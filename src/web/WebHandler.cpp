#include "web/WebHandler.h"
#include "core/ConfigManager.h"
#include "web/WebAssets.h"
#include "core/PwnPower.h"
#include "core/PwnPet.h"
#include "WiFiTools.h"
#include "EvilPortal.h"
#include <SD_MMC.h>
#include <DNSServer.h>
#include <WiFi.h>
#include <Update.h>
#include <ArduinoJson.h>

static AsyncWebServer* server = nullptr;
static DNSServer* dns = nullptr;
static AsyncWebSocket* ws = nullptr;
static bool running = false;
static volatile bool s_pending_reboot = false;
static uint32_t s_reboot_at_ms = 0;
static uint32_t s_last_ws_clean_ms = 0;

// Cached power telemetry updated on main loop thread (avoids I2C race from AsyncTCP)
static float s_cached_vbat = 0.0f;
static int   s_cached_pct  = 0;
static bool  s_cached_chg  = false;
static uint32_t s_last_pwr_cache_ms = 0;

static bool isSafePath(const String& p) {
    if (p.indexOf("..") >= 0) return false;
    if (p == "/config.json" || p == "/portal_creds.json") return false;
    return true;
}

void WebHandler::init() {
    running = false;
    s_pending_reboot = false;
    Serial.println("[WebHandler] Inicializado");
}

void WebHandler::loop() {
    uint32_t now = millis();
    if (s_pending_reboot && (int32_t)(now - s_reboot_at_ms) >= 0) {
        ESP.restart();
    }

    if (now - s_last_pwr_cache_ms >= 1000) {
        s_last_pwr_cache_ms = now;
        s_cached_vbat = PwnPower::pmu_ok ? PwnPower::getBatteryVoltage() : 0.0f;
        s_cached_pct  = PwnPower::pmu_ok ? PwnPower::getBatteryPercent() : 0;
        s_cached_chg  = PwnPower::pmu_ok && PwnPower::isCharging();
    }

    if (dns) dns->processNextRequest();
    if (ws && (now - s_last_ws_clean_ms >= 2000)) {
        s_last_ws_clean_ms = now;
        ws->cleanupClients();
    }

    if (EvilPortal::isActive()) {
        if (running) { stop(); Serial.println("[WebHandler] Pausado (EvilPortal ativo)"); }
        return;
    }
    if (running) return;
    if (WiFi.status() != WL_CONNECTED && WiFi.softAPgetStationNum() == 0) return;

    if (!server) {
        server = new AsyncWebServer(80);
        ws = new AsyncWebSocket("/ws");

        server->on("/", HTTP_GET, [](AsyncWebServerRequest *request) {
            request->send(200, "text/html", index_html);
        });
        server->on("/index.html", HTTP_GET, [](AsyncWebServerRequest *request) {
            request->send(200, "text/html", index_html);
        });
        server->on("/favicon.ico", HTTP_GET, [](AsyncWebServerRequest *request) {
            request->send(204);
        });

        server->on("/api/status", HTTP_GET, [](AsyncWebServerRequest *request) {
            request->send(200, "application/json", getStatusJSON());
        });
        server->on("/api/config", HTTP_GET, [](AsyncWebServerRequest *request) {
            request->send(200, "application/json", getConfigJSON());
        });
        server->on("/api/config", HTTP_POST, [](AsyncWebServerRequest *request) {
            request->send(200, "application/json", "{\"ok\":true}");
        }, nullptr, [](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total) {
            static char cfgBuf[1536];
            static size_t cfgLen = 0;
            if (index == 0) cfgLen = 0;
            size_t room = sizeof(cfgBuf) - 1 - cfgLen;
            size_t n = len < room ? len : room;
            memcpy(cfgBuf + cfgLen, data, n);
            cfgLen += n;
            cfgBuf[cfgLen] = 0;
            if (index + len >= total) updateConfig(cfgBuf);
        });
        server->on("/api/reboot", HTTP_POST, [](AsyncWebServerRequest *request) {
            request->send(200, "application/json", "{\"ok\":true}");
            s_reboot_at_ms = millis() + 350;
            s_pending_reboot = true;
        });

        server->on("/api/files", HTTP_GET, [](AsyncWebServerRequest *request) {
            if (SD_MMC.cardType() == CARD_NONE) {
                request->send(503, "application/json", "[]");
                return;
            }
            String path = "/";
            if (request->hasParam("path")) path = request->getParam("path")->value();
            if (!path.startsWith("/")) path = "/" + path;
            if (path.indexOf("..") >= 0) {
                request->send(403, "application/json", "[]");
                return;
            }
            File dir = SD_MMC.open(path);
            if (!dir || !dir.isDirectory()) {
                request->send(404, "application/json", "[]");
                return;
            }
            JsonDocument doc;
            JsonArray arr = doc.to<JsonArray>();
            for (File f = dir.openNextFile(); f; f = dir.openNextFile()) {
                JsonObject o = arr.add<JsonObject>();
                o["name"] = f.name();
                o["size"] = (uint32_t)f.size();
                o["isDir"] = (bool)f.isDirectory();
                f.close();
            }
            dir.close();
            String out;
            serializeJson(doc, out);
            request->send(200, "application/json", out);
        });
        server->on("/api/download", HTTP_GET, [](AsyncWebServerRequest *request) {
            if (!request->hasParam("file")) { request->send(400, "text/plain", "parametro 'file' ausente"); return; }
            String path = request->getParam("file")->value();
            if (!path.startsWith("/")) path = "/" + path;
            if (!isSafePath(path)) { request->send(403, "text/plain", "acesso negado"); return; }
            if (SD_MMC.cardType() == CARD_NONE || !SD_MMC.exists(path)) {
                request->send(404, "text/plain", "arquivo nao encontrado");
                return;
            }
            String mime = "application/octet-stream";
            if (path.endsWith(".json")) mime = "application/json";
            else if (path.endsWith(".txt") || path.endsWith(".md")) mime = "text/plain";
            request->send(SD_MMC, path, mime, true);
        });

        handleUpload();

        server->on("/update", HTTP_POST,
            [](AsyncWebServerRequest *request) {
                bool ok = !Update.hasError();
                request->send(200, "text/plain", ok ? "OK" : "FAIL");
                if (ok) {
                    s_reboot_at_ms = millis() + 500;
                    s_pending_reboot = true;
                }
            },
            [](AsyncWebServerRequest *request, String filename, size_t index,
               uint8_t *data, size_t len, bool final) {
                if (index == 0 && !Update.begin(UPDATE_SIZE_UNKNOWN)) {
                    Update.printError(Serial);
                }
                if (len && Update.write(data, len) != len) {
                    Update.printError(Serial);
                }
                if (final && !Update.end(true)) {
                    Update.printError(Serial);
                }
            });

        server->addHandler(ws);
        server->onNotFound([](AsyncWebServerRequest *request) {
            if (request->url().startsWith("/api/")) {
                request->send(404, "application/json", "{\"error\":\"not_found\"}");
                return;
            }
            request->send(200, "text/html", index_html);
        });
    }

    server->begin();
    if (WiFi.status() != WL_CONNECTED) {
        dns = new DNSServer();
        dns->start(53, "*", WiFi.softAPIP());
    }
    IPAddress ip = (WiFi.status() == WL_CONNECTED) ? WiFi.localIP() : WiFi.softAPIP();
    running = true;
    Serial.printf("[WebHandler] WebUI ativa: http://%s/\n", ip.toString().c_str());
}

void WebHandler::stop() {
    if (server) {
        server->end();
        delete server; // deletes registered handlers including ws
        server = nullptr;
        ws = nullptr;
    }
    if (dns) { dns->stop(); delete dns; dns = nullptr; }
    running = false;
}

bool WebHandler::isRunning() { return running; }

void WebHandler::restart() {
    stop();
    init();
}

String WebHandler::getStatusJSON() {
    uint32_t up = millis() / 1000UL;
    float vbat = s_cached_vbat;
    int pct = s_cached_pct;
    bool charging = s_cached_chg;
    int wifi_devices = WiFiTools::getAPCount() + WiFiTools::getDeviceCount();

    int hap = PwnPet::stats.happiness;
    const char *mood = "TRISTE";
    if (hap > 80) mood = "FELIZ";
    else if (hap > 50) mood = "CONTENTE";
    else if (hap > 20) mood = "ENTEDIADO";

    float hours = 0;
    if (PwnPower::pmu_ok && !charging && PwnPower::battery_capacity_mah > 0)
        hours = (PwnPower::battery_capacity_mah * pct / 100.0f) / 150.0f;

    JsonDocument doc;
    doc["uptime"] = up;
    doc["heap_free"] = (uint32_t)ESP.getFreeHeap();
    doc["wifi_mac"] = WiFi.macAddress();
    doc["pet_name"] = PwnPet::stats.name;
    doc["pet_mood"] = mood;
    doc["pet_stage"] = (int)PwnPet::stats.stage;
    doc["pet_stage_name"] = PwnPet::getStageName();
    doc["pet_charging"] = charging;
    doc["pet_level"] = PwnPet::stats.level;
    doc["pet_xp"] = PwnPet::stats.xp;
    doc["pet_hunger"] = PwnPet::stats.hunger;
    doc["pet_happiness"] = PwnPet::stats.happiness;
    doc["pet_handshakes"] = PwnPet::stats.total_handshakes;
    doc["wifi_devices"] = wifi_devices;
    doc["pwr_battery"] = pct;
    doc["pwr_voltage"] = vbat;
    doc["pwr_charging"] = charging;
    doc["pwr_vbus"] = PwnPower::last_vbus;
    doc["pwr_hours"] = hours;
    doc["pwr_charge_status"] = charging ? "Carregando" : "Bateria";

    String out;
    serializeJson(doc, out);
    return out;
}

String WebHandler::getConfigJSON() {
    ConfigManager *cfg = ConfigManager::getInstance();
    return cfg->getJSONRedacted().as<String>();
}

bool WebHandler::updateConfig(const char* json) {
    return ConfigManager::getInstance()->updateFromJSON(json);
}

void WebHandler::handleUpload() {
    if (!server) return;
    server->on("/api/upload", HTTP_POST,
        [](AsyncWebServerRequest *request) {
            request->send(200, "application/json", "{\"ok\":true}");
        },
        [](AsyncWebServerRequest *request, String filename, size_t index,
           uint8_t *data, size_t len, bool final) {
            if (SD_MMC.cardType() == CARD_NONE) return;
            static File uploadFile;
            if (index == 0) {
                String path = filename.startsWith("/") ? filename : ("/" + filename);
                if (!isSafePath(path)) return;
                uploadFile = SD_MMC.open(path, FILE_WRITE);
            }
            if (uploadFile && len) {
                uploadFile.write(data, len);
            }
            if (final && uploadFile) {
                uploadFile.close();
            }
        });
}

void WebHandler::sendWebSocket(const char* msg) {
    if (ws && msg) ws->textAll(msg);
}
