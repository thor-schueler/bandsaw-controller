// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

#include "support/saw.h"

TEST_SUITE("blade")
{
    TEST_CASE("the start button switches the blade on and off")
    {
        Saw saw;
        for(int i = 0; i < 5; i++)
        {
            CAPTURE(i);
            saw.press(Button::Start);
            saw.run_ms(800);
            CHECK(saw.is_blade_on());
            CHECK(saw.shows(Button::Start, Tab::On));
            saw.press(Button::Start);
            saw.run_ms(800);
            CHECK_FALSE(saw.is_blade_on());
            CHECK(saw.shows(Button::Start, Tab::Off));
        }
        CHECK_FALSE(saw.is_motor_on());
    }

    TEST_CASE("the start button on the screen does the same")
    {
        Saw saw;
        saw.tap(Button::Start);
        saw.run_ms(500);
        CHECK(saw.is_blade_on());
        saw.tap(Button::Start);
        saw.run_ms(500);
        CHECK_FALSE(saw.is_blade_on());
    }

    TEST_CASE("holding the start button switches only once")
    {
        Saw saw;
        saw.press(Button::Start, 5000);
        saw.run_ms(1000);
        CHECK(saw.is_blade_on());
    }

    TEST_CASE("the display is drawn before the relay switches")
    {
        // The motor makes electrical noise when it starts, which can disturb the display.
        Saw saw;
        saw.press(Button::Start);
        CHECK(saw.shows(Button::Start, Tab::On));
        CHECK_FALSE(saw.is_blade_on());
        saw.run_ms(300);
        CHECK(saw.is_blade_on());
    }

    TEST_CASE("the blade does not start at the feed limit")
    {
        Saw saw({ .position = Saw::TRAVEL });
        saw.press(Button::Start);
        saw.run_ms(1000);
        CHECK_FALSE(saw.is_blade_on());
        CHECK(saw.has_logged("safety criteria not met"));
        CHECK(saw.shows(Button::Start, Tab::Off));
    }

    TEST_CASE("the blade stops when the carriage is moved to the feed limit by hand")
    {
        Saw saw({ .position = Saw::TRAVEL - 1000 });
        saw.press(Button::Start);
        saw.run_ms(800);
        REQUIRE(saw.is_blade_on());
        saw.turn_wheel(20);
        CHECK_FALSE(saw.is_blade_on());
        saw.run_ms(1500);
        CHECK(saw.shows("Blade stopped due to safety criteria"));
        CHECK(saw.shows(Button::Start, Tab::Off));
    }

    TEST_CASE("the blade can be started again after moving away from the feed limit")
    {
        Saw saw({ .position = Saw::TRAVEL });
        saw.turn_wheel(-5);
        saw.run_ms(2000);
        REQUIRE(saw.position() < Saw::TRAVEL);
        saw.press(Button::Start);
        saw.run_ms(800);
        CHECK(saw.is_blade_on());
    }

    TEST_CASE("the blade does not start while homing")
    {
        Saw saw;
        saw.press(Button::Home);
        saw.run_ms(500);
        saw.press(Button::Start);
        saw.run_ms(800);
        CHECK_FALSE(saw.is_blade_on());
        CHECK(saw.shows("Cannot engage blade during homing operation"));
    }

    TEST_CASE("the start button does not stop the blade during a cut")
    {
        Saw saw;
        saw.press(Button::Feed);
        saw.run_ms(3000);
        REQUIRE(saw.is_blade_on());
        saw.press(Button::Start);
        saw.run_ms(800);
        CHECK(saw.is_blade_on());
        CHECK(saw.is_moving());
        CHECK(saw.shows("Cannot stop blade during cutting or feeding"));
    }
}
