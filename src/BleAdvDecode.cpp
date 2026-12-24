#include "BleAdvDecode.h"
#include <string.h>

static const char* kEddyScheme[4] = { "http://www.", "https://www.", "http://", "https://" };
static const char* kEddyExpand[14] = {
    ".com/", ".org/", ".edu/", ".net/", ".info/", ".biz/", ".gov/",
    ".com",  ".org",  ".edu",  ".net",  ".info",  ".biz",  ".gov"
};
static uint16_t be16(const uint8_t* p) { return (uint16_t)((p[0] << 8) | p[1]); }

bool ble_ibeacon_body(const uint8_t* body, uint16_t len,
                      uint8_t uuid[16], uint16_t* major, uint16_t* minor, int8_t* power) {
    // Formato: 0x02 0x15 | UUID[16] | major(BE) | minor(BE) | power = 23 bytes
    if (!body || len < 23 || body[0] != 0x02 || body[1] != 0x15) return false;
    if (uuid)  memcpy(uuid, body + 2, 16);
    if (major) *major = be16(body + 18);
    if (minor) *minor = be16(body + 20);
    if (power) *power = (int8_t)body[22];
    return true;
}

int ble_eddystone_body(const uint8_t* body, uint16_t len,
                       int8_t* tx_power, char* url, size_t url_cap,
                       uint8_t ns[10], uint8_t inst[6],
                       uint16_t* batt_mv, float* temp_c,
                       uint32_t* adv_cnt, uint32_t* sec_cnt) {
    if (!body || len < 1) return BLE_EDDY_NONE;
    uint8_t frame = body[0];
    if (frame == 0x00 && len >= 18) {                    // UID
        if (tx_power) *tx_power = (int8_t)body[1];
        if (ns)   memcpy(ns, body + 2, 10);
        if (inst) memcpy(inst, body + 12, 6);
        return BLE_EDDY_UID;
    }
    if (frame == 0x10 && len >= 3) {                     // URL
        if (tx_power) *tx_power = (int8_t)body[1];
        if (url && url_cap) {
            size_t w = 0;
            uint8_t scheme = body[2];
            if (scheme < 4) { const char* s = kEddyScheme[scheme];
                for (size_t i = 0; s[i] && w < url_cap - 1; i++) url[w++] = s[i]; }
            for (uint16_t i = 3; i < len && w < url_cap - 1; i++) {
                uint8_t c = body[i];
                if (c < 14) { const char* e = kEddyExpand[c];
                    for (size_t j = 0; e[j] && w < url_cap - 1; j++) url[w++] = e[j]; }
                else if (c >= 0x20 && c < 0x7F) url[w++] = (char)c;
            }
            url[w] = '\0';
        }
        return BLE_EDDY_URL;
    }
    if (frame == 0x20 && len >= 14) {                    // TLM (não criptografado)
        if (batt_mv) *batt_mv = be16(body + 2);
        if (temp_c)  *temp_c = (float)((int16_t)be16(body + 4)) / 256.0f;
        if (adv_cnt) *adv_cnt = ((uint32_t)body[6] << 24) | ((uint32_t)body[7] << 16) | ((uint32_t)body[8] << 8) | body[9];
        if (sec_cnt) *sec_cnt = ((uint32_t)body[10] << 24) | ((uint32_t)body[11] << 16) | ((uint32_t)body[12] << 8) | body[13];
        return BLE_EDDY_TLM;
    }
    return BLE_EDDY_NONE;
}
