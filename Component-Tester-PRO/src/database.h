#ifndef DATABASE_H
#define DATABASE_H

#include <Arduino.h>

// Estrutura para um componente de referência.
//   min_value / max_value: faixa típica do parâmetro em `unit`
//   (Vf p/ diodos/LEDs, Vbe p/ transistores, valor nominal ±tol p/ passivos).
typedef struct {
    const char* name;
    const char* type;
    float min_value;
    float max_value;
    const char* unit;
} ComponentEntry;

// Banco de referência com valores reais/típicos (datasheets usuais).
// Usado para classificar/identificar o DUT após a medição.
const ComponentEntry componentDatabase[] PROGMEM = {
    // --- Resistores (nominal ±5%) ---
    {"Resistor 10R",     "Resistor",        9.5,     10.5,    "Ohm"},
    {"Resistor 100R",    "Resistor",        95.0,    105.0,   "Ohm"},
    {"Resistor 220R",    "Resistor",        209.0,   231.0,   "Ohm"},
    {"Resistor 330R",    "Resistor",        313.0,   347.0,   "Ohm"},
    {"Resistor 470R",    "Resistor",        446.0,   494.0,   "Ohm"},
    {"Resistor 1k",      "Resistor",        950.0,   1050.0,  "Ohm"},
    {"Resistor 2k2",     "Resistor",        2090.0,  2310.0,  "Ohm"},
    {"Resistor 4k7",     "Resistor",        4465.0,  4935.0,  "Ohm"},
    {"Resistor 10k",     "Resistor",        9500.0,  10500.0, "Ohm"},
    {"Resistor 47k",     "Resistor",        44650.0, 49350.0, "Ohm"},
    {"Resistor 100k",    "Resistor",        95000.0, 105000.0,"Ohm"},
    {"Resistor 1M",      "Resistor",        950000.0,1050000.0,"Ohm"},

    // --- Capacitores cerâmicos (±10%) ---
    {"Cap 100pF",        "Capacitor",       0.00009, 0.00011, "uF"},
    {"Cap 1nF",          "Capacitor",       0.0009,  0.0011,  "uF"},
    {"Cap 10nF",         "Capacitor",       0.009,   0.011,   "uF"},
    {"Cap 100nF",        "Capacitor",       0.090,   0.110,   "uF"},
    // --- Capacitores eletrolíticos (±20%) ---
    {"Cap 1uF",          "Capacitor Elec.", 0.80,    1.20,    "uF"},
    {"Cap 10uF",         "Capacitor Elec.", 8.0,     12.0,    "uF"},
    {"Cap 100uF",        "Capacitor Elec.", 80.0,    120.0,   "uF"},
    {"Cap 470uF",        "Capacitor Elec.", 376.0,   564.0,   "uF"},
    {"Cap 1000uF",       "Capacitor Elec.", 800.0,   1200.0,  "uF"},

    // --- Indutores (±10%) ---
    {"Indutor 10uH",     "Indutor",         9.0,     11.0,    "uH"},
    {"Indutor 100uH",    "Indutor",         90.0,    110.0,   "uH"},
    {"Indutor 1mH",      "Indutor",         900.0,   1100.0,  "uH"},
    {"Indutor 10mH",     "Indutor",         9000.0,  11000.0, "uH"},

    // --- Diodos (Vf típico) ---
    {"1N4148 (Si)",      "Diodo",           0.60,    0.75,    "Vf"},
    {"1N4001-07 (Si)",   "Diodo Retif.",    0.65,    0.85,    "Vf"},
    {"1N5819 (Schottky)","Diodo Schottky",  0.15,    0.45,    "Vf"},
    {"1N5408 (Si 3A)",   "Diodo Retif.",    0.70,    0.95,    "Vf"},
    {"BAT54 (Schottky)", "Diodo Schottky",  0.15,    0.40,    "Vf"},
    {"Germanio (1N34)",  "Diodo Ge",        0.25,    0.40,    "Vf"},

    // --- Zeners (tensão de ruptura nominal) ---
    {"Zener 3V3",        "Zener",           3.1,     3.5,     "Vz"},
    {"Zener 5V1",        "Zener",           4.8,     5.4,     "Vz"},
    {"Zener 9V1",        "Zener",           8.6,     9.6,     "Vz"},
    {"Zener 12V",        "Zener",           11.4,    12.6,    "Vz"},

    // --- LEDs (Vf por cor) ---
    {"LED Vermelho",     "LED",             1.6,     2.1,     "Vf"},
    {"LED Amarelo",      "LED",             1.9,     2.2,     "Vf"},
    {"LED Verde",        "LED",             1.9,     2.4,     "Vf"},
    {"LED Azul",         "LED",             2.8,     3.4,     "Vf"},
    {"LED Branco",       "LED",             2.8,     3.4,     "Vf"},

    // --- Transistores bipolares (Vbe típico) ---
    {"BC547 (NPN)",      "Transistor NPN",  0.60,    0.72,    "Vbe"},
    {"BC557 (PNP)",      "Transistor PNP",  0.60,    0.72,    "Vbe"},
    {"2N2222 (NPN)",     "Transistor NPN",  0.60,    0.70,    "Vbe"},
    {"2N3904 (NPN)",     "Transistor NPN",  0.60,    0.72,    "Vbe"},
    {"2N3906 (PNP)",     "Transistor PNP",  0.60,    0.72,    "Vbe"},
    {"S8050 (NPN)",      "Transistor NPN",  0.60,    0.70,    "Vbe"},
    {"BD139 (NPN pot.)", "Transistor NPN",  0.60,    0.75,    "Vbe"},
    {"TIP120 (Darl.)",   "Transistor Darl.",1.00,    1.40,    "Vbe"},

    // --- MOSFETs (Vgs(th) típico) ---
    {"2N7000 (N-MOS)",   "MOSFET N",        1.0,     3.0,     "Vgsth"},
    {"IRLZ44N (N-MOS)",  "MOSFET N log.",   1.0,     2.0,     "Vgsth"},
    {"IRF540N (N-MOS)",  "MOSFET N",        2.0,     4.0,     "Vgsth"},
};

const int NUM_DATABASE_ENTRIES = sizeof(componentDatabase) / sizeof(componentDatabase[0]);

#endif // DATABASE_H
