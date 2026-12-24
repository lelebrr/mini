#ifndef UTILS_H
#define UTILS_H

#include <Arduino.h>

// Offset de resistência de pontas/contato (ohms), persistido em EEPROM.
// Subtraído de measure_resistor(). cal_load() deve ser chamado no setup().
extern float g_r_lead_offset;
void cal_load();

// Funções utilitárias
void calibrate_probes();   // mede o offset com as pontas em curto e SALVA
void set_offsets();        // zera o offset salvo
void handle_timeout();
void millis_helper();

#endif // UTILS_H
