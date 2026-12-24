// BleAdvDecode — extratores de CONTEÚDO de beacon, para complementar
// BleBlue::parseAdv (que já detecta o tipo/vendor, mas não decodifica o corpo).
// Só corpo do beacon; sem AD-walking. Seguros contra overread (tudo validado
// contra `len`). Sem dependência de Arduino.
#ifndef BLE_ADV_DECODE_H
#define BLE_ADV_DECODE_H

#include <stdint.h>
#include <stddef.h>

// `body` aponta para o 1º byte após o company id Apple (= 0x02,0x15,... no
// iBeacon). Preenche uuid/major/minor/power. Retorna true se for iBeacon válido.
bool ble_ibeacon_body(const uint8_t* body, uint16_t len,
                      uint8_t uuid[16], uint16_t* major, uint16_t* minor, int8_t* power);

enum { BLE_EDDY_NONE = -1, BLE_EDDY_UID = 0, BLE_EDDY_URL = 1, BLE_EDDY_TLM = 2 };

// `body` aponta para o 1º byte após o UUID de serviço 0xFEAA (= frame type).
// Preenche só os campos do frame detectado (ponteiros podem ser NULL).
// Retorna o frame (BLE_EDDY_UID/URL/TLM) ou BLE_EDDY_NONE.
int ble_eddystone_body(const uint8_t* body, uint16_t len,
                       int8_t* tx_power, char* url, size_t url_cap,
                       uint8_t ns[10], uint8_t inst[6],
                       uint16_t* batt_mv, float* temp_c,
                       uint32_t* adv_cnt, uint32_t* sec_cnt);

#endif // BLE_ADV_DECODE_H
