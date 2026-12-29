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

    TEST_CASE("turns against a closed limit switch are discarded")
    {
        Saw saw;
        for(int direction : { 1, -1 })
        {
            CAPTURE(direction);
            const auto hold = [&](bool closed) { if(direction > 0) saw.hold_feed_switch(closed); else saw.hold_home_switch(closed); };
            saw.turn_wheel(20 * direction, 50);
            REQUIRE(saw.is_moving());
            hold(true);
            saw.run_ms(20);
            CHECK_FALSE(saw.is_motor_on());
            const double position = saw.position();
            saw.turn_wheel(20 * direction, 50);
            saw.run_ms(200);
            hold(false);
            saw.run_ms(3000);
            CHECK(saw.position() == position);
            CHECK_FALSE(saw.is_motor_on());

            saw.turn_wheel(5 * direction);      // and it works again
            saw.run_ms(2000);
            CHECK((saw.position() - position) * direction > 300);
        }
    }

    TEST_CASE("the first click back moves the carriage away from a closed limit switch")
    {
        Saw saw;
        saw.turn_wheel(10, 50);
        saw.hold_feed_switch(true);
        saw.turn_wheel(10, 50);
        saw.run_ms(200);
        const double position = saw.position();
        saw.turn_wheel(-1);
        saw.run_ms(3000);
        CHECK(position - saw.position() > 75);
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

    TEST_CASE("clicks against a limit do not disturb homing later")
    {
        Saw saw({ .position = Saw::TRAVEL });
        saw.turn_wheel(30);
        saw.run_ms(3000);
        saw.press(Button::Home);
        CHECK(saw.run_until([&] { return saw.position() <= 0; }, 15000));
    }

    TEST_CASE("the pause before a click never stops the firmware")
    {
        Saw saw;
        saw.turn_wheel(1, 1);
        for(int ms : { 54613, 65535, 54613 })
        {
            saw.run_ms(ms);
            const double position = saw.position();
            saw.turn_wheel(1);
            CHECK(saw.position() > position);
        }
    }

    TEST_CASE("feed takes over while the carriage still moves from the handwheel")
    {
        Saw saw;
        saw.press(Button::Start);
        saw.run_ms(800);
        saw.turn_wheel(-40, 10);                // away from the blade, the wrong way for the feed
        REQUIRE(saw.is_moving());
        sim.set_expander(0, LOW);               // the feed button
        const bool is_feeding = saw.run_until([&] { saw.turn_wheel(-1, 20); return sim.has_task("cuttingRunner"); }, 200);
        sim.set_expander(0, HIGH);
        REQUIRE(is_feeding);
        saw.run_ms(300);
        const double start = saw.position();
        for(int i = 0; i < 50; i++)
        {
            saw.run_ms(100);
            CHECK(saw.is_moving());
            CHECK(sim.pin(15));                 // towards the blade
        }
        CHECK(saw.position() - start > 1000);
        CHECK(saw.is_blade_on());
    }

    TEST_CASE("homing takes over while the carriage still moves from the handwheel")
    {
        Saw saw;
        sim.set_expander(8, LOW);               // the home button
        const bool is_homing = saw.run_until([&] { saw.turn_wheel(1, 20); return sim.has_task("homingRunner"); }, 200);
        sim.set_expander(8, HIGH);
        REQUIRE(is_homing);
        saw.run_ms(300);
        CHECK(saw.run_until([&] { return !saw.is_motor_on(); }, 15000));
        CHECK(saw.position() <= 0);
        const double position = saw.position();
        saw.run_ms(3000);
        CHECK(saw.position() == position);      // nothing is left to do for the handwheel
    }

    TEST_CASE("the carriage stops when the settings are opened while it still moves")
    {
        Saw saw;
        saw.turn_wheel(40, 10);
        REQUIRE(saw.is_moving());
        saw.tap_settings();
        saw.run_ms(300);
        CHECK_FALSE(saw.is_motor_on());
        const double position = saw.position();
        saw.tap_settings();
        saw.run_ms(3000);
        CHECK(saw.position() == position);
        saw.turn_wheel(5);
        CHECK(saw.position() > position);
    }
}
