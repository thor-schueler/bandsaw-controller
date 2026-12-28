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
    bool uses_register = false;             // for the microsteps, otherwise its pins decide
    bool was_reset = true;                  // GSTAT

    int actual_microsteps() const { return uses_register ? microsteps : 8; }

    /**
     * @brief Forgets everything, like the real driver when its supply is switched off and on
     */
    void lose_power()
    {
        const SimulatedDriver old = *this;
        *this = SimulatedDriver();
        microsteps = 256;
        toff = 3;
        load = old.load;
        spread_pin = old.spread_pin;
        is_disconnected = old.is_disconnected;
    }

    // set by the tests
    uint16_t load = 200;                    // SG_RESULT, 0 to 1023, lower is more load
    bool spread_pin = false;
    bool is_disconnected = false;           // every read fails and every write is lost
};
extern SimulatedDriver driver;

class TMC2209Stepper
{
public:
    TMC2209Stepper(HardwareSerial*, float, uint8_t) {}
    void begin() { write(driver.uses_register, true); }
    void GSTAT(uint8_t) { write(driver.was_reset, false); }
    uint8_t GSTAT() { return static_cast<uint8_t>(read(driver.was_reset)); }
    void toff(uint8_t value) { write(driver.toff, value); }
    void blank_time(uint8_t) {}
    void rms_current(uint16_t ma) { write(driver.current_ma, ma); }
    void microsteps(uint16_t value) { write(driver.microsteps, value); }
    void intpol(bool value) { write(driver.interpolation, value); }
    void en_spreadCycle(bool value) { write(driver.spread_cycle, value); write(driver.uses_register, true); }  // the library writes the whole register
    void pwm_autoscale(bool value) { write(driver.autoscale, value); }
    void TCOOLTHRS(uint32_t value) { write(driver.stall_min_speed, value); }
    void SGTHRS(uint8_t value) { write(driver.stall_threshold, value); }
    void irun(uint8_t value) { write(driver.run_current, value); }
    void ihold(uint8_t value) { write(driver.hold_current, value); }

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
    template<typename T, typename V>
    void write(T& target, V value) { if(!driver.is_disconnected) target = static_cast<T>(value); }

    uint32_t read(uint32_t value)
    {
        CRCerror = driver.is_disconnected;
        return driver.is_disconnected ? 0 : value;
    }
};
