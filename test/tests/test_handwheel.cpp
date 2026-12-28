// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

#include "support/saw.h"
#include "support/stored_settings.h"

TEST_SUITE("handwheel")
{
    TEST_CASE("each click moves the carriage by about 100 steps")
    {
        Saw saw;
        for(int direction : { 1, -1 })
        {
            CAPTURE(direction);
            const double start = saw.position();
            saw.turn_wheel(20 * direction);
            saw.run_ms(6000);
            const double moved = (saw.position() - start) * direction;
            CHECK(moved > 1600);
            CHECK(moved < 2100);
            CHECK_FALSE(saw.is_motor_on());
        }
    }

    TEST_CASE("the carriage stops soon after the handwheel")
    {
        Saw saw;
        saw.turn_wheel(30, 50);
        CHECK(saw.is_moving());
        CHECK(saw.run_until([&] { return !saw.is_motor_on(); }, 3000));
    }

    TEST_CASE("turning faster moves faster but not faster than 2000 steps per second")
    {
        Saw saw({ .position = 1000 });
        saw.turn_wheel(8, 500);
        const uint32_t slow = sim.step_hz;
        CHECK(slow >= 48);
        saw.turn_wheel(20, 80);
        const uint32_t fast = sim.step_hz;
        CHECK(fast > 2 * slow);
        saw.turn_wheel(60, 5);
        CHECK(sim.step_hz > fast);
        CHECK(sim.step_hz <= 2000);
    }

    TEST_CASE("a click right after the carriage has stopped moves it as far as any other click")
    {
        Saw saw({ .position = 3000 });
        for(int pause_ms : { 0, 5, 20, 60, 200 })
        {
            CAPTURE(pause_ms);
            saw.turn_wheel(10, 30);
            REQUIRE(saw.run_until([&] { return !saw.is_motor_on(); }, 6000));
            saw.run_ms(pause_ms);
            const double start = saw.position();
            saw.turn_wheel(1, 30);
            saw.run_ms(3000);
            CHECK(saw.position() - start > 75);
            CHECK(saw.position() - start < 105);
        }
    }

    TEST_CASE("turning back stops the carriage before it reverses")
    {
        Saw saw;
        saw.turn_wheel(10, 50);
        REQUIRE(saw.is_moving());
        saw.turn_wheel(-1, 60);
        CHECK_FALSE(saw.is_motor_on());
        const double position = saw.position();
        saw.turn_wheel(-10);
        CHECK(saw.position() < position);
    }

    TEST_CASE("the handwheel cannot push the carriage past home")
    {
        Saw saw({ .position = 500 });
        saw.turn_wheel(-30, 50);
        saw.run_ms(2000);
        CHECK(saw.position() <= 0);
        CHECK(saw.position() > -10);
        CHECK_FALSE(saw.is_motor_on());
        saw.turn_wheel(5);                      // it can move away again
        saw.turn_wheel(10);
        saw.run_ms(3000);
        CHECK(saw.position() > 500);
    }

    TEST_CASE("the handwheel stops at the feed limit")
    {
        Saw saw({ .position = Saw::TRAVEL - 500 });
        saw.turn_wheel(30, 50);
        saw.run_ms(2000);
        CHECK(saw.position() >= Saw::TRAVEL);
        CHECK(saw.position() < Saw::TRAVEL + 10);
        CHECK_FALSE(saw.is_motor_on());
    }

    TEST_CASE("the screen shows the speed and goes back to 0")
    {
        Saw saw;
        saw.turn_wheel(30);
        CHECK(saw.shown_speed() > 0.5);
        CHECK(saw.shown_speed() < 6);
        saw.run_ms(12000);
        CHECK(saw.shown_speed() == 0);
    }

    TEST_CASE("the speed is also shown when a task calculates it")
    {
        store_settings<job_settings_t>("jobs", [](auto& s) { s.use_task_for_manual_feeding = true; });
        Saw saw;
        saw.turn_wheel(30);
        CHECK(sim.has_task("manualSpeedMonitor"));
        CHECK(saw.shown_speed() > 0.5);
        CHECK(saw.shown_speed() < 6);
        saw.run_ms(12000);
        CHECK_FALSE(sim.has_task("manualSpeedMonitor"));
        CHECK(saw.shown_speed() == 0);
    }

    TEST_CASE("the blade keeps running while the carriage is moved by hand")
    {
        Saw saw;
        saw.press(Button::Start);
        saw.run_ms(800);
        saw.turn_wheel(20);
        CHECK(saw.is_moving());
        CHECK(saw.is_blade_on());
    }

    TEST_CASE("the carriage does not move while the settings or alerts are open")
    {
        Saw saw;
        saw.tap_settings();
        saw.turn_wheel(10);
        saw.tap_settings();
        saw.run_ms(500);
        saw.tap_alerts();
        saw.turn_wheel(10);
        saw.tap_line(2);
        saw.run_ms(2000);
        CHECK(saw.position() == 10000);
        saw.turn_wheel(10);
        CHECK(saw.position() > 10000);
    }

    // Known issue: clicks against a closed limit are kept and take over the next feed.
    TEST_CASE("clicks against a limit do not disturb homing later" * doctest::should_fail())
    {
        Saw saw({ .position = Saw::TRAVEL });
        saw.turn_wheel(30);
        saw.run_ms(3000);
        saw.press(Button::Home);
        CHECK(saw.run_until([&] { return saw.position() <= 0; }, 15000));
    }

    // Known issue: the time since the last click is kept in 16 bits, and 1.2 times it wraps around to 0.
    // The firmware then divides by that, which restarts the controller. It also ends the test program, so this test only
    // runs with --no-skip. Remove the skip once this is fixed.
    TEST_CASE("the pause before a click never stops the firmware" * doctest::skip())
    {
        Saw saw;
        saw.turn_wheel(1, 1);
        saw.run_ms(54613);
        saw.turn_wheel(1);
        CHECK(saw.position() > 10000);
    }
}
