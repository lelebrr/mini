#include "drivers/PwnRTC.h"
#include <WiFi.h>
#include <time.h>
#include <sys/time.h>

static uint8_t bcd2dec(uint8_t v) { return (uint8_t)(((v >> 4) * 10) + (v & 0x0F)); }
static uint8_t dec2bcd(uint8_t v) { return (uint8_t)(((v / 10) << 4) | (v % 10)); }

void PwnRTC::init() {
    ok = false;
    Wire.beginTransmission(PCF85063_ADDR);
    if (Wire.endTransmission() == 0) {
        ok = true;
        Serial.println("[PwnRTC] PCF85063 detectado");
        // Ensure oscillator is running (clear STOP bit 5 in Control_1 reg 0x00)
        uint8_t ctrl[2] = {0};
        readRegisters(ctrl, 2);
        if (ctrl[0] & 0x20) {
            writeRegister(0x00, ctrl[0] & ~0x20);
        }
        if (syncFromHardware()) {
            Serial.printf("[PwnRTC] Relogio sincronizado do PCF85063: %s %s\n",
                          getDateString().c_str(), getTimeString().c_str());
        } else {
            // Seed a sensible default if RTC battery was never set
            setDateTime(2026, 11, 23, 12, 0, 0);
        }
    } else {
        Serial.println("[PwnRTC] PCF85063 nao encontrado");
    }
}

bool PwnRTC::syncFromHardware() {
    if (!ok) return false;
    Wire.beginTransmission(PCF85063_ADDR);
    Wire.write(0x04);
    if (Wire.endTransmission() != 0) return false;

    uint8_t raw[7] = {0};
    if (Wire.requestFrom(PCF85063_ADDR, (uint8_t)7) < 7) return false;
    for (int i = 0; i < 7 && Wire.available(); i++) raw[i] = Wire.read();

    // Bit 7 of seconds is OS (Oscillator Stop) flag -> invalid time if set
    if (raw[0] & 0x80) return false;

    int sec  = bcd2dec(raw[0] & 0x7F);
    int min  = bcd2dec(raw[1] & 0x7F);
    int hour = bcd2dec(raw[2] & 0x3F);
    int day  = bcd2dec(raw[3] & 0x3F);
    int mon  = bcd2dec(raw[5] & 0x1F);
    int year = 2000 + bcd2dec(raw[6]);

    if (year < 2024 || year > 2099 || mon < 1 || mon > 12 || day < 1 || day > 31 ||
        hour > 23 || min > 59 || sec > 59) {
        return false;
    }

    struct tm t = {};
    t.tm_year = year - 1900;
    t.tm_mon  = mon - 1;
    t.tm_mday = day;
    t.tm_hour = hour;
    t.tm_min  = min;
    t.tm_sec  = sec;
    time_t epoch = mktime(&t);
    if (epoch <= 0) return false;

    struct timeval tv = { .tv_sec = epoch, .tv_usec = 0 };
    settimeofday(&tv, nullptr);
    return true;
}

bool PwnRTC::syncNTP(const char* server, int tz) {
    if (WiFi.status() != WL_CONNECTED) return false;
    const char* srv = (server && server[0]) ? server : "pool.ntp.org";
    configTime(tz * 3600, 0, srv);
    Serial.printf("[PwnRTC] NTP sync: %s (tz=%d)\n", srv, tz);

    // Wait briefly (non-excessive, max 1.5s) for NTP response and persist to PCF85063
    struct tm t = {};
    if (getLocalTime(&t, 1500)) {
        if (ok) {
            setDateTime(t.tm_year + 1900, t.tm_mon + 1, t.tm_mday,
                        t.tm_hour, t.tm_min, t.tm_sec);
        }
        return true;
    }
    return false;
}

String PwnRTC::getTimeString() {
    time_t now = time(nullptr);
    struct tm t = {};
    localtime_r(&now, &t);
    char buf[16];
    snprintf(buf, sizeof(buf), "%02d:%02d:%02d", t.tm_hour, t.tm_min, t.tm_sec);
    return String(buf);
}

String PwnRTC::getShortTimeString() {
    time_t now = time(nullptr);
    struct tm t = {};
    localtime_r(&now, &t);
    char buf[8];
    snprintf(buf, sizeof(buf), "%02d:%02d", t.tm_hour, t.tm_min);
    return String(buf);
}

String PwnRTC::getDateString() {
    static const char* kDays[7] = {"DOM", "SEG", "TER", "QUA", "QUI", "SEX", "SAB"};
    static const char* kMons[12] = {"JAN", "FEV", "MAR", "ABR", "MAI", "JUN",
                                    "JUL", "AGO", "SET", "OUT", "NOV", "DEZ"};
    time_t now = time(nullptr);
    struct tm t = {};
    localtime_r(&now, &t);
    int wday = (t.tm_wday >= 0 && t.tm_wday < 7) ? t.tm_wday : 0;
    int mon  = (t.tm_mon >= 0 && t.tm_mon < 12) ? t.tm_mon : 0;
    char buf[24];
    snprintf(buf, sizeof(buf), "%s %02d %s %04d", kDays[wday], t.tm_mday, kMons[mon], t.tm_year + 1900);
    return String(buf);
}

void PwnRTC::setDateTime(int y, int m, int d, int h, int min, int s) {
    if (y < 2000) y = 2000;
    if (y > 2099) y = 2099;
    m = constrain(m, 1, 12);
    d = constrain(d, 1, 31);
    h = constrain(h, 0, 23);
    min = constrain(min, 0, 59);
    s = constrain(s, 0, 59);

    // Update ESP32 system clock first so mktime calculates tm_wday
    struct tm t = {};
    t.tm_year = y - 1900;
    t.tm_mon  = m - 1;
    t.tm_mday = d;
    t.tm_hour = h;
    t.tm_min  = min;
    t.tm_sec  = s;
    time_t epoch = mktime(&t);
    if (epoch > 0) {
        struct timeval tv = { .tv_sec = epoch, .tv_usec = 0 };
        settimeofday(&tv, nullptr);
        localtime_r(&epoch, &t);
    }

    if (!ok) return;
    Wire.beginTransmission(PCF85063_ADDR);
    Wire.write(0x04);
    Wire.write(dec2bcd((uint8_t)s) & 0x7F); // clears OS bit
    Wire.write(dec2bcd((uint8_t)min));
    Wire.write(dec2bcd((uint8_t)h));
    Wire.write(dec2bcd((uint8_t)d));
    Wire.write((uint8_t)(t.tm_wday & 0x07));
    Wire.write(dec2bcd((uint8_t)m));
    Wire.write(dec2bcd((uint8_t)(y - 2000)));
    Wire.endTransmission();
}

unsigned long PwnRTC::getEpoch() {
    return (unsigned long)time(nullptr);
}

String PwnRTC::formatTimestamp() {
    time_t now = time(nullptr);
    struct tm t = {};
    localtime_r(&now, &t);
    char buf[24];
    snprintf(buf, sizeof(buf), "%04d%02d%02d-%02d%02d%02d",
             t.tm_year + 1900, t.tm_mon + 1, t.tm_mday,
             t.tm_hour, t.tm_min, t.tm_sec);
    return String(buf);
}

void PwnRTC::readRegisters(uint8_t* data, uint8_t len) {
    if (!ok || !data || len == 0) return;
    Wire.beginTransmission(PCF85063_ADDR);
    Wire.write(0x00);
    if (Wire.endTransmission() != 0) return;
    Wire.requestFrom(PCF85063_ADDR, len);
    for (uint8_t i = 0; i < len && Wire.available(); i++) data[i] = Wire.read();
}

void PwnRTC::writeRegister(uint8_t reg, uint8_t val) {
    if (!ok) return;
    Wire.beginTransmission(PCF85063_ADDR);
    Wire.write(reg);
    Wire.write(val);
    Wire.endTransmission();
}
