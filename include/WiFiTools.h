#ifndef WIFITOOLS_H
#define WIFITOOLS_H

#include <Arduino.h>
#include <vector>
#include "esp_wifi.h"

struct SniffedDevice {
    uint8_t bssid[6];
    int channel;
    int rssi;
    String ssid;
    uint8_t encryption;
    bool has_eapol;
    unsigned long first_seen;
    unsigned long last_seen;
    int packet_count;
};

struct CapFrame {
    uint8_t* data;
    uint16_t len;
    wifi_promiscuous_pkt_type_t type;
    uint32_t timestamp;
};

struct DevEvent {
    uint8_t mac[6];
    uint8_t type;
    int rssi;
};

class WiFiTools {
public:
    static const int CAP_QUEUE = 64;
    static const int DEV_QUEUE = 32;
    static const int MGMT_QUEUE = 16;
    
    static std::vector<SniffedDevice> nearby_devices;
    static CapFrame cap_queue[CAP_QUEUE];
    static volatile int cap_head;
    static volatile int cap_tail;
    static DevEvent dev_queue[DEV_QUEUE];
    static volatile int dev_head;
    static volatile int dev_tail;
    static volatile uint32_t eapol_count;
    static volatile uint32_t frames_captured;
    static portMUX_TYPE cap_mux;
    static bool sniffing;
    static bool pcap_header_written;
    static String pcap_path;
    static bool channel_hop_enabled;
    static uint8_t current_channel;

    static void beginNewCapture();
    static void startSnifferPassive();
    static void startSnifferActive();
    static void stopSniffer();
    static void flush();

    // Dona do radio: uma operacao RED (WPS/deauth) marca o canal como "segurado"
    // e o hopping fica pausado ate releaseRadio(). balanceado (pode aninhar).
    static void claimRadio();
    static void releaseRadio();
    static bool radioHeld();

    static void pollBeacons();   // drena beacons/probe-resp -> nearby_devices
    static void pollBeaconsChannel(uint8_t channel); // parse beacons on specific channel
    static void persistDevices();
    static int getAPCount();
    static int getDeviceCount();
    static SniffedDevice getAP(int i);
    static bool isSniffing();
    static void enableDeauth(bool en);
    static int getDeauthCount();
    static int getEapolCount();
    static uint32_t getFramesCaptured();
    static bool startChannelHop(uint8_t start_ch, uint8_t end_ch);
    static void stopChannelHop();
    static uint8_t getCurrentChannel();
    static bool channelHopEnabled();
    static void setChannelHopSpeed(uint32_t ms_per_channel);
    static uint8_t scanNetworks(bool hidden = false);
    static String getNetworkSSID(int i);
    static int8_t getNetworkRSSI(int i);
    static uint8_t getNetworkEncryption(int i);
    static bool networkExists(const String& ssid);
    static std::vector<SniffedDevice> getAllDevices();
    static SniffedDevice getDevice(int i);
    static void clearDevices();
    static void saveDevices(const char* path = "/devices.json");
    static bool loadDevices(const char* path = "/devices.json");
};

#endif // WIFITOOLS_H