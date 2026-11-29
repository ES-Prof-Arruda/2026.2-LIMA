// =====================================================================
//  SmartBarista V60 - TESTE DE HARDWARE E CALIBRACAO  (versao 27/11)
//
//  Serial Monitor em 115200 baud, final de linha "Nova linha" (Newline).
//  Digite o numero do teste + Enter. Nos testes continuos, Enter sozinho
//  sai do teste; nos testes de balanca, "t" + Enter faz a tara.
//
//  Pinos e parametros vem do config.h (copia identica do firmware).
//  Se mudar a pinagem, copie o config.h do SmartBaristaV60 para esta pasta.
//  O filtro da balanca e o mesmo BalancaFiltro.h usado no firmware.
//
//  A calibracao (teste 5) fica salva na flash ("smartbar"/"calib") e o
//  firmware principal le automaticamente.
// =====================================================================
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <HX711.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <Preferences.h>
#include "config.h"
#include "BalancaFiltro.h"

Adafruit_SSD1306 oled(128, 64, &Wire, -1);
HX711 hx;
OneWire ow(PIN_DS18B20);
DallasTemperature ds(&ow);
bool oledOk = false;

// =====================================================================
//  Utilitarios de serial
// =====================================================================
void limparEntrada() {
  delay(5);
  while (Serial.available()) Serial.read();
}

// Espera uma linha digitada (bloqueante; so para menus)
String lerLinha() {
  limparEntrada();
  String s;
  while (true) {
    if (Serial.available()) {
      char c = Serial.read();
      if (c == '\n' || c == '\r') { if (s.length()) break; }
      else s += c;
    }
    delay(2);
  }
  s.trim();
  return s;
}

// Nao bloqueante: 0 = nada digitado, '\n' = Enter sozinho, senao a letra digitada
char lerComando() {
  if (!Serial.available()) return 0;
  delay(5);
  char c = 0;
  while (Serial.available()) {
    char x = Serial.read();
    if (x != '\n' && x != '\r' && !c) c = x;
  }
  return c ? (char)tolower(c) : '\n';
}

bool teclou() { return lerComando() != 0; }

// =====================================================================
//  Utilitarios de balanca
// =====================================================================
bool balancaResponde() {
  if (hx.wait_ready_timeout(1000)) return true;
  Serial.printf("HX711 nao responde: confira DT=GPIO %d, SCK=GPIO %d e VCC em 3V3.\n",
                PIN_HX711_DT, PIN_HX711_SCK);
  return false;
}

long mediaBruta(int n) {
  long soma = 0; int ok = 0;
  for (int i = 0; i < n; i++)
    if (hx.wait_ready_timeout(300)) { soma += hx.read(); ok++; }
  return ok ? soma / ok : 0;
}

float lerFatorSalvo(bool avisar) {
  Preferences p;
  p.begin("smartbar", true);
  float f = p.getFloat("calib", 0);
  p.end();
  if (f == 0) {
    if (avisar) Serial.printf("Balanca ainda NAO calibrada: usando CALIB_PADRAO (%.1f). Rode o teste 5.\n", CALIB_PADRAO);
    return CALIB_PADRAO;
  }
  if (avisar) Serial.printf("Fator de calibracao salvo: %.3f\n", f);
  return f;
}

// Mostra o peso filtrado no OLED, no mesmo formato do firmware (passos de 0,5 g)
void oledPeso(float g, bool estavel, const char* titulo) {
  if (!oledOk) return;
  oled.clearDisplay();
  oled.setTextColor(SSD1306_WHITE);
  oled.setTextSize(1);
  oled.setCursor(0, 0);  oled.print(titulo);
  oled.setTextSize(3);
  oled.setCursor(0, 22); oled.printf("%6.1f", g);
  oled.setTextSize(1);
  oled.setCursor(110, 36); oled.print("g");
  oled.setCursor(0, 56); oled.print(estavel ? "ESTAVEL" : "...");
  oled.setCursor(70, 56); oled.print("t=tara");
  oled.display();
}

// Laco de leitura com o BalancaFiltro: usado no teste 9 e na conferencia
// da calibracao. Le o HX711 sem bloquear (10 Hz), mostra na serial e no OLED.
void rodarBalancaFiltrada(float fator, long zeroBruto, const char* titulo) {
  BalancaFiltro bf;
  Serial.println("Colunas: bruto = sem filtro | fino = filtrado (vazao/metas) | tela = passos de 0,5 g");
  Serial.println("Comandos: t + Enter = tara (bf.tarar())   |   Enter = sair");
  uint32_t ultimoPrint = 0, ultimaLeitura = millis();
  float bruto = 0;
  limparEntrada();
  while (true) {
    char c = lerComando();
    if (c == '\n') break;
    if (c == 't') { bf.tarar(); Serial.println(">> TARA"); }

    if (hx.is_ready()) {
      bruto = (hx.read() - zeroBruto) / fator;
      bf.atualizar(bruto);
      ultimaLeitura = millis();
    }
    if (millis() - ultimaLeitura > 1000) {
      Serial.println("HX711 parou de responder! Confira os fios.");
      ultimaLeitura = millis();
    }
    if (millis() - ultimoPrint >= 200) {
      ultimoPrint = millis();
      Serial.printf("bruto %8.2f | fino %8.2f | tela %7.1f g  %s\n",
                    bruto, bf.fino(), bf.valor(), bf.estavel() ? "[estavel]" : "");
      oledPeso(bf.valor(), bf.estavel(), titulo);
    }
  }
}

// =====================================================================
//  1. I2C + OLED
// =====================================================================
void testeI2C() {
  Serial.printf("\n== Scanner I2C (SDA=GPIO %d, SCL=GPIO %d) ==\n", PIN_OLED_SDA, PIN_OLED_SCL);
  int n = 0;
  for (uint8_t a = 1; a < 127; a++) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) { Serial.printf("Dispositivo em 0x%02X\n", a); n++; }
  }
  if (!n) Serial.printf("Nada encontrado: confira VCC 3V3/GND, SDA=GPIO %d, SCL=GPIO %d.\n", PIN_OLED_SDA, PIN_OLED_SCL);
  oledOk = oled.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR);
  if (oledOk) {
    oled.clearDisplay();
    oled.drawRect(0, 0, 128, 64, SSD1306_WHITE);
    oled.setTextColor(SSD1306_WHITE);
    oled.setTextSize(2); oled.setCursor(16, 16); oled.print("OLED OK");
    oled.setTextSize(1); oled.setCursor(10, 40); oled.print("borda deve aparecer");
    oled.display();
    Serial.println("OLED iniciado: deve aparecer 'OLED OK' com uma borda em volta.");
  } else {
    Serial.printf("Falha no OLED em 0x%02X. Se o scanner achou 0x3D, mude OLED_ADDR no config.h.\n", OLED_ADDR);
  }
}

// =====================================================================
//  2. Encoder e botoes
// =====================================================================
void testeEntradas() {
  Serial.printf("\n== Encoder (CLK=%d, DT=%d) e botoes (VOLTAR=%d, OK=%d) == (Enter para sair)\n",
                PIN_ENC_CLK, PIN_ENC_DT, PIN_BTN_VOLTAR, PIN_BTN_OK);
  pinMode(PIN_ENC_CLK, INPUT_PULLUP);
  pinMode(PIN_ENC_DT, INPUT_PULLUP);
  pinMode(PIN_BTN_VOLTAR, INPUT_PULLUP);
  pinMode(PIN_BTN_OK, INPUT_PULLUP);

  // Mesma tabela de quadratura do Entradas.h: transicao invalida (ruido) soma 0
  static const int8_t tab[16] = {0,-1,1,0, 1,0,0,-1, -1,0,0,1, 0,1,-1,0};
  uint8_t est = (digitalRead(PIN_ENC_CLK) << 1) | digitalRead(PIN_ENC_DT);
  long pos = 0, ultimaPos = 0;
  int voltarAnt = HIGH, okAnt = HIGH;
  uint32_t okDesde = 0;
  bool longoAvisado = false;

  limparEntrada();
  while (!teclou()) {  // polling: suficiente para teste
    uint8_t s = (digitalRead(PIN_ENC_CLK) << 1) | digitalRead(PIN_ENC_DT);
    est = ((est << 2) | s) & 0x0F;
    pos += ENC_INVERTER ? -tab[est] : tab[est];
    if (pos != ultimaPos) {
      Serial.printf("Encoder passos: %ld  (cliques ~ %ld)\n", pos, pos / ENC_PASSOS_POR_CLIQUE);
      ultimaPos = pos;
    }

    int voltar = digitalRead(PIN_BTN_VOLTAR), ok = digitalRead(PIN_BTN_OK);
    if (voltar != voltarAnt) {
      Serial.println(voltar == LOW ? "VOLTAR pressionado" : "VOLTAR solto");
      voltarAnt = voltar; delay(20);
    }
    if (ok != okAnt) {
      Serial.println(ok == LOW ? "OK pressionado" : "OK solto");
      okAnt = ok; okDesde = millis(); longoAvisado = false; delay(20);
    }
    if (ok == LOW && !longoAvisado && millis() - okDesde >= 1500) {
      Serial.println("OK segurado 1,5 s  -> no firmware isso CANCELA e desliga a chaleira");
      longoAvisado = true;
    }
  }
  Serial.printf("Config atual: ENC_PASSOS_POR_CLIQUE=%d, ENC_INVERTER=%d.\n", ENC_PASSOS_POR_CLIQUE, ENC_INVERTER);
  Serial.println("Girando p/ direita os passos devem SUBIR (senao ENC_INVERTER 1). 1 clique = 4 passos (ou 2).");
}

// =====================================================================
//  3. DS18B20
// =====================================================================
float lerTemp() {
  ds.requestTemperatures();  // bloqueante (750 ms): ok para teste
  return ds.getTempCByIndex(0);
}

void testeTemp() {
  Serial.printf("\n== DS18B20 (GPIO %d) == (Enter para sair)\n", PIN_DS18B20);
  ds.begin();
  int n = ds.getDeviceCount();
  Serial.printf("Sensores encontrados: %d\n", n);
  if (!n) {
    Serial.printf("Nenhum: confira o resistor 4,7k entre dados e 3V3 e o fio de dados no GPIO %d.\n", PIN_DS18B20);
    return;
  }
  ds.setResolution(12);
  ds.setWaitForConversion(true);
  limparEntrada();
  while (!teclou()) {
    float t = lerTemp();
    if (t == DEVICE_DISCONNECTED_C) Serial.println("Leitura falhou (-127): mau contato ou falta o pull-up?");
    else Serial.printf("Temperatura: %.2f C\n", t);
  }
  Serial.println("Verificacao: gelo + agua deve ler 0 +- 0,5 C; agua fervendo ~98-100 C (menos em altitude).");
}

// =====================================================================
//  4. Balanca: leitura bruta (sem calibracao e sem filtro)
// =====================================================================
void testeBalancaBruta() {
  Serial.printf("\n== HX711 leitura bruta (DT=%d, SCK=%d) == (Enter para sair)\n", PIN_HX711_DT, PIN_HX711_SCK);
  if (!balancaResponde()) return;
  long zero = mediaBruta(10);
  Serial.printf("Zero bruto: %ld\n", zero);
  limparEntrada();
  while (!teclou()) {
    long r = mediaBruta(5);
    Serial.printf("bruto %ld   (diferenca do zero: %ld)\n", r, r - zero);
  }
  Serial.println("Verificacao: aperte o prato -> a diferenca muda bastante e volta ao soltar.");
  Serial.println("Valor travado ou sempre 0 = fio da celula, DT/SCK trocados ou VCC.");
}

// =====================================================================
//  5. Calibracao (media bruta, sem filtro) + conferencia COM o filtro
// =====================================================================
void calibrar() {
  Serial.println("\n== Calibracao da balanca ==");
  if (!balancaResponde()) return;
  lerFatorSalvo(true);

  Serial.println("1) Deixe a balanca VAZIA (so o prato), sem encostar, e aperte Enter.");
  lerLinha();
  delay(1000);  // deixa assentar depois de apertar a mesa
  long zero = mediaBruta(30);
  Serial.printf("   zero = %ld\n", zero);

  Serial.println("2) Coloque um peso CONHECIDO (ideal 200-1000 g, pesado numa balanca de cozinha),");
  Serial.println("   espere uns 3 s e digite o peso em gramas + Enter:");
  float g = lerLinha().toFloat();
  if (g <= 0) { Serial.println("Peso invalido. Nada salvo."); return; }
  long carga = mediaBruta(30);
  float fator = (carga - zero) / g;
  Serial.printf("   carga = %ld  ->  fator = %.3f\n", carga, fator);
  if (fabsf(fator) < 1) { Serial.println("Fator muito pequeno: a celula esta ligada? Nada salvo."); return; }
  if (fator < 0) Serial.println("   (fator negativo = celula invertida; funciona normalmente)");

  Preferences p;
  p.begin("smartbar", false);
  p.putFloat("calib", fator);
  p.end();
  Serial.println("   Salvo na flash! O firmware principal vai usar este valor.");

  Serial.println("\n3) Conferencia com o BalancaFiltro (igual ao firmware).");
  Serial.println("   Tire e recoloque o peso algumas vezes: 'tela' deve voltar ao mesmo valor (+- 0,5 g).");
  rodarBalancaFiltrada(fator, zero, "Conferencia calib.");
}

// =====================================================================
//  6. SSR
// =====================================================================
void testeSSR() {
  Serial.printf("\n== SSR / LED no GPIO %d ==\n", PIN_SSR);
  Serial.println("Use um LED (330 ohm) ou uma LAMPADA no lugar da chaleira no primeiro teste.");
  Serial.println("Digite 's' + Enter para piscar 3 vezes (1 s ligado, 1 s desligado).");
  if (lerLinha() != "s") return;
  for (int i = 0; i < 3; i++) {
    digitalWrite(PIN_SSR, HIGH); Serial.println("LIGADO  (LED do SSR deve acender)"); delay(1000);
    digitalWrite(PIN_SSR, LOW);  Serial.println("desligado"); delay(1000);
  }
  Serial.println("Verificacao: multimetro na entrada do SSR -> ~3,2 V ligado e 0 V desligado.");
}

// =====================================================================
//  7. Inercia termica (ajusta TEMP_OFFSET_DESLIGA)
// =====================================================================
void testeInercia() {
  Serial.println("\n== Teste de inercia termica (chaleira real) ==");
  ds.begin();
  if (!ds.getDeviceCount()) { Serial.println("Sem DS18B20."); return; }
  ds.setResolution(12);
  ds.setWaitForConversion(true);
  Serial.println("Chaleira com agua (o volume que voce costuma usar), sensor na agua,");
  Serial.println("interruptor da chaleira LIGADO. Digite a temperatura de corte (ex.: 85):");
  float alvo = lerLinha().toFloat();
  if (alvo < 40 || alvo > 95) { Serial.println("Use um valor entre 40 e 95."); return; }
  Serial.printf("Digite 's' + Enter para aquecer ate %.1f C (Enter durante o teste aborta).\n", alvo);
  if (lerLinha() != "s") return;

  uint32_t t0 = millis();
  float t = lerTemp(), tInicial = t;
  if (t == DEVICE_DISCONNECTED_C) { Serial.println("Sensor sem leitura. Abortado."); return; }
  digitalWrite(PIN_SSR, HIGH);
  Serial.println("CSV;t_s;temp_C;ssr");
  bool abortado = false;
  while (t < alvo) {
    t = lerTemp();
    Serial.printf("CSV;%.1f;%.2f;1\n", (millis() - t0) / 1000.0, t);
    if (teclou() || millis() - t0 > AQUEC_TIMEOUT_MS || t == DEVICE_DISCONNECTED_C) { abortado = true; break; }
    if (millis() - t0 > 90000 && t - tInicial < AQUEC_MIN_SUBIDA) { Serial.println("Nao esquentou em 90 s!"); abortado = true; break; }
  }
  digitalWrite(PIN_SSR, LOW);
  if (abortado) { Serial.println("Abortado, SSR desligado."); return; }

  float maximo = t;
  uint32_t tc = millis();
  while (millis() - tc < 90000 && !teclou()) {  // observa 90 s depois de desligar
    t = lerTemp();
    if (t != DEVICE_DISCONNECTED_C && t > maximo) maximo = t;
    Serial.printf("CSV;%.1f;%.2f;0\n", (millis() - t0) / 1000.0, t);
  }
  float over = maximo - alvo;
  Serial.printf("\nDesligou em %.1f C, maximo depois: %.1f C  ->  overshoot = %.1f C\n", alvo, maximo, over);
  Serial.printf("Coloque TEMP_OFFSET_DESLIGA = %.1f no config.h (hoje: %.1f)\n", over < 0.3f ? 0.3f : over, TEMP_OFFSET_DESLIGA);
}

// =====================================================================
//  8. Buzzer
// =====================================================================
void testeBuzzer() {
  Serial.printf("\n== Buzzer (GPIO %d) ==\n", PIN_BUZZER);
  pinMode(PIN_BUZZER, OUTPUT);
  Serial.println("Tom (buzzer passivo): 3 notas...");
  tone(PIN_BUZZER, 1500); delay(200); tone(PIN_BUZZER, 2200); delay(200); tone(PIN_BUZZER, 3000); delay(200);
  noTone(PIN_BUZZER);
  delay(300);
  Serial.println("Liga/desliga (buzzer ativo): 3 bipes...");
  for (int i = 0; i < 3; i++) { digitalWrite(PIN_BUZZER, HIGH); delay(150); digitalWrite(PIN_BUZZER, LOW); delay(150); }
  Serial.printf("Config atual: BUZZER_ATIVO=%d.\n", BUZZER_ATIVO);
  Serial.println("So o segundo tocou -> buzzer ATIVO (BUZZER_ATIVO 1). As 3 notas tocaram bem -> passivo (0).");
}

// =====================================================================
//  9. Balanca com filtro (BalancaFiltro.h), serial + OLED
// =====================================================================
void testeBalancaFiltro() {
  Serial.println("\n== Balanca com filtro (BalancaFiltro.h) ==");
  if (!balancaResponde()) return;
  float fator = lerFatorSalvo(true);
  Serial.println("Deixe a balanca vazia: zerando...");
  long zero = mediaBruta(15);
  Serial.println("Verificacoes:");
  Serial.println(" - parada: 'tela' nao pode ficar pulando; [estavel] aparece em ~1,5 s");
  Serial.println(" - despejando agua: 'fino' acompanha rapido, sem atraso grande");
  Serial.println(" - parada com peso: 'bruto' pode subir devagar (creep), 'tela' deve ficar presa");
  rodarBalancaFiltrada(fator, zero, "Balanca filtrada");
}

// =====================================================================
//  10. Deriva / creep com log CSV (bruto x filtrado)
// =====================================================================
void testeDeriva() {
  Serial.println("\n== Deriva da balanca (log CSV, bruto x filtrado) ==");
  if (!balancaResponde()) return;
  float fator = lerFatorSalvo(true);
  Serial.println("Duracao em minutos (Enter vazio nao vale; ex.: 5):");
  int minutos = lerLinha().toInt();
  if (minutos < 1 || minutos > 60) { Serial.println("Use de 1 a 60 min."); return; }

  Serial.println("1) Balanca VAZIA, sem encostar. Enter para zerar.");
  lerLinha();
  delay(1000);
  long zero = mediaBruta(20);
  BalancaFiltro bf;
  for (int i = 0; i < 20; i++)                                   // enche o filtro
    if (hx.wait_ready_timeout(300)) bf.atualizar((hx.read() - zero) / fator);
  bf.tarar();

  Serial.println("2) Coloque o peso (ex.: 500 g), solte e aperte Enter. O log comeca em 3 s.");
  lerLinha();
  uint32_t espera = millis();
  while (millis() - espera < 3000)                               // assenta, mantendo o filtro vivo
    if (hx.is_ready()) bf.atualizar((hx.read() - zero) / fator);

  Serial.println("CSV;t_s;bruto_g;fino_g;tela_g;estavel");
  uint32_t t0 = millis(), ultimo = t0, fim = t0 + minutos * 60000UL;
  double soma = 0; int n = 0;
  float bMin = 1e9, bMax = -1e9, tMin = 1e9, tMax = -1e9, bIni = NAN, bFim = 0;
  limparEntrada();
  while (millis() < fim && !teclou()) {
    if (hx.is_ready()) {
      float g = (hx.read() - zero) / fator;
      bf.atualizar(g);
      soma += g; n++;
    }
    if (millis() - ultimo >= 1000 && n) {                        // 1 linha por segundo
      ultimo += 1000;
      float bruto = soma / n; soma = 0; n = 0;
      if (isnan(bIni)) bIni = bruto;
      bFim = bruto;
      bMin = min(bMin, bruto); bMax = max(bMax, bruto);
      tMin = min(tMin, bf.valor()); tMax = max(tMax, bf.valor());
      Serial.printf("CSV;%lu;%.2f;%.2f;%.1f;%d\n", (millis() - t0) / 1000, bruto, bf.fino(), bf.valor(), bf.estavel());
      oledPeso(bf.valor(), bf.estavel(), "Teste de deriva");
    }
  }
  if (isnan(bIni)) { Serial.println("Sem leituras."); return; }
  Serial.println("\n----- Resumo -----");
  Serial.printf("Bruto (media/s): andou %+.2f g do inicio ao fim, variacao total %.2f g\n", bFim - bIni, bMax - bMin);
  Serial.printf("Tela (filtrada): variacao total %.1f g\n", tMax - tMin);
  Serial.println("Meta do roteiro: < 1 g em 5 min. Copie as linhas CSV para o relatorio");
  Serial.println("(da para comparar antes/depois da base 3D cantilever).");
}

// =====================================================================
//  Menu
// =====================================================================
void menu() {
  Serial.println("\n========= SmartBarista - Teste de Hardware =========");
  Serial.println(" 1 - I2C + OLED");
  Serial.println(" 2 - Encoder e botoes");
  Serial.println(" 3 - Termometro DS18B20");
  Serial.println(" 4 - Balanca: leitura bruta");
  Serial.println(" 5 - Balanca: CALIBRAR (salva na flash) + conferencia filtrada");
  Serial.println(" 6 - SSR (pisca 3x)");
  Serial.println(" 7 - Inercia termica da chaleira (ajusta TEMP_OFFSET_DESLIGA)");
  Serial.println(" 8 - Buzzer");
  Serial.println(" 9 - Balanca com filtro (BalancaFiltro.h) na serial e no OLED");
  Serial.println("10 - Balanca: teste de deriva com log CSV");
  Serial.print("Escolha: ");
}

void imprimirPinagem() {
  Serial.println("Pinagem (config.h):");
  Serial.printf("  HX711 DT/SCK %d/%d | SSR %d | DS18B20 %d\n", PIN_HX711_DT, PIN_HX711_SCK, PIN_SSR, PIN_DS18B20);
  Serial.printf("  OLED SDA/SCL %d/%d (0x%02X) | Encoder CLK/DT %d/%d\n", PIN_OLED_SDA, PIN_OLED_SCL, OLED_ADDR, PIN_ENC_CLK, PIN_ENC_DT);
  Serial.printf("  VOLTAR %d | OK %d | Buzzer %d\n", PIN_BTN_VOLTAR, PIN_BTN_OK, PIN_BUZZER);
  if (psramFound())
    Serial.println("  ATENCAO: modulo com PSRAM (WROVER): GPIO 16/17 sao da PSRAM e nao funcionam para OLED/encoder!");
}

void setup() {
  pinMode(PIN_SSR, OUTPUT);
  digitalWrite(PIN_SSR, LOW);  // seguranca primeiro
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);
  Serial.begin(115200);
  delay(500);
  Wire.begin(PIN_OLED_SDA, PIN_OLED_SCL);
  oledOk = oled.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR);
  if (oledOk) {
    oled.clearDisplay();
    oled.setTextColor(SSD1306_WHITE);
    oled.setTextSize(1);
    oled.setCursor(0, 0);  oled.print("TesteHardware");
    oled.setCursor(0, 16); oled.print("Use o Serial Monitor");
    oled.setCursor(0, 28); oled.print("115200 / Nova linha");
    oled.display();
  }
  hx.begin(PIN_HX711_DT, PIN_HX711_SCK);
  ds.begin();
  Serial.println();
  imprimirPinagem();
  menu();
}

void loop() {
  String op = lerLinha();
  Serial.println(op);
  switch (op.toInt()) {
    case 1:  testeI2C(); break;
    case 2:  testeEntradas(); break;
    case 3:  testeTemp(); break;
    case 4:  testeBalancaBruta(); break;
    case 5:  calibrar(); break;
    case 6:  testeSSR(); break;
    case 7:  testeInercia(); break;
    case 8:  testeBuzzer(); break;
    case 9:  testeBalancaFiltro(); break;
    case 10: testeDeriva(); break;
    default: Serial.println("Opcao invalida."); break;
  }
  digitalWrite(PIN_SSR, LOW);
  menu();
}
