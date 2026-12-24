#ifndef CONFIG_H
#define CONFIG_H

// =============================================================================
// Component Tester PRO - Configuração de hardware
// =============================================================================

// --- Pinos de prova (frente analógica) -------------------------------------
// PROBE1 é usado como pino de EXCITAÇÃO (saída digital / tone / série com REF)
// PROBE2 é usado como pino de LEITURA (ADC / sense / pull-up de continuidade)
#define PROBE1_PIN A0
#define PROBE2_PIN A1

// --- Botões -----------------------------------------------------------------
#define BTN_UP_PIN 2
#define BTN_DOWN_PIN 3
#define BTN_LEFT_PIN 5
#define BTN_RIGHT_PIN 6
#define BTN_OK_PIN 7
#define BTN_BACK_PIN 8

// --- Indicadores ------------------------------------------------------------
#define BUZZER_PIN 9
#define LED_GREEN_PIN 10
#define LED_RED_PIN 11

// --- Display TFT (SPI) ------------------------------------------------------
#define TFT_CS_PIN 12
#define TFT_DC_PIN 13
#define TFT_RST_PIN A2
// Rotação do display. Definível por build flag; default aqui evita erro de
// compilação em main.cpp (tft.setRotation(TFT_ROTATION)).
#ifndef TFT_ROTATION
#define TFT_ROTATION 1
#endif

// --- Armazenamento / sensores -----------------------------------------------
#define SD_CS_PIN 4
#define ONEWIRE_BUS_PIN 4

// --- Limites de temperatura da sonda térmica (°C) ---------------------------
#define TEMP_NORMAL_THRESHOLD 70.0
#define TEMP_HOT_THRESHOLD 90.0
#define TEMP_DANGER_THRESHOLD 110.0

// =============================================================================
// Parâmetros de medição  (AJUSTE conforme a SUA placa)
// =============================================================================
// Referência e resolução do ADC do MCU (default por arquitetura; sobreponha
// com -DADC_VREF_MV / -DADC_MAX_COUNT se sua placa/attenuação diferir).
//   ESP32 / RP2040 : 3300 mV, 12 bits -> MAX 4095
//   ESP8266        : 3300 mV, 10 bits -> MAX 1023 (assume divisor p/ 3V3)
//   AVR (fallback) : 5000 mV, 10 bits -> MAX 1023
#ifndef ADC_VREF_MV
#if defined(ARDUINO_ARCH_AVR)
#define ADC_VREF_MV 5000L
#else
#define ADC_VREF_MV 3300L
#endif
#endif
#ifndef ADC_MAX_COUNT
#if defined(ESP32) || defined(ARDUINO_ARCH_RP2040)
#define ADC_MAX_COUNT 4095L
#else
#define ADC_MAX_COUNT 1023L
#endif
#endif

// Nº de amostras por leitura (média para reduzir ruído).
#ifndef ADC_SAMPLES
#define ADC_SAMPLES 16
#endif

// Resistor de REFERÊNCIA (Ohms) usado nas medições de RESISTOR e DIODO.
// Topologia necessária (frente de 2 fios):
//   PROBE1 --[ R_ref ]--+-- PROBE2(sense)
//                       +-- DUT -- GND
// Escolha R_ref próximo da faixa a medir (1k cobre ~100R..100k).
#ifndef REF_RESISTOR_OHMS
#define REF_RESISTOR_OHMS 1000.0f
#endif

// Divisor externo opcional para o voltímetro DC (Vreal = Vadc * DIVIDER).
// 1.0 = medida direta no pino (apenas 0..VREF!). Para tensões maiores, use um
// divisor resistivo externo e informe a razão aqui.
#ifndef VOLTMETER_DIVIDER
#define VOLTMETER_DIVIDER 1.0f
#endif

// Frequência (Hz) do gerador de onda quadrada (saída em PROBE1 via tone()).
#ifndef PWM_GEN_FREQ_HZ
#define PWM_GEN_FREQ_HZ 1000
#endif

// Limiar de continuidade (Ohms aproximados) — abaixo disso => "fechado".
#ifndef CONTINUITY_MAX_OHMS
#define CONTINUITY_MAX_OHMS 50.0f
#endif

#endif // CONFIG_H
