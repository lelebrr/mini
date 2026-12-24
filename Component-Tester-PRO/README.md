# Component Tester PRO

Testador de componentes com tela TFT, navegação por botões, sonda térmica
DS18B20 e calibração persistida. Este README descreve o **estado real do
código** (não uma lista de desejos).

> **Autor:** Leandro

---

## ⚠️ Nota crítica de hardware (leia antes de compilar)

O código usa **TFT_eSPI** (`tft.pushImage`, `tft.color565`, etc.). A
biblioteca **TFT_eSPI NÃO suporta Arduino Uno/AVR** — só **ESP32, ESP8266,
RP2040 e STM32**. O `platformio.ini` antigo (`platform = atmelavr`,
`board = uno` + `bodmer/TFT_eSPI`) **não compila**.

Escolha uma das rotas:

1. **(recomendado) Rodar em ESP32 / ESP8266 / RP2040** — mantém TFT_eSPI. O
   código já se adapta à arquitetura (ADC e EEPROM, veja abaixo).
2. **Insistir no Uno/AVR** — troque o driver de display por um compatível
   com AVR (ex.: `Adafruit_GFX` + `Adafruit_ILI9341`, ou `MCUFRIEND_kbv`) e
   reescreva as chamadas de desenho. TFT_eSPI não é opção no Uno.

O código compila (verificado com `-Wall -Wextra`) para o alvo ESP; a
validação final é no seu build do PlatformIO.

---

## Pinagem (de `src/config.h`)

| Pino | Função |
|------|--------|
| A0 | PROBE1 — excitação (saída/tone/série com R_ref) |
| A1 | PROBE2 — leitura (ADC/sense/pull-up) |
| GND | Terra comum (obrigatório com o DUT) |
| D2 / D3 | Botão Cima / Baixo |
| D5 / D6 | Botão Esquerda / Direita |
| D7 / D8 | OK / Voltar |
| D9 | Buzzer |
| D10 / D11 | LED Verde / Vermelho |
| D12 / D13 / A2 | TFT CS / DC / RST |
| D4 | SD CS **e** 1-Wire (DS18B20) |

Botões em `INPUT_PULLUP` (fecham para GND).

---

## Funções implementadas (reais)

A frente analógica tem **apenas 2 pontas** (PROBE1/PROBE2), então só o que é
fisicamente possível com 2 pinos foi implementado de verdade:

| Função | Como mede |
|--------|-----------|
| **Resistor** | divisor com R_ref: `R = R_ref·(MAX−adc)/adc`; subtrai offset de calibração |
| **Capacitor (C)** | tempo RC até 63,2%: `C = τ/R_ref` (faixa depende de R_ref; ESR **não** medido) |
| **Diodo / LED (Vf)** | queda direta via R_ref |
| **Voltímetro DC** | ADC direto em PROBE2 (0..VREF; use divisor externo p/ mais) |
| **Frequencímetro** | `pulseIn` em sinal lógico (freq + duty) |
| **Gerador de onda quadrada** | `tone()` em PROBE1 (50%) |
| **Continuidade / Cable** | PROBE2 pull-up + limiar (com e sem buzzer) |
| **Logic Probe** | classifica PROBE2 em ALTO / BAIXO / PULSANDO + duty |
| **Calibração** | mede R de pontas em curto e **salva em EEPROM** (subtraída do resistor) |
| **Sonda térmica** | DS18B20 (1-Wire), leitura contínua + alertas |
| **Sobre / Configurações** | telas de info (parâmetros read-only) |

### Não implementado (exige hardware que a placa não tem)

Transistor, Capacitor **ESR**, Indutor, Optoacoplador, Ponte retificadora e
Auto-Detect precisam de uma **porta de teste de 3 fios** (rede 680 Ω + 470 kΩ
por ponta, 3 pinos ADC — padrão "transistor tester"). Com 2 pontas isso é
impossível, então essas opções mostram um **aviso técnico honesto** em vez de
um número inventado. Para habilitá-las, adicione a porta de 3 fios e
implemente a rotina de medição.

---

## Configuração (`src/config.h`)

Defaults por arquitetura (sobreponíveis por `-D...` no `build_flags`):

| Parâmetro | ESP32 / RP2040 | ESP8266 | AVR |
|-----------|----------------|---------|-----|
| `ADC_VREF_MV` | 3300 | 3300 | 5000 |
| `ADC_MAX_COUNT` | 4095 | 1023 | 1023 |

Outros: `REF_RESISTOR_OHMS` (default 1000 — cobre ~1 µF..1 mF / ~100 Ω..100 kΩ;
use valor maior para nF / caps pequenos), `ADC_SAMPLES` (média, 16),
`PWM_GEN_FREQ_HZ` (1000), `VOLTMETER_DIVIDER` (1.0), `CONTINUITY_MAX_OHMS`.

---

## Calibração (EEPROM)

Menu de medições → **Calibrar R**: una as pontas em curto; o firmware mede a
resistência residual de pontas/contato e grava em EEPROM. A partir daí o
resistor subtrai esse offset. **Zerar Cal.** limpa. `cal_load()` restaura no
boot. Em ESP a EEPROM é emulada em flash (`begin()`/`commit()` — já tratado);
em AVR/RP2040 é direta.

---

## UI

Tema escuro com barra de cabeçalho, menu com rolagem (independente da
resolução — lê `tft.width()/height()`), cartões de resultado com cor de estado
e **ícones esquemáticos monocromáticos** (`src/icons/icons_ct.h`, imunes a
byte-swap, desenhados com preto transparente).

> Os headers `src/icons/icon_*.h` antigos são **placeholders all-black não
> usados** — podem ser removidos.

---

## Estrutura

```
Component-Tester-PRO/src/
├── main.cpp          loop/estados; cal_load() no boot
├── config.h          pinos + parâmetros de medição (por arquitetura)
├── measurements.*    medições + UI dos cartões + menu
├── utils.*           calibração (EEPROM) + offset
├── info.*            telas Sobre / Configurações
├── menu.*            menu principal
├── thermal.*         sonda DS18B20
├── buttons/leds/buzzer/drawings/logger/globals
├── database.h        tabela de referência (51 itens reais)
└── icons/icons_ct.h  ícones monocromáticos usados pela UI
```

## Build

Crie um `platformio.ini` para o seu alvo **ESP** (TFT_eSPI configurada via
`User_Setup.h`), por exemplo ESP32:

```ini
[env:esp32]
platform = espressif32
board = esp32dev
framework = arduino
monitor_speed = 115200
lib_deps =
    bodmer/TFT_eSPI
    paulstoffregen/OneWire
    milesburton/DallasTemperature
    thomasfredericks/Bounce2
    arduino-libraries/SD
```

(Para Uno, veja a nota crítica no topo — TFT_eSPI não serve.)
