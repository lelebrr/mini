#include "core/PwnBLE.h"
#include "BleBlue.h"
#include <BLEDevice.h>
#include <BLEScan.h>
#include <BLEAdvertisedDevice.h>

static BLEScan* pScan = nullptr;
static std::vector<String> device_names;
static std::vector<String> device_addrs;
static std::vector<int> device_rssi;
static volatile bool s_async_scanning = false;

class AdvertisedDeviceCallbacks : public BLEAdvertisedDeviceCallbacks {
    void onResult(BLEAdvertisedDevice dev) override {
        PwnBLE::total_seen++;
        uint8_t addr[6];
        BLEAddress ba = dev.getAddress();
        memcpy(addr, ba.getNative(), 6);
        const uint8_t* pl = dev.getPayload();
        size_t pll = dev.getPayloadLength();
        if (pl && pll) {
            BleBlue::onAdv(pl, (uint16_t)pll, addr,
                           (uint8_t)dev.getAddressType(), (int8_t)dev.getRSSI());
        }
    }
};

static AdvertisedDeviceCallbacks s_adv_cb;

static void onAsyncScanDone(BLEScanResults results) {
    int count = results.getCount();
    device_names.clear();
    device_addrs.clear();
    device_rssi.clear();
    for (int i = 0; i < count && i < 50; i++) {
        BLEAdvertisedDevice dev = results.getDevice(i);
        device_names.push_back(dev.getName().c_str());
        device_addrs.push_back(dev.getAddress().toString().c_str());
        device_rssi.push_back(dev.getRSSI());
    }
    PwnBLE::last_count = (int)device_names.size();
    if (pScan) pScan->clearResults();
    s_async_scanning = false;
}

void PwnBLE::init() {
    BLEDevice::init("MiniLele");
    pScan = BLEDevice::getScan();
    pScan->setAdvertisedDeviceCallbacks(&s_adv_cb, false);
    pScan->setActiveScan(true);
    pScan->setInterval(80);
    pScan->setWindow(60);
    last_count = 0;
    total_seen = 0;
    s_async_scanning = false;
    BleBlue::init();
    Serial.println("[PwnBLE] BLE inicializado");
}

void PwnBLE::deinit() {
    s_async_scanning = false;
    pScan = nullptr;
    BLEDevice::deinit();
}

int PwnBLE::scan(int timeout_sec) {
    if (!pScan) PwnBLE::init();
    if (!pScan) return 0;
    if (s_async_scanning) return last_count;

    if (timeout_sec <= 0) timeout_sec = 1;
    s_async_scanning = true;
    // Start non-blocking BLE scan so LVGL animations and touch stay 100% fluid!
    if (!pScan->start(timeout_sec, onAsyncScanDone, false)) {
        s_async_scanning = false;
    }
    return BleBlue::count();
}

int PwnBLE::getDeviceCount() { return (int)device_names.size(); }

String PwnBLE::getDeviceName(int index) {
    if (index >= 0 && index < (int)device_names.size()) return device_names[index];
    return "";
}

String PwnBLE::getDeviceAddress(int index) {
    if (index >= 0 && index < (int)device_addrs.size()) return device_addrs[index];
    return "";
}

int PwnBLE::getDeviceRSSI(int index) {
    if (index >= 0 && index < (int)device_rssi.size()) return device_rssi[index];
    return 0;
}

void PwnBLE::clear() {
    device_names.clear();
    device_addrs.clear();
    device_rssi.clear();
    last_count = 0;
}
