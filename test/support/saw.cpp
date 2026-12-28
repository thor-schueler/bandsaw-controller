// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

#include "saw.h"
#include <cmath>
#include <LovyanGFX.hpp>
#include "src/controller/controller.h"

void setup();                               // from main.cpp
extern const uint16_t cancel_sprite[];      // from dialog.h, which does not go together with display.h

static int gpio(Button button)
{
    switch(button)
    {
        case Button::Start: return EXT_GPIO_START_PIN;
        case Button::Feed: return EXT_GPIO_ENGAGE_PIN;
        case Button::Home: return EXT_GPIO_HOME_PIN;
        case Button::Coolant: return EXT_GPIO_LUBE_AUTO;
        case Button::Air: return EXT_GPIO_AIR_AUTO;
        default: return EXT_GPIO_LIGHT_COLD;
    }
}

static int row(Button button) { return 55 + 34 * static_cast<int>(button); }    // on the main screen

Saw::Saw(const Settings& settings) : _position(settings.position)
{
    static bool is_first = true;
    if(!is_first) FAIL("Only use one saw per test, as the firmware can only start once. Run the tests with ctest.");
    is_first = false;

    sim.set_pin(EN_PIN, HIGH);
    sim.set_pin(POWER_RELAY_PIN, HIGH);
    sim.set_pin(PCF8575_INT_PIN, HIGH);
    sim.set_pin(TOUCH_IRQ_PIN, HIGH);
    set_emergency_stop(settings.emergency_stop);
    set_air(settings.air);
    set_coolant(settings.coolant);
    set_light(settings.light);
    sim.on_ms = [this] { update(); };
    sim.on_pin = [this](int pin, bool level) { check_pin(pin, level); };
    update();
    setup();
    run_ms(500);
}

Saw::~Saw()
{
    sim.on_ms = nullptr;
    sim.on_pin = nullptr;
    for(const std::string& text : _violations) FAIL_CHECK(text);
}

bool Saw::run_until(const std::function<bool()>& condition, uint64_t max_ms)
{
    for(uint64_t i = 0; i < max_ms && !condition(); i++) run_ms(1);
    return condition();
}

#pragma region simulated hardware
void Saw::violation(const std::string& text)
{
    if(_violations.empty()) _violations.push_back(text + ", " + std::to_string(sim.now_ms()) + " ms after switching on");
}

void Saw::update()
{
    if(is_moving()) _position += (sim.pin(DIR_PIN) ? 1 : -1) * (sim.step_hz / 1000.0) * MOTOR_MICROSTEPS / driver.actual_microsteps();
    sim.set_pin(LIMIT_1_PIN, _position > 0 && !_is_home_held);
    sim.set_pin(LIMIT_2_PIN, _position < TRAVEL && !_is_feed_held);

    _past_limit_ms = is_moving() && (_position < -20 || _position > TRAVEL + 20) ? _past_limit_ms + 1 : 0;
    if(_past_limit_ms > 20) violation("The carriage was driven into its end stop");
    _blade_at_limit_ms = is_blade_on() && _position >= TRAVEL ? _blade_at_limit_ms + 1 : 0;
    if(_blade_at_limit_ms > 200) violation("The blade was still on at the feed limit");

    if(_emergency_stop && sim.now_ms() > _emergency_ms + 200)
    {
        if(is_blade_on()) violation("The blade was on during an emergency stop");
        if(is_motor_on()) violation("The feed motor was on during an emergency stop");
        if(is_air_open()) violation("Air was open during an emergency stop");
        if(is_coolant_open()) violation("Coolant was open during an emergency stop");
    }
}

void Saw::check_pin(int pin, bool level)
{
    if(!_emergency_stop || sim.now_ms() <= _emergency_ms + 200) return;
    if(pin == POWER_RELAY_PIN && !level) violation("The blade was started during an emergency stop");
    if(pin == EN_PIN && !level) violation("The feed motor was started during an emergency stop");
}

void Saw::stall()
{
    sim.set_pin(DIAG_PIN, HIGH);
    run_ms(5);
    sim.set_pin(DIAG_PIN, LOW);
}
#pragma endregion

#pragma region controls
void Saw::press(Button button, int ms)
{
    sim.set_expander(gpio(button), LOW);
    run_ms(ms);
    sim.set_expander(gpio(button), HIGH);
    run_ms(100);
}

void Saw::set_emergency_stop(bool active)
{
    _emergency_stop = active;
    _emergency_ms = sim.now_ms();
    sim.set_expander(EXT_GPIO_EMS, !active);
}

void Saw::set_air(Mode mode)
{
    sim.set_expander(EXT_GPIO_AIR_ON, mode != Mode::On);
    sim.set_expander(EXT_GPIO_AIR_AUTO, mode != Mode::Auto);
}

void Saw::set_coolant(Mode mode)
{
    sim.set_expander(EXT_GPIO_LUBE_ON, mode != Mode::On);
    sim.set_expander(EXT_GPIO_LUBE_AUTO, mode != Mode::Auto);
}

void Saw::hold_home_switch(bool closed)
{
    _is_home_held = closed;
    sim.set_pin(LIMIT_1_PIN, _position > 0 && !closed);
}

void Saw::hold_feed_switch(bool closed)
{
    _is_feed_held = closed;
    sim.set_pin(LIMIT_2_PIN, _position < TRAVEL && !closed);
}

void Saw::set_light(Light light)
{
    sim.set_expander(EXT_GPIO_LIGHT_COLD, light != Light::Cold);
    sim.set_expander(EXT_GPIO_LIGHT_WARM, light != Light::Warm);
}

void Saw::turn_wheel(int clicks, int ms_per_click)
{
    // Both contacts of the encoder close and open once per click, one after the other.
    static const int CONTACTS[] = { 0b00, 0b10, 0b11, 0b01 };
    for(int click = 0; click < std::abs(clicks); click++)
    {
        for(int i = 0; i < 4; i++)
        {
            _wheel = (_wheel + (clicks > 0 ? 1 : 3)) % 4;
            sim.set_pin(WHEEL_A, CONTACTS[_wheel] >> 1);
            sim.set_pin(WHEEL_B, CONTACTS[_wheel] & 1);
        }
        run_ms(ms_per_click);
    }
}

void Saw::tap(int x, int y, int ms)
{
    sim.touch_x = x;
    sim.touch_y = y;
    sim.is_touched = true;
    sim.set_pin(TOUCH_IRQ_PIN, LOW);
    run_ms(ms);
    sim.is_touched = false;
    sim.set_pin(TOUCH_IRQ_PIN, HIGH);
    run_ms(400);
}

void Saw::tap(Button button, int ms) { tap(30, row(button) + 15, ms); }
#pragma endregion

#pragma region outputs
bool Saw::is_blade_on() const { return !sim.pin(POWER_RELAY_PIN); }
bool Saw::is_air_open() const { return sim.pin(SOLENOID_A_PIN); }
bool Saw::is_coolant_open() const { return sim.pin(SOLENOID_B_PIN); }
bool Saw::is_strip_on() const { return sim.pin(LIGHT_STRIP_PIN); }
bool Saw::is_motor_on() const { return !sim.pin(EN_PIN); }
bool Saw::is_moving() const { return is_motor_on() && sim.is_stepping; }
#pragma endregion

#pragma region display and log
bool Saw::shows(const std::string& text) const
{
    for(const lgfx::Text& t : sim.screen->texts()) if(t.text.find(text) != std::string::npos) return true;
    return false;
}

bool Saw::shows(const uint16_t* image, int x, int y, int w, int h) const
{
    for(int row = 0; row < h; row++)
    {
        for(int column = 0; column < w; column++)
        {
            const uint16_t color = image[row * w + column];
            if(color != 0 && sim.screen->pixel(x + column, y + row) != color) return false;
        }
    }
    return true;
}

bool Saw::shows(Button button, Tab tab) const
{
    const uint16_t* image = tab == Tab::On ? active_tab : tab == Tab::Off ? inactive_tab : pending_tab;
    return shows(image, 64, row(button), TAB_WIDTH, TAB_HEIGHT);
}

bool Saw::shows_emergency() const { return shows(ems, 0, 0, sim.SCREEN_W, sim.SCREEN_H); }
bool Saw::shows_dialog() const { return shows(cancel_sprite, 226, 56 + 138, 59, 17); }

bool Saw::shows_status(const uint16_t* image, int w) const
{
    for(int x = 88; x + w <= 88 + STATUS_W; x++) if(shows(image, x, 281, w, STATUS_GLYPH_H)) return true;
    return false;
}

double Saw::shown_speed() const
{
    // Two columns of neighboring characters overlap, so only compare what is in between.
    static const uint16_t* const DIGITS[] = { D0, D1, D2, D3, D4, D5, D6, D7, D8, D9, DDot };
    const auto matches = [](const uint16_t* image, int left, int w)
    {
        for(int row = 0; row < 32; row++)
        {
            for(int column = 2; column < w - 2; column++)
            {
                if(sim.screen->pixel(left + column, 58 + FEED_Y_OFFSET + row) != image[row * w + column]) return false;
            }
        }
        return true;
    };

    std::string text;
    int x = 353 + FEED_X_OFFSET;
    for(bool found = true; found;)
    {
        found = false;
        for(int i = 0; i < 11 && !found; i++)
        {
            const int w = i < 10 ? 14 : DDOT_WIDTH;
            if(!matches(DIGITS[i], x, w)) continue;
            text += "0123456789."[i];
            x += w - 2;
            found = true;
        }
    }
    return text.empty() ? -1 : std::stod(text);
}

int Saw::count_pixels(uint16_t color) const
{
    int count = 0;
    for(int y = 95; y < 95 + HOMING_H; y++) for(int x = 88; x < 88 + HOMING_W; x++) count += sim.screen->pixel(x, y) == color;
    return count;
}

bool Saw::has_logged(const std::string& text) const { return HardwareSerial::output().find(text) != std::string::npos; }
void Saw::clear_log() { HardwareSerial::output().clear(); }

std::vector<std::string> Saw::logged_lines(const std::string& with) const
{
    std::vector<std::string> lines;
    const std::string& log = HardwareSerial::output();
    for(size_t start = 0, end; (end = log.find("\r\n", start)) != std::string::npos; start = end + 2)
    {
        const std::string line = log.substr(start, end - start);
        if(line.find(with) != std::string::npos) lines.push_back(line);
    }
    return lines;
}
#pragma endregion
