
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "config.h"
#include "Entradas.h"
#include "Sensores.h"
#include "Chaleira.h"
#include "Receita.h"  

Adafruit_SSD1306 tela(128, 64, &Wire, -1);
Botao btnOk(PIN_BTN_OK);
Botao btnVoltar(PIN_BTN_VOLTAR);
Balanca balanca;
Termometro termometro;
Chaleira chaleira;
Receita receita;

// ---------------- MAQUINA DE ESTADOS 
enum Estado {
  ST_AGUA, ST_RATIO, ST_TEMP, ST_RESUMO,
  ST_DOSE, ST_MOER, ST_MONTAR, ST_CAFE, ST_PRONTO,
  ST_PREPARO, ST_RESULTADO
};
Estado estado = ST_AGUA;
uint32_t tEstado = 0;

// Selecoes do usuario
int aguaSel = AGUA_PADRAO;
int ratioSel = RATIO_PADRAO_X10;
int tempSel = TEMP_PADRAO;

// Preparo
uint32_t tInicioPreparo = 0;
uint8_t idxEtapa = 0;
float tFimDespejo = 0;         
bool ultimoAvaliado = false;
float pontosEtapa[3] = {0, 0, 0};
float erroEtapa[3] = {0, 0, 0};
uint8_t nAvaliadas = 0;
bool doseBipou = false;
bool avisoAgua = false;
uint32_t ultimoLog = 0;

// Resultado
float resTotal = 0, resDrawdown = 0, resPontos = 0, resPesoFinal = 0;
int8_t resCliques = 0;
const char* resTexto = "";

Chaleira::Estado chaleiraAnterior = Chaleira::DESLIGADA;

//  FUNCOES DE DESENHO
// =====================================================================
void textoCentro(const char* s, int y, uint8_t tam = 1) {
  int16_t x1, y1;
  uint16_t w, h;
  tela.setTextSize(tam);
  tela.getTextBounds(s, 0, 0, &x1, &y1, &w, &h);
  tela.setCursor((128 - w) / 2, y);
  tela.print(s);
}

// Barra horizontal: frac 0..1 preenchido; marcador (0..1) = linha vertical "onde deveria estar"
void barra(int x, int y, int w, int h, float frac, float marcador = -1) {
  frac = constrain(frac, 0.0f, 1.0f);
  tela.drawRect(x, y, w, h, SSD1306_WHITE);
  int cheio = (int)((w - 4) * frac);
  if (cheio > 0) tela.fillRect(x + 2, y + 2, cheio, h - 4, SSD1306_WHITE);
  if (marcador >= 0) {
    int mx = x + 2 + (int)((w - 4) * constrain(marcador, 0.0f, 1.0f));
    // desenha em "inverso" para aparecer sobre a parte cheia ou vazia
    for (int yy = y - 2; yy < y + h + 2; yy++) tela.drawPixel(mx, yy, SSD1306_INVERSE);
  }
}

void tempoMMSS(char* buf, size_t n, float s) {
  if (s < 0) s = 0;
  int t = (int)s;
  snprintf(buf, n, "%d:%02d", t / 60, t % 60);
}

// Cabecalho: titulo a esquerda, temperatura/estado da chaleira a direita
void cabecalho(const char* titulo) {
  tela.setTextSize(1);
  tela.setCursor(0, 0);
  tela.print(titulo);
  char buf[12];
  if (chaleira.estado() == Chaleira::FALHA) snprintf(buf, sizeof(buf), "ERRO");
  else if (termometro.ok()) snprintf(buf, sizeof(buf), "%.0f", termometro.celsius());
  else snprintf(buf, sizeof(buf), "--");
  int x = 128 - (strlen(buf) + 1) * 6;
  tela.setCursor(x, 0);
  tela.print(buf);
  tela.write(248);  // simbolo de grau (cp437)
  if (chaleira.ssr()) tela.fillCircle(x - 5, 3, 2, SSD1306_WHITE);        // aquecendo
  else if (chaleira.ligada()) tela.drawCircle(x - 5, 3, 2, SSD1306_WHITE); // mantendo
  tela.drawFastHLine(0, 10, 128, SSD1306_WHITE);
}

void linhaAgua(int y) {
  char buf[24];
  tela.setTextSize(1);
  tela.setCursor(0, y);
  if (chaleira.estado() == Chaleira::FALHA) {
    snprintf(buf, sizeof(buf), "Chaleira: %s", chaleira.falha());
  } else if (chaleira.pronta()) {
    snprintf(buf, sizeof(buf), "Agua pronta (%.0f%c)", termometro.celsius(), 248);
  } else if (chaleira.ligada()) {
    snprintf(buf, sizeof(buf), "Agua: %.0f/%d%c", termometro.ok() ? termometro.celsius() : 0.0f, tempSel, 248);
  } else {
    snprintf(buf, sizeof(buf), "Chaleira desligada");
  }
  tela.print(buf);
}

void desenhar() {
  char buf[32];
  tela.clearDisplay();
  tela.setTextColor(SSD1306_WHITE);

  switch (estado) {
    case ST_AGUA: {
      cabecalho("1/3 Agua total");
      snprintf(buf, sizeof(buf), "%dg", aguaSel);
      textoCentro(buf, 20, 3);
      snprintf(buf, sizeof(buf), "Cafe: %.1fg", aguaSel / (ratioSel / 10.0f));
      textoCentro(buf, 54, 1);
      break;
    }
    case ST_RATIO: {
      cabecalho("2/3 Proporcao");
      snprintf(buf, sizeof(buf), "1:%.1f", ratioSel / 10.0f);
      textoCentro(buf, 20, 3);
      snprintf(buf, sizeof(buf), "%dg agua / %.1fg cafe", aguaSel, aguaSel / (ratioSel / 10.0f));
      textoCentro(buf, 54, 1);
      break;
    }
    case ST_TEMP: {
      cabecalho("3/3 Temperatura");
      snprintf(buf, sizeof(buf), "%d%cC", tempSel, 248);
      textoCentro(buf, 20, 3);
      textoCentro("Claro 94+ Escuro 88-", 54, 1);
      break;
    }
    case ST_RESUMO: {
      cabecalho("Resumo");
      tela.setTextSize(1);
      tela.setCursor(0, 16); tela.printf("Agua:  %d g", aguaSel);
      tela.setCursor(0, 26); tela.printf("Cafe:  %.1f g (1:%.1f)", receita.cafe, receita.ratio);
      tela.setCursor(0, 36); tela.printf("Temp:  %d%cC", tempSel, 248);
      tela.setCursor(0, 54); tela.print("OK = ligar chaleira");
      break;
    }
    case ST_DOSE: {
      cabecalho("Pese o cafe");
      float p = balanca.gramas();        // tela: passos de 0,5 g
      float pf = balanca.fino();         // meta: valor sem arredondar
      snprintf(buf, sizeof(buf), "%.1fg", p);
      tela.setTextSize(2); tela.setCursor(0, 15); tela.print(buf);
      snprintf(buf, sizeof(buf), "/%.1fg", receita.cafe);
      tela.setTextSize(1); tela.setCursor(128 - strlen(buf) * 6, 21); tela.print(buf);
      barra(0, 34, 128, 10, pf / receita.cafe);
      float falta = receita.cafe - pf;
      tela.setCursor(0, 54);
      if (fabsf(falta) <= DOSE_TOLERANCIA_G) tela.print("Na medida! OK >");
      else if (falta > 0) tela.printf("Falta %.1f g", falta);
      else tela.printf("Tire %.1f g", -falta);
      break;
    }
    case ST_MOER: {
      cabecalho("Moa o cafe");
      tela.setTextSize(1);
      tela.setCursor(0, 14); tela.print("Moa os graos (medio-");
      tela.setCursor(0, 23); tela.print("fino, tipo sal fino)");
      tela.setCursor(0, 33); tela.print("Enxague o filtro.");
      linhaAgua(44);
      tela.setCursor(0, 55); tela.print("OK quando terminar");
      break;
    }
    case ST_MONTAR: {
      cabecalho("Monte na balanca");
      tela.setTextSize(1);
      tela.setCursor(0, 16); tela.print("Jarra + V60 + filtro");
      tela.setCursor(0, 26); tela.print("(filtro ja molhado,");
      tela.setCursor(0, 36); tela.print(" agua descartada)");
      tela.setCursor(0, 54); tela.print("OK = zerar balanca");
      break;
    }
    case ST_CAFE: {
      cabecalho("Coloque o cafe");
      float p = balanca.gramas();
      snprintf(buf, sizeof(buf), "%.1fg", p);
      tela.setTextSize(2); tela.setCursor(0, 15); tela.print(buf);
      snprintf(buf, sizeof(buf), "/%.1fg", receita.cafe);
      tela.setTextSize(1); tela.setCursor(128 - strlen(buf) * 6, 21); tela.print(buf);
      tela.setCursor(0, 35); tela.print("Nivele o leito");
      if (avisoAgua) {
        tela.setCursor(0, 46); tela.print("Agua nao esta pronta");
        tela.setCursor(0, 55); tela.print("OK de novo p/ seguir");
      } else {
        linhaAgua(46);
        tela.setCursor(0, 55); tela.print("OK = continuar");
      }
      break;
    }
    case ST_PRONTO: {
      cabecalho("Tudo pronto!");
      tela.setTextSize(1);
      tela.setCursor(0, 15); tela.print("Comece o bloom:");
      snprintf(buf, sizeof(buf), "%.0f g", receita.e[0].alvo);
      textoCentro(buf, 26, 2);
      tela.setCursor(0, 46); tela.print("Timer inicia sozinho");
      tela.setCursor(0, 55); tela.print("ao despejar (ou OK)");
      break;
    }
    case ST_PREPARO: {
      const Etapa& s = receita.e[idxEtapa];
      float t = (millis() - tInicioPreparo) / 1000.0f;
      float p = balanca.gramas();   // numero grande da tela
      float pf = balanca.fino();    // barra e dicas (sem atraso do arredondamento)

      // linha 1: nome da etapa + cronometro
      tela.setTextSize(1);
      tela.setCursor(0, 0); tela.print(s.nome);
      tempoMMSS(buf, sizeof(buf), t);
      tela.setCursor(128 - strlen(buf) * 6, 0); tela.print(buf);
      tela.drawFastHLine(0, 10, 128, SSD1306_WHITE);

      // peso atual grande + alvo
      snprintf(buf, sizeof(buf), "%.0fg", p);
      tela.setTextSize(2); tela.setCursor(0, 14); tela.print(buf);
      snprintf(buf, sizeof(buf), "/%.0fg", s.alvo);
      tela.setTextSize(1); tela.setCursor(128 - strlen(buf) * 6, 20); tela.print(buf);

      tela.setCursor(0, 54);
      if (s.despejo) {
        float delta = s.alvo - s.alvoAnterior;
        float ideal = receita.pesoIdeal(idxEtapa, t);
        barra(0, 36, 128, 12, (pf - s.alvoAnterior) / delta, (ideal - s.alvoAnterior) / delta);
        float tol = (delta * 0.08f > 4.0f) ? delta * 0.08f : 4.0f;
        if (pf >= s.alvo + 3) tela.printf("PASSOU! +%.0fg", pf - s.alvo);
        else if (pf >= s.alvo - 1.5f) tela.print(">> PARE! Alvo ok <<");
        else if (pf < ideal - tol) tela.print("Mais rapido >>>");
        else if (pf > ideal + tol) tela.print("Mais devagar...");
        else tela.print("Boa! Ritmo certo");
      } else if (idxEtapa < 5) {
        // espera: barra = contagem regressiva para a proxima etapa
        float frac = (t - s.inicio) / (float)(s.fim - s.inicio);
        barra(0, 36, 128, 12, frac);
        tempoMMSS(buf, sizeof(buf), s.fim - t);
        if (pf >= s.alvo + 3) tela.printf("Passou +%.0fg  %s", pf - s.alvo, buf);
        else tela.printf("Proximo: %.0fg em %s", receita.e[idxEtapa + 1].alvo, buf);
      } else {
        // drawdown
        float d = tFimDespejo > 0 ? t - tFimDespejo : 0;
        tempoMMSS(buf, sizeof(buf), d);
        tela.setCursor(0, 36); tela.printf("Escorrendo %s", buf);
        tela.setCursor(0, 46); tela.printf("(ideal %d-%ds)", receita.drawMin, receita.drawMax);
        tela.setCursor(0, 55); tela.print("OK = parou de pingar");
      }
      break;
    }
    case ST_RESULTADO: {
      tela.setTextSize(1);
      tela.setCursor(0, 0); tela.print("RESULTADO");
      // estrelas: 1 a 3
      int estrelas = resPontos >= 85 ? 3 : (resPontos >= 60 ? 2 : 1);
      for (int i = 0; i < 3; i++) {
        int cx = 100 + i * 10;
        if (i < estrelas) {  // estrela cheia = dois triangulos sobrepostos
          tela.fillTriangle(cx - 4, 6, cx + 4, 6, cx, 0, SSD1306_WHITE);
          tela.fillTriangle(cx - 4, 2, cx + 4, 2, cx, 8, SSD1306_WHITE);
        } else {
          tela.drawTriangle(cx - 4, 6, cx + 4, 6, cx, 0, SSD1306_WHITE);
        }
      }
      tela.drawFastHLine(0, 10, 128, SSD1306_WHITE);
      char t1[8], t2[8];
      tempoMMSS(t1, sizeof(t1), resTotal);
      tempoMMSS(t2, sizeof(t2), resDrawdown);
      tela.setCursor(0, 13); tela.printf("Total %s  %.0fg", t1, resPesoFinal);
      tela.setCursor(0, 23); tela.printf("Drawdown %s (%d-%d)", t2, receita.drawMin, receita.drawMax);
      tela.setCursor(0, 33); tela.printf("Pontos: %.0f/100", resPontos);
      tela.setCursor(0, 44); tela.print(resTexto);
      tela.setCursor(0, 55);
      if (resCliques != 0) tela.printf("~%d clique%s  OK=menu", abs(resCliques), abs(resCliques) > 1 ? "s" : "");
      else tela.print("OK = nova receita");
      break;
    }
  }
  tela.display();
}

void telaMensagem(const char* l1, const char* l2 = "") {
  tela.clearDisplay();
  tela.setTextColor(SSD1306_WHITE);
  textoCentro(l1, 20, 1);
  textoCentro(l2, 34, 1);
  tela.display();
}

void tararComTela() {
  telaMensagem("Zerando balanca...", "nao toque nela");
  balanca.tarar();
  Buzzer::bipe(1, 3000, 40);
}

// =====================================================================
//  TRANSICOES
// =====================================================================
void irPara(Estado novo) {
  estado = novo;
  tEstado = millis();
  Encoder::zerar();
  Serial.printf("[ESTADO] -> %d\n", (int)novo);
}

void cancelar() {
  chaleira.parar();
  Buzzer::bipe(1, 800, 400);
  irPara(ST_AGUA);
}

void iniciarPreparo() {
  tInicioPreparo = millis();
  idxEtapa = 0;
  tFimDespejo = 0;
  nAvaliadas = 0;
  ultimoAvaliado = false;
  Buzzer::bipe(2);
  Serial.println("CSV;t_s;peso_g;peso_tela_g;temp_C;etapa");
  irPara(ST_PREPARO);
}

void avaliarDespejo(float alvo, float peso) {
  if (nAvaliadas >= 3) return;
  erroEtapa[nAvaliadas] = peso - alvo;
  pontosEtapa[nAvaliadas] = receita.pontosDespejo(peso - alvo);
  Serial.printf("[AVALIA] despejo %d: alvo %.0f, peso %.1f, pontos %.0f\n",
                nAvaliadas + 1, alvo, peso, pontosEtapa[nAvaliadas]);
  nAvaliadas++;
}

void finalizarPreparo(float t) {
  float p = balanca.fino();
  if (!ultimoAvaliado) { avaliarDespejo(receita.agua, p); ultimoAvaliado = true; }
  if (tFimDespejo <= 0) tFimDespejo = receita.e[4].fim;  // nunca chegou em 97%
  resTotal = t;
  resDrawdown = t - tFimDespejo;
  resPesoFinal = p;
  float somaP = 0;
  for (uint8_t i = 0; i < nAvaliadas; i++) somaP += pontosEtapa[i];
  float mediaDespejos = nAvaliadas ? somaP / nAvaliadas : 0;
  resPontos = 0.7f * mediaDespejos + 0.3f * receita.pontosDrawdown(resDrawdown);
  resTexto = receita.recomendacao(resDrawdown, resCliques);
  Serial.printf("[RESULTADO] total %.0fs drawdown %.0fs pontos %.0f -> %s\n",
                resTotal, resDrawdown, resPontos, resTexto);
  Buzzer::bipe(3, 2600, 100);
  irPara(ST_RESULTADO);
}

// =====================================================================
//  LOGICA DE CADA ESTADO (entradas)
// =====================================================================
void processar(int giro) {
  bool ok = btnOk.clicou();
  bool voltar = btnVoltar.clicou();

  switch (estado) {
    case ST_AGUA:
      aguaSel = constrain(aguaSel + giro * AGUA_PASSO, AGUA_MIN, AGUA_MAX);
      if (ok) irPara(ST_RATIO);
      break;

    case ST_RATIO:
      ratioSel = constrain(ratioSel + giro * RATIO_PASSO_X10, RATIO_MIN_X10, RATIO_MAX_X10);
      if (ok) irPara(ST_TEMP);
      if (voltar) irPara(ST_AGUA);
      break;

    case ST_TEMP:
      tempSel = constrain(tempSel + giro, TEMP_MIN, TEMP_MAX);
      if (ok) { receita.calcular(aguaSel, ratioSel / 10.0f); irPara(ST_RESUMO); }
      if (voltar) irPara(ST_RATIO);
      break;

    case ST_RESUMO:
      if (ok) {
        chaleira.limparFalha();
        chaleira.iniciar(tempSel);
        doseBipou = false;
        tararComTela();
        irPara(ST_DOSE);
      }
      if (voltar) irPara(ST_TEMP);
      break;

    case ST_DOSE: {
      float falta = receita.cafe - balanca.fino();
      if (fabsf(falta) <= DOSE_TOLERANCIA_G) {
        if (!doseBipou) { Buzzer::bipe(2, 2800, 60); doseBipou = true; }
      } else if (fabsf(falta) > 1.0f) {
        doseBipou = false;
      }
      if (ok) irPara(ST_MOER);
      if (voltar) { chaleira.parar(); irPara(ST_RESUMO); }
      break;
    }

    case ST_MOER:
      if (ok) irPara(ST_MONTAR);
      if (voltar) irPara(ST_DOSE);
      break;

    case ST_MONTAR:
      if (ok) { tararComTela(); avisoAgua = false; irPara(ST_CAFE); }
      if (voltar) irPara(ST_MOER);
      break;

    case ST_CAFE:
      if (ok) {
        if (!chaleira.pronta() && chaleira.ligada() && !avisoAgua) {
          avisoAgua = true;             // primeiro OK: so avisa
          Buzzer::bipe(2, 900, 120);
        } else {
          chaleira.parar();             // agua vai sair da base: desliga o SSR
          tararComTela();
          irPara(ST_PRONTO);
        }
      }
      if (voltar) irPara(ST_MONTAR);
      break;

    case ST_PRONTO:
      if (ok || balanca.fino() >= INICIO_AUTO_G) iniciarPreparo();
      if (voltar) { chaleira.iniciar(tempSel); avisoAgua = false; irPara(ST_CAFE); }
      break;

    case ST_PREPARO: {
      float t = (millis() - tInicioPreparo) / 1000.0f;
      float p = balanca.fino();     // metas, avaliacao e drawdown usam o valor fino
      if (tFimDespejo <= 0 && p >= FIM_DESPEJO_FRACAO * receita.agua) tFimDespejo = t;

      // avanca etapas pelo tempo
      while (idxEtapa < 5 && t >= receita.e[idxEtapa].fim) {
        const Etapa& s = receita.e[idxEtapa];
        // avalia o despejo anterior ao fim de cada espera (da tempo de terminar o despejo)
        if (!s.despejo) avaliarDespejo(s.alvo, p);
        idxEtapa++;
        Buzzer::bipe(receita.e[idxEtapa].despejo ? 2 : 1);
      }
      // ultimo despejo: avalia 15 s apos o fim previsto
      if (idxEtapa == 5 && !ultimoAvaliado && t >= receita.e[5].inicio + PAUSA_ENTRE_S) {
        avaliarDespejo(receita.agua, p);
        ultimoAvaliado = true;
      }
      if (idxEtapa == 5 && ok) finalizarPreparo(t);
      // log CSV para graficos do relatorio
      if (millis() - ultimoLog >= LOG_CSV_MS) {
        ultimoLog = millis();
        Serial.printf("CSV;%.1f;%.2f;%.1f;%.2f;%d\n", t, p, balanca.gramas(), termometro.celsius(), idxEtapa);
      }
      break;
    }

    case ST_RESULTADO:
      if (ok) irPara(ST_AGUA);
      break;
  }
}

// =====================================================================
//  SETUP / LOOP
// =====================================================================
void setup() {
  Serial.begin(115200);
  chaleira.begin();  // primeiro de tudo: garante SSR desligado
  Buzzer::begin();

  Wire.begin(PIN_OLED_SDA, PIN_OLED_SCL);
  if (!tela.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    Serial.println("ERRO: OLED nao encontrado (confira endereco 0x3C/0x3D e fios SDA/SCL)");
  }
  tela.cp437(true);
  tela.clearDisplay();
  tela.setTextColor(SSD1306_WHITE);
  textoCentro("SmartBarista", 8, 2);
  textoCentro("V60", 28, 2);
  tela.display();

  Encoder::begin();
  btnOk.begin();
  btnVoltar.begin();
  termometro.begin();
  balanca.begin();

  bool balOk = balanca.detectada();
  if (balOk) balanca.tarar();
  delay(900);
  termometro.update();
  int nSens = termometro.sensores();

  tela.clearDisplay();
  tela.setTextSize(1);
  tela.setCursor(0, 0);  tela.print("Verificacao:");
  tela.setCursor(0, 14); tela.printf("Balanca:  %s", balOk ? "OK" : "ERRO");
  tela.setCursor(0, 24); tela.printf("Termometro: %s", nSens > 0 ? "OK" : "ERRO");
  tela.setCursor(0, 34); tela.printf("Calib: %.1f", balanca.fator());
  tela.setCursor(0, 50); tela.print(balOk && nSens ? "Tudo certo!" : "Veja o Serial Monitor");
  tela.display();
  Serial.printf("Balanca: %s (BalancaFiltro ativo) | DS18B20: %d sensor(es) | calib %.2f\n",
                balOk ? "OK" : "ERRO", nSens, balanca.fator());
  Buzzer::bipe(1);
  uint32_t t0 = millis();
  while (millis() - t0 < 2000) Buzzer::update();

  receita.calcular(aguaSel, ratioSel / 10.0f);
  irPara(ST_AGUA);
}

void loop() {
  btnOk.update();
  btnVoltar.update();
  balanca.update();
  termometro.update();
  chaleira.update(termometro.celsius());
  Buzzer::update();

  // alerta sonoro se a chaleira entrar em falha
  if (chaleira.estado() == Chaleira::FALHA && chaleiraAnterior != Chaleira::FALHA) Buzzer::bipe(4, 700, 150);
  // bipe quando a agua chega na temperatura
  if (chaleira.estado() == Chaleira::MANTENDO && chaleiraAnterior == Chaleira::AQUECENDO) Buzzer::bipe(3, 2400, 80);
  chaleiraAnterior = chaleira.estado();

  int giro = Encoder::ler();

  if (btnOk.longo() && estado != ST_AGUA) {
    cancelar();
  } else {
    processar(giro);
  }

  static uint32_t ultimoDesenho = 0;
  if (millis() - ultimoDesenho >= 80) {  // ~12 quadros/s
    ultimoDesenho = millis();
    desenhar();
  }
}
