// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

// The I2C bus, with only the PCF8575 expander on it. The tests use the real PCF8575 library on top of this.
#pragma once
#include "Arduino.h"

class TwoWire
{
public:
    bool begin(int = SDA, int = SCL) { return true; }
    void beginTransmission(int) {}
    size_t write(uint8_t) { return 1; }
    uint8_t endTransmission() { return 0; }
    uint8_t requestFrom(uint8_t address, uint8_t size);
    int available() const { return _available; }
    int read();

private:
    uint16_t _data = 0;
    int _available = 0;
};
extern TwoWire Wire;
