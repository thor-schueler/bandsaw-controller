// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

#pragma once
#include "Arduino.h"

#define SERIAL_8N1 0x800001c

/**
 * @brief A serial port. What the firmware writes to Serial is kept, so that the tests can look at it.
 */
class HardwareSerial
{
public:
    explicit HardwareSerial(int port) : _port(port) {}
    explicit operator bool() const { return true; }
    void begin(unsigned long speed, uint32_t config = SERIAL_8N1, int rx_pin = -1, int tx_pin = -1);
    void end() {}
    void flush() {}
    size_t print(const char* text);
    size_t print(const String& text) { return print(text.c_str()); }
    size_t print(int value) { return print(String(value)); }
    size_t println(const String& text = "") { return print(text) + print("\r\n"); }
    void printf(const char* format, ...);

    // for the tests
    static std::string& output();           // everything written to Serial. A function, as the logger writes before main().
    static unsigned long& speed();

private:
    int _port;
};
extern HardwareSerial Serial;
