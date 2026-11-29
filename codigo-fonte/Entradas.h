// =====================================================================
//  Entradas: encoder rotativo (por interrupcao) e botoes com debounce
// =====================================================================
#pragma once
#include <Arduino.h>
#include "config.h"

// ---------------- ENCODER ----------------
// Decodificacao em quadratura por tabela: cada mudanca de CLK/DT gera
// +1, -1 ou 0 (ruido/salto invalido). Robusto contra bounce.
// Encoder "pelado" (3 pinos, sem modulo): pino do meio no GND, os outros
// dois em CLK/DT. Os pull-ups internos do ESP32 bastam.
namespace Encoder {
  static volatile int32_t contagem = 0;
  static volatile uint8_t estadoAnt = 0;
  static int32_t consumido = 0;
  static DRAM_ATTR const int8_t TABELA[16] = {
     0, -1,  1,  0,
     1,  0,  0, -1,
    -1,  0,  0,  1,
     0,  1, -1,  0 };

  static void IRAM_ATTR isr() {
    uint8_t s = (digitalRead(PIN_ENC_CLK) << 1) | digitalRead(PIN_ENC_DT);
    estadoAnt = ((estadoAnt << 2) | s) & 0x0F;
    contagem += TABELA[estadoAnt];
  }

  static void begin() {
    pinMode(PIN_ENC_CLK, INPUT_PULLUP);
    pinMode(PIN_ENC_DT, INPUT_PULLUP);
    estadoAnt = (digitalRead(PIN_ENC_CLK) << 1) | digitalRead(PIN_ENC_DT);
    attachInterrupt(digitalPinToInterrupt(PIN_ENC_CLK), isr, CHANGE);
    attachInterrupt(digitalPinToInterrupt(PIN_ENC_DT), isr, CHANGE);
  }

  // Retorna quantos "cliques" o encoder girou desde a ultima chamada (+/-)
  static int ler() {
    int32_t c = contagem;  // leitura de 32 bits e atomica no ESP32
    int32_t cliques = (c - consumido) / ENC_PASSOS_POR_CLIQUE;
    consumido += cliques * ENC_PASSOS_POR_CLIQUE;
#if ENC_INVERTER
    return -cliques;
#else
    return cliques;
#endif
  }

  static void zerar() { consumido = contagem; }
}

// ---------------- BOTAO ----------------
// Gera eventos de "clique" (soltou antes de 1,5 s) e "longo" (segurou 1,5 s).
class Botao {
 public:
  explicit Botao(uint8_t pino) : pino_(pino) {}

  void begin() { pinMode(pino_, INPUT_PULLUP); }

  void update() {
    clique_ = false;
    longo_ = false;
    bool leitura = (digitalRead(pino_) == LOW);
    uint32_t agora = millis();
    if (leitura != ultimaLeitura_) {
      ultimaLeitura_ = leitura;
      ultimaMudanca_ = agora;
    }
    if ((agora - ultimaMudanca_) > 25 && leitura != estavel_) {
      estavel_ = leitura;
      if (estavel_) {
        inicio_ = agora;
        longoDisparado_ = false;
      } else if (!longoDisparado_) {
        clique_ = true;
      }
    }
    if (estavel_ && !longoDisparado_ && (agora - inicio_) > 1500) {
      longo_ = true;
      longoDisparado_ = true;
    }
  }

  bool clicou() const { return clique_; }
  bool longo() const { return longo_; }
  bool pressionado() const { return estavel_; }

 private:
  uint8_t pino_;
  bool ultimaLeitura_ = false, estavel_ = false;
  bool clique_ = false, longo_ = false, longoDisparado_ = false;
  uint32_t ultimaMudanca_ = 0, inicio_ = 0;
};
