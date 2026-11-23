#include "drivers/TouchFT3168.h"

#define FT3168_REG_MODE   0x00
#define FT3168_REG_TOUCH  0x02
#define CST820_ADDR       0x15
#define CST820_REG_TOUCH  0x02

bool TouchFT3168::begin(TwoWire &w, uint8_t addr, int irq_pin) {
    wire = &w;
    _addr = addr;
    _irq_pin = irq_pin;
    _is_cst820 = false;

    if (_irq_pin >= 0) {
        pinMode(_irq_pin, INPUT_PULLUP);
    }

    // Try V1 FT3168 (0x38)
    wire->beginTransmission(_addr);
    if (wire->endTransmission() == 0) {
        wire->beginTransmission(_addr);
        wire->write(FT3168_REG_MODE);
        wire->write(0x00);
        wire->endTransmission();
        return true;
    }

    // Fallback: try V2 CST820 (0x15)
    wire->beginTransmission(CST820_ADDR);
    if (wire->endTransmission() == 0) {
        _addr = CST820_ADDR;
        _is_cst820 = true;
        // Disable auto-sleep on CST820 for responsive touch
        wire->beginTransmission(_addr);
        wire->write(0xFE);
        wire->write(0xFF);
        wire->endTransmission();
        Serial.println("[Touch] CST820 (V2) detectado @0x15");
        return true;
    }

    return false;
}

TouchFT3168::Point TouchFT3168::read() {
    Point p;
    if (!wire) return p;

    wire->beginTransmission(_addr);
    wire->write(_is_cst820 ? CST820_REG_TOUCH : FT3168_REG_TOUCH);
    if (wire->endTransmission() != 0) return p;

    if (wire->requestFrom(_addr, (uint8_t)5) >= 5 && wire->available() >= 5) {
        uint8_t d[5];
        for (int i = 0; i < 5; i++) d[i] = wire->read();

        uint8_t points = d[0] & 0x0F;
        if (_is_cst820) {
            p.touched = (points > 0);
        } else {
            uint8_t event = (d[1] >> 6) & 0x03; // 0=down, 1=up, 2=contact
            p.touched = (points > 0) && (event != 0x01);
        }
        p.x = ((uint16_t)(d[1] & 0x0F) << 8) | d[2];
        p.y = ((uint16_t)(d[3] & 0x0F) << 8) | d[4];
    }
    return p;
}

bool TouchFT3168::isTouched() {
    if (!wire) return false;
    wire->beginTransmission(_addr);
    wire->write(_is_cst820 ? CST820_REG_TOUCH : FT3168_REG_TOUCH);
    if (wire->endTransmission() != 0) return false;
    if (wire->requestFrom(_addr, (uint8_t)1) >= 1 && wire->available()) {
        return (wire->read() & 0x0F) > 0;
    }
    return false;
}

uint8_t TouchFT3168::getGesture() {
    if (!wire) return 0;
    wire->beginTransmission(_addr);
    wire->write(0x01);
    if (wire->endTransmission() != 0) return 0;
    if (wire->requestFrom(_addr, (uint8_t)1) >= 1 && wire->available()) {
        return wire->read();
    }
    return 0;
}
