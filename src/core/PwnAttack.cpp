#include "core/PwnAttack.h"
#include "core/ConfigManager.h"
#include "WiFiTools.h"
#include "EvilPortal.h"
#include "Deauth.h"
#include "RedGate.h"
#include <WiFi.h>

// Estado persistido em config (chaves atk_*)
static int     scan_interval_sec = 10;
static uint32_t deauth_delay_ms  = 100;
static String  portal_ssid       = "SENTINEL-LAB";
static int     deauth_count      = 0;
static int     target_idx        = -1;   // alvo corrente (indice no inventario)

bool PwnAttack::deauth_enabled = false;
bool PwnAttack::evilportal_enabled = false;
bool PwnAttack::auto_scan = false;

void PwnAttack::init() {
    stats = {};
    scan_active = false;
    deauth_enabled = false;
    evilportal_enabled = false;
    auto_scan = false;
    deauth_count = 0;
    target_idx = -1;
    scan_interval_sec = 10;
    deauth_delay_ms = 100;
    portal_ssid = "SENTINEL-LAB";

    ConfigManager *cfg = ConfigManager::getInstance();
    if (cfg->has("atk_deauth_delay_ms")) deauth_delay_ms = (uint32_t)cfg->getInt64("atk_deauth_delay_ms", 100);
    if (cfg->has("atk_ble_interval_sec")) scan_interval_sec = (int)cfg->getInt64("atk_ble_interval_sec", 10);
    if (cfg->has("atk_portal_ssid")) portal_ssid = cfg->getString("atk_portal_ssid", "SENTINEL-LAB");
    Deauth::setInterval(deauth_delay_ms);
    Serial.println("[PwnAttack] Modulo de ataques inicializado");
}

void PwnAttack::setDeauthCount(int count) {
    deauth_count = count;
    ConfigManager::getInstance()->set("atk_deauth_count", (int64_t)count);
}

bool PwnAttack::getAutoScan() {
    if (ConfigManager::getInstance()->has("atk_auto_scan"))
        return ConfigManager::getInstance()->getBool("atk_auto_scan");
    return auto_scan;
}

bool PwnAttack::getEvilPortalEnabled() {
    return evilportal_enabled || EvilPortal::isActive();
}

void PwnAttack::setPortalSSID(const char* ssid) {
    if (!ssid || !ssid[0]) return;
    portal_ssid = ssid;
    ConfigManager::getInstance()->set("atk_portal_ssid", ssid);
}

String PwnAttack::getPortalSSID() {
    ConfigManager *cfg = ConfigManager::getInstance();
    if (cfg->has("atk_portal_ssid")) return cfg->getString("atk_portal_ssid", "SENTINEL-LAB");
    return portal_ssid;
}

void PwnAttack::setScanInterval(int seconds) {
    scan_interval_sec = constrain(seconds, 5, 60);
    ConfigManager::getInstance()->set("atk_ble_interval_sec", (int64_t)scan_interval_sec);
}

int PwnAttack::getScanInterval() {
    if (ConfigManager::getInstance()->has("atk_ble_interval_sec"))
        return (int)ConfigManager::getInstance()->getInt64("atk_ble_interval_sec", 10);
    return scan_interval_sec;
}

void PwnAttack::setDeauthDelay(uint32_t ms) {
    deauth_delay_ms = ms;
    ConfigManager::getInstance()->set("atk_deauth_delay_ms", (int64_t)ms);
    Deauth::setInterval(ms);
}

uint32_t PwnAttack::getDeauthDelay() {
    if (ConfigManager::getInstance()->has("atk_deauth_delay_ms"))
        return (uint32_t)ConfigManager::getInstance()->getInt64("atk_deauth_delay_ms", 100);
    return deauth_delay_ms;
}

void PwnAttack::start() {
    if (scan_active) return;
    scan_active = true;
    stats.start_time = millis();
    if (!WiFiTools::isSniffing()) WiFiTools::startSnifferPassive();
    Serial.println("[PwnAttack] Escaneamento iniciado");
}

void PwnAttack::stop() {
    scan_active = false;
    if (Deauth::isActive()) Deauth::stop("PWNATTACK_STOP");
    WiFiTools::stopSniffer();
    EvilPortal::stop();
    evilportal_enabled = false;
    Serial.println("[PwnAttack] Escaneamento parado");
}

void PwnAttack::tick() {
    stats.eapol = WiFiTools::eapol_count;
    stats.handshakes = WiFiTools::eapol_count;
    stats.packets = WiFiTools::frames_captured;
    stats.deauth = Deauth::framesSent();
}

bool PwnAttack::isScanning() {
    return scan_active;
}

int PwnAttack::getHandshakeCount() {
    return stats.handshakes;
}

// ---------------------------------------------------------------------------
// Proximo alvo: delegado ao modulo Deauth (dona da allowlist + gates).
// ---------------------------------------------------------------------------
void PwnAttack::cycleTarget() {
    if (WiFiTools::getAPCount() <= 0) {
        Serial.println("[PwnAttack] sem APs no inventario (rode um scan antes)");
        return;
    }
    Deauth::cycleTarget();
}

int PwnAttack::getDeauthCount() {
    return deauth_count;
}

// ---------------------------------------------------------------------------
// Deauth: RED gated (RedGate: ARM + allowlist + termico + auditoria).
// Janela maxima definida no proprio Deauth (auto-stop).
// ---------------------------------------------------------------------------
void PwnAttack::enableDeauth(bool en) {
    deauth_enabled = en;
    if (!en) {
        Deauth::stop("UI_OFF");
        Serial.println("[PwnAttack] Deauth DESABILITADO");
        return;
    }
    if (!Deauth::startAuto()) {
        deauth_enabled = false;
        return;
    }
    Serial.println("[PwnAttack] Deauth HABILITADO");
}

void PwnAttack::enableEvilPortal(bool en) {
    evilportal_enabled = en;
    if (en) {
        ConfigManager *cfg = ConfigManager::getInstance();
        String ssid = cfg->getString("atk_portal_ssid", "SENTINEL-LAB");
        EvilPortal::setTemplate(cfg->getString("atk_portal_template", "").c_str());
        EvilPortal::begin(ssid.c_str());
        RedGate::audit("PORTAL", nullptr, "start", ssid.c_str());
    } else {
        EvilPortal::stop();
        RedGate::audit("PORTAL", nullptr, "stop", "");
    }
    Serial.printf("[PwnAttack] EvilPortal %s\n", en ? "HABILITADO" : "DESABILITADO");
}

void PwnAttack::setAutoScan(bool en) {
    auto_scan = en;
    ConfigManager::getInstance()->set("atk_auto_scan", en);
}
