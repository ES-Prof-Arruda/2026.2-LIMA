// =====================================================================
//  SmartBarista V60 - configuracoes gerais
//  Mude aqui os pinos e parametros; o resto do codigo usa estes nomes.
// =====================================================================
#pragma once

// ---------------- PINOS ----------------
// Traseira (cabos): HX711, SSR, termometro
#define PIN_HX711_DT   13
#define PIN_HX711_SCK  14
#define PIN_SSR        33   
#define PIN_DS18B20    32   // manter 4,7 kΩ p/ 3V3

// Frente (painel): OLED, encoder, botoes, buzzer
#define PIN_OLED_SDA    4
#define PIN_OLED_SCL   16
#define OLED_ADDR    0x3C   // endereço I2C do display
#define PIN_ENC_CLK    17
#define PIN_ENC_DT     18
#define PIN_BTN_VOLTAR 19   // botao da esquerda
#define PIN_BTN_OK     21   // botao da direita
#define PIN_BUZZER     22

// ---------------- HARDWARE ----------------
#define BUZZER_ATIVO          0   // 1 = buzzer ativo (so liga/desliga), 0 = passivo (tom)
#define ENC_PASSOS_POR_CLIQUE 4   // normalmente 4. Se precisar de 2 cliques para mudar 1 valor, use 2
#define ENC_INVERTER          0   // 1 se girar para a direita diminuir

// ---------------- RECEITA ----------------
#define AGUA_MIN      150     // g
#define AGUA_MAX      600     // g (V60 tamanho 02 aguenta ~600 g)
#define AGUA_PASSO    10
#define AGUA_PADRAO   250

#define RATIO_MIN_X10    130  // 1:13.0
#define RATIO_MAX_X10    180  // 1:18.0
#define RATIO_PASSO_X10  5    // passos de 0.5
#define RATIO_PADRAO_X10 150  // 1:15

#define TEMP_MIN      85      // graus C
#define TEMP_MAX      97
#define TEMP_PADRAO   93

#define BLOOM_FATOR         2.5f   // bloom = 2.5 x peso do cafe
#define BLOOM_ESPERA_S      45     // 2o despejo comeca aos 45 s (ou 30 s apos o bloom)
#define VAZAO_IDEAL_GS      4.0f   // g/s usado para calcular a duracao dos despejos
#define DESPEJO_MIN_S       30     // duracao minima de cada despejo principal
#define PAUSA_ENTRE_S       15     // pausa entre o 2o e o 3o despejo
#define FRACAO_DESPEJO2     0.60f  // 2o despejo leva ate 60% da agua

#define DRAWDOWN_MIN_S      60     // drawdown ideal para 250 g de agua
#define DRAWDOWN_JANELA_S   30     // ideal = [min, min + janela]
#define DRAWDOWN_POR_100G   10     // + 10 s de drawdown para cada 100 g acima de 250 g

// ---------------- BALANCA ----------------
#define CALIB_PADRAO        420.0f // usado se nunca calibrou (rode o TesteHardware)
#define DOSE_TOLERANCIA_G   0.3f
#define INICIO_AUTO_G       3.0f   // cronometro inicia quando entram 3 g de agua
#define FIM_DESPEJO_FRACAO  0.97f  // considera "terminou de despejar" com 97% da agua

// ---------------- CHALEIRA ----------------
#define TEMP_OFFSET_DESLIGA 1.5f   // desliga X graus antes do alvo (inercia termica) - ajuste com o teste
#define TEMP_HISTERESE      1.5f   // religa quando cair X graus abaixo do ponto de desligar
#define AQUEC_TIMEOUT_MS    (15UL * 60UL * 1000UL) // maximo aquecendo direto
#define MANTER_TIMEOUT_MS   (25UL * 60UL * 1000UL) // maximo mantendo quente sem iniciar o preparo
#define SSR_ON_MAX_MANTER_MS (5UL * 60UL * 1000UL) // SSR ligado direto no modo manter (chaleira fora da base?)
#define AQUEC_CHECK_MS      60000UL // a cada 60 s verifica se a agua esquentou
#define AQUEC_MIN_SUBIDA    2.0f    // ...pelo menos 2 graus
#define TEMP_FERVURA_MIN    88.0f   // acima disso, "nao sobe mais" = fervendo (altitude)

// ---------------- DEBUG ----------------
#define LOG_CSV_MS          500     // CSV pela serial durante o preparo
