#include "IrRemote.h"
#include "IrCatalog.h"
#include "core/ConfigManager.h"
#include "AudioHandler.h"
#include <SD_MMC.h>
#include <ArduinoJson.h>
#include <esp_heap_caps.h>
#include <strings.h>      // strcasecmp

#include <IRrecv.h>
#include <IRsend.h>
#include <IRutils.h>
#include <IRac.h>

// ---------------------------------------------------------------------------
// Caminhos no cartão SD (relativos à raiz; o SD_MMC prefixa o mountpoint)
// ---------------------------------------------------------------------------
static const char* IR_DIR          = "/ir";
static const char* IR_LEARNED_DIR  = "/ir/learned";
static const char* IR_PROFILES     = "/ir/remotes.json";
static const char* IR_LAST         = "/ir/last.json";

// ---------------------------------------------------------------------------
// Estado interno
// ---------------------------------------------------------------------------
static IRrecv* _irrecv  = nullptr;
static IRsend* _irsend  = nullptr;
static IRac*   _ac      = nullptr;

static bool     _ready         = false;
static bool     _rx_ready      = false;
static bool     _tx_ready      = false;
static bool     _listening     = false;
static bool     _rx_disabled   = false;
static uint32_t _rx_mute_until = 0;     // janela em que o RX fica off após TX
static uint32_t _tx_busy_until = 0;

static uint16_t* _raw = nullptr;        // buffer compartilhado p/ raw/Pronto
static IrSignal  _last;
static IrSignal  _learned[IrRemote::MAX_LEARNED];
static int       _learned_n       = 0;
static String    _last_human;           // dump legível do último decode
static bool      _has_last        = false;
static uint32_t  _capture_count   = 0;
static uint32_t  _last_capture_ms = 0;
static bool      _copy_armed      = false;
static uint32_t  _copy_armed_ms   = 0;
static bool      _copy_ready      = false;
static uint16_t  _copy_timeout_ms = 15000;

static int  _cat   = IR_CAT_TV;
static int  _brand = 0;

// Ar-condicionado (estado corrente do controle virtual)
static int  _ac_temp  = 24;
static int  _ac_mode  = 1;      // 0=AUTO 1=FRIO 2=CALOR 3=SECO 4=VENT
static int  _ac_fan   = 0;      // 0=AUTO 1=MIN 2=BAIXO 3=MEDIO 4=ALTO 5=MAX 6=MED+
static int  _ac_swing = 0;      // 0=OFF 1=AUTO 2=MAX 3=ALTO 4=MEDIO 5=BAIXO 6=MIN
static int  _ac_sleep = -1;     // minutos (-1 = off)
static bool _ac_power = false;
static stdAc::state_t _ac_prev;
static bool _ac_prev_set = false;

// Perfis: liga uma tecla da UI a um sinal aprendido (funciona com qualquer
// controle, inclusive de marcas que não estão no catálogo).
struct IrBind { int8_t key; int8_t slot; };
struct IrProfile {
    char   name[24];
    IrBind binds[8];
    int    bind_n;
};
static IrProfile _profiles[IrRemote::MAX_PROFILES];
static int _profile_n   = 0;
static int _profile_cur = 0;
static bool _cfg_dirty  = false;
static uint32_t _cfg_dirty_ms = 0;

// Blast (varredura de POWER para descobrir a marca)
static bool       _blast_on = false;
static int        _blast_idx = 0;
static int        _blast_total = 0;
static uint32_t   _blast_next_ms = 0;
static IrCategory _blast_cat = IR_CAT_TV;
static char       _blast_label[28] = {0};

// ---------------------------------------------------------------------------
// Helpers internos
// ---------------------------------------------------------------------------
static stdAc::opmode_t modeFromIdx(int i) {
    switch (i) {
        case 1: return stdAc::opmode_t::kCool;
        case 2: return stdAc::opmode_t::kHeat;
        case 3: return stdAc::opmode_t::kDry;
        case 4: return stdAc::opmode_t::kFan;
        default: return stdAc::opmode_t::kAuto;
    }
}
static stdAc::fanspeed_t fanFromIdx(int i) {
    switch (i) {
        case 1: return stdAc::fanspeed_t::kMin;
        case 2: return stdAc::fanspeed_t::kLow;
        case 3: return stdAc::fanspeed_t::kMedium;
        case 4: return stdAc::fanspeed_t::kHigh;
        case 5: return stdAc::fanspeed_t::kMax;
        case 6: return stdAc::fanspeed_t::kMediumHigh;
        default: return stdAc::fanspeed_t::kAuto;
    }
}
static stdAc::swingv_t swingFromIdx(int i) {
    switch (i) {
        case 0: return stdAc::swingv_t::kOff;
        case 2: return stdAc::swingv_t::kHighest;
        case 3: return stdAc::swingv_t::kHigh;
        case 4: return stdAc::swingv_t::kMiddle;
        case 5: return stdAc::swingv_t::kLow;
        case 6: return stdAc::swingv_t::kLowest;
        default: return stdAc::swingv_t::kAuto;
    }
}

static void learnedPath(int idx, char* out, size_t n) {
    snprintf(out, n, "%s/slot%02d.json", IR_LEARNED_DIR, idx);
}

static bool sdReady() {
    return SD_MMC.cardType() != CARD_NONE;
}

// Mute do receptor durante/depois do TX: evita que o próprio LED seja "ouvido"
// (auto-aprendizado) e que o decode interfira na transmissão.
static void markTx(uint32_t ms) {
    uint32_t until = millis() + ms;
    _rx_mute_until = until;
    _tx_busy_until = until;
}

// Copia os dados de um decode_results para um IrSignal + buffer raw.
static void fillFromResults(const decode_results* r, IrSignal* out) {
    memset(out, 0, sizeof(*out));
    out->proto = r->decode_type;
    out->bits  = r->bits;
    out->is_ac = hasACState(r->decode_type);
    out->has_value = (!out->is_ac && r->decode_type != decode_type_t::UNKNOWN);
    out->value   = out->has_value ? r->value : 0;
    out->address = out->has_value ? r->address : 0;
    out->command = out->has_value ? r->command : 0;
    out->repeat  = r->repeat ? 1 : 0;
    out->khz     = 38;         // o receptor não informa a portadora: assume 38 kHz
    uint16_t len = getCorrectedRawLength(r);
    if (len > IR_CAPTURE_BUF) len = IR_CAPTURE_BUF;
    uint16_t* arr = resultToRawArray(r);
    if (arr && _raw) {
        for (uint16_t i = 0; i < len; i++) _raw[i] = arr[i];
        out->raw_len = len;
    } else {
        out->raw_len = 0;
    }
    if (arr) free(arr);
}

// Implementações na seção de ar-condicionado (mais abaixo).
static bool acSend();
static bool acSendPower(bool on);

// ---------------------------------------------------------------------------
// Ciclo de vida
// ---------------------------------------------------------------------------
void IrRemote::init() {
    if (_ready) return;

    // Buffer do raw: PSRAM quando disponível (8 MB na placa), senão RAM interna.
    _raw = (uint16_t*)heap_caps_malloc(sizeof(uint16_t) * IR_CAPTURE_BUF,
                                       MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!_raw) _raw = (uint16_t*)malloc(sizeof(uint16_t) * IR_CAPTURE_BUF);

    // Emissor: LED IR via transistor (GPIO em nível baixo = LED apagado).
    pinMode(IR_TX_GPIO, OUTPUT);
    digitalWrite(IR_TX_GPIO, LOW);
    _irsend = new IRsend(IR_TX_GPIO);
    _irsend->begin();
    _ac = new IRac(IR_TX_GPIO);

    // Receptor: saída push-pull do TSOP/VS1838B (não precisa de pull-up).
    pinMode(IR_RX_GPIO, INPUT);
    _irrecv = new IRrecv(IR_RX_GPIO, IR_CAPTURE_BUF, IR_TIMEOUT_MS, false);

    // Config persistida (/config.json)
    ConfigManager* cfg = ConfigManager::getInstance();
    _cat      = cfg->getInt("ir_category", IR_CAT_TV);
    if (_cat < 0 || _cat >= IR_CAT_COUNT) _cat = IR_CAT_TV;
    _brand    = cfg->getInt("ir_brand", 0);
    _ac_temp  = cfg->getInt("ir_ac_temp", 24);
    _ac_mode  = cfg->getInt("ir_ac_mode", 1);
    _ac_fan   = cfg->getInt("ir_ac_fan", 0);
    _ac_swing = cfg->getInt("ir_ac_swing", 0);
    _ac_power = cfg->getBool("ir_ac_power", false);
    _copy_timeout_ms = (uint16_t)cfg->getInt("ir_copy_timeout_ms", 15000);
    if (_copy_timeout_ms < 3000) _copy_timeout_ms = 3000;
    if (_brand < 0 || _brand >= IrCatalog::brandCount((IrCategory)_cat)) _brand = 0;

    memset(&_last, 0, sizeof(_last));
    _last.proto = decode_type_t::UNKNOWN;
    _has_last = false;
    loadProfiles();

    _ready = true;
    _rx_ready = (_irrecv != nullptr);
    _tx_ready = (_irsend != nullptr);
    listen(cfg->getBool("ir_rx_enabled", true));

    Serial.printf("[IR] pronto — RX=GPIO%d TX=GPIO%d buffer=%d amostras "
                  "(%s), timeout=%dms\n", IR_RX_GPIO, IR_TX_GPIO, IR_CAPTURE_BUF,
                  _raw ? "buffer ok" : "SEM BUFFER", (int)IR_TIMEOUT_MS);
    Serial.printf("[IR] marca atual: %s / %s | categoria %d | %d sinal(is) "
                  "aprendido(s)\n", brandName(), brandModel(), _cat, _learned_n);
}

bool IrRemote::rxReady() { return _rx_ready; }
bool IrRemote::txReady() { return _tx_ready; }

bool IrRemote::isReady() { return _ready; }

bool IrRemote::listen(bool on) {
    if (!_irrecv) return false;
    if (on && !_listening) {
        _irrecv->enableIRIn();
        _rx_disabled = false;
        _listening = true;
    } else if (!on && _listening) {
        _irrecv->disableIRIn();
        _rx_disabled = true;
        _listening = false;
    }
    ConfigManager::getInstance()->set("ir_rx_enabled", _listening);
    _cfg_dirty = true;
    return _listening;
}

bool IrRemote::isListening() { return _listening; }

void IrRemote::armCopy(bool on) {
    _copy_armed = on;
    _copy_armed_ms = millis();
    if (on) {
        _copy_ready = false;
        if (!_listening) listen(true);
    }
}
bool IrRemote::isCopyArmed() { return _copy_armed; }
bool IrRemote::hasLast()     { return _has_last; }
const IrSignal& IrRemote::last() { return _last; }
uint32_t IrRemote::captureCount() { return _capture_count; }
uint32_t IrRemote::lastCaptureMs() { return _last_capture_ms; }
bool IrRemote::busy() { return _tx_busy_until && (int32_t)(millis() - _tx_busy_until) < 0; }

// ---------------------------------------------------------------------------
// poll() — chamado a cada iteração do loop principal (não bloqueia)
// ---------------------------------------------------------------------------
void IrRemote::poll() {
    if (!_ready || !_listening || !_irrecv) return;

    uint32_t now = millis();
    // Durante o TX e na janela de mute seguinte o receptor fica desligado.
    if (_tx_busy_until && (int32_t)(now - _tx_busy_until) < 0) return;
    if ((int32_t)(now - _rx_mute_until) < 0) {
        if (!_rx_disabled) { _irrecv->disableIRIn(); _rx_disabled = true; }
        return;
    }
    if (_rx_disabled) { _irrecv->enableIRIn(); _rx_disabled = false; }

    decode_results res;
    if (!_irrecv->decode(&res)) return;

    _capture_count++;
    _last_capture_ms = now;
    fillFromResults(&res, &_last);
    _has_last = true;
    snprintf(_last.name, sizeof(_last.name), "%s", "capturado");
    _last_human = resultToHumanReadableBasic(&res);
    if (hasACState(res.decode_type)) {
        String ac = IRAcUtils::resultAcToString(&res);
        if (ac.length()) _last_human += "\nAC: " + ac;
    }

    if (_copy_armed) { _copy_armed = false; _copy_ready = true; }
    // Salva o buffer de trabalho no cartão (útil p/ debug e p/ a WebUI).
    if (sdReady()) {
        File f = SD_MMC.open(IR_LAST, FILE_WRITE);
        if (f) {
            f.printf("{\"protocol\":\"%s\",\"bits\":%u,\"value\":\"0x%llX\","
                     "\"address\":%u,\"command\":%u,\"khz\":%u,\"raw_len\":%u,"
                     "\"repeat\":%u,\"ac\":%s}\n",
                     typeToString(_last.proto).c_str(), (unsigned)_last.bits,
                     (unsigned long long)_last.value, (unsigned)_last.address,
                     (unsigned)_last.command, (unsigned)_last.khz,
                     (unsigned)_last.raw_len, (unsigned)_last.repeat,
                     _last.is_ac ? "true" : "false");
            f.close();
        }
    }
    _irrecv->resume();
    Serial.printf("[IR] capturado: %s (%u amostras)\n", lastText().c_str(),
                  (unsigned)_last.raw_len);
}

// ---------------------------------------------------------------------------
// tick() — 1 Hz (chamado pelo loop principal)
// ---------------------------------------------------------------------------
void IrRemote::tick() {
    if (!_ready) return;
    uint32_t now = millis();

    // Modo cópia expira se nada for capturado (evita receptor armado eterno).
    if (_copy_armed && (now - _copy_armed_ms) > _copy_timeout_ms) {
        _copy_armed = false;
        Serial.println("[IR] modo copia expirou (nada capturado)");
    }

    // Blast: envia POWER da próxima marca da lista a cada 700 ms.
    if (_blast_on) {
        if ((int32_t)(now - _blast_next_ms) < 0) return;
        const IrBrand* b = IrCatalog::brand(_blast_cat, _blast_idx);
        if (!b || _blast_idx >= _blast_total) {
            _blast_on = false;
            Serial.printf("[IR] blast concluido (%d marcas testadas)\n", _blast_total);
            return;
        }
        snprintf(_blast_label, sizeof(_blast_label), "%s", b->name);
        int prev_cat = _cat, prev_brand = _brand;
        _cat = _blast_cat; _brand = _blast_idx;
        bool ok = b->ac ? acSendPower(true) : sendKey(_blast_idx, IR_KEY_POWER);
        _cat = prev_cat; _brand = prev_brand;
        Serial.printf("[IR] blast %d/%d: %s %s\n", _blast_idx + 1, _blast_total,
                      b->name, ok ? "enviado" : "sem codigo POWER");
        _blast_idx++;
        _blast_next_ms = now + 700;
        if (_blast_idx >= _blast_total) {
            _blast_on = false;
            Serial.printf("[IR] blast concluido (%d marcas)\n", _blast_total);
        }
    }

    // Persistência preguiçosa de /config.json (evita escrita a cada toque).
    if (_cfg_dirty && (now - _cfg_dirty_ms) > 5000) {
        _cfg_dirty_ms = now;
        _cfg_dirty = false;
        ConfigManager::getInstance()->save();
    }
}

// ---------------------------------------------------------------------------
// Texto / estado
// ---------------------------------------------------------------------------
String IrRemote::lastText() {
    if (!_has_last) return String("(nada capturado)");
    char buf[80];
    if (_last.is_ac) {
        snprintf(buf, sizeof(buf), "%s %ub (AC, %u amostras)",
                 typeToString(_last.proto).c_str(), (unsigned)_last.bits,
                 (unsigned)_last.raw_len);
    } else if (_last.has_value) {
        snprintf(buf, sizeof(buf), "%s %ub 0x%llX",
                 typeToString(_last.proto).c_str(), (unsigned)_last.bits,
                 (unsigned long long)_last.value);
    } else {
        snprintf(buf, sizeof(buf), "DESCONHECIDO %ub (%u amostras)",
                 (unsigned)_last.bits, (unsigned)_last.raw_len);
    }
    return String(buf);
}

String IrRemote::lastDetail() {
    if (!_has_last) return String("(nada capturado ainda)");
    String out = _last_human.length() ? _last_human : lastText();
    out += "\nraw=";
    out += String((unsigned)_last.raw_len);
    out += " amostras @";
    out += String((unsigned)_last.khz);
    out += "kHz";
    return out;
}

// ---------------------------------------------------------------------------
// Emissor
// ---------------------------------------------------------------------------
// Envia um IrSignal. Para sinais COM raw (aprendidos/capturados) o raw precisa
// estar no buffer interno — é o caso de _last e de replayLearned().
bool IrRemote::sendSignal(const IrSignal& s, uint8_t repeats) {
    if (!_irsend) return false;
    markTx(450);
    uint16_t rep = repeats ? (uint16_t)(repeats - 1) : s.repeat;
    if (s.has_value) {
        bool ok = _irsend->send(s.proto, s.value, s.bits, rep);
        Serial.printf("[IR] TX %s 0x%llX (%ub)\n", typeToString(s.proto).c_str(),
                      (unsigned long long)s.value, (unsigned)s.bits);
        return ok;
    }
    if (s.raw_len > 0 && s.raw_len <= IR_CAPTURE_BUF && _raw) {
        uint16_t khz = s.khz ? s.khz : 38;
        _irsend->sendRaw(_raw, s.raw_len, khz);
        Serial.printf("[IR] TX raw %u amostras @%ukHz\n",
                      (unsigned)s.raw_len, (unsigned)khz);
        return true;
    }
    Serial.println("[IR] TX: sinal sem valor decodificado e sem raw");
    return false;
}

bool IrRemote::replayLast() {
    if (!_has_last) return false;
    return sendSignal(_last);
}

bool IrRemote::sendHex(decode_type_t proto, uint64_t value, uint16_t bits) {
    if (!_irsend) return false;
    markTx(450);
    if (!bits) bits = 32;
    bool ok = _irsend->send(proto, value, bits, 0);
    Serial.printf("[IR] TX %s 0x%llX (%ub) %s\n", typeToString(proto).c_str(),
                  (unsigned long long)value, (unsigned)bits, ok ? "ok" : "falhou");
    return ok;
}

bool IrRemote::sendRawList(const uint16_t* buf, uint16_t len, uint16_t khz) {
    if (!_irsend || !buf || !len || !_raw) return false;
    if (len > IR_CAPTURE_BUF) len = IR_CAPTURE_BUF;
    for (uint16_t i = 0; i < len; i++) _raw[i] = buf[i];
    markTx(450);
    _irsend->sendRaw(_raw, len, khz ? khz : 38);
    return true;
}

// Envio de uma tecla do catálogo (usa a categoria/marca selecionadas).
bool IrRemote::sendKey(int brandIdx, IrKey key) {
    if (!_irsend) return false;
    const IrBrand* b = IrCatalog::brand((IrCategory)_cat, brandIdx);
    if (!b) return false;

    if (b->ac) {
        // Em AC as "teclas" mudam o estado do controle virtual e reenviam o
        // frame completo (é assim que os controles reais funcionam).
        switch (key) {
            case IR_KEY_POWER:     _ac_power = !_ac_power; break;
            case IR_KEY_TEMP_UP:   acSetTemp(_ac_temp + 1); return true;
            case IR_KEY_TEMP_DOWN: acSetTemp(_ac_temp - 1); return true;
            case IR_KEY_MODE:      acCycleMode(1);  return true;
            case IR_KEY_FAN_SPEED: acCycleFan(1);   return true;
            case IR_KEY_SWING:     acCycleSwing(1); return true;
            case IR_KEY_SLEEP:     _ac_sleep = (_ac_sleep > 0) ? -1 : 480; break;
            default: return false;
        }
        _cfg_dirty = true;
        ConfigManager::getInstance()->set("ir_ac_power", _ac_power);
        return acSend();
    }

    uint64_t code = b->keys.get(key);
    if (!code) {
        Serial.printf("[IR] %s: tecla %s sem codigo conferido (use o modo COPIA)\n",
                      b->name, IrCatalog::keyName(key));
        return false;
    }
    markTx(450);
    uint16_t bits = b->bits ? b->bits : 32;
    switch (b->proto) {
        case decode_type_t::SONY:      _irsend->sendSony(code, bits, b->repeat ? b->repeat : 2); break;
        case decode_type_t::SAMSUNG:   _irsend->sendSAMSUNG(code, bits, b->repeat); break;
        case decode_type_t::PANASONIC: _irsend->sendPanasonic64(code, bits, b->repeat); break;
        case decode_type_t::RC5:       _irsend->sendRC5(code, bits, b->repeat); break;
        case decode_type_t::RC6:       _irsend->sendRC6(code, bits, b->repeat); break;
        case decode_type_t::JVC:       _irsend->sendJVC(code, bits, b->repeat); break;
        case decode_type_t::ZEPEAL:    _irsend->sendZepeal(code, bits, b->repeat ? b->repeat : 4); break;
        default:                       _irsend->send(b->proto, code, bits, b->repeat); break;
    }
    Serial.printf("[IR] TX %s: %s 0x%llX (%s)\n", b->name, IrCatalog::keyName(key),
                  (unsigned long long)code, typeToString(b->proto).c_str());
    return true;
}

// ---------------------------------------------------------------------------
// Categoria / marca atual
// ---------------------------------------------------------------------------
int  IrRemote::category() { return _cat; }
int  IrRemote::brandIdx() { return _brand; }
const char* IrRemote::brandName() {
    const IrBrand* b = IrCatalog::brand((IrCategory)_cat, _brand);
    return b ? b->name : "?";
}
const char* IrRemote::brandModel() {
    const IrBrand* b = IrCatalog::brand((IrCategory)_cat, _brand);
    return b ? b->model : "";
}
bool IrRemote::brandHasCodes() {
    const IrBrand* b = IrCatalog::brand((IrCategory)_cat, _brand);
    if (!b) return false;
    if (b->ac) return true;
    return b->keys.any();
}

void IrRemote::setCategory(int cat) {
    if (cat < 0 || cat >= IR_CAT_COUNT) return;
    _cat = cat;
    if (_brand >= IrCatalog::brandCount((IrCategory)_cat)) _brand = 0;
    _ac_prev_set = false;       // troca de vendor: não reaproveitar estado antigo
    ConfigManager::getInstance()->set("ir_category", (int64_t)_cat);
    ConfigManager::getInstance()->set("ir_brand", (int64_t)_brand);
    _cfg_dirty = true;
}

void IrRemote::setBrandIdx(int idx) {
    int n = IrCatalog::brandCount((IrCategory)_cat);
    if (n <= 0) return;
    if (idx < 0) idx = n - 1;
    if (idx >= n) idx = 0;
    _brand = idx;
    _ac_prev_set = false;
    ConfigManager::getInstance()->set("ir_brand", (int64_t)_brand);
    _cfg_dirty = true;
}

void IrRemote::cycleBrand(int delta) {
    setBrandIdx(_brand + delta);
}

// ---------------------------------------------------------------------------
// Ar-condicionado (IRac: um frame completo por comando, como o controle real)
// ---------------------------------------------------------------------------
static bool acSend() {
    const IrBrand* b = IrCatalog::brand((IrCategory)_cat, _brand);
    if (!b || !b->ac || !_ac) return false;

    stdAc::state_t s;
    IRac::initState(&s);
    s.protocol = b->proto;
    s.model    = b->ac_model;
    s.power    = _ac_power;
    s.mode     = modeFromIdx(_ac_mode);
    s.degrees  = (float)_ac_temp;
    s.celsius  = true;
    s.fanspeed = fanFromIdx(_ac_fan);
    s.swingv   = swingFromIdx(_ac_swing);
    s.swingh   = stdAc::swingh_t::kOff;
    s.light = false; s.quiet = false; s.turbo = false; s.econo = false;
    s.filter = false; s.clean = false; s.beep = false;
    s.sleep = _ac_sleep; s.clock = -1;

    markTx(700);      // frames de AC são longos (até ~200 ms de transmissão)
    bool ok = _ac->sendAc(s, _ac_prev_set ? &_ac_prev : NULL);
    _ac_prev = s;
    _ac_prev_set = true;
    Serial.printf("[IR] TX AC %s: %s %dC %s fan=%s swing=%s%s\n", b->name,
                  _ac_power ? "ON" : "OFF", _ac_temp,
                  IrCatalog::acModeName(_ac_mode), IrCatalog::acFanName(_ac_fan),
                  IrCatalog::acSwingName(_ac_swing),
                  (_ac_sleep > 0) ? " sleep" : "");
    return ok;
}

// Usada no blast: liga/desliga sem depender do estado anterior.
static bool acSendPower(bool on) {
    _ac_power = on;
    return acSend();
}

bool IrRemote::acOn()    { return _ac_power; }
int  IrRemote::acTemp()  { return _ac_temp; }
int  IrRemote::acMode()  { return _ac_mode; }
int  IrRemote::acFan()   { return _ac_fan; }
int  IrRemote::acSwing() { return _ac_swing; }

static void acPersist() {
    ConfigManager* cfg = ConfigManager::getInstance();
    cfg->set("ir_ac_power", _ac_power);
    cfg->set("ir_ac_temp", (int64_t)_ac_temp);
    cfg->set("ir_ac_mode", (int64_t)_ac_mode);
    cfg->set("ir_ac_fan", (int64_t)_ac_fan);
    cfg->set("ir_ac_swing", (int64_t)_ac_swing);
    _cfg_dirty = true;
}

void IrRemote::acSetOn(bool on) {
    _ac_power = on;
    acPersist();
    acSend();
}

void IrRemote::acSetTemp(int tempC) {
    if (tempC < 16) tempC = 16;
    if (tempC > 30) tempC = 30;
    if (tempC == _ac_temp) return;
    _ac_temp = tempC;
    acPersist();
    acSend();
}

void IrRemote::acCycleMode(int delta) {
    int n = IrCatalog::acModeCount();
    _ac_mode = ((_ac_mode + delta) % n + n) % n;
    acPersist();
    acSend();
}

void IrRemote::acCycleFan(int delta) {
    int n = IrCatalog::acFanCount();
    _ac_fan = ((_ac_fan + delta) % n + n) % n;
    acPersist();
    acSend();
}

void IrRemote::acCycleSwing(int delta) {
    int n = IrCatalog::acSwingCount();
    _ac_swing = ((_ac_swing + delta) % n + n) % n;
    acPersist();
    acSend();
}

String IrRemote::acStateText() {
    char buf[96];
    snprintf(buf, sizeof(buf), "%s %dC %s fan=%s swing=%s%s", 
             _ac_power ? "LIGADO" : "DESLIGADO", _ac_temp,
             IrCatalog::acModeName(_ac_mode), IrCatalog::acFanName(_ac_fan),
             IrCatalog::acSwingName(_ac_swing),
             (_ac_sleep > 0) ? " SLEEP" : "");
    return String(buf);
}

// ---------------------------------------------------------------------------
// Sinais aprendidos (modo cópia) — /ir/learned/slotNN.json
// ---------------------------------------------------------------------------
int IrRemote::learnedCount() { return _learned_n; }

const IrSignal* IrRemote::learned(int i) {
    if (i < 0 || i >= MAX_LEARNED) return nullptr;
    if (!_learned[i].raw_len && !_learned[i].has_value) return nullptr;
    return &_learned[i];
}

// Grava um sinal no slot indicado (JSON legível/editável no PC).
static bool saveLearnedSlot(int slot, const IrSignal& s, const uint16_t* raw) {
    if (!sdReady()) return false;
    if (!SD_MMC.exists(IR_LEARNED_DIR)) SD_MMC.mkdir(IR_LEARNED_DIR);
    char path[48];
    learnedPath(slot, path, sizeof(path));
    File f = SD_MMC.open(path, FILE_WRITE);
    if (!f) return false;
    char hexbuf[24];
    snprintf(hexbuf, sizeof(hexbuf), "0x%llX", (unsigned long long)s.value);
    JsonDocument doc;
    doc["name"]     = s.name;
    doc["protocol"] = typeToString(s.proto);
    doc["bits"]     = s.bits;
    doc["value"]    = hexbuf;
    doc["address"]  = s.address;
    doc["command"]  = s.command;
    doc["khz"]      = s.khz;
    doc["repeat"]   = s.repeat;
    doc["raw_len"]  = s.raw_len;
    if (raw && s.raw_len > 0) {
        JsonArray arr = doc["raw"].to<JsonArray>();
        for (uint16_t i = 0; i < s.raw_len; i++) arr.add(raw[i]);
    }
    size_t n = serializeJson(doc, f);
    f.close();
    Serial.printf("[IR] salvo %s (%u bytes)\n", path, (unsigned)n);
    return n > 0;
}

// Lê só os metadados do slot (o raw fica no disco até ser necessário).
static bool loadLearnedSlot(int slot) {
    if (!sdReady()) return false;
    char path[48];
    learnedPath(slot, path, sizeof(path));
    if (!SD_MMC.exists(path)) return false;
    File f = SD_MMC.open(path);
    if (!f) return false;
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, f);
    f.close();
    if (err) return false;

    IrSignal s;
    memset(&s, 0, sizeof(s));
    snprintf(s.name, sizeof(s.name), "%s",
             (const char*)(doc["name"] | "sem nome"));
    s.proto   = strToDecodeType((const char*)(doc["protocol"] | "UNKNOWN"));
    s.bits    = (uint16_t)(doc["bits"] | 0);
    s.value   = strtoull((const char*)(doc["value"] | "0x0"), nullptr, 0);
    s.address = (uint32_t)(doc["address"] | 0);
    s.command = (uint32_t)(doc["command"] | 0);
    s.khz     = (uint16_t)(doc["khz"] | 38);
    s.repeat  = (uint16_t)(doc["repeat"] | 0);
    s.raw_len = (uint16_t)(doc["raw_len"] | 0);
    if (s.raw_len > IR_CAPTURE_BUF) s.raw_len = IR_CAPTURE_BUF;
    s.is_ac     = hasACState(s.proto);
    s.has_value = (!s.is_ac && s.proto != decode_type_t::UNKNOWN);
    _learned[slot] = s;
    return true;
}

// Carrega o raw do arquivo para o buffer interno (usado no replay).
static bool loadRawFromSlot(int slot, uint16_t* out, uint16_t maxlen,
                            uint16_t* out_len) {
    *out_len = 0;
    if (!sdReady() || !out) return false;
    char path[48];
    learnedPath(slot, path, sizeof(path));
    File f = SD_MMC.open(path);
    if (!f) return false;
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, f);
    f.close();
    if (err) return false;
    JsonArray arr = doc["raw"].as<JsonArray>();
    if (arr.isNull()) return false;
    uint16_t n = 0;
    for (JsonVariant v : arr) {
        if (n >= maxlen) break;
        out[n++] = (uint16_t)v.as<unsigned>();
    }
    *out_len = n;
    return n > 0;
}

int IrRemote::saveLastAs(const char* name) {
    if (!_has_last) return -1;
    int slot = -1;
    for (int i = 0; i < MAX_LEARNED; i++) {
        char path[48];
        learnedPath(i, path, sizeof(path));
        if (!sdReady() || !SD_MMC.exists(path)) { slot = i; break; }
    }
    if (slot < 0) return -1;                  // memória cheia (24 slots)

    IrSignal s = _last;
    snprintf(s.name, sizeof(s.name), "%s",
             (name && *name) ? name : "sinal copiado");
    if (!saveLearnedSlot(slot, s, _raw)) return -1;
    _learned[slot] = s;
    int n = 0;
    for (int i = 0; i < MAX_LEARNED; i++)
        if (_learned[i].raw_len || _learned[i].has_value) n++;
    _learned_n = n;
    return slot;
}

bool IrRemote::replayLearned(int i) {
    if (i < 0 || i >= MAX_LEARNED || !_irsend) return false;
    if (!_learned[i].raw_len && !_learned[i].has_value) {
        if (!loadLearnedSlot(i)) return false;
    }
    uint16_t len = 0;
    if (_raw && loadRawFromSlot(i, _raw, IR_CAPTURE_BUF, &len)) {
        _learned[i].raw_len = len;
        uint16_t khz = _learned[i].khz ? _learned[i].khz : 38;
        markTx(450);
        _irsend->sendRaw(_raw, len, khz);
        _last = _learned[i];
        _has_last = true;
        snprintf(_last.name, sizeof(_last.name), "%s", _learned[i].name);
        _last_human = String("aprendido: ") + _last.name;
        Serial.printf("[IR] replay #%d '%s' (%u amostras @%ukHz)\n", i, _last.name,
                      (unsigned)len, (unsigned)khz);
        return true;
    }
    return sendSignal(_learned[i]);
}

bool IrRemote::deleteLearned(int i) {
    if (i < 0 || i >= MAX_LEARNED) return false;
    char path[48];
    learnedPath(i, path, sizeof(path));
    if (sdReady()) SD_MMC.remove(path);
    memset(&_learned[i], 0, sizeof(IrSignal));
    _learned[i].proto = decode_type_t::UNKNOWN;
    // Remove dangling bindings referencing deleted slot i
    bool unbound = false;
    for (int p = 0; p < _profile_n; p++) {
        int out = 0;
        for (int b = 0; b < _profiles[p].bind_n; b++) {
            if (_profiles[p].binds[b].slot != (int8_t)i) {
                _profiles[p].binds[out++] = _profiles[p].binds[b];
            } else {
                unbound = true;
            }
        }
        _profiles[p].bind_n = out;
    }
    if (unbound) saveProfiles();
    int n = 0;
    for (int j = 0; j < MAX_LEARNED; j++)
        if (_learned[j].raw_len || _learned[j].has_value) n++;
    _learned_n = n;
    Serial.printf("[IR] removido slot %d (%s)\n", i, path);
    return true;
}

// ---------------------------------------------------------------------------
// Bind tecla -> sinal aprendido (perfil do controle virtual)
// ---------------------------------------------------------------------------
int IrRemote::slotFor(IrKey key) {
    if (_profile_cur < 0 || _profile_cur >= _profile_n) return -1;
    for (int i = 0; i < _profiles[_profile_cur].bind_n; i++)
        if (_profiles[_profile_cur].binds[i].key == (int8_t)key)
            return _profiles[_profile_cur].binds[i].slot;
    return -1;
}

bool IrRemote::bindLearned(int i, IrKey key) {
    if (i < 0 || i >= MAX_LEARNED) return false;
    if (_profile_n <= 0) {                 // cria o primeiro perfil
        snprintf(_profiles[0].name, sizeof(_profiles[0].name), "Controle 1");
        _profiles[0].bind_n = 0;
        _profile_n = 1;
        _profile_cur = 0;
    }
    IrProfile* p = &_profiles[_profile_cur];
    int idx = -1;
    for (int b = 0; b < p->bind_n; b++)
        if (p->binds[b].key == (int8_t)key) { idx = b; break; }
    if (idx < 0) {
        if (p->bind_n >= (int)(sizeof(p->binds) / sizeof(p->binds[0]))) return false;
        idx = p->bind_n++;
    }
    p->binds[idx].key  = (int8_t)key;
    p->binds[idx].slot = (int8_t)i;
    saveProfiles();
    Serial.printf("[IR] tecla %s -> sinal #%d ('%s')\n", IrCatalog::keyName(key),
                  i, _learned[i].name);
    return true;
}

// ---------------------------------------------------------------------------
// Perfis — /ir/remotes.json
// ---------------------------------------------------------------------------
bool IrRemote::saveProfiles() {
    if (!sdReady()) return false;
    if (!SD_MMC.exists(IR_DIR)) SD_MMC.mkdir(IR_DIR);
    File f = SD_MMC.open(IR_PROFILES, FILE_WRITE);
    if (!f) return false;
    JsonDocument doc;
    doc["current"]  = _profile_cur;
    doc["category"] = _cat;
    doc["brand"]    = brandName();
    JsonArray arr = doc["profiles"].to<JsonArray>();
    for (int p = 0; p < _profile_n; p++) {
        JsonObject po = arr.add<JsonObject>();
        po["name"] = _profiles[p].name;
        JsonArray ba = po["binds"].to<JsonArray>();
        for (int b = 0; b < _profiles[p].bind_n; b++) {
            JsonObject bo = ba.add<JsonObject>();
            bo["key"]  = IrCatalog::keyName((IrKey)_profiles[p].binds[b].key);
            bo["slot"] = _profiles[p].binds[b].slot;
        }
    }
    size_t n = serializeJson(doc, f);
    f.close();
    Serial.printf("[IR] perfis salvos em %s (%u bytes)\n", IR_PROFILES, (unsigned)n);
    return n > 0;
}

bool IrRemote::loadProfiles() {
    // Lista os sinais aprendidos do cartão
    _learned_n = 0;
    for (int i = 0; i < MAX_LEARNED; i++) {
        memset(&_learned[i], 0, sizeof(IrSignal));
        _learned[i].proto = decode_type_t::UNKNOWN;
        if (loadLearnedSlot(i)) _learned_n++;
    }

    if (!sdReady()) return false;
    if (!SD_MMC.exists(IR_PROFILES)) {
        snprintf(_profiles[0].name, sizeof(_profiles[0].name), "Controle 1");
        _profiles[0].bind_n = 0;
        _profile_n = 1;
        _profile_cur = 0;
        return false;
    }
    File f = SD_MMC.open(IR_PROFILES);
    if (!f) return false;
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, f);
    f.close();
    if (err) return false;

    _profile_cur = doc["current"] | 0;
    _profile_n = 0;
    JsonArray arr = doc["profiles"].as<JsonArray>();
    for (JsonObject po : arr) {
        if (_profile_n >= MAX_PROFILES) break;
        IrProfile* p = &_profiles[_profile_n];
        snprintf(p->name, sizeof(p->name), "%s", (const char*)(po["name"] | "Controle"));
        p->bind_n = 0;
        JsonArray ba = po["binds"].as<JsonArray>();
        for (JsonObject bo : ba) {
            if (p->bind_n >= (int)(sizeof(p->binds) / sizeof(p->binds[0]))) break;
            const char* kname = bo["key"] | "";
            int slot = bo["slot"] | -1;
            int key = -1;
            for (int k = 0; k < IR_KEY_COUNT; k++)
                if (strcasecmp(kname, IrCatalog::keyName((IrKey)k)) == 0) { key = k; break; }
            if (key >= 0 && slot >= 0) {
                p->binds[p->bind_n].key  = (int8_t)key;
                p->binds[p->bind_n].slot = (int8_t)slot;
                p->bind_n++;
            }
        }
        _profile_n++;
    }
    if (_profile_n <= 0) {
        snprintf(_profiles[0].name, sizeof(_profiles[0].name), "Controle 1");
        _profiles[0].bind_n = 0;
        _profile_n = 1;
    }
    if (_profile_cur < 0 || _profile_cur >= _profile_n) _profile_cur = 0;
    Serial.printf("[IR] perfis carregados: %d, sinais aprendidos: %d\n",
                  _profile_n, _learned_n);
    return true;
}

// ---------------------------------------------------------------------------
// Blast (varredura de POWER para descobrir a marca)
// ---------------------------------------------------------------------------
void IrRemote::blastStart(IrCategory cat) {
    if (cat < 0 || cat >= IR_CAT_COUNT) cat = IR_CAT_TV;
    _blast_cat   = cat;
    _blast_total = IrCatalog::brandCount(cat);
    _blast_idx   = 0;
    _blast_on    = _blast_total > 0;
    _blast_next_ms = millis();
    if (_blast_on && !_listening) listen(true);
    _blast_label[0] = 0;
    Serial.printf("[IR] blast %s: testando %d marca(s) — pare quando o "
                  "aparelho reagir\n", IrCatalog::categoryName(cat), _blast_total);
}

void IrRemote::blastStop() {
    if (_blast_on) {
        // Mantém selecionada a última marca testada — quando o aparelho reagir,
        // o usuário simplesmente aperta PARAR e continua usando o controle.
        int found = (_blast_idx > 0) ? (_blast_idx - 1) : _brand;
        setCategory((int)_blast_cat);
        setBrandIdx(found);
        Serial.printf("[IR] blast interrompido em '%s' (marca selecionada)\n",
                      _blast_label);
    }
    _blast_on = false;
}
bool IrRemote::blastActive()   { return _blast_on; }
int  IrRemote::blastProgress() { return _blast_idx; }
int  IrRemote::blastTotal()    { return _blast_total; }
const char* IrRemote::blastLabel() { return _blast_label; }

// ---------------------------------------------------------------------------
// Status (console / WebUI)
// ---------------------------------------------------------------------------
String IrRemote::statusText() {
    String out = "== IR ==\n";
    out += "RX GPIO"; out += String(IR_RX_GPIO);
    if (_rx_ready) {
        out += _listening ? (isCopyArmed() ? " [escutando/copy armado]" : " [escutando]")
                          : " [desligado]";
    } else {
        out += " [NAO ENCONTRADO]";
    }
    out += " | TX GPIO"; out += String(IR_TX_GPIO);
    if (_tx_ready) {
        out += "\n";
    } else {
        out += " [NAO ENCONTRADO]\n";
    }
    out += "categoria: "; out += IrCatalog::categoryName((IrCategory)_cat);
    out += " | marca: "; out += brandName();
    out += " ("; out += brandModel(); out += ")\n";
    out += brandHasCodes() ? "codigos: ok\n"
                           : "codigos: sem codigo conferido — use COPIA/blast\n";
    const IrBrand* cb = IrCatalog::brand((IrCategory)_cat, _brand);
    if (cb && cb->ac) { out += "AC: "; out += acStateText(); out += "\n"; }
    out += "ultimo: "; out += lastText();
    out += " | capturas: "; out += String(_capture_count); out += "\n";
    out += "aprendidos: "; out += String(_learned_n); out += "/";
    out += String(MAX_LEARNED); out += " | perfis: "; out += String(_profile_n);
    out += "\n";
    if (_blast_on) {
        out += "blast: "; out += IrCatalog::categoryName(_blast_cat);
        out += " "; out += String(_blast_idx); out += "/"; out += String(_blast_total);
        out += " ("; out += _blast_label; out += ")\n";
    }
    return out;
}

// ---------------------------------------------------------------------------
// Console serial: comandos "ir ..."
// ---------------------------------------------------------------------------
static int keyByName(const String& name) {
    for (int k = 0; k < IR_KEY_COUNT; k++)
        if (name.equalsIgnoreCase(IrCatalog::keyName((IrKey)k)) ||
            name.equalsIgnoreCase(IrCatalog::keyShort((IrKey)k))) return k;
    return -1;
}

static int catByName(const String& name) {
    for (int c = 0; c < IR_CAT_COUNT; c++)
        if (name.equalsIgnoreCase(IrCatalog::categoryName((IrCategory)c))) return c;
    if (name.equalsIgnoreCase("ac") || name.equalsIgnoreCase("ar")) return IR_CAT_AC;
    if (name.equalsIgnoreCase("som") || name.equalsIgnoreCase("audio")) return IR_CAT_AUDIO;
    if (name.equalsIgnoreCase("projetor")) return IR_CAT_PROJ;
    return -1;
}

void IrRemote::handleCommand(const String& rawLine) {
    String line = rawLine;
    line.trim();
    if (!(line == "ir" || line.startsWith("ir "))) return;
    String rest = line.substring(2);
    rest.trim();

    if (rest.length() == 0 || rest.startsWith("status")) {
        Serial.println(statusText());
        return;
    }
    if (rest.startsWith("listen")) {
        bool on = !rest.endsWith("off");
        listen(on);
        Serial.printf("[ir] receptor %s\n", on ? "LIGADO" : "DESLIGADO");
        return;
    }
    if (rest.startsWith("decode")) {
        Serial.println(lastDetail());
        return;
    }
    if (rest.startsWith("send")) {
        String args = rest.substring(4); args.trim();
        int sp = args.indexOf(' ');
        if (sp <= 0) {
            Serial.println("[ir] uso: ir send <proto> <hex> (ex: ir send nec 0x20DF10EF)");
            return;
        }
        String pname = args.substring(0, sp);
        String hexs  = args.substring(sp + 1); hexs.trim();
        decode_type_t proto = strToDecodeType(pname.c_str());
        uint64_t val = strtoull(hexs.c_str(), nullptr, 0);
        sendHex(proto, val, 0);
        return;
    }
    if (rest.startsWith("raw")) {
        String args = rest.substring(3); args.trim();
        int khz = 38;
        int at = args.indexOf('@');
        if (at > 0) { khz = args.substring(at + 1).toInt(); args = args.substring(0, at); }
        uint16_t* tmp = (uint16_t*)malloc(sizeof(uint16_t) * IR_CAPTURE_BUF);
        if (!tmp) { Serial.println("[ir] sem memoria"); return; }
        uint16_t n = 0;
        int start = 0;
        while (start < (int)args.length() && n < IR_CAPTURE_BUF) {
            int comma = args.indexOf(',', start);
            String tok = (comma < 0) ? args.substring(start) : args.substring(start, comma);
            tok.trim();
            if (tok.length()) tmp[n++] = (uint16_t)tok.toInt();
            if (comma < 0) break;
            start = comma + 1;
        }
        bool ok = sendRawList(tmp, n, khz);
        free(tmp);
        Serial.printf("[ir] raw: %u amostras @%dkHz %s\n", (unsigned)n, khz,
                      ok ? "enviado" : "falhou");
        return;
    }
    if (rest.startsWith("brand")) {
        String args = rest.substring(5); args.trim();
        int sp = args.indexOf(' ');
        String cs = (sp > 0) ? args.substring(0, sp) : args;
        String bs = (sp > 0) ? args.substring(sp + 1) : "";
        int c = catByName(cs);
        if (c < 0) c = _cat;
        setCategory(c);
        if (bs.length()) {
            int b = IrCatalog::findBrand((IrCategory)c, bs.c_str());
            if (b < 0) b = bs.toInt();
            setBrandIdx(b);
        }
        Serial.printf("[ir] categoria=%s marca=%s\n",
                      IrCatalog::categoryName((IrCategory)_cat), brandName());
        return;
    }
    if (rest.startsWith("key") || rest.startsWith("tecla")) {
        String args = rest.startsWith("key") ? rest.substring(3) : rest.substring(5);
        args.trim();
        int k = keyByName(args);
        if (k < 0) { Serial.println("[ir] tecla desconhecida (ex: power, vol+, ok)"); return; }
        int slot = slotFor((IrKey)k);
        bool ok;
        if (slot >= 0) ok = replayLearned(slot);       // perfil aprendido
        else           ok = sendKey(_brand, (IrKey)k);
        Serial.printf("[ir] tecla %s %s%s\n", IrCatalog::keyName((IrKey)k),
                      ok ? "enviada" : "FALHOU",
                      slot >= 0 ? " (sinal copiado)" : "");
        return;
    }

    if (rest.startsWith("ac")) {
        String args = rest.substring(2); args.trim();
        if (args.startsWith("on"))        acSetOn(true);
        else if (args.startsWith("off"))  acSetOn(false);
        else if (args.startsWith("temp")) {
            int sp = args.indexOf(' ');
            if (sp > 0) acSetTemp(args.substring(sp + 1).toInt());
        }
        else if (args.startsWith("mode"))  acCycleMode(1);
        else if (args.startsWith("fan"))   acCycleFan(1);
        else if (args.startsWith("swing")) acCycleSwing(1);
        Serial.printf("[ir] AC: %s\n", acStateText().c_str());
        return;
    }
    if (rest.startsWith("copy")) {
        bool on = !rest.endsWith("off");
        armCopy(on);
        Serial.printf("[ir] modo copia %s — aponte o controle original\n",
                      on ? "ARMADO" : "cancelado");
        return;
    }
    if (rest.startsWith("save")) {
        String name = rest.substring(4); name.trim();
        int slot = saveLastAs(name.length() ? name.c_str() : "sinal copiado");
        if (slot < 0) Serial.println("[ir] falha ao salvar (nada capturado / cartao cheio)");
        else Serial.printf("[ir] salvo como #%d ('%s')\n", slot, _learned[slot].name);
        return;
    }
    if (rest.startsWith("list")) {
        if (!_learned_n) { Serial.println("[ir] nenhum sinal aprendido ainda"); return; }
        for (int i = 0; i < MAX_LEARNED; i++) {
            const IrSignal* s = learned(i);
            if (!s) continue;
            Serial.printf("[ir] #%d  %-22s %-12s %ub raw=%u\n", i, s->name,
                          typeToString(s->proto).c_str(), (unsigned)s->bits,
                          (unsigned)s->raw_len);
        }
        return;
    }
    if (rest.startsWith("replay")) {
        int slot = rest.substring(6).toInt();
        Serial.printf("[ir] replay #%d %s\n", slot, replayLearned(slot) ? "ok" : "falhou");
        return;
    }
    if (rest.startsWith("del")) {
        int slot = rest.substring(3).toInt();
        Serial.printf("[ir] del #%d %s\n", slot, deleteLearned(slot) ? "ok" : "falhou");
        return;
    }
    if (rest.startsWith("bind")) {
        String args = rest.substring(4); args.trim();
        int sp = args.indexOf(' ');
        if (sp <= 0) { Serial.println("[ir] uso: ir bind <slot> <tecla>"); return; }
        int slot = args.substring(0, sp).toInt();
        int k = keyByName(args.substring(sp + 1));
        if (k < 0) { Serial.println("[ir] tecla desconhecida"); return; }
        Serial.printf("[ir] bind #%d -> %s %s\n", slot, IrCatalog::keyName((IrKey)k),
                      bindLearned(slot, (IrKey)k) ? "ok" : "falhou");
        return;
    }
    if (rest.startsWith("blast")) {
        String args = rest.substring(5); args.trim();
        if (args.startsWith("stop")) { blastStop(); return; }
        int c = args.length() ? catByName(args) : _cat;
        if (c < 0) c = _cat;
        blastStart((IrCategory)c);
        return;
    }
    if (rest.startsWith("profile")) {
        String args = rest.substring(7); args.trim();
        if (args.startsWith("save")) saveProfiles();
        else loadProfiles();
        Serial.printf("[ir] perfis: %s\n", args.c_str());
        return;
    }
    Serial.println("[ir] cmds: status | listen on/off | decode | send <proto> <hex> | "
                   "raw <us,...> [@khz] | brand <cat> <marca> | key <tecla> | "
                   "ac on/off/temp N/mode/fan/swing | copy [off] | save <nome> | "
                   "list | replay N | del N | bind N <tecla> | blast <cat|stop> | "
                   "profile save/load");
}