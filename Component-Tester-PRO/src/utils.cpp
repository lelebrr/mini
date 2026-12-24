#include "utils.h"
#include "globals.h"
#include "config.h"
#include <TFT_eSPI.h>
#include <EEPROM.h>

extern TFT_eSPI tft;

// --- Offset de pontas persistido em EEPROM (portável AVR / ESP / RP2040) -----
// ESP8266/ESP32 emulam EEPROM em flash: exigem begin(size) e commit().
// AVR/RP2040 (core Arduino-mbed) têm EEPROM real: begin/commit são no-op.
#if defined(ESP32) || defined(ESP8266)
  #define CAL_EEPROM_BEGIN()  EEPROM.begin(16)
  #define CAL_EEPROM_COMMIT() EEPROM.commit()
#else
  #define CAL_EEPROM_BEGIN()  ((void)0)
  #define CAL_EEPROM_COMMIT() ((void)0)
#endif

float g_r_lead_offset = 0.0f;
static const int     CAL_ADDR  = 0;
static const uint8_t CAL_MAGIC = 0xA7;

void cal_load() {
    CAL_EEPROM_BEGIN();
    uint8_t magic = 0;
    EEPROM.get(CAL_ADDR, magic);
    if (magic == CAL_MAGIC) {
        EEPROM.get(CAL_ADDR + 1, g_r_lead_offset);
    }
    // sanidade: descarta valor corrompido/NaN
    if (!(g_r_lead_offset >= 0.0f && g_r_lead_offset < 100000.0f)) g_r_lead_offset = 0.0f;
}

static void cal_save() {
    CAL_EEPROM_BEGIN();
    EEPROM.put(CAL_ADDR, CAL_MAGIC);
    EEPROM.put(CAL_ADDR + 1, g_r_lead_offset);
    CAL_EEPROM_COMMIT();
}

// Calibração REAL das ponteiras: com as pontas em CURTO, mede a resistência
// residual (pontas + contato) pelo mesmo divisor usado em measure_resistor().
// Serve de referência para o usuário subtrair do valor lido.
void calibrate_probes() {
    tft.fillScreen(TFT_BLACK);
    tft.setTextColor(TFT_CYAN, TFT_BLACK);
    tft.setTextSize(2);
    tft.setCursor(8, 8);
    tft.println(F("Calib. Probes"));
    tft.drawFastHLine(0, 30, tft.width(), TFT_DARKGREY);

    tft.setTextSize(1);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setCursor(8, 40);
    tft.println(F("Curte PROBE1+PROBE2 e aguarde..."));

    pinMode(PROBE1_PIN, OUTPUT);
    digitalWrite(PROBE1_PIN, HIGH);
    pinMode(PROBE2_PIN, INPUT);
    delay(5);
    long acc = 0;
    for (int i = 0; i < ADC_SAMPLES; i++) acc += analogRead(PROBE2_PIN);
    long adc = acc / ADC_SAMPLES;
    digitalWrite(PROBE1_PIN, LOW);
    pinMode(PROBE1_PIN, INPUT);

    tft.setTextSize(2);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setCursor(8, 60);
    if (adc >= ADC_MAX_COUNT - 2) {
        tft.print(F("R pontas ~0 ohm"));
    } else if (adc <= 1) {
        tft.setTextColor(TFT_RED, TFT_BLACK);
        tft.print(F("Nao esta em curto!"));
    } else {
        float r = REF_RESISTOR_OHMS * (float)(ADC_MAX_COUNT - adc) / (float)adc;
        g_r_lead_offset = r;      // captura o offset de pontas/contato
        cal_save();               // persiste em EEPROM
        char buf[24];
        dtostrf(r, 0, 2, buf);
        tft.print(F("R pontas: "));
        tft.print(buf);
        tft.print(F(" ohm"));
        tft.setTextSize(1);
        tft.setTextColor(TFT_GREEN, TFT_BLACK);
        tft.setCursor(8, 84);
        tft.print(F("Offset salvo (subtraido do resistor)."));
    }

    tft.setTextSize(1);
    tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
    tft.setCursor(8, tft.height() - 12);
    tft.println(F("Pressione BACK para voltar."));
}

// Zera o offset de calibração salvo.
void set_offsets() {
    g_r_lead_offset = 0.0f;
    cal_save();
    tft.fillScreen(TFT_BLACK);
    tft.setTextColor(TFT_CYAN, TFT_BLACK);
    tft.setTextSize(2);
    tft.setCursor(8, 8);
    tft.println(F("Zerar Calib."));
    tft.drawFastHLine(0, 30, tft.width(), TFT_DARKGREY);
    tft.setTextSize(2);
    tft.setTextColor(TFT_GREEN, TFT_BLACK);
    tft.setCursor(8, 48);
    tft.println(F("Offset = 0"));
    tft.setTextSize(1);
    tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
    tft.setCursor(8, tft.height() - 12);
    tft.println(F("Pressione BACK para voltar."));
}

// Função para lidar com timeouts
void handle_timeout() {
    // Implementação futura
}

// Função auxiliar para millis (se necessário, pode ser mais complexa)
void millis_helper() {
    // Implementação futura
}
