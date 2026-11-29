// =====================================================================
//  Controle da chaleira via SSR: liga/desliga com histerese + seguranca
// =====================================================================
#pragma once
#include <Arduino.h>
#include "config.h"

class Chaleira {
 public:
  enum Estado { DESLIGADA, AQUECENDO, MANTENDO, FALHA };

  void begin() {
    pinMode(PIN_SSR, OUTPUT);
    setSSR(false);
  }

  void iniciar(float alvo) {
    alvo_ = alvo;
    estado_ = AQUECENDO;
    pronta_ = false;
    fervura_ = false;
    falha_ = "";
    tInicio_ = millis();
    tRef_ = 0;
    tempRef_ = NAN;
  }

  void parar() {
    if (estado_ != FALHA) estado_ = DESLIGADA;
    setSSR(false);
  }

  // Chamar sempre no loop com a temperatura atual (NAN se sensor falhou)
  void update(float temp) {
    if (estado_ == DESLIGADA || estado_ == FALHA) {
      setSSR(false);
      return;
    }
    uint32_t agora = millis();
    if (isnan(temp)) { falhar("Sensor temp."); return; }

    float desliga = alvo_ - TEMP_OFFSET_DESLIGA;

    if (estado_ == AQUECENDO) {
      setSSR(true);
      if (isnan(tempRef_)) { tempRef_ = temp; tRef_ = agora; }

      if (temp >= desliga) {               // chegou: desliga e passa a manter
        setSSR(false);
        estado_ = MANTENDO;
        pronta_ = true;
        tManter_ = agora;
        return;
      }
      if (agora - tRef_ > AQUEC_CHECK_MS) {  // esta esquentando?
        if (temp - tempRef_ < AQUEC_MIN_SUBIDA) {
          if (temp >= TEMP_FERVURA_MIN) {
            // Nao sobe mais e esta quente: e o ponto de fervura local (altitude).
            // Novo alvo = temperatura atual.
            fervura_ = true;
            alvo_ = temp + TEMP_OFFSET_DESLIGA - 0.5f;
            setSSR(false);
            estado_ = MANTENDO;
            pronta_ = true;
            tManter_ = agora;
            return;
          }
          falhar("Nao esquenta");  // chaleira desligada? sensor fora da agua?
          return;
        }
        tempRef_ = temp;
        tRef_ = agora;
      }
      if (agora - tInicio_ > AQUEC_TIMEOUT_MS) falhar("Timeout aquec.");

    } else if (estado_ == MANTENDO) {
      if (ssr_ && temp >= desliga) setSSR(false);
      else if (!ssr_ && temp <= desliga - TEMP_HISTERESE) setSSR(true);

      if (ssr_ && agora - tSsrOn_ > SSR_ON_MAX_MANTER_MS) falhar("Nao reaquece");
      if (agora - tManter_ > MANTER_TIMEOUT_MS) { parar(); }  // esqueceram ligada
    }
  }

  Estado estado() const { return estado_; }
  bool ligada() const { return estado_ == AQUECENDO || estado_ == MANTENDO; }
  bool pronta() const { return pronta_; }
  bool ssr() const { return ssr_; }
  bool emFervura() const { return fervura_; }
  const char* falha() const { return falha_; }
  float alvo() const { return alvo_; }
  void limparFalha() { if (estado_ == FALHA) estado_ = DESLIGADA; falha_ = ""; }

 private:
  void setSSR(bool on) {
    if (on && !ssr_) tSsrOn_ = millis();
    ssr_ = on;
    digitalWrite(PIN_SSR, on ? HIGH : LOW);
  }
  void falhar(const char* motivo) {
    setSSR(false);
    estado_ = FALHA;
    falha_ = motivo;
    Serial.printf("[CHALEIRA] FALHA: %s\n", motivo);
  }

  Estado estado_ = DESLIGADA;
  float alvo_ = TEMP_PADRAO;
  bool ssr_ = false, pronta_ = false, fervura_ = false;
  const char* falha_ = "";
  uint32_t tInicio_ = 0, tRef_ = 0, tManter_ = 0, tSsrOn_ = 0;
  float tempRef_ = NAN;
};
