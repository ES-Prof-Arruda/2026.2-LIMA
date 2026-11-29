// =====================================================================
//  Balanca (HX711), termometro (DS18B20) e buzzer - tudo nao bloqueante
// =====================================================================
#pragma once
#include <Arduino.h>
#include <HX711.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <Preferences.h>
#include "config.h"
#include "BalancaFiltro.h"

// ---------------- BALANCA ----------------
// HX711 + BalancaFiltro (mediana, media adaptativa, trava de deriva/auto-zero,
// tela em passos de 0,5 g com histerese).
//   gramas()  -> valor para MOSTRAR na tela (passos de 0,5 g, nao fica pulando)
//   fino()    -> valor filtrado sem arredondar: usar em metas, vazao e pontuacao
//   estavel() -> true quando a leitura esta parada
class Balanca {
 public:
  void begin() {
    hx_.begin(PIN_HX711_DT, PIN_HX711_SCK);
    // Fator de calibracao salvo na memoria flash (NVS) pelo sketch TesteHardware
    Preferences p;
    p.begin("smartbar", true);
    fator_ = p.getFloat("calib", CALIB_PADRAO);
    p.end();
    if (fator_ == 0) fator_ = CALIB_PADRAO;
  }

  bool detectada() { return hx_.wait_ready_timeout(1000); }

  // Tara bloqueante (~1,5 s a 10 Hz). Chamar com a tela mostrando "Zerando...".
  // Faz a media bruta (zero exato em contagens do HX711) e reinicia o filtro,
  // assim a deriva acumulada antes da tara nao passa para a proxima etapa.
  void tarar(uint8_t amostras = 15) {
    long soma = 0;
    uint8_t ok = 0;
    for (uint8_t i = 0; i < amostras; i++) {
      if (hx_.wait_ready_timeout(300)) {
        soma += hx_.read();
        ok++;
      }
    }
    if (ok) offset_ = soma / ok;
    bf_ = BalancaFiltro();  // filtro novo, comeca em 0,0 g
    for (uint8_t i = 0; i < 5; i++)  // enche a mediana para nao comecar "nervoso"
      if (hx_.wait_ready_timeout(300)) bf_.atualizar((hx_.read() - offset_) / fator_);
    bf_.tarar();
    ultimaLeitura_ = millis();
  }

  // Tara instantanea por software (nao trava o loop)
  void tararRapido() { bf_.tarar(); }

  // Chamar sempre no loop: le quando o HX711 tem dado novo (10 ou 80 Hz)
  void update() {
    if (!hx_.is_ready()) return;
    bf_.atualizar((hx_.read() - offset_) / fator_);
    ultimaLeitura_ = millis();
  }

  float gramas() const { return bf_.valor(); }
  float fino() const { return bf_.fino(); }
  bool estavel() const { return bf_.estavel(); }
  bool ok() const { return (millis() - ultimaLeitura_) < 1000; }
  float fator() const { return fator_; }

 private:
  HX711 hx_;
  BalancaFiltro bf_;
  long offset_ = 0;
  float fator_ = CALIB_PADRAO;
  uint32_t ultimaLeitura_ = 0;
};

// ---------------- TERMOMETRO ----------------
class Termometro {
 public:
  Termometro() : ow_(PIN_DS18B20), ds_(&ow_) {}

  void begin() {
    ds_.begin();
    ds_.setResolution(12);            // 0,0625 C, conversao de 750 ms
    ds_.setWaitForConversion(false);  // nao trava o loop
    ds_.requestTemperatures();
    tPedido_ = millis();
  }

  void update() {
    if (millis() - tPedido_ < 800) return;
    float t = ds_.getTempCByIndex(0);
    bool invalida = (t == DEVICE_DISCONNECTED_C) || (t < -20 || t > 110);
    // 85.0 e o valor de "power-on reset" do sensor: so aceita se for coerente
    if (t == 85.0f && (isnan(temp_) || fabsf(temp_ - 85.0f) > 5)) invalida = true;
    if (invalida) {
      if (++falhas_ >= 3) temp_ = NAN;
    } else {
      falhas_ = 0;
      temp_ = t;
    }
    ds_.requestTemperatures();
    tPedido_ = millis();
  }

  float celsius() const { return temp_; }
  bool ok() const { return !isnan(temp_); }
  int sensores() { return ds_.getDeviceCount(); }

 private:
  OneWire ow_;
  DallasTemperature ds_;
  float temp_ = NAN;
  uint8_t falhas_ = 0;
  uint32_t tPedido_ = 0;
};

// ---------------- BUZZER ----------------
namespace Buzzer {
  static uint32_t fim = 0;
  static uint8_t repeticoes = 0;
  static uint16_t freq = 0, dur = 0;
  static uint32_t proximo = 0;

  static void begin() {
    pinMode(PIN_BUZZER, OUTPUT);
    digitalWrite(PIN_BUZZER, LOW);
  }

  static void somAgora(uint16_t f, uint16_t ms) {
#if BUZZER_ATIVO
    digitalWrite(PIN_BUZZER, HIGH);
#else
    tone(PIN_BUZZER, f);
#endif
    fim = millis() + ms;
  }

  // n bipes de 'ms' milissegundos (nao bloqueia)
  static void bipe(uint8_t n = 1, uint16_t f = 2200, uint16_t ms = 80) {
    repeticoes = n;
    freq = f;
    dur = ms;
    proximo = millis();
  }

  static void update() {
    uint32_t agora = millis();
    if (fim && (int32_t)(agora - fim) >= 0) {
#if BUZZER_ATIVO
      digitalWrite(PIN_BUZZER, LOW);
#else
      noTone(PIN_BUZZER);
#endif
      fim = 0;
    }
    if (repeticoes && !fim && (int32_t)(agora - proximo) >= 0) {
      somAgora(freq, dur);
      repeticoes--;
      proximo = agora + dur * 2;
    }
  }
}
