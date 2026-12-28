// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

#pragma once
#include <doctest.h>
#include <string>
#include <vector>
#include "simulator.h"

enum class Mode { Off, Auto, On };          // the switches for air and coolant
enum class Light { Off, Cold, Warm };
enum class Tab { On, Off, Waiting };        // the colored end of a button on the main screen
enum class Button { Start, Feed, Home, Coolant, Air, Light };

/**
 * @brief A bandsaw with the controller installed. Creating it switches on the controller and runs setup() from main.cpp.
 * @details The tests use the switches, the handwheel and the touch screen like an operator would, and look at the
 * outputs, the carriage, the display and the log. They do not know about anything inside of the firmware.
 *
 * Every test with a saw also fails if one of these ever happens:
 *  - the carriage keeps running into one of its end stops
 *  - the blade, the feed motor, air or coolant are on 200 ms after the emergency stop was pressed, or start after that
 *  - the blade is on 200 ms after the carriage has reached the feed limit
 */
class Saw
{
public:
    /**
     * @brief How everything is set when the controller is switched on
     */
    struct Settings
    {
        double position = 10000;            // of the carriage in steps, 0 is home. 800 steps are 1 mm.
        bool emergency_stop = false;
        Mode air = Mode::Off;
        Mode coolant = Mode::Off;
        Light light = Light::Off;
    };
    static constexpr double TRAVEL = 20000; // where the feed limit is

    Saw() : Saw(Settings()) {}
    explicit Saw(const Settings& settings);
    ~Saw();
    Saw(const Saw&) = delete;
    Saw& operator=(const Saw&) = delete;

    void run_ms(uint64_t ms) { sim.run_ms(ms); }

    /**
     * @brief Lets time pass until something is true
     * @return false if it was not after this time
     */
    bool run_until(const std::function<bool()>& condition, uint64_t max_ms = 60000);

    // the controls
    void press(Button button, int ms = 100);            // Start, Feed or Home
    void set_emergency_stop(bool active);
    void set_air(Mode mode);
    void set_coolant(Mode mode);
    void set_light(Light light);
    void hold_home_switch(bool closed);                 // by hand, wherever the carriage is
    void hold_feed_switch(bool closed);
    void turn_wheel(int clicks, int ms_per_click = 100);    // positive is towards the blade
    void tap(int x, int y, int ms = 100);
    void tap(Button button, int ms = 100);
    void tap_alerts() { tap(440, 168); }
    void tap_settings() { tap(30, 275); }
    void tap_line(int line, int ms = 100) { tap(410, 108 + line * 35, ms); }  // the menu on the right of the settings and alerts screens
    void tap_proceed() { tap(90, 205); }
    void tap_cancel() { tap(255, 205); }

    // what the saw does
    bool is_blade_on() const;
    bool is_air_open() const;
    bool is_coolant_open() const;
    bool is_strip_on() const;               // the light strip
    bool is_motor_on() const;               // holds the carriage, but does not have to move it
    bool is_moving() const;
    double position() const { return _position; }
    void stall();                           // the motor driver reports a stall

    // what the display shows
    bool shows(const std::string& text) const;
    bool shows(const uint16_t* image, int x, int y, int w, int h) const;    // black parts of the image do not matter
    bool shows(Button button, Tab tab) const;
    bool shows_emergency() const;
    bool shows_dialog() const;
    bool shows_status(const uint16_t* image, int w) const;  // anywhere in the status bar
    double shown_speed() const;             // in inches per minute, -1 if there is none
    int count_pixels(uint16_t color) const; // in the work area

    /**
     * @brief True if the text was logged since the last clear_log()
     */
    bool has_logged(const std::string& text) const;
    std::vector<std::string> logged_lines(const std::string& with) const;
    void clear_log();

private:
    void update();
    void check_pin(int pin, bool level);
    void violation(const std::string& text);

    double _position;
    bool _emergency_stop = false;
    uint64_t _emergency_ms = 0;
    int _past_limit_ms = 0;
    int _blade_at_limit_ms = 0;
    int _wheel = 0;
    bool _is_home_held = false;
    bool _is_feed_held = false;
    std::vector<std::string> _violations;
};
