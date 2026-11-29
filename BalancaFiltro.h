// BalancaFiltro.h — SmartBarista V60
// Filtro para a leitura do HX711: mediana (tira picos) + média adaptativa
// (suave parada, rápida no despejo) + compensação de deriva/creep quando estável
// + exibição em passos de 0,5 g com histerese (o número não fica pulando).
//
// Uso:
//   #include "BalancaFiltro.h"
//   BalancaFiltro bf;
//   void loop() {
//     if (balanca.is_ready()) {                 // não bloqueia
//       float g = bf.atualizar(balanca.get_units(1));  // 1 leitura, já calibrada
//       // g        -> número para a tela (passos de 0,5 g)
//       // bf.fino()   -> valor sem arredondar (use p/ vazão g/s e para as metas)
//       // bf.estavel() -> true quando parado (bom p/ ícone "estável")
//     }
//   }
//   Tara: troque balanca.tare() por bf.tarar() (instantâneo, não trava o loop).
#pragma once
#include <Arduino.h>
#include <math.h>

class BalancaFiltro {
public:
  // ===================== Ajustes =====================
  float    passo          = 0.5f;   // resolução mostrada (g)
  float    histerese      = 0.15f;  // g extras antes de trocar o número (0,5/2 + 0,15 = 0,4 g)
  float    alfaLento      = 0.08f;  // suavização parada (menor = mais estável, mais lento)
  float    alfaRapido     = 0.60f;  // suavização durante mudança real (despejo)
  float    limiarMudanca  = 1.5f;   // g de diferença p/ chegar no alfaRapido
  float    faixaEstavel   = 0.30f;  // variação máx. em ~1 s p/ considerar parada (g)
  uint32_t tempoEstavelMs = 1500;   // tempo parada antes de travar a deriva
  float    faixaZero      = 1.0f;   // estável abaixo disso => puxa para 0,0 (auto-zero)
  float    ganhoDeriva    = 0.05f;  // velocidade da correção por amostra (~2 s a 10 Hz)
  float    derivaMax      = 5.0f;   // limite da correção acumulada (g)
  float    faixaRetrava   = 0.8f;   // se reestabilizar perto do valor anterior, mantém o anterior
  bool     compensarDeriva = true;  // false = desliga creep/auto-zero

  // Recebe gramas (já com calibração) e devolve o valor para exibir.
  float atualizar(float gramas) {
    if (isnan(gramas)) return _mostrado;
    uint32_t agora = millis();

    // 1) Mediana móvel de 5: elimina picos isolados
    _med[_iMed] = gramas;
    _iMed = (_iMed + 1) % MED_N;
    if (_nMed < MED_N) _nMed++;
    float m = mediana();

    if (!_iniciado) {
      _ema = m; _tara = m; _iniciado = true; _desde = agora;
    }

    // 2) Média exponencial adaptativa
    float d = m - _ema;
    float t = fabsf(d) / limiarMudanca;
    if (t > 1.0f) t = 1.0f;
    _ema += (alfaLento + (alfaRapido - alfaLento) * t) * d;

    // 3) Estabilidade: faixa de variação no último ~1 s
    _jan[_iJan] = _ema;
    _iJan = (_iJan + 1) % JAN_N;
    if (_nJan < JAN_N) _nJan++;
    float mn = _jan[0], mx = _jan[0];
    for (uint8_t i = 1; i < _nJan; i++) { mn = min(mn, _jan[i]); mx = max(mx, _jan[i]); }
    bool quieto = (_nJan == JAN_N) && (mx - mn) < faixaEstavel;
    if (!quieto) { _desde = agora; _estavel = false; _travado = false; }
    else if (agora - _desde >= tempoEstavelMs) _estavel = true;

    // 4) Compensação de deriva: parada, o valor fica preso onde estabilizou
    float v = _ema - _tara - _deriva;
    if (_estavel && compensarDeriva) {
      if (!_travado) {
        _travado = true;
        if (fabsf(v) < faixaZero)                  _ref = 0.0f;
        else if (fabsf(v - _ref) > faixaRetrava)   _ref = v;   // mudou de verdade
        // senão: foi só uma oscilação, continua preso no valor anterior
      }
      _deriva += ganhoDeriva * (v - _ref);
      if (_deriva >  derivaMax) _deriva =  derivaMax;
      if (_deriva < -derivaMax) _deriva = -derivaMax;
      v = _ema - _tara - _deriva;
    }
    _fino = v;

    // 5) Passos de 0,5 g com histerese
    if (fabsf(v - _mostrado) > passo * 0.5f + histerese) {
      _mostrado = roundf(v / passo) * passo;
      if (_mostrado == 0.0f) _mostrado = 0.0f;  // evita "-0.0"
    }
    return _mostrado;
  }

  void tarar() {                  // tara por software, instantânea
    _tara = _ema; _deriva = 0; _fino = 0; _mostrado = 0; _ref = 0;
    _travado = false; _estavel = false; _desde = millis();
  }

  float valor()   const { return _mostrado; }
  float fino()    const { return _fino; }
  bool  estavel() const { return _estavel; }

private:
  static const uint8_t MED_N = 5;
  static const uint8_t JAN_N = 10;   // ~1 s a 10 Hz
  float   _med[MED_N] = {0}, _jan[JAN_N] = {0};
  uint8_t _iMed = 0, _nMed = 0, _iJan = 0, _nJan = 0;
  bool    _iniciado = false, _estavel = false, _travado = false;
  float   _ema = 0, _tara = 0, _deriva = 0, _ref = 0, _fino = 0, _mostrado = 0;
  uint32_t _desde = 0;

  float mediana() {
    float a[MED_N];
    for (uint8_t i = 0; i < _nMed; i++) a[i] = _med[i];
    for (uint8_t i = 1; i < _nMed; i++) {      // insertion sort (5 itens)
      float x = a[i]; int8_t j = i - 1;
      while (j >= 0 && a[j] > x) { a[j + 1] = a[j]; j--; }
      a[j + 1] = x;
    }
    return a[_nMed / 2];
  }
};
