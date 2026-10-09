#include "RedGate.h"
#include <SD_MMC.h>

static uint8_t          s_allow[RED_ALLOW_MAX][6];
static int              s_allow_n = 0;
static bool             s_allow_loaded = false;
static bool             s_pin_ready = false;
static RedGate::StatusCb s_cb = nullptr;
static char             s_last_result[48] = "IDLE";

static bool macEq(const uint8_t* a, const uint8_t* b) { return memcmp(a, b, 6) == 0; }

static void macToStr(const uint8_t b[6], char* out /*>=18*/) {
    snprintf(out, 18, "%02X:%02X:%02X:%02X:%02X:%02X", b[0],b[1],b[2],b[3],b[4],b[5]);
}

void RedGate::init() {
#if RED_ARM_GPIO >= 0
    pinMode(RED_ARM_GPIO, RED_ARM_ACTIVE_HIGH ? INPUT_PULLDOWN : INPUT_PULLUP);
    s_pin_ready = true;
#else
    s_pin_ready = false;   // sem GPIO de ARM configurado => nunca armado
#endif
    s_allow_n = 0;
    s_allow_loaded = false;
    snprintf(s_last_result, sizeof(s_last_result), "IDLE");
    Serial.printf("[RedGate] ARM GPIO%d (%s), allowlist nao carregada\n",
                  RED_ARM_GPIO, RED_ARM_ACTIVE_HIGH ? "ativo-alto" : "ativo-baixo");
}

void RedGate::setStatusCallback(StatusCb cb) { s_cb = cb; }

void RedGate::emit(const char* msg, uint32_t color) {
    Serial.printf("[RedGate] %s\n", msg);
    if (s_cb) s_cb(msg, color);
}

const char* RedGate::lastResult() { return s_last_result; }

bool RedGate::isArmed() {
    if (!s_pin_ready) return false;
    int v = digitalRead(RED_ARM_GPIO);
    return RED_ARM_ACTIVE_HIGH ? (v == HIGH) : (v == LOW);
}

bool RedGate::thermalOk() {
    float t = temperatureRead();      // SoC (arduino-esp32)
    if (t > RED_THERMAL_MAX_C) {
        Serial.printf("[RedGate] termico: %.1f C > %.0f C\n", t, (double)RED_THERMAL_MAX_C);
        return false;
    }
    return true;
}

int RedGate::loadAllowlist(const char* path) {
    s_allow_n = 0;
    File f = SD_MMC.open(path, FILE_READ);
    if (!f) {
        // Cria um template SO de comentarios: allowlist continua VAZIA =>
        // toda operacao RED continua recusada (fail-closed), mas o operador
        // sabe onde editar.
        File t = SD_MMC.open(path, FILE_WRITE);
        if (t) {
            t.print("# Allowlist RED — um BSSID por linha (XX:XX:XX:XX:XX:XX).\n");
            t.print("# VAZIA = toda operacao RED e RECUSADA (fail-closed).\n");
            t.print("# Ex.: AA:BB:CC:DD:EE:FF  # AP de laboratorio\n");
            t.close();
        }
        s_allow_loaded = true;
        Serial.printf("[RedGate] allowlist ausente: %s (RED recusa tudo)\n", path);
        return 0;
    }
    while (f.available() && s_allow_n < RED_ALLOW_MAX) {
        String line = f.readStringUntil('\n');
        line.trim();
        if (line.length() < 17 || line[0] == '#') continue;
        int hash = line.indexOf('#');
        String macpart = (hash >= 0) ? line.substring(0, hash) : line;
        macpart.trim();
        uint8_t b[6];
        if (sscanf(macpart.c_str(), "%hhx:%hhx:%hhx:%hhx:%hhx:%hhx",
                   &b[0],&b[1],&b[2],&b[3],&b[4],&b[5]) == 6)
            memcpy(s_allow[s_allow_n++], b, 6);
    }
    f.close();
    s_allow_loaded = true;
    Serial.printf("[RedGate] allowlist: %d BSSID(s)\n", s_allow_n);
    return s_allow_n;
}

int RedGate::allowlistCount() {
    if (!s_allow_loaded) loadAllowlist();
    return s_allow_n;
}

bool RedGate::isAllowlisted(const uint8_t mac[6]) {
    if (!s_allow_loaded) loadAllowlist();
    if (!mac) return false;
    for (int i = 0; i < s_allow_n; i++) if (macEq(s_allow[i], mac)) return true;
    return false;
}

bool RedGate::audit(const char* op, const uint8_t mac[6],
                    const char* event, const char* detail) {
    if (!SD_MMC.exists("/logs")) SD_MMC.mkdir("/logs");
    File f = SD_MMC.open("/logs/red_audit.jsonl", FILE_APPEND);
    if (!f) { Serial.println("[RedGate] AUDIT: falha ao abrir log"); return false; }
    char m[18];
    if (mac) macToStr(mac, m); else strcpy(m, "??");
    f.printf("{\"t\":%lu,\"op\":\"%s\",\"target\":\"%s\",\"event\":\"%s\",\"detail\":\"%s\"}\n",
             (unsigned long)millis(), op ? op : "", m,
             event ? event : "", detail ? detail : "");
    f.close();
    return true;
}

const char* RedGate::checkTarget(const char* op, const uint8_t mac[6]) {
    const char* why = nullptr;

    if (!isArmed()) {
        why = "REFUSED_NOT_ARMED";
        audit(op, mac, "gate", why);
        emit("RECUSA: ARM fisico ausente (jumper GPIO17)", 0xFF3232);
    } else if (allowlistCount() == 0) {
        why = "REFUSED_EMPTY_ALLOWLIST";
        audit(op, mac, "gate", why);
        emit("RECUSA: allowlist vazia (/sd/allowlist/bssid.txt)", 0xFF3232);
    } else if (!mac) {
        why = "REFUSED_NO_TARGET";
        audit(op, mac, "gate", why);
        emit("RECUSA: sem alvo (coringa proibido)", 0xFF3232);
    } else if (!isAllowlisted(mac)) {
        why = "REFUSED_NOT_ALLOWLISTED";
        audit(op, mac, "gate", why);
        emit("RECUSA: alvo fora da allowlist", 0xFF3232);
    } else if (!thermalOk()) {
        why = "REFUSED_THERMAL";
        audit(op, mac, "gate", why);
        emit("RECUSA: temperatura alta", 0xFF3232);
    }

    snprintf(s_last_result, sizeof(s_last_result), "%s", why ? why : "OK");
    return why;
}
