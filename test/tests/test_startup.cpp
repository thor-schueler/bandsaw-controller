// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

#include <TMCStepper.h>
#include "support/saw.h"
#include "version.h"

void loop();                                // from main.cpp

TEST_SUITE("startup")
{
    TEST_CASE("everything is off after switching on")
    {
        Saw saw;
        saw.run_ms(5000);
        CHECK_FALSE(saw.is_blade_on());
        CHECK_FALSE(saw.is_motor_on());
        CHECK_FALSE(saw.is_air_open());
        CHECK_FALSE(saw.is_coolant_open());
        CHECK_FALSE(saw.is_strip_on());
        CHECK(saw.position() == 10000);
        CHECK(saw.shown_speed() == 0);
        CHECK(saw.shows("Move the carriage using the wheel"));
        CHECK_FALSE(saw.shows_emergency());
    }

    TEST_CASE("the screen and the log show the version")
    {
        Saw saw;
        char version[40];
        snprintf(version, sizeof(version), "%d.%d.%d.%d", FW_VERSION_MAJOR, FW_VERSION_MINOR, FW_VERSION_PATCH, static_cast<int>(FW_BUILD_NUMBER));
        CHECK(saw.shows(version));
        CHECK(saw.has_logged("Firmware Version: " + std::string(version) + "+" + FW_BUILD_COMMIT));
    }

    TEST_CASE("the motor driver is set up")
    {
        Saw saw;
        CHECK(driver.current_ma == 2000);
        CHECK(driver.microsteps == 4);          // the feed rate that is shown depends on this one
        CHECK(driver.interpolation);
        CHECK(driver.toff > 0);                 // 0 switches the driver off
        CHECK(driver.run_current == 31);
        CHECK(driver.stall_threshold == 0);     // only used during a cut
    }

    TEST_CASE("switches that are already on take effect")
    {
        Saw saw({ .air = Mode::On, .coolant = Mode::On, .light = Light::Cold });
        CHECK(saw.is_air_open());
        CHECK(saw.is_coolant_open());
        CHECK(saw.is_strip_on());
        CHECK(saw.shows(Button::Air, Tab::On));
        CHECK(saw.shows(Button::Coolant, Tab::On));
        CHECK(saw.shows(Button::Light, Tab::On));
    }

    TEST_CASE("an emergency stop that is already pressed is respected")
    {
        Saw saw({ .emergency_stop = true, .air = Mode::On, .coolant = Mode::On });
        saw.run_ms(500);
        CHECK(saw.shows_emergency());
        saw.press(Button::Start);
        saw.press(Button::Feed);
        saw.press(Button::Home);
        saw.turn_wheel(10);
        CHECK_FALSE(saw.is_blade_on());
        CHECK_FALSE(saw.is_motor_on());
        CHECK_FALSE(saw.is_air_open());
        CHECK_FALSE(saw.is_coolant_open());
        CHECK(saw.position() == 10000);

        saw.set_emergency_stop(false);
        saw.run_ms(1000);
        CHECK_FALSE(saw.shows_emergency());
        CHECK_FALSE(saw.is_blade_on());
        CHECK(saw.is_air_open());
        saw.press(Button::Start);
        saw.run_ms(500);
        CHECK(saw.is_blade_on());
    }

    TEST_CASE("the main loop reports memory and stack use once a minute")
    {
        Saw saw;
        saw.clear_log();
        const uint64_t started_ms = sim.now_ms();
        loop();
        CHECK(sim.now_ms() - started_ms == 60000);
        CHECK(saw.has_logged("Free heap: 200000"));
        for(const char* task : { "Main:", "Touch runner", "Statusbar Runner", "Blade Safety", "Manual feed runner", "Extended GPIO Watcher", "Wheel runner" })
        {
            CAPTURE(task);
            CHECK(saw.has_logged(task));
        }
    }
}
