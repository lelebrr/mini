#include "drivers/TCA9554.h"

#define TCA9554_REG_INPUT  0x00
#define TCA9554_REG_OUTPUT 0x01
#define TCA9554_REG_CONFIG 0x03

bool TCA9554::begin(TwoWire &w, uint8_t addr) {
    wire = &w;
    _addr = addr;
    _output = 0xFF;
    _input = 0x00;
    _config = 0x00;
    wire->beginTransmission(_addr);
    if (wire->endTransmission() != 0) return false;
    write8(_output);
    wire->beginTransmission(_addr);
    wire->write(TCA9554_REG_CONFIG);
    wire->write(_config);
    return wire->endTransmission() == 0;
}

void TCA9554::pinMode(uint8_t pin, uint8_t mode) {
    if (!wire || pin >= 8) return;
    if (mode == INPUT) _config |= (1u << pin);
    else _config &= ~(1u << pin);
    wire->beginTransmission(_addr);
    wire->write(TCA9554_REG_CONFIG);
    wire->write(_config);
    wire->endTransmission();
}

void TCA9554::digitalWrite(uint8_t pin, uint8_t val) {
    if (!wire || pin >= 8) return;
    if (val) _output |= (1u << pin);
    else _output &= ~(1u << pin);
    wire->beginTransmission(_addr);
    wire->write(TCA9554_REG_OUTPUT);
    wire->write(_output);
    wire->endTransmission();
}

uint8_t TCA9554::digitalRead(uint8_t pin) {
    if (!wire || pin >= 8) return 0;
    uint8_t v = read8();
    return (v >> pin) & 0x01;
}

uint8_t TCA9554::read8() {
    if (!wire) return 0;
    wire->beginTransmission(_addr);
    wire->write(TCA9554_REG_INPUT);
    if (wire->endTransmission() != 0) return _input;
    if (wire->requestFrom(_addr, (uint8_t)1) == 1 && wire->available()) {
        _input = wire->read();
    }
    return _input;
}

void TCA9554::write8(uint8_t val) {
    if (!wire) return;
    _output = val;
    wire->beginTransmission(_addr);
    wire->write(TCA9554_REG_OUTPUT);
    wire->write(_output);
    wire->endTransmission();
}
