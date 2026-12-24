#include "info.h"
#include "globals.h"
#include "buttons.h"
#include "menu.h"
#include "config.h"
#include <TFT_eSPI.h>

extern TFT_eSPI tft;

// Paleta local (mesma linguagem visual de measurements.cpp)
static inline uint16_t IC_BG()     { return tft.color565(10, 12, 16); }
static inline uint16_t IC_PANEL()  { return tft.color565(22, 27, 34); }
static inline uint16_t IC_ACCENT() { return tft.color565(56, 189, 248); }
static inline uint16_t IC_TXT()    { return tft.color565(230, 237, 243); }
static inline uint16_t IC_DIM()    { return tft.color565(139, 148, 158); }

static const int IHEADER_H = 26;
static const int IFOOTER_H = 16;

static void info_frame(const char* title) {
    tft.fillScreen(IC_BG());
    tft.fillRect(0, 0, tft.width(), IHEADER_H, IC_PANEL());
    tft.drawFastHLine(0, IHEADER_H, tft.width(), IC_ACCENT());
    tft.setTextColor(IC_ACCENT(), IC_PANEL());
    tft.setTextSize(2);
    tft.setCursor(8, 6);
    tft.print(title);
    int y = IHEADER_H + 8;
    tft.fillRoundRect(6, y, tft.width() - 12, tft.height() - y - IFOOTER_H - 6, 8, IC_PANEL());
    tft.fillRect(0, tft.height() - IFOOTER_H, tft.width(), IFOOTER_H, IC_PANEL());
    tft.setTextSize(1);
    tft.setTextColor(IC_DIM(), IC_PANEL());
    tft.setCursor(6, tft.height() - IFOOTER_H + 4);
    tft.print("BACK: voltar");
}

static void info_line(int row, const char* text, uint16_t color) {
    int y = IHEADER_H + 18 + row * 14;
    tft.setTextSize(1);
    tft.setTextColor(color, IC_PANEL());
    tft.setCursor(16, y);
    tft.print(text);
}

// Comum: ao entrar redesenha uma vez; BACK volta ao menu.
static bool back_to_menu() {
    buttons_update();
    if (isBackPressed()) {
        currentAppState = STATE_MENU;
        draw_menu();
        return true;
    }
    return false;
}

void about_handle() {
    static bool drawn = false;
    if (!drawn) {
        info_frame("Sobre");
        info_line(0, "Component Tester PRO v2.0", IC_TXT());
        info_line(1, "Autor: Leandro", IC_DIM());
        info_line(2, "Build: " __DATE__, IC_DIM());
        info_line(4, "Funcoes reais (2 pinos):", IC_ACCENT());
        info_line(5, "R, C, Diodo, Vdc, Freq,", IC_TXT());
        info_line(6, "PWM, Continuidade, Logic", IC_TXT());
        info_line(8, "Transistor/Indutor/Opto:", IC_DIM());
        info_line(9, "exigem porta de 3 fios", IC_DIM());
        drawn = true;
    }
    if (back_to_menu()) drawn = false;
}

void settings_handle() {
    static bool drawn = false;
    if (!drawn) {
        info_frame("Configuracoes");
        char b[40], f[16];
        snprintf(b, sizeof(b), "VREF ADC: %ld mV", (long)ADC_VREF_MV);           info_line(0, b, IC_TXT());
        snprintf(b, sizeof(b), "ADC max:  %ld counts", (long)ADC_MAX_COUNT);     info_line(1, b, IC_TXT());
        snprintf(b, sizeof(b), "Amostras: %d", (int)ADC_SAMPLES);                info_line(2, b, IC_TXT());
        dtostrf((double)REF_RESISTOR_OHMS, 0, 0, f);
        snprintf(b, sizeof(b), "R_ref:    %s ohm", f);                           info_line(3, b, IC_TXT());
        dtostrf((double)VOLTMETER_DIVIDER, 0, 2, f);
        snprintf(b, sizeof(b), "Div. V:   %s", f);                               info_line(4, b, IC_TXT());
        snprintf(b, sizeof(b), "PWM gen:  %d Hz", (int)PWM_GEN_FREQ_HZ);         info_line(5, b, IC_TXT());
        info_line(7, "Edite em config.h e recompile.", IC_DIM());
        drawn = true;
    }
    if (back_to_menu()) drawn = false;
}
