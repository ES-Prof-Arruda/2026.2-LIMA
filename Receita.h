// =====================================================================
//  Receita V60: calcula as etapas (bloom + 2 despejos) e a avaliacao
// =====================================================================
#pragma once
#include <Arduino.h>
#include "config.h"

static inline uint16_t maiorU16(uint32_t a, uint32_t b) { return (uint16_t)(a > b ? a : b); }

struct Etapa {
  const char* nome;
  uint16_t inicio;      // s
  uint16_t fim;         // s
  float alvoAnterior;   // g acumulados no inicio da etapa
  float alvo;           // g acumulados ao final da etapa
  bool despejo;         // true = despejar; false = aguardar
};

class Receita {
 public:
  static const uint8_t N_ETAPAS = 6;  // 0 bloom, 1 espera, 2 despejo, 3 pausa, 4 despejo, 5 drawdown
  Etapa e[N_ETAPAS];
  float agua = AGUA_PADRAO;   // g
  float cafe = 0;             // g
  float ratio = 15.0f;
  uint16_t drawMin = 60, drawMax = 90;  // janela ideal de drawdown (s)

  void calcular(float aguaG, float ratioX) {
    agua = aguaG;
    ratio = ratioX;
    cafe = roundf(agua / ratio * 10.0f) / 10.0f;  // 1 casa decimal

    float bloom = roundf(cafe * BLOOM_FATOR);
    float alvo2 = roundf(agua * FRACAO_DESPEJO2);

    uint16_t t = 0;
    uint16_t dBloom = maiorU16(10, (uint16_t)(bloom / 5.0f));
    e[0] = {"Bloom", t, (uint16_t)(t + dBloom), 0, bloom, true};
    t += dBloom;

    uint16_t t2 = maiorU16(BLOOM_ESPERA_S, t + 30);
    e[1] = {"Bloom: aguarde", t, t2, bloom, bloom, false};
    t = t2;

    uint16_t d2 = maiorU16(DESPEJO_MIN_S, (uint16_t)((alvo2 - bloom) / VAZAO_IDEAL_GS));
    e[2] = {"2o despejo", t, (uint16_t)(t + d2), bloom, alvo2, true};
    t += d2;

    e[3] = {"Aguarde", t, (uint16_t)(t + PAUSA_ENTRE_S), alvo2, alvo2, false};
    t += PAUSA_ENTRE_S;

    uint16_t d3 = maiorU16(DESPEJO_MIN_S, (uint16_t)((agua - alvo2) / VAZAO_IDEAL_GS));
    e[4] = {"3o despejo", t, (uint16_t)(t + d3), alvo2, agua, true};
    t += d3;

    e[5] = {"Drawdown", t, 0xFFFF, agua, agua, false};  // termina quando o usuario aperta OK

    // Leito de cafe maior escorre mais devagar
    float extra = ((agua > 250.0f) ? (agua - 250.0f) : 0.0f) / 100.0f * DRAWDOWN_POR_100G;
    drawMin = DRAWDOWN_MIN_S + (uint16_t)extra;
    drawMax = drawMin + DRAWDOWN_JANELA_S;
  }

  // Peso que "deveria" estar na balanca no instante t (rampa linear nos despejos)
  float pesoIdeal(uint8_t i, float t) const {
    const Etapa& s = e[i];
    if (!s.despejo) return s.alvo;
    float f = (t - s.inicio) / (float)(s.fim - s.inicio);
    f = constrain(f, 0.0f, 1.0f);
    return s.alvoAnterior + f * (s.alvo - s.alvoAnterior);
  }

  // Pontos (0-100) de um despejo pelo erro no fim da etapa.
  // Erro de 25 g (receita de 250 g) zera; escala com o tamanho da receita.
  float pontosDespejo(float erroG) const {
    float escala = 4.0f * 250.0f / agua;
    return constrain(100.0f - fabsf(erroG) * escala, 0.0f, 100.0f);
  }

  // Pontos (0-100) do drawdown: dentro da janela = 100, perde 3 pontos por segundo fora
  float pontosDrawdown(float d) const {
    if (d >= drawMin && d <= drawMax) return 100;
    float fora = (d < drawMin) ? (drawMin - d) : (d - drawMax);
    return constrain(100.0f - fora * 3.0f, 0.0f, 100.0f);
  }

  // Recomendacao de moagem a partir do tempo de drawdown
  const char* recomendacao(float d, int8_t& cliques) const {
    if (d < drawMin - 15) { cliques = -2; return "Moa MAIS FINO"; }
    if (d < drawMin)      { cliques = -1; return "Moa um pouco + fino"; }
    if (d > drawMax + 15) { cliques = 2;  return "Moa MAIS GROSSO"; }
    if (d > drawMax)      { cliques = 1;  return "Moa um pouco + grosso"; }
    cliques = 0;
    return "Moagem perfeita!";
  }
};
