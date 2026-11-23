#include "WiFiTools.h"
#include "WpsBlue.h"
#include "EspNowScan.h"
#include "Deauth.h"
#include "core/ConfigManager.h"
#include <SD_MMC.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <ArduinoJson.h>

// Fila de frames de gerenciamento (beacon/probe-resp) p/ inventário Wi-Fi.
// O callback promíscuo roda na task do WiFi: apenas enfileira (barato).
// O parse (SSID/IEs/privacidade) ocorre em pollBeacons(), na task do loop.
#define MGMT_QUEUE 16
struct MgmtFrame {
    uint16_t len;
    int8_t   rssi;
    uint8_t  channel;
    uint8_t  data[160];
};
static MgmtFrame mgmt_queue[MGMT_QUEUE];
static volatile int mgmt_head = 0, mgmt_tail = 0;

// Hopping de canais: FEITO AQUI (task do loop) — uma unica task manda no canal.
// Claim/release deixam uma operacao RED (WPS RED, deauth) dona do radio sem que
// o hopper roube o canal dela.
static uint32_t s_hop_ms    = 400;   // ms por canal (passivo). Active usa 200.
static uint32_t s_last_hop  = 0;
static uint8_t  s_hop_lo    = 1;
static uint8_t  s_hop_hi    = 13;
static int      s_radio_hold = 0;

void WiFiTools::claimRadio()    { s_radio_hold++; }
void WiFiTools::releaseRadio()  { if (s_radio_hold > 0) s_radio_hold--; }
bool WiFiTools::radioHeld()     { return s_radio_hold > 0; }

static void wifi_promisc_cb(void* buf, wifi_promiscuous_pkt_type_t type) {
    if (!WiFiTools::sniffing) return;
    wifi_promiscuous_pkt_t* pkt = (wifi_promiscuous_pkt_t*)buf;
    // WPS BLUE: alimenta o parser de IE WPS com quadros de gerenciamento
    // (beacon/probe-resp). Apenas enfileira; o parse ocorre em WpsBlue::poll().
    if (type == WIFI_PKT_MGMT) {
        WpsBlue::onFrame(pkt->payload, pkt->rx_ctrl.sig_len,
                         (int8_t)pkt->rx_ctrl.rssi, (uint8_t)pkt->rx_ctrl.channel);
        EspNowScan::onFrame(pkt->payload, pkt->rx_ctrl.sig_len,
                            (int8_t)pkt->rx_ctrl.rssi, (uint8_t)pkt->rx_ctrl.channel);
        // Inventario Wi-Fi: enfileira mgmt p/ parse de beacons em pollBeacons()
        // (o callback roda na task do WiFi: NÃO tocar no vector aqui).
        int mnext = (mgmt_head + 1) % MGMT_QUEUE;
        if (mnext != mgmt_tail) {
            MgmtFrame &mf = mgmt_queue[mgmt_head];
            int mlen = pkt->rx_ctrl.sig_len;
            if (mlen > (int)sizeof(mf.data)) mlen = sizeof(mf.data);
            memcpy(mf.data, pkt->payload, mlen);
            mf.len = (uint16_t)mlen;
            mf.rssi = (int8_t)pkt->rx_ctrl.rssi;
            mf.channel = (uint8_t)pkt->rx_ctrl.channel;
            mgmt_head = mnext;
        }
    }
    // Detect 802.1X EAPOL (LLC SNAP 0xAA 0xAA 0x03 0x00 0x00 0x00 0x88 0x8E) in Data frames
    bool is_eapol = false;
    int plen = pkt->rx_ctrl.sig_len;
    if (type == WIFI_PKT_DATA && plen >= 34) {
        const uint8_t* p = pkt->payload;
        for (int off = 24; off <= 32 && off + 8 <= plen; off += 2) {
            if (p[off] == 0xAA && p[off+1] == 0xAA && p[off+2] == 0x03 &&
                p[off+6] == 0x88 && p[off+7] == 0x8E) {
                is_eapol = true;
                break;
            }
        }
    }

    WiFiTools::frames_captured = WiFiTools::frames_captured + 1;
    if (is_eapol) {
        WiFiTools::eapol_count = WiFiTools::eapol_count + 1;
    }

    // Only enqueue EAPOL and management frames for PCAP persistence (avoids heap thrashing)
    if (!is_eapol && type != WIFI_PKT_MGMT) return;

    int next = (WiFiTools::cap_head + 1) % WiFiTools::CAP_QUEUE;
    if (next == WiFiTools::cap_tail) return;

    int len = plen;
    if (len > 256) len = 256;
    WiFiTools::cap_queue[WiFiTools::cap_head].data = (uint8_t*)malloc(len);
    if (!WiFiTools::cap_queue[WiFiTools::cap_head].data) return;
    memcpy(WiFiTools::cap_queue[WiFiTools::cap_head].data, pkt->payload, len);
    WiFiTools::cap_queue[WiFiTools::cap_head].len = len;
    WiFiTools::cap_queue[WiFiTools::cap_head].type = is_eapol ? WIFI_PKT_DATA : type;
    WiFiTools::cap_queue[WiFiTools::cap_head].timestamp = millis();
    WiFiTools::cap_head = next;
}

static void freeCapQueue() {
    while (WiFiTools::cap_tail != WiFiTools::cap_head) {
        if (WiFiTools::cap_queue[WiFiTools::cap_tail].data) {
            free(WiFiTools::cap_queue[WiFiTools::cap_tail].data);
            WiFiTools::cap_queue[WiFiTools::cap_tail].data = nullptr;
        }
        WiFiTools::cap_tail = (WiFiTools::cap_tail + 1) % WiFiTools::CAP_QUEUE;
    }
    WiFiTools::cap_head = 0;
    WiFiTools::cap_tail = 0;
}

void WiFiTools::beginNewCapture() {
    nearby_devices.clear();
    freeCapQueue();
    frames_captured = 0;
    eapol_count = 0;
    pcap_header_written = false;
    pcap_path = String("/capturas/cap_") + String((unsigned long)(millis() / 1000)) + ".pcap";
    current_channel = 1;
    channel_hop_enabled = false;
    Serial.printf("[WiFiTools] Nova captura iniciada (%s)\n", pcap_path.c_str());
}

void WiFiTools::startSnifferPassive() {
    if (sniffing) return;
    sniffing = true;
    WiFi.mode(WIFI_STA);
    esp_wifi_set_promiscuous(true);
    esp_wifi_set_promiscuous_rx_cb(&wifi_promisc_cb);
    esp_wifi_set_channel(1, WIFI_SECOND_CHAN_NONE);
    channel_hop_enabled = true;
    current_channel = 1;
    s_hop_ms = 400;
    s_hop_lo = 1; s_hop_hi = 13;
    s_last_hop = millis();
    Serial.println("[WiFiTools] Sniffer passivo iniciado (hopping 1..13)");
}

void WiFiTools::startSnifferActive() {
    if (sniffing) return;
    sniffing = true;
    WiFi.mode(WIFI_AP_STA);
    esp_wifi_set_promiscuous(true);
    esp_wifi_set_promiscuous_rx_cb(&wifi_promisc_cb);
    esp_wifi_set_channel(1, WIFI_SECOND_CHAN_NONE);
    // Hopping rapido, mas ainda na task do loop (nenhuma task extra disputa canal).
    channel_hop_enabled = true;
    current_channel = 1;
    s_hop_ms = 200;
    s_hop_lo = 1; s_hop_hi = 13;
    s_last_hop = millis();
    Serial.println("[WiFiTools] Sniffer ativo com hopping de canal (200 ms/ch)");
}

void WiFiTools::stopSniffer() {
    sniffing = false;
    esp_wifi_set_promiscuous(false);
    esp_wifi_set_promiscuous_rx_cb(nullptr);
    channel_hop_enabled = false;
    Serial.println("[WiFiTools] Sniffer parado");
}

void WiFiTools::flush() {
    pollBeacons();   // primeiro converte mgmt pendentes em dispositivos

    // Hopping de canais (unica fonte de troca de canal). Pausa quando uma
    // operacao RED segurou o radio (claimRadio) ou quando o hop esta desligado.
    if (sniffing && channel_hop_enabled && s_radio_hold == 0 &&
        millis() - s_last_hop >= s_hop_ms) {
        s_last_hop = millis();
        current_channel++;
        if (current_channel > s_hop_hi || current_channel < s_hop_lo)
            current_channel = s_hop_lo;
        esp_wifi_set_channel(current_channel, WIFI_SECOND_CHAN_NONE);
    }

    while (cap_tail != cap_head) {
        CapFrame &cp = cap_queue[cap_tail];
        if (cp.data) {
            if (cp.type == WIFI_PKT_DATA && SD_MMC.cardType() != CARD_NONE) {
                if (pcap_path.length() == 0) {
                    pcap_path = String("/capturas/cap_") + String((unsigned long)(millis() / 1000)) + ".pcap";
                }
                if (!SD_MMC.exists("/capturas")) SD_MMC.mkdir("/capturas");
                File pf = SD_MMC.open(pcap_path.c_str(), pcap_header_written ? FILE_APPEND : FILE_WRITE);
                if (pf) {
                    if (!pcap_header_written) {
                        uint32_t ghdr[6] = {0xA1B2C3D4, 0x00040002, 0, 0, 65535, 105};
                        pf.write((const uint8_t*)ghdr, sizeof(ghdr));
                        pcap_header_written = true;
                    }
                    uint32_t phdr[4] = {
                        cp.timestamp / 1000,
                        (cp.timestamp % 1000) * 1000,
                        (uint32_t)cp.len,
                        (uint32_t)cp.len
                    };
                    pf.write((const uint8_t*)phdr, sizeof(phdr));
                    pf.write(cp.data, cp.len);
                    pf.close();
                }
            }
            free(cp.data);
            cp.data = nullptr;
        }
        cap_tail = (cap_tail + 1) % CAP_QUEUE;
    }
}

// ---------------------------------------------------------------------------
// Inventario Wi-Fi: parse de beacon/probe-resp enfileirados pelo callback.
// Layout 802.11 mgmt: FC(2) dur(2) addr1(6) addr2(6) addr3(6) seq(2) = 24,
// depois timestamp(8) interval(2) capability(2) -> IEs a partir do offset 36.
// IEs: SSID = tag 0, DS Parameter Set (canal) = tag 3.
// ---------------------------------------------------------------------------
static void wifiUpsertDevice(const uint8_t bssid[6], const String& ssid,
                             int8_t rssi, uint8_t ch, bool privacy) {
    for (size_t i = 0; i < WiFiTools::nearby_devices.size(); i++) {
        SniffedDevice &d = WiFiTools::nearby_devices[i];
        if (memcmp(d.bssid, bssid, 6) == 0) {
            d.rssi = rssi;
            d.channel = ch;
            d.encryption = privacy ? 1 : 0;
            d.last_seen = millis();
            d.packet_count++;
            if (ssid.length() > 0) d.ssid = ssid;
            return;
        }
    }
    if ((int)WiFiTools::nearby_devices.size() >= 64) return;  // limite do inventário
    SniffedDevice d = {};
    memcpy(d.bssid, bssid, 6);
    d.ssid = ssid;
    d.rssi = rssi;
    d.channel = ch;
    d.encryption = privacy ? 1 : 0;   // 0 = aberta, 1 = protegida (privacy bit)
    d.has_eapol = false;
    d.first_seen = d.last_seen = millis();
    d.packet_count = 1;
    WiFiTools::nearby_devices.push_back(d);
}

void WiFiTools::pollBeacons() {
    while (mgmt_tail != mgmt_head) {
        MgmtFrame &mf = mgmt_queue[mgmt_tail];
        mgmt_tail = (mgmt_tail + 1) % MGMT_QUEUE;
        const uint8_t *p = mf.data;
        if (mf.len < 36) continue;
        uint8_t ftype = (p[0] >> 2) & 0x3;
        uint8_t subtype = (p[0] >> 4) & 0xF;
        if (ftype != 0 || (subtype != 8 && subtype != 5)) continue;  // beacon | probe-resp
        const uint8_t *bssid = p + 10;                 // addr2 = transmissor (BSSID AP)
        bool privacy = (p[34] & 0x10) != 0;            // capability bit "privacy"
        String ssid;
        uint8_t ch = mf.channel;
        int pos = 36;
        while (pos + 2 <= (int)mf.len) {
            uint8_t tag = p[pos];
            uint8_t tlen = p[pos + 1];
            if (pos + 2 + tlen > (int)mf.len) break;
            if (tag == 0 && tlen <= 32) {
                for (int i = 0; i < tlen; i++) {
                    char c = (char)p[pos + 2 + i];
                    ssid += (c >= 32 && c < 127) ? c : '.';
                }
            } else if (tag == 3 && tlen == 1) {
                ch = p[pos + 2];
            }
            pos += 2 + tlen;
        }
        wifiUpsertDevice(bssid, ssid, mf.rssi, ch, privacy);
    }
}

void WiFiTools::pollBeaconsChannel(uint8_t channel) {
    // Parse beacons capturados no canal específico
    while (mgmt_tail != mgmt_head) {
        MgmtFrame &mf = mgmt_queue[mgmt_tail];
        mgmt_tail = (mgmt_tail + 1) % MGMT_QUEUE;
        if (mf.channel != channel) continue;  // só processa o canal atual
        const uint8_t *p = mf.data;
        if (mf.len < 36) continue;
        uint8_t ftype = (p[0] >> 2) & 0x3;
        uint8_t subtype = (p[0] >> 4) & 0xF;
        if (ftype != 0 || (subtype != 8 && subtype != 5)) continue;
        const uint8_t *bssid = p + 10;
        bool privacy = (p[34] & 0x10) != 0;
        String ssid;
        int pos = 36;
        while (pos + 2 <= (int)mf.len) {
            uint8_t tag = p[pos];
            uint8_t tlen = p[pos + 1];
            if (pos + 2 + tlen > (int)mf.len) break;
            if (tag == 0 && tlen <= 32) {
                for (int i = 0; i < tlen; i++) {
                    char c = (char)p[pos + 2 + i];
                    ssid += (c >= 32 && c < 127) ? c : '.';
                }
            }
            pos += 2 + tlen;
        }
        wifiUpsertDevice(bssid, ssid, mf.rssi, channel, privacy);
        break;  // apenas um quadro por chamada
    }
}

int WiFiTools::getAPCount() { return nearby_devices.size(); }
int WiFiTools::getDeviceCount() { return nearby_devices.size(); }
SniffedDevice WiFiTools::getAP(int i) {
    if (i >= 0 && i < (int)nearby_devices.size()) return nearby_devices[i];
    return {};
}
bool WiFiTools::isSniffing() { return sniffing; }

void WiFiTools::enableDeauth(bool en) {
    // Deauth real e RED/gated: ver modulo Deauth (ARM + allowlist + janela).
    Serial.printf("[WiFiTools] Deauth %s (via Deauth module)\n", en ? "ON" : "OFF");
    Deauth::setEnabled(en);
}

int WiFiTools::getDeauthCount() { return Deauth::framesSent(); }

int WiFiTools::getEapolCount() { return (int)eapol_count; }

uint32_t WiFiTools::getFramesCaptured() { return frames_captured; }

bool WiFiTools::startChannelHop(uint8_t start_ch, uint8_t end_ch) {
    if (start_ch < 1 || start_ch > 13 || end_ch < 1 || end_ch > 13) return false;
    if (start_ch > end_ch) return false;
    channel_hop_enabled = true;
    s_hop_lo = start_ch;
    s_hop_hi = end_ch;
    current_channel = start_ch;
    s_last_hop = millis();
    esp_wifi_set_channel(start_ch, WIFI_SECOND_CHAN_NONE);
    return true;
}

void WiFiTools::stopChannelHop() {
    channel_hop_enabled = false;
}

uint8_t WiFiTools::getCurrentChannel() { return current_channel; }

bool WiFiTools::channelHopEnabled() { return channel_hop_enabled; }

void WiFiTools::setChannelHopSpeed(uint32_t ms_per_channel) {
    if (ms_per_channel < 50) ms_per_channel = 50;
    if (ms_per_channel > 5000) ms_per_channel = 5000;
    s_hop_ms = ms_per_channel;
}

uint8_t WiFiTools::scanNetworks(bool hidden) {
    // Escaneia redes Wi-Fi visíveis usando WiFi.scanNetworks()
    (void)hidden;
    int n = WiFi.scanNetworks();
    if (n <= 0) return 0;
    // Limpa dispositivos anteriores
    nearby_devices.clear();
    for (int i = 0; i < n; i++) {
        SniffedDevice d;
        memcpy(d.bssid, WiFi.BSSID(i), 6);
        d.ssid = WiFi.SSID(i);
        d.rssi = WiFi.RSSI(i);
        d.channel = WiFi.channel(i);
        d.encryption = WiFi.encryptionType(i);
        d.has_eapol = false;
        d.first_seen = d.last_seen = millis();
        d.packet_count = 1;
        nearby_devices.push_back(d);
    }
    return (uint8_t)(n > 255 ? 255 : n);
}

String WiFiTools::getNetworkSSID(int i) {
    if (i >= 0 && i < (int)nearby_devices.size()) return nearby_devices[i].ssid;
    return "";
}

int8_t WiFiTools::getNetworkRSSI(int i) {
    if (i >= 0 && i < (int)nearby_devices.size()) return nearby_devices[i].rssi;
    return 0;
}

uint8_t WiFiTools::getNetworkEncryption(int i) {
    if (i >= 0 && i < (int)nearby_devices.size()) return nearby_devices[i].encryption;
    return 0;
}

bool WiFiTools::networkExists(const String& ssid) {
    for (size_t i = 0; i < nearby_devices.size(); i++) {
        if (nearby_devices[i].ssid.equals(ssid)) return true;
    }
    return false;
}

std::vector<SniffedDevice> WiFiTools::getAllDevices() { return nearby_devices; }

SniffedDevice WiFiTools::getDevice(int i) {
    if (i >= 0 && i < (int)nearby_devices.size()) return nearby_devices[i];
    return {};
}

void WiFiTools::persistDevices() {
    if (!SD_MMC.begin("/sd", true)) return;
    File f = SD_MMC.open("/devices.json", FILE_WRITE);
    if (!f) return;
    f.print("{\"devices\":[");
    for (size_t i = 0; i < nearby_devices.size(); i++) {
        if (i > 0) f.print(",");
        char buf[160];
        snprintf(buf, sizeof(buf),
                 "{\"ssid\":\"%s\",\"rssi\":%d,\"channel\":%d,\"bssid\":\"%02X:%02X:%02X:%02X:%02X:%02X\"}",
                 nearby_devices[i].ssid.c_str(), nearby_devices[i].rssi,
                 nearby_devices[i].channel,
                 nearby_devices[i].bssid[0], nearby_devices[i].bssid[1],
                 nearby_devices[i].bssid[2], nearby_devices[i].bssid[3],
                 nearby_devices[i].bssid[4], nearby_devices[i].bssid[5]);
        f.print(buf);
    }
    f.print("]}");
    f.close();
}

void WiFiTools::clearDevices() {
    nearby_devices.clear();
    freeCapQueue();
}

void WiFiTools::saveDevices(const char* path) {
    if (SD_MMC.cardType() == CARD_NONE || !path) return;
    File f = SD_MMC.open(path, FILE_WRITE);
    if (!f) return;
    f.print("{\"devices\":[");
    for (size_t i = 0; i < nearby_devices.size(); i++) {
        if (i > 0) f.print(",");
        char buf[128];
        snprintf(buf, sizeof(buf), "{\"ssid\":\"%s\",\"rssi\":%d,\"channel\":%d}",
                 nearby_devices[i].ssid.c_str(), nearby_devices[i].rssi, nearby_devices[i].channel);
        f.print(buf);
    }
    f.print("]}");
    f.close();
}

bool WiFiTools::loadDevices(const char* path) {
    if (SD_MMC.cardType() == CARD_NONE || !path) return false;
    File f = SD_MMC.open(path, FILE_READ);
    if (!f) return false;
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, f);
    f.close();
    if (err || !doc["devices"].is<JsonArray>()) return false;
    nearby_devices.clear();
    for (JsonObject o : doc["devices"].as<JsonArray>()) {
        SniffedDevice d = {};
        d.ssid = o["ssid"] | "";
        d.rssi = o["rssi"] | -80;
        d.channel = o["channel"] | 1;
        d.last_seen = millis();
        nearby_devices.push_back(d);
    }
    return true;
}