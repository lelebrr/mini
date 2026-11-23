#include "OnlineCrack.h"
#include "core/ConfigManager.h"
#include <SD_MMC.h>
#include <WiFi.h>
#include <HTTPClient.h>

static bool s_uploading = false;
static bool s_auto_upload = false;
static String s_api_url = "";
static String s_api_key = "";

void OnlineCrack::init() {
    s_uploading = false;
    ConfigManager* cfg = ConfigManager::getInstance();
    s_auto_upload = cfg->getBool("crack_auto_upload", false);
    s_api_url = cfg->getString("crack_url", "");
    s_api_key = cfg->getString("crack_key", "");
    Serial.println("[OnlineCrack] Inicializado");
}

void OnlineCrack::uploadHandshake(const char* path) {
    if (!path || !path[0]) return;
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("[OnlineCrack] Wi-Fi STA desconectado - upload adiado");
        return;
    }
    if (SD_MMC.cardType() == CARD_NONE || !SD_MMC.exists(path)) {
        Serial.printf("[OnlineCrack] Arquivo nao encontrado: %s\n", path);
        return;
    }
    if (s_api_url.length() == 0) {
        Serial.println("[OnlineCrack] URL do servidor nao configurada (crack_url)");
        return;
    }

    s_uploading = true;
    File f = SD_MMC.open(path, FILE_READ);
    if (f) {
        HTTPClient http;
        http.setTimeout(5000);
        if (http.begin(s_api_url)) {
            http.addHeader("Content-Type", "application/vnd.tcpdump.pcap");
            if (s_api_key.length() > 0) {
                http.addHeader("X-API-Key", s_api_key);
            }
            int code = http.sendRequest("POST", &f, f.size());
            Serial.printf("[OnlineCrack] Upload %s -> HTTP %d\n", path, code);
            http.end();
        }
        f.close();
    }
    s_uploading = false;
}

void OnlineCrack::uploadAll() {
    if (WiFi.status() != WL_CONNECTED || SD_MMC.cardType() == CARD_NONE) return;
    File dir = SD_MMC.open("/capturas");
    if (!dir || !dir.isDirectory()) return;
    File entry = dir.openNextFile();
    while (entry) {
        if (!entry.isDirectory()) {
            String name = entry.name();
            if (name.endsWith(".pcap")) {
                String full = name.startsWith("/") ? name : String("/capturas/") + name;
                entry.close();
                uploadHandshake(full.c_str());
                entry = dir.openNextFile();
                continue;
            }
        }
        entry.close();
        entry = dir.openNextFile();
    }
    dir.close();
}

bool OnlineCrack::isUploading() { return s_uploading; }

void OnlineCrack::setCredentials(const char* ssid, const char* pass, const char* key) {
    ConfigManager* cfg = ConfigManager::getInstance();
    if (ssid && ssid[0]) cfg->set("wifi_sta_ssid", String(ssid));
    if (pass) cfg->set("wifi_sta_pass", String(pass));
    if (key) {
        s_api_key = String(key);
        cfg->set("crack_key", s_api_key);
    }
    Serial.printf("[OnlineCrack] Credenciais atualizadas (%s)\n", ssid ? ssid : "");
}

void OnlineCrack::setAutoUpload(bool en) {
    s_auto_upload = en;
    ConfigManager::getInstance()->set("crack_auto_upload", en);
}
