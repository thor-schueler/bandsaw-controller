// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

#include <LovyanGFX.hpp>
#include <TMCStepper.h>
#include "support/saw.h"

static bool start_homing(Saw& saw)
{
    saw.press(Button::Home);
    return saw.run_until([&] { return saw.is_moving(); }, 3000);
}

TEST_SUITE("homing")
{
    TEST_CASE("homing moves to the home switch and stops there")
    {
        Saw saw;
        REQUIRE(start_homing(saw));
        CHECK(saw.shows(Button::Home, Tab::On));
        CHECK(saw.run_until([&] { return !saw.is_motor_on(); }));
        CHECK(saw.position() <= 0);
        CHECK(saw.position() > -10);
        saw.run_ms(2000);
        CHECK(saw.shows(Button::Home, Tab::Off));
        CHECK(saw.shows("Homing completed successfully."));
        CHECK_FALSE(saw.is_motor_on());
        CHECK_FALSE(saw.is_blade_on());
        CHECK(saw.has_logged("Homing successful"));
    }

    TEST_CASE("homing starts slowly and then runs at 3200 steps per second")
    {
        Saw saw;
        REQUIRE(start_homing(saw));
        CHECK(sim.step_hz <= 200);
        uint32_t previous = sim.step_hz;
        for(int i = 0; i < 40; i++)
        {
            saw.run_ms(50);
            CHECK(sim.step_hz >= previous);
            CHECK(sim.step_hz <= previous + 100);       // or the motor would lose steps
            previous = sim.step_hz;
        }
        CHECK(sim.step_hz == 3200);
        saw.run_ms(100);
        CHECK(saw.shown_speed() == doctest::Approx(9.45));
    }

    TEST_CASE("homing on the home switch does not move")
    {
        Saw saw({ .position = 0 });
        saw.press(Button::Home);
        saw.run_ms(3000);
        CHECK(saw.position() == 0);
        CHECK_FALSE(saw.is_motor_on());
        CHECK(saw.has_logged("Carriage already home"));
        CHECK(saw.shows(Button::Home, Tab::Off));
    }

    TEST_CASE("pressing home again stops the carriage")
    {
        Saw saw;
        REQUIRE(start_homing(saw));
        saw.run_ms(1000);
        saw.press(Button::Home);
        saw.run_ms(500);
        CHECK_FALSE(saw.is_motor_on());
        const double position = saw.position();
        CHECK(position > 0);
        saw.run_ms(3000);
        CHECK(saw.position() == position);
        CHECK(saw.shows(Button::Home, Tab::Off));

        REQUIRE(start_homing(saw));             // still works afterwards
        CHECK(saw.run_until([&] { return !saw.is_motor_on(); }));
        CHECK(saw.position() <= 0);
    }

    TEST_CASE("homing that was stopped early is not reported as successful")
    {
        Saw saw;
        REQUIRE(start_homing(saw));
        saw.run_ms(500);
        saw.press(Button::Home);
        saw.run_ms(1500);
        REQUIRE(saw.position() > 0);
        CHECK_FALSE(saw.shows("Homing completed successfully."));
    }

    TEST_CASE("homing does not start while the blade runs")
    {
        Saw saw;
        saw.press(Button::Start);
        saw.run_ms(800);
        saw.press(Button::Home);
        saw.run_ms(1500);
        CHECK(saw.position() == 10000);
        CHECK_FALSE(saw.is_motor_on());
        CHECK(saw.is_blade_on());
        CHECK(saw.shows("Cannot start homing operation while blade is running"));
        CHECK(saw.shows(Button::Home, Tab::Off));
    }

    TEST_CASE("the handwheel changes the homing speed within limits")
    {
        Saw saw({ .position = 19000 });
        REQUIRE(start_homing(saw));
        saw.run_ms(1700);
        REQUIRE(sim.step_hz == 3200);
        saw.turn_wheel(1, 20);
        CHECK(sim.step_hz == 3220);
        saw.turn_wheel(-2, 20);
        CHECK(sim.step_hz == 3180);
        saw.turn_wheel(-200, 1);
        CHECK(sim.step_hz == 100);
        saw.turn_wheel(350, 1);
        CHECK(sim.step_hz == 6000);
        CHECK(saw.run_until([&] { return !saw.is_motor_on(); }));
        CHECK(saw.position() <= 0);
    }

    TEST_CASE("homing does not speed up again after the wheel has slowed it down during the start")
    {
        Saw saw({ .position = Saw::TRAVEL - 100 });
        REQUIRE(start_homing(saw));
        REQUIRE(saw.run_until([&] { return sim.step_hz >= 2900; }, 5000));
        saw.turn_wheel(30, 1);                  // quickly past the 3200 steps per second at the end of the start
        saw.run_ms(100);
        CHECK(sim.step_hz > 3200);
        saw.turn_wheel(-50, 2);
        const auto step_hz = sim.step_hz;
        CHECK(step_hz < 3000);
        saw.run_ms(1000);
        CHECK(saw.is_moving());
        CHECK(sim.step_hz == step_hz);
    }

    TEST_CASE("electrical noise just before the home switch does not hide it")
    {
        Saw saw({ .position = 5000 });
        REQUIRE(start_homing(saw));
        REQUIRE(saw.run_until([&] { return saw.position() < 300; }));
        sim.set_pin(35, LOW);                   // the feed limit
        sim.set_pin(35, HIGH);
        saw.run_ms(3000);
        CHECK_FALSE(saw.is_motor_on());
    }

    TEST_CASE("homing stops at the home switch even if its interrupt is lost")
    {
        Saw saw({ .position = 5000 });
        REQUIRE(start_homing(saw));
        sim.enable_interrupt(33, false);
        CHECK(saw.run_until([&] { return !saw.is_motor_on(); }, 10000));
        CHECK(saw.position() <= 0);
        saw.run_ms(2000);
        CHECK(saw.has_logged("Homing successful"));
    }

    TEST_CASE("homing ends if the home switch opens again right after it has stopped the motor")
    {
        Saw saw({ .position = 5000 });
        REQUIRE(start_homing(saw));
        saw.run_ms(500);
        saw.hold_home_switch(true);
        saw.hold_home_switch(false);
        CHECK_FALSE(saw.is_motor_on());
        saw.run_ms(2000);
        CHECK(saw.shows(Button::Home, Tab::Off));
        CHECK(start_homing(saw));                   // the next run starts normally
        CHECK(saw.run_until([&] { return saw.position() <= 0; }));
    }

    TEST_CASE("the log only has the driver mode if the setting is on")
    {
        Saw saw;
        REQUIRE(start_homing(saw));
        saw.run_ms(3000);
        CHECK_FALSE(saw.has_logged("MODE,home"));
    }
}
