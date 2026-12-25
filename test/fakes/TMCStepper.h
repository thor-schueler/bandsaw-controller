// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

// The TMC2209 stepper driver. Keeps what the firmware sets, and reports the load that a test has set.
#pragma once
#include "Arduino.h"

/**
 * @brief What is inside of the driver chip
 */
struct SimulatedDriver
{
    bool spread_cycle = false;
    bool autoscale = false;
    bool interpolation = false;
    uint8_t toff = 0;
    uint8_t stall_threshold = 0;            // SGTHRS
    uint32_t stall_min_speed = 0;           // TCOOLTHRS
    uint16_t current_ma = 0;
    uint16_t microsteps = 0;
    uint8_t run_current = 0;
    uint8_t hold_current = 0;

    // set by the tests
    uint16_t load = 200;                    // SG_RESULT, 0 to 1023, lower is more load
    bool spread_pin = false;
    bool is_disconnected = false;           // every read fails
};
extern SimulatedDriver driver;

class TMC2209Stepper
{
public:
    TMC2209Stepper(HardwareSerial*, float, uint8_t) {}
    void begin() {}
    void toff(uint8_t value) { driver.toff = value; }
    void blank_time(uint8_t) {}
    void rms_current(uint16_t ma) { driver.current_ma = ma; }
    void microsteps(uint16_t value) { driver.microsteps = value; }
    void intpol(bool value) { driver.interpolation = value; }
    void en_spreadCycle(bool value) { driver.spread_cycle = value; }
    void pwm_autoscale(bool value) { driver.autoscale = value; }
    void TCOOLTHRS(uint32_t value) { driver.stall_min_speed = value; }
    void SGTHRS(uint8_t value) { driver.stall_threshold = value; }
    void irun(uint8_t value) { driver.run_current = value; }
    void ihold(uint8_t value) { driver.hold_current = value; }

    bool en_spreadCycle() { return read(driver.spread_cycle); }
    bool spread_en() { return read(driver.spread_pin); }
    bool stealth() { return read(driver.spread_cycle == driver.spread_pin); }
    uint16_t SG_RESULT() { return static_cast<uint16_t>(read(driver.load)); }
    uint32_t IHOLD_IRUN() { return read(driver.run_current << 8 | driver.hold_current); }
    uint32_t TPOWERDOWN() { return read(0); }
    uint32_t GCONF() { return read(driver.spread_cycle << 2); }
    uint32_t DRV_STATUS() { return read(0); }
    bool CRCerror = false;

private:
    uint32_t read(uint32_t value)
    {
        CRCerror = driver.is_disconnected;
        return driver.is_disconnected ? 0 : value;
    }
};
