#include "measurements.h"
#include "globals.h"
#include "buttons.h"
#include "leds.h"
#include "buzzer.h"
#include "config.h"
#include "utils.h"
#include "icons/icons_ct.h"
#include <TFT_eSPI.h>

extern TFT_eSPI tft;

// =============================================================================
// Component Tester PRO - Medições  (UI moderna + funções reais)
//
// Frente analógica de 2 pinos (PROBE1 = excitação, PROBE2 = leitura/ADC):
//   REAIS: Capacitor(C via RC), Resistor, Diodo/LED(Vf), Voltímetro DC,
//          Frequencímetro, Gerador onda quadrada, Continuidade x2, Logic Probe
//   EXIGEM porta de 3 fios (680R/470k por ponta) -> aviso honesto, sem número
//          falso: Transistor, Indutor, Optoacoplador, Ponte, Auto-Detect
// =============================================================================

// ---- Paleta (RGB565 via color565; UI não é hot loop) -----------------------
static inline uint16_t C_BG()     { return tft.color565(10, 12, 16); }
static inline uint16_t C_PANEL()  { return tft.color565(22, 27, 34); }
static inline uint16_t C_ACCENT() { return tft.color565(56, 189, 248); } // ciano
static inline uint16_t C_SEL()    { return tft.color565(14, 92, 120); }  // barra sel.
static inline uint16_t C_OK()     { return tft.color565(74, 222, 128); } // verde
static inline uint16_t C_WARN()   { return tft.color565(251, 146, 60); } // laranja
static inline uint16_t C_ERR()    { return tft.color565(248, 81, 73); }  // vermelho
static inline uint16_t C_TXT()    { return tft.color565(230, 237, 243); }
static inline uint16_t C_DIM()    { return tft.color565(139, 148, 158); }

static const int HEADER_H = 26;
static const int FOOTER_H = 16;
static const int ROW_H    = 22;

const char* measurementNames[] = {
    "Capacitor (C)",
    "Resistor",
    "Diodo / LED",
    "Transistor",
    "Indutor",
    "Voltimetro DC",
    "Freq. Counter",
    "PWM Generator",
    "Optoacoplador",
    "Cable Tester",
    "Ponte Retif.",
    "Auto Detect",
    "Continuidade",
    "Logic Probe",
    "Calibrar R",
    "Zerar Cal."
};
const int NUM_MEASUREMENTS = sizeof(measurementNames) / sizeof(measurementNames[0]);

int currentMeasurementItem = 0;
static int menuTop = 0;   // primeira linha visível (rolagem)

// ---- Primitivas de UI ------------------------------------------------------
static void ui_header(const char* title) {
    noTone(PROBE1_PIN);
    tft.fillScreen(C_BG());
    tft.fillRect(0, 0, tft.width(), HEADER_H, C_PANEL());
    tft.drawFastHLine(0, HEADER_H, tft.width(), C_ACCENT());
    tft.setTextColor(C_ACCENT(), C_PANEL());
    tft.setTextSize(2);
    tft.setCursor(8, 6);
    tft.print(title);
}

static void ui_footer(const char* hint) {
    tft.fillRect(0, tft.height() - FOOTER_H, tft.width(), FOOTER_H, C_PANEL());
    tft.setTextSize(1);
    tft.setTextColor(C_DIM(), C_PANEL());
    tft.setCursor(6, tft.height() - FOOTER_H + 4);
    tft.print(hint);
}

// Cartão de resultado: valor grande + nota, com cor de estado + ícone opcional.
static void ui_result(const char* title, const char* value, uint16_t valColor,
                      const char* note, const uint16_t* icon = nullptr) {
    ui_header(title);
    int cardY = HEADER_H + 8;
    int cardH = tft.height() - cardY - FOOTER_H - 6;
    tft.fillRoundRect(6, cardY, tft.width() - 12, cardH, 8, C_PANEL());
    // ícone no canto sup. direito; desenhado ANTES do valor (preto=transparente)
    // para que, em telas estreitas, o texto do valor prevaleça sobre o ícone.
    if (icon) tft.pushImage(tft.width() - 12 - ICON_W, cardY + 6, ICON_W, ICON_H,
                            icon, (uint16_t)0x0000);
    tft.setTextColor(valColor, C_PANEL());
    tft.setTextSize(3);
    tft.setCursor(18, cardY + 14);
    tft.print(value);
    if (note && note[0]) {
        tft.setTextSize(1);
        tft.setTextColor(C_DIM(), C_PANEL());
        tft.setCursor(18, cardY + cardH - 16);
        tft.print(note);
    }
    ui_footer("OK: medir de novo   BACK: voltar");
}

// ---- Helpers de aquisição --------------------------------------------------
static long adc_avg(uint8_t pin) {
    long acc = 0;
    for (int i = 0; i < ADC_SAMPLES; i++) acc += analogRead(pin);
    return acc / ADC_SAMPLES;
}
static long adc_to_mv(long counts) { return (counts * ADC_VREF_MV) / ADC_MAX_COUNT; }

// ---------------------------------------------------------------------------
// VOLTÍMETRO DC — leitura direta em PROBE2
// ---------------------------------------------------------------------------
void measure_voltmeter_dc() {
    pinMode(PROBE1_PIN, INPUT);
    pinMode(PROBE2_PIN, INPUT);
    long counts = adc_avg(PROBE2_PIN);
    float mv = adc_to_mv(counts) * VOLTMETER_DIVIDER;
    char buf[20];
    if (mv >= 1000.0f) { dtostrf(mv / 1000.0f, 0, 3, buf); strcat(buf, " V"); }
    else               { dtostrf(mv, 0, 0, buf);           strcat(buf, " mV"); }
    set_green_led(true); set_red_led(false);
    ui_result("Voltimetro DC", buf, C_OK(),
              (VOLTMETER_DIVIDER == 1.0f) ? "Direto em PROBE2 (0..VREF), GND comum"
                                          : "Com divisor externo (VOLTMETER_DIVIDER)", ICON_VOLT);
}

// ---------------------------------------------------------------------------
// RESISTOR — divisor:  PROBE1(HIGH)--[R_ref]--+--PROBE2--DUT--GND
//   R = R_ref * (MAX - adc) / adc
// ---------------------------------------------------------------------------
void measure_resistor() {
    pinMode(PROBE1_PIN, OUTPUT); digitalWrite(PROBE1_PIN, HIGH);
    pinMode(PROBE2_PIN, INPUT);  delay(2);
    long adc = adc_avg(PROBE2_PIN);
    digitalWrite(PROBE1_PIN, LOW); pinMode(PROBE1_PIN, INPUT);

    char buf[24];
    if (adc <= 1) {
        set_red_led(true); set_green_led(false);
        ui_result("Resistor", "ABERTO", C_ERR(), "DUT ausente ou R >> R_ref");
    } else if (adc >= ADC_MAX_COUNT - 1) {
        set_red_led(true); set_green_led(false);
        ui_result("Resistor", "< 1 ohm", C_WARN(), "Curto ou R << R_ref");
    } else {
        float r = REF_RESISTOR_OHMS * (float)(ADC_MAX_COUNT - adc) / (float)adc;
        r -= g_r_lead_offset;                 // compensa R de pontas (calibracao)
        if (r < 0.0f) r = 0.0f;
        if (r >= 1000.0f) { dtostrf(r / 1000.0f, 0, 2, buf); strcat(buf, " kOhm"); }
        else              { dtostrf(r, 0, 1, buf);           strcat(buf, " Ohm");  }
        set_green_led(true); set_red_led(false);
        ui_result("Resistor", buf, C_OK(),
                  (g_r_lead_offset > 0.0f) ? "Calibrado (offset de pontas aplicado)"
                                           : "PROBE1-[R_ref]-PROBE2-DUT-GND", ICON_RES);
    }
}

// ---------------------------------------------------------------------------
// DIODO / LED — Vf:  PROBE1(HIGH)--[R_ref]--+--PROBE2--anodo|DUT|catodo--GND
// ---------------------------------------------------------------------------
void measure_diode() {
    pinMode(PROBE1_PIN, OUTPUT); digitalWrite(PROBE1_PIN, HIGH);
    pinMode(PROBE2_PIN, INPUT);  delay(2);
    long adc = adc_avg(PROBE2_PIN);
    long mv  = adc_to_mv(adc);
    digitalWrite(PROBE1_PIN, LOW); pinMode(PROBE1_PIN, INPUT);

    char buf[24];
    if (adc >= ADC_MAX_COUNT - 2) {
        set_red_led(true); set_green_led(false);
        ui_result("Diodo / LED", "ABERTO", C_ERR(), "Sem conducao ou invertido");
    } else if (adc <= 2) {
        set_red_led(true); set_green_led(false);
        ui_result("Diodo / LED", "CURTO", C_WARN(), "Vf ~0 V: juncao em curto");
    } else {
        dtostrf(mv / 1000.0f, 0, 3, buf); strcat(buf, " V");
        set_green_led(true); set_red_led(false);
        ui_result("Diodo / LED", buf, C_OK(), "~0.6 Si | ~0.3 Ge | 1.6-3.4 LED", ICON_DIODE);
    }
}

// ---------------------------------------------------------------------------
// CAPACITOR — capacitância por tempo RC (2 pinos):
//   PROBE2 OUTPUT LOW (descarrega) -> INPUT; PROBE1 HIGH via [R_ref];
//   mede t até ADC=63.2% -> tau=R*C -> C=tau/R_ref.
//   (ESR precisa de frente dedicada -> não medido.)
// Faixa útil depende de R_ref: 1k cobre ~1uF..1mF; use R maior p/ nF.
// ---------------------------------------------------------------------------
void measure_capacitor() {
    // descarrega o capacitor pelo pino de sense
    pinMode(PROBE1_PIN, INPUT);
    pinMode(PROBE2_PIN, OUTPUT); digitalWrite(PROBE2_PIN, LOW); delay(60);
    pinMode(PROBE2_PIN, INPUT);

    const long thresh = (ADC_MAX_COUNT * 632L) / 1000L;   // 63.2% de VREF
    pinMode(PROBE1_PIN, OUTPUT);
    unsigned long t0 = micros();
    digitalWrite(PROBE1_PIN, HIGH);
    unsigned long elapsed = 0;
    bool reached = false;
    while ((micros() - t0) < 3000000UL) {                 // timeout 3 s
        if (analogRead(PROBE2_PIN) >= thresh) { elapsed = micros() - t0; reached = true; break; }
    }
    digitalWrite(PROBE1_PIN, LOW); pinMode(PROBE1_PIN, INPUT);

    char buf[24];
    if (!reached) {
        set_red_led(true); set_green_led(false);
        ui_result("Capacitor (C)", "ABERTO", C_ERR(), "Sem cap ou C grande demais p/ 3s");
        return;
    }
    if (elapsed < 300) {   // abaixo da resolucao do ADC -> R_ref pequeno demais
        set_red_led(true); set_green_led(false);
        ui_result("Capacitor (C)", "< faixa", C_WARN(), "Use R_ref maior p/ caps pequenos");
        return;
    }
    // C = tau / R  ; tau[s] = elapsed/1e6
    float farads = ((float)elapsed / 1000000.0f) / REF_RESISTOR_OHMS;
    float uF = farads * 1000000.0f;
    set_green_led(true); set_red_led(false);
    if (uF >= 1.0f) { dtostrf(uF, 0, 2, buf);           strcat(buf, " uF"); }
    else            { dtostrf(uF * 1000.0f, 0, 1, buf); strcat(buf, " nF"); }
    ui_result("Capacitor (C)", buf, C_OK(), "Metodo RC (ESR nao medido)", ICON_CAP);
}

// ---------------------------------------------------------------------------
// FREQUENCÍMETRO — nível lógico em PROBE1 (pulseIn), gate 1 s
// ---------------------------------------------------------------------------
void measure_frequency_counter() {
    noTone(PROBE1_PIN);
    pinMode(PROBE1_PIN, INPUT);
    unsigned long high = pulseIn(PROBE1_PIN, HIGH, 500000UL);
    unsigned long low  = pulseIn(PROBE1_PIN, LOW,  500000UL);
    char buf[24], note[40];
    if (high == 0 || low == 0) {
        set_red_led(true); set_green_led(false);
        ui_result("Freq. Counter", "SEM SINAL", C_ERR(), "Esperado sinal logico em PROBE1");
    } else {
        float period_us = (float)(high + low);
        float freq = 1000000.0f / period_us;
        float duty = 100.0f * (float)high / period_us;
        if (freq >= 1000.0f) { dtostrf(freq / 1000.0f, 0, 3, buf); strcat(buf, " kHz"); }
        else                 { dtostrf(freq, 0, 1, buf);          strcat(buf, " Hz");  }
        char d[8]; dtostrf(duty, 0, 0, d);
        strcpy(note, "Duty "); strcat(note, d); strcat(note, "% (nivel logico)");
        set_green_led(true); set_red_led(false);
        ui_result("Freq. Counter", buf, C_OK(), note, ICON_WAVE);
    }
}

// ---------------------------------------------------------------------------
// GERADOR DE ONDA QUADRADA — tone() em PROBE1 (continua ate BACK)
// ---------------------------------------------------------------------------
void generate_pwm() {
    pinMode(PROBE1_PIN, OUTPUT);
    tone(PROBE1_PIN, PWM_GEN_FREQ_HZ);
    char buf[16]; dtostrf((float)PWM_GEN_FREQ_HZ, 0, 0, buf); strcat(buf, " Hz");
    set_green_led(true); set_red_led(false);
    ui_result("Gerador Quad.", buf, C_OK(), "Onda quadrada 50% em PROBE1", ICON_WAVE);
}

// ---------------------------------------------------------------------------
// CONTINUIDADE — PROBE1 OUT LOW, PROBE2 INPUT_PULLUP
// ---------------------------------------------------------------------------
static bool read_continuity() {
    pinMode(PROBE1_PIN, OUTPUT); digitalWrite(PROBE1_PIN, LOW);
    pinMode(PROBE2_PIN, INPUT_PULLUP); delay(2);
    bool closed = (digitalRead(PROBE2_PIN) == LOW);
    pinMode(PROBE1_PIN, INPUT); pinMode(PROBE2_PIN, INPUT);
    return closed;
}
void test_cable_continuity() {
    bool c = read_continuity();
    if (c) { set_green_led(true); set_red_led(false);
        ui_result("Continuidade", "FECHADO", C_OK(), "Baixa resistencia entre pontas", ICON_CONT); }
    else   { set_red_led(true); set_green_led(false);
        ui_result("Continuidade", "ABERTO", C_ERR(), "Sem caminho entre pontas"); }
}
void test_continuity_buzzer() {
    bool c = read_continuity();
    if (c) { set_green_led(true); set_red_led(false); play_beep(400);
        ui_result("Continuidade+som", "BIP!", C_OK(), "Fechado: buzzer acionado", ICON_CONT); }
    else   { set_red_led(true); set_green_led(false);
        ui_result("Continuidade+som", "ABERTO", C_ERR(), "Aberto: sem som"); }
}

// ---------------------------------------------------------------------------
// LOGIC PROBE — classifica PROBE2 em ALTO / BAIXO / PULSANDO (janela 300 ms)
// ---------------------------------------------------------------------------
void measure_logic_probe() {
    pinMode(PROBE2_PIN, INPUT);
    int last = digitalRead(PROBE2_PIN);
    long trans = 0, hi = 0, tot = 0;
    unsigned long t0 = millis();
    while (millis() - t0 < 300) {
        int v = digitalRead(PROBE2_PIN);
        if (v != last) { trans++; last = v; }
        if (v) hi++;
        tot++;
    }
    if (tot == 0) tot = 1;
    if (trans > 4) {
        char note[40], d[8];
        dtostrf(100.0f * (float)hi / (float)tot, 0, 0, d);
        strcpy(note, "Duty ~"); strcat(note, d); strcat(note, "%");
        set_green_led(true); set_red_led(false);
        ui_result("Logic Probe", "PULSANDO", C_ACCENT(), note, ICON_WAVE);
    } else if (hi > (tot * 8) / 10) {
        set_green_led(true); set_red_led(false);
        ui_result("Logic Probe", "ALTO (1)", C_OK(), "Nivel logico alto estavel");
    } else if (hi < (tot * 2) / 10) {
        set_red_led(true); set_green_led(false);
        ui_result("Logic Probe", "BAIXO (0)", C_WARN(), "Nivel logico baixo estavel");
    } else {
        set_red_led(false); set_green_led(false);
        ui_result("Logic Probe", "INDEFINIDO", C_DIM(), "Tensao intermediaria / flutuando");
    }
}

// ---------------------------------------------------------------------------
// Exigem porta de teste de 3 fios — aviso honesto (sem número falso)
// ---------------------------------------------------------------------------
static void needs_3wire_port(const char* name) {
    ui_header(name);
    int y = HEADER_H + 10;
    tft.fillRoundRect(6, y, tft.width() - 12, tft.height() - y - FOOTER_H - 6, 8, C_PANEL());
    tft.pushImage(tft.width() - 12 - ICON_W, y + 6, ICON_W, ICON_H, ICON_CHIP, (uint16_t)0x0000);
    tft.setTextSize(1);
    tft.setTextColor(C_WARN(), C_PANEL());
    tft.setCursor(16, y + 10);  tft.print("Requer porta de teste 3 fios");
    tft.setTextColor(C_TXT(), C_PANEL());
    tft.setCursor(16, y + 26);  tft.print("(rede 680R + 470k por ponta +");
    tft.setCursor(16, y + 38);  tft.print("3 pinos ADC). Esta placa tem 2");
    tft.setCursor(16, y + 50);  tft.print("pontas -> medida real impossivel");
    tft.setCursor(16, y + 62);  tft.print("sem esse hardware dedicado.");
    set_red_led(false); set_green_led(false);
    ui_footer("BACK: voltar");
}
void measure_transistor()    { needs_3wire_port("Transistor"); }
void measure_inductor()      { needs_3wire_port("Indutor"); }
void test_optocoupler()      { needs_3wire_port("Optoacoplador"); }
void test_bridge_rectifier() { needs_3wire_port("Ponte Retif."); }
void auto_detect_component() { needs_3wire_port("Auto Detect"); }

// ---------------------------------------------------------------------------
// Menu com rolagem (resolução-independente)
// ---------------------------------------------------------------------------
void draw_measurements_menu() {
    noTone(PROBE1_PIN);
    tft.fillScreen(C_BG());
    tft.fillRect(0, 0, tft.width(), HEADER_H, C_PANEL());
    tft.drawFastHLine(0, HEADER_H, tft.width(), C_ACCENT());
    tft.setTextColor(C_ACCENT(), C_PANEL());
    tft.setTextSize(2);
    tft.setCursor(8, 6);
    tft.print("Medicoes");

    int listTop = HEADER_H + 4;
    int avail   = tft.height() - listTop - FOOTER_H;
    int visible = avail / ROW_H; if (visible < 1) visible = 1;

    if (currentMeasurementItem < menuTop) menuTop = currentMeasurementItem;
    if (currentMeasurementItem >= menuTop + visible) menuTop = currentMeasurementItem - visible + 1;

    for (int row = 0; row < visible; row++) {
        int i = menuTop + row;
        if (i >= NUM_MEASUREMENTS) break;
        int y = listTop + row * ROW_H;
        bool sel = (i == currentMeasurementItem);
        if (sel) {
            tft.fillRoundRect(4, y, tft.width() - 8, ROW_H - 3, 5, C_SEL());
            tft.setTextColor(C_TXT(), C_SEL());
        } else {
            tft.setTextColor(C_DIM(), C_BG());
        }
        tft.setTextSize(2);
        tft.setCursor(12, y + 3);
        tft.print(measurementNames[i]);
    }

    // rodapé: dica + posição
    char pos[16];
    snprintf(pos, sizeof(pos), "%d/%d", currentMeasurementItem + 1, NUM_MEASUREMENTS);
    tft.fillRect(0, tft.height() - FOOTER_H, tft.width(), FOOTER_H, C_PANEL());
    tft.setTextSize(1);
    tft.setTextColor(C_DIM(), C_PANEL());
    tft.setCursor(6, tft.height() - FOOTER_H + 4);
    tft.print("UP/DW  OK  BACK");
    tft.setCursor(tft.width() - 44, tft.height() - FOOTER_H + 4);
    tft.print(pos);
}

void measurements_handle() {
    buttons_update();

    if (isUpPressed()) {
        currentMeasurementItem = (currentMeasurementItem - 1 + NUM_MEASUREMENTS) % NUM_MEASUREMENTS;
        draw_measurements_menu();
    }
    if (isDownPressed()) {
        currentMeasurementItem = (currentMeasurementItem + 1) % NUM_MEASUREMENTS;
        draw_measurements_menu();
    }
    if (isOkPressed()) {
        switch (currentMeasurementItem) {
            case 0:  measure_capacitor();         break;
            case 1:  measure_resistor();          break;
            case 2:  measure_diode();             break;
            case 3:  measure_transistor();        break;
            case 4:  measure_inductor();          break;
            case 5:  measure_voltmeter_dc();      break;
            case 6:  measure_frequency_counter(); break;
            case 7:  generate_pwm();              break;
            case 8:  test_optocoupler();          break;
            case 9:  test_cable_continuity();     break;
            case 10: test_bridge_rectifier();     break;
            case 11: auto_detect_component();     break;
            case 12: test_continuity_buzzer();    break;
            case 13: measure_logic_probe();       break;
            case 14: calibrate_probes();          break;
            case 15: set_offsets();               break;
        }
    }
    if (isBackPressed()) {
        noTone(PROBE1_PIN);
        set_green_led(false); set_red_led(false);
        currentAppState = STATE_MENU;
        tft.fillScreen(C_BG());
    }
}
