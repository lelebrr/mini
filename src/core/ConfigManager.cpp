#include "core/ConfigManager.h"
#include <SD_MMC.h>
#include <ArduinoJson.h>
#include <Arduino.h>

static const char* CONFIG_PATH = "/config.json";

ConfigManager* ConfigManager::getInstance() {
    if (!instance) instance = new ConfigManager();
    return instance;
}

void ConfigManager::destroyInstance() {
    if (instance) {
        delete instance;
        instance = nullptr;
    }
}

const char* ConfigManager::DEFAULT_CONFIG_PATH = "/config.json";

// ---------------------------------------------------------------------------
// Tabela de padroes (fonte unica: loadDefaults + defaultInt/Bool/Float/String)
// ---------------------------------------------------------------------------
struct CfgDefault { const char* key; const char* val; };
static const CfgDefault CFG_DEFAULTS[] = {
    {"disp_brightness",        "200"},
    {"disp_timeout_sec",       "30"},
    {"disp_theme",             "0"},
    {"pwr_battery_capacity_mah","1500"},
    {"pwr_charge_current_ma",  "200"},
    {"pwr_cpu_freq_max",       "240"},
    {"pwr_deep_sleep_enabled", "true"},
    {"pwr_deep_sleep_after_sec","300"},
    {"sys_ntp_server",         "0.pool.ntp.org"},
    {"sys_timezone",           "0"},
    {"sys_watchdog",           "true"},
    {"sys_sound_on_boot",      "true"},
    {"atk_auto_scan",          "false"},
    {"atk_ble_scan",           "false"},
    {"atk_ble_interval_sec",   "30"},
    {"atk_deauth_delay_ms",    "100"},
    {"atk_portal_ssid",        "SENTINEL-LAB"},
    {"atk_portal_template",    "/arquivos_cartao_sd/evil_portal/01_wifi_update.html"},
    {nullptr, nullptr}
};

static const char* defaultValOf(const char* key) {
    if (!key) return nullptr;
    for (int i = 0; CFG_DEFAULTS[i].key; i++)
        if (strcmp(CFG_DEFAULTS[i].key, key) == 0) return CFG_DEFAULTS[i].val;
    return nullptr;
}

static bool isBoolLiteral(const char* v) {
    return strcmp(v, "true") == 0 || strcmp(v, "false") == 0;
}
static bool isNumberLiteral(const char* v) {
    if (!v || !*v) return false;
    if (*v == '-' || *v == '+') v++;
    bool digits = false, dot = false;
    for (; *v; v++) {
        if (*v == '.') { if (dot) return false; dot = true; }
        else if (*v >= '0' && *v <= '9') digits = true;
        else return false;
    }
    return digits;
}

bool ConfigManager::hasDefault(const char* key) { return defaultValOf(key) != nullptr; }

int64_t ConfigManager::defaultInt(const char* key, int64_t def) {
    const char* v = defaultValOf(key);
    return v ? (int64_t)atoll(v) : def;
}
bool ConfigManager::defaultBool(const char* key, bool def) {
    const char* v = defaultValOf(key);
    if (!v) return def;
    return strcmp(v, "true") == 0;
}
float ConfigManager::defaultFloat(const char* key, float def) {
    const char* v = defaultValOf(key);
    return v ? (float)atof(v) : def;
}
const char* ConfigManager::defaultString(const char* key, const char* def) {
    const char* v = defaultValOf(key);
    return v ? v : def;
}

int ConfigManager::getInt(const char* key, int def) {
    if (!doc[key].is<int>()) return def;
    return doc[key].as<int>();
}

bool ConfigManager::getBool(const char* key, bool def) {
    if (!doc[key].is<bool>()) return def;
    return doc[key].as<bool>();
}

float ConfigManager::getFloat(const char* key, float def) {
    if (!doc[key].is<float>()) return def;
    return doc[key].as<float>();
}

String ConfigManager::getString(const char* key, const char* def) {
    if (!doc[key].is<const char*>()) return String(def);
    return doc[key].as<String>();
}

int64_t ConfigManager::getInt64(const char* key, int64_t def) {
    if (!doc[key].is<int64_t>()) return def;
    return doc[key].as<int64_t>();
}

uint64_t ConfigManager::getUInt64(const char* key, uint64_t def) {
    if (!doc[key].is<uint64_t>()) return def;
    return doc[key].as<uint64_t>();
}

bool ConfigManager::has(const char* key) {
    return !doc[key].isNull();
}

bool ConfigManager::exists(const char* key) {
    return has(key);   // ArduinoJson v7: containsKey() deprecado
}

void ConfigManager::remove(const char* key) {
    if (has(key)) doc.remove(key);
}

void ConfigManager::clear() {
    doc.clear();
}

void ConfigManager::set(const char* key, int64_t val) { doc[key] = val; }
void ConfigManager::set(const char* key, bool val) { doc[key] = val; }
void ConfigManager::set(const char* key, float val) { doc[key] = val; }
void ConfigManager::set(const char* key, const char* val) { doc[key] = val; }
void ConfigManager::set(const char* key, String val) { doc[key] = val.c_str(); }

bool ConfigManager::load() {
    if (!SD_MMC.begin("/sd", true)) {
        Serial.println("[Config] SD nao disponivel, usando padroes");
        loadDefaults();
        return false;
    }
    File f = SD_MMC.open(CONFIG_PATH);
    if (!f) {
        Serial.println("[Config] config.json nao encontrado, criando padrao");
        loadDefaults();
        save();
        return false;
    }
    DeserializationError err = deserializeJson(doc, f);
    f.close();
    if (err) {
        Serial.printf("[Config] Erro parsing JSON: %s\n", err.c_str());
        doc.clear();
        loadDefaults();
        save();
        return false;
    }
    // Chaves novas deste firmware que faltam no config.json do usuario.
    loadDefaults();
    Serial.println("[Config] Configuracao carregada");
    return true;
}

bool ConfigManager::save() {
    if (!SD_MMC.begin("/sd", true)) return false;
    File f = SD_MMC.open(CONFIG_PATH, FILE_WRITE);
    if (!f) return false;
    serializeJson(doc, f);
    f.close();
    return true;
}

JsonDocument ConfigManager::getJSONRedacted() {
    JsonDocument copy;
    copy.set(doc);
    copy.remove("wifi_password");
    copy.remove("api_key");
    copy.remove("bt_mac");
    copy.remove("ble_scan_ssid");
    return copy;
}

bool ConfigManager::updateFromJSON(const char* json) {
    JsonDocument newDoc;
    DeserializationError err = deserializeJson(newDoc, json);
    if (err) return false;
    doc.set(newDoc);
    return save();
}

String ConfigManager::exportJSON() {
    String output;
    serializeJson(doc, output);
    return output;
}

bool ConfigManager::importJSON(const String& json) {
    JsonDocument newDoc;
    DeserializationError err = deserializeJson(newDoc, json);
    if (err) return false;
    doc.set(newDoc);
    return save();
}

bool ConfigManager::loadDefaults() {
    // Preenche apenas as chaves ausentes, com o TIPO certo (bool/int/float/string)
    // — gravar tudo como string quebraria get<int>() depois.
    int added = 0;
    for (int i = 0; CFG_DEFAULTS[i].key; i++) {
        const char* key = CFG_DEFAULTS[i].key;
        const char* val = CFG_DEFAULTS[i].val;
        if (has(key)) continue;
        if (isBoolLiteral(val))       set(key, strcmp(val, "true") == 0);
        else if (isNumberLiteral(val)) {
            if (strchr(val, '.')) set(key, (float)atof(val));
            else                  set(key, (int64_t)atoll(val));
        } else                        set(key, val);
        added++;
        Serial.printf("[Config] padrao: %s = %s\n", key, val);
    }
    if (added) save();
    Serial.printf("[Config] padroes aplicados (%d chave(s))\n", added);
    return added > 0;
}

void ConfigManager::saveBatch(const char** keys, int64_t* values, int count) {
    if (!keys || !values || count <= 0) return;
    for (int i = 0; i < count; i++) if (keys[i]) set(keys[i], values[i]);
    save();
}