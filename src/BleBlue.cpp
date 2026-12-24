#include "BleBlue.h"
#include "BleAdvDecode.h"   // extratores de conteudo iBeacon/Eddystone
#include <SD_MMC.h>

BleDevice BleBlue::_dev[BleBlue::MAX_DEV];
BleBlue::Observer BleBlue::_obs = nullptr;
portMUX_TYPE BleBlue::_mux = portMUX_INITIALIZER_UNLOCKED;
uint32_t BleBlue::_last_scan_ms = 0;
int BleBlue::_scan_count = 0;
void BleBlue::setObserver(Observer cb) { _obs = cb; }

// NUS (Nordic UART Service) 6E400001-B5A3-F393-E0A9-E50E24DCCA9E em bytes LE
// (como aparecem no AD, ordem invertida do texto).
static const uint8_t NUS_UUID128_LE[16] = {
    0x9E,0xCA,0xDC,0x24,0x0E,0xE5,0xA9,0xE0,
    0x93,0xF3,0xA3,0xB5,0x01,0x00,0x40,0x6E
};

static inline uint16_t rd16le(const uint8_t* p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static bool macEq(const uint8_t* a, const uint8_t* b) { return memcmp(a, b, 6) == 0; }
static void macToStr(const uint8_t b[6], char* o) {
    snprintf(o, 18, "%02X:%02X:%02X:%02X:%02X:%02X", b[0],b[1],b[2],b[3],b[4],b[5]);
}
static void copyAscii(char* dst, size_t cap, const uint8_t* src, uint16_t n) {
    if (n >= cap) n = cap - 1;
    for (uint16_t i = 0; i < n; i++) { uint8_t c = src[i]; dst[i] = (c>=0x20 && c<0x7F)?(char)c:'.'; }
    dst[n] = 0;
}

void BleBlue::init() {
    memset(_dev, 0, sizeof(_dev));
    _last_scan_ms = 0;
    _scan_count = 0;
    Serial.println("[BleBlue] Inventário BLE inicializado (BLUE)");
}

// ===========================================================================
// Parser de AD — à prova de truncar. Cada estrutura: [len][type][data(len-1)].
// ===========================================================================
bool BleBlue::parseAdv(const uint8_t* p, uint16_t len, BleParsed* out) {
    if (!p || !out) return false;
    memset(out, 0, sizeof(*out));
    out->tx_power = 0;

    uint16_t i = 0;
    while (i < len) {
        uint8_t flen = p[i];
        if (flen == 0) break;                 // fim / padding
        if (i + 1 + flen > len) break;         // truncado -> para (nunca lê além)
        uint8_t type = p[i + 1];
        const uint8_t* d = &p[i + 2];
        uint8_t dlen = flen - 1;

        switch (type) {
            case BLE_AD_FLAGS:
                if (dlen >= 1) { out->flags = d[0]; out->has_flags = true; }
                break;
            case BLE_AD_NAME_SHORT:
            case BLE_AD_NAME_COMPLETE:
                copyAscii(out->name, sizeof(out->name), d, dlen);
                out->has_name = true;
                break;
            case BLE_AD_TX_POWER:
                if (dlen >= 1) { out->tx_power = (int8_t)d[0]; out->has_tx_power = true; }
                break;
            case BLE_AD_UUID16_INCOMPLETE:
            case BLE_AD_UUID16_COMPLETE:
                for (uint8_t k = 0; k + 2 <= dlen && out->n_svc < 8; k += 2)
                    out->svc_uuid16[out->n_svc++] = rd16le(d + k);
                break;
            case BLE_AD_SVC_DATA_16:
                if (dlen >= 2) {
                    if (out->n_svc < 8) out->svc_uuid16[out->n_svc++] = rd16le(d);
                    if (rd16le(d) == BLE_UUID_EDDYSTONE) {   // decodifica o corpo Eddystone
                        int fr = ble_eddystone_body(d + 2, (uint16_t)(dlen - 2),
                                     nullptr, out->eddy_url, sizeof(out->eddy_url),
                                     out->eddy_ns, out->eddy_inst,
                                     &out->eddy_batt_mv, &out->eddy_temp_c,
                                     &out->eddy_adv_cnt, &out->eddy_sec_cnt);
                        if (fr != BLE_EDDY_NONE) { out->eddy_valid = true; out->eddy_frame = (int8_t)fr; }
                    }
                }
                break;
            case BLE_AD_UUID128_INCOMPLETE:
            case BLE_AD_UUID128_COMPLETE:
            case BLE_AD_SVC_DATA_128:
                out->has_uuid128 = true;
                if (dlen >= 16 && memcmp(d, NUS_UUID128_LE, 16) == 0)
                    out->vendor = VND_NUS;     // marca provisória (classify confirma)
                break;
            case BLE_AD_MANUFACTURER:
                if (dlen >= 2) {
                    out->company_id = rd16le(d);
                    out->has_mfr = true;
                    if (out->company_id == BLE_CID_APPLE && dlen >= 3) {
                        out->cont_type = d[2];
                        if (out->cont_type == APPLE_CONT_IBEACON)   // decodifica o corpo iBeacon
                            out->ib_valid = ble_ibeacon_body(d + 2, (uint16_t)(dlen - 2),
                                                out->ib_uuid, &out->ib_major, &out->ib_minor, &out->ib_power);
                    }
                }
                break;
            default: break;
        }
        i += 1 + flen;
    }

    // flag HID (serviço 0x1812 presente)
    for (uint8_t k = 0; k < out->n_svc; k++)
        if (out->svc_uuid16[k] == BLE_UUID_HIDEO) out->hid = true;

    out->vendor = classify(out);
    return true;
}

// ===========================================================================
// Classificação de vendor — única fonte de verdade em BleCommon.h
// ===========================================================================
BleVendor BleBlue::classify(const BleParsed* p) {
    return classifyVendor(p);
}

// ===========================================================================
// onAdv — chamado pelo callback de scan
// ===========================================================================
void BleBlue::onAdv(const uint8_t* payload, uint16_t len,
                    const uint8_t addr[6], uint8_t addr_type, int8_t rssi) {
    BleParsed pa;
    if (!parseAdv(payload, len, &pa)) return;   // AD vazio/ruim: ignora

    BleDevice snap;
    bool had = false;
    bool fresh = false;                      // slot recem-usado => inventario cresceu
    portENTER_CRITICAL(&_mux);
    BleDevice* e = _slotFor(addr);
    if (e) {
        fresh = !e->used || !macEq(e->addr, addr);
        if (fresh) {
            memset(e, 0, sizeof(*e));
            e->used = true;
            memcpy(e->addr, addr, 6);
            e->first_seen = millis();
        }
        e->addr_type = addr_type;
        e->addr_kind = bleClassifyAddr(addr, addr_type);
        e->rssi = rssi;
        // preserva o nome se este advertising nao trouxe um (nome costuma vir no scan-resp)
        if (pa.has_name || !e->ad.has_name) e->ad = pa;
        else { BleParsed keepName = pa; strncpy(keepName.name, e->ad.name, sizeof(keepName.name)-1);
               keepName.name[sizeof(keepName.name)-1]=0; keepName.has_name = e->ad.has_name; e->ad = keepName; }
        e->last_seen = millis();
        e->seen_count++;
        snap = *e;
        had = true;
    }
    _last_scan_ms = millis();
    _scan_count++;
    portEXIT_CRITICAL(&_mux);

    // Observer roda FORA da secao critica (BleIds faz log/printf).
    // `fresh` sinaliza que o inventario cresceu (usado pela UI/IDS).
    (void)fresh;
    if (had && _obs) _obs(&snap, &pa);
}

// ===========================================================================
// Inventário
// ===========================================================================
BleDevice* BleBlue::_slotFor(const uint8_t addr[6]) {
    int free_i = -1;
    for (int i = 0; i < MAX_DEV; i++) {
        if (_dev[i].used && macEq(_dev[i].addr, addr)) return &_dev[i];
        if (!_dev[i].used && free_i < 0) free_i = i;
    }
    if (free_i >= 0) return &_dev[free_i];
    int oldest = 0;                              // recicla o mais antigo
    for (int i = 1; i < MAX_DEV; i++)
        if (_dev[i].last_seen < _dev[oldest].last_seen) oldest = i;
    return &_dev[oldest];
}

int BleBlue::count() { int n=0; for (int i=0;i<MAX_DEV;i++) if (_dev[i].used) n++; return n; }
const BleDevice* BleBlue::get(int idx) {
    int n=0; for (int i=0;i<MAX_DEV;i++){ if(!_dev[i].used) continue; if(n==idx) return &_dev[i]; n++; }
    return nullptr;
}
const BleDevice* BleBlue::findByAddr(const uint8_t addr[6]) {
    for (int i=0;i<MAX_DEV;i++) if (_dev[i].used && macEq(_dev[i].addr, addr)) return &_dev[i];
    return nullptr;
}
void BleBlue::clear() {
    portENTER_CRITICAL(&_mux);
    memset(_dev, 0, sizeof(_dev));
    portEXIT_CRITICAL(&_mux);
}
int BleBlue::countHid() { int n=0; for(int i=0;i<MAX_DEV;i++) if(_dev[i].used && _dev[i].ad.hid) n++; return n; }
int BleBlue::countVendor(BleVendor v){ int n=0; for(int i=0;i<MAX_DEV;i++) if(_dev[i].used && _dev[i].ad.vendor==v) n++; return n; }

// ===========================================================================
// Análise (BLUE, somente leitura)
// ===========================================================================
const BleDevice* BleBlue::findByRssi(int8_t min_rssi) {
    const BleDevice* best = nullptr;
    for (int i = 0; i < MAX_DEV; i++) {
        if (!_dev[i].used || _dev[i].rssi < min_rssi) continue;
        if (!best || _dev[i].rssi > best->rssi) best = &_dev[i];
    }
    return best;
}

int BleBlue::countByRssi(int8_t min_rssi) {
    int n = 0;
    for (int i = 0; i < MAX_DEV; i++)
        if (_dev[i].used && _dev[i].rssi >= min_rssi) n++;
    return n;
}

String BleBlue::getVendorStats() {
    String s;
    int total = count();
    for (int v = VND_UNKNOWN; v <= VND_SMALL; v++) {
        int n = countVendor((BleVendor)v);
        if (n <= 0) continue;
        if (s.length()) s += " | ";
        s += bleVendorName((BleVendor)v);
        s += ": ";
        s += String(n);
    }
    if (!s.length()) s = "nenhum";
    s += "  (total ";
    s += String(total);
    s += ")";
    return s;
}

String BleBlue::reportByVendor(BleVendor v) {
    String s = "\n### vendor: ";
    s += bleVendorName(v);
    s += " (`";
    s += String(countVendor(v));
    s += "`)\n";
    char mac[18];
    int shown = 0;
    for (int i = 0; i < MAX_DEV && shown < 32; i++) {
        const BleDevice* e = &_dev[i];
        if (!e->used || e->ad.vendor != v) continue;
        macToStr(e->addr, mac);
        s += "- `"; s += mac; s += "`  ";
        s += (e->ad.has_name ? e->ad.name : "(sem nome)");
        s += "  rssi "; s += String((int)e->rssi);
        s += " dBm  seen "; s += String((unsigned)e->seen_count);
        s += "x  "; s += bleAddrKindName(e->addr_kind);
        s += isConnectable(e) ? "  connectable\n" : "  non-connectable\n";
        shown++;
    }
    if (!shown) s += "- _(nenhum)_\n";
    return s;
}

bool BleBlue::isConnectable(const BleDevice* d) {
    if (!d || !d->used) return false;
    const BleParsed* p = &d->ad;
    if (p->has_flags)  // Flags bit0/1 = limited/general discoverable
        return (p->flags & (BLE_FLAG_LIMITED_DISCOVERABLE |
                            BLE_FLAG_GENERAL_DISCOVERABLE)) != 0;
    // Sem Flags: beacons/oráculos não existem para conectar.
    switch (p->vendor) {
        case VND_EDDYSTONE:
        case VND_IBEACON:
        case VND_APPLE_FINDMY:
        case VND_TILE:
            return false;
        default:
            return true;
    }
}

uint32_t BleBlue::getLastScanMs() { return _last_scan_ms; }
int     BleBlue::getScanCount()   { return _scan_count; }

// ===========================================================================
// Relatório
// ===========================================================================
String BleBlue::reportSection() {
    String s = "## BLE inventory\n";
    s += "_BLUE — observação passiva. "; s += String(count()); s += " device(s), ";
    s += String(countHid()); s += " HID._\n";
    char mac[18];
    for (int i = 0; i < MAX_DEV; i++) {
        const BleDevice* e = &_dev[i];
        if (!e->used) continue;
        macToStr(e->addr, mac);
        s += "\n### "; s += (e->ad.has_name ? e->ad.name : "(sem nome)");
        s += "  `"; s += mac; s += "`\n";
        s += "- addr: "; s += bleAddrKindName(e->addr_kind);
        s += " | rssi: "; s += String((int)e->rssi); s += " dBm";
        s += " | visto: "; s += String((unsigned)e->seen_count); s += "x\n";
        s += "- vendor: **"; s += bleVendorName(e->ad.vendor); s += "**";
        if (e->ad.hid) s += " (HID/HOGP)";
        s += "\n";
        if (e->ad.has_mfr) { char h[16]; snprintf(h,sizeof(h),"0x%04X",e->ad.company_id);
                             s += "- company_id: "; s += h;
                             if (e->ad.company_id==BLE_CID_APPLE){ char c[12]; snprintf(c,sizeof(c)," cont=0x%02X",e->ad.cont_type); s+=c; }
                             s += "\n"; }
        if (e->ad.n_svc) { s += "- svc16:"; for(uint8_t k=0;k<e->ad.n_svc;k++){ char u[8]; snprintf(u,sizeof(u)," %04X",e->ad.svc_uuid16[k]); s+=u; } s+="\n"; }
        if (e->ad.has_tx_power) { s += "- tx_power: "; s += String((int)e->ad.tx_power); s += " dBm\n"; }
        if (e->ad.ib_valid) {
            char ub[40]; const uint8_t* u = e->ad.ib_uuid;
            snprintf(ub, sizeof(ub), "%02X%02X%02X%02X-..-%02X%02X%02X%02X",
                     u[0],u[1],u[2],u[3],u[12],u[13],u[14],u[15]);
            s += "- iBeacon: "; s += ub;
            s += " maj="; s += String(e->ad.ib_major);
            s += " min="; s += String(e->ad.ib_minor);
            s += " @"; s += String((int)e->ad.ib_power); s += "dBm\n";
        }
        if (e->ad.eddy_valid) {
            if (e->ad.eddy_frame == BLE_EDDY_URL) {
                s += "- Eddystone URL: "; s += e->ad.eddy_url; s += "\n";
            } else if (e->ad.eddy_frame == BLE_EDDY_TLM) {
                char tb[48]; snprintf(tb, sizeof(tb), "%u mV, %.1f C, adv %u",
                    e->ad.eddy_batt_mv, (double)e->ad.eddy_temp_c, (unsigned)e->ad.eddy_adv_cnt);
                s += "- Eddystone TLM: "; s += tb; s += "\n";
            } else if (e->ad.eddy_frame == BLE_EDDY_UID) {
                char nb[40]; const uint8_t* n = e->ad.eddy_ns; const uint8_t* in = e->ad.eddy_inst;
                snprintf(nb, sizeof(nb), "ns %02X%02X%02X..%02X inst %02X%02X..%02X",
                    n[0],n[1],n[2],n[9], in[0],in[1],in[5]);
                s += "- Eddystone UID: "; s += nb; s += "\n";
            }
        }
    }
    if (count() == 0) s += "\n_(nenhum device observado ainda)_\n";
    return s;
}

bool BleBlue::writeReport(const char* path) {
    if (!SD_MMC.exists("/reports")) SD_MMC.mkdir("/reports");
    File f = SD_MMC.open(path, FILE_WRITE);
    if (!f) { Serial.println("[BleBlue] relatório: falha ao escrever"); return false; }
    f.print(reportSection());
    f.close();
    Serial.printf("[BleBlue] relatório BLE em %s\n", path);
    return true;
}
