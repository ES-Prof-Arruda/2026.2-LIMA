# SmartBarista V60

Guia de preparo de café V60 com ESP32. O equipamento pesa a água e o café em tempo real, controla a temperatura da água e conduz o preparo etapa por etapa em um display OLED, com avisos sonoros.

Projeto da disciplina de Sistemas Embarcados — Sistemas de Informação.

## O que o projeto faz

- **Receita guiada:** a partir da dose de café, calcula o bloom (2,5× o peso do café) e os despejos (até 60% e 100% da água), mostrando na tela quanto falta para cada etapa.
- **Balança com filtro:** célula de carga + HX711, com filtro em software (mediana de 5 amostras, média adaptativa, trava de deriva/auto-zero e exibição em passos de 0,5 g).
- **Controle de temperatura:** sensor DS18B20 e um relé de estado sólido (SSR) que liga a chaleira, mantém a temperatura com histerese e desliga quando o preparo termina.
- **Recomendação de moagem:** mede o tempo de drawdown (até 97% da água passar) e o compara com a janela ideal (60–90 s para 250 g) para sugerir ajuste.
- **Pontuação do preparo:** 70% pela regularidade dos despejos e 30% pelo drawdown.
- **Segurança:** o aquecimento é cortado por sensor inválido, falta de subida de temperatura, ou tempo máximo aquecendo/mantendo.
- **Registro:** cada preparo gera um log CSV pela serial (`t_s; peso_g; peso_tela_g; temp_C; etapa`).

## Hardware

| Módulo | Função | Pino ESP32 |
|---|---|---|
| HX711 (DT/SCK) | Leitura da célula de carga | 13 / 14 |
| DS18B20 | Temperatura da água | 32 (pull-up 4,7 kΩ) |
| SSR | Aciona a chaleira | 33 (pull-down 10 kΩ) |
| OLED I2C (0x3C) | Interface | SDA 4 / SCL 16 |
| Encoder rotativo | Navegação e ajustes | CLK 17 / DT 18 |
| Botão VOLTAR | Voltar | 19 |
| Botão OK | Confirmar (segurar 1,5 s = cancelar) | 21 |
| Buzzer | Avisos sonoros | 22 |

Placa: **ESP32 Dev Module** (módulo WROOM; em módulos WROVER os GPIO 16/17 são ocupados pela PSRAM).

> **Segurança elétrica:** o SSR fica em uma extensão controlada, que comuta apenas a fase, com fusível, dissipador e cabo de 2,5 mm². A chaleira em si não é modificada.

## Estrutura do repositório

```
SmartBaristaV60/   Firmware principal (config.h, Sensores.h, BalancaFiltro.h, ...)

```

Os pinos e parâmetros ficam em `config.h`.

## Como compilar e gravar

1. Instale a Arduino IDE e o suporte à placa ESP32.
2. Abra `SmartBaristaV60/` e selecione **ESP32 Dev Module**.
3. Compile e grave.

Para validar o hardware antes, use o sketch em `TesteHardware/`. Ele cobre botões, encoder, balança filtrada (teste 9), deriva da balança com log CSV (teste 10), entre outros. A calibração da balança é salva na memória NVS do ESP32.

> A Arduino IDE só compila arquivos da pasta do sketch. O `TesteHardware/` tem cópias de `config.h` e `BalancaFiltro.h`, que devem ser atualizadas se a pinagem ou o filtro mudarem.

