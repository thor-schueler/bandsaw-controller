// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

#include "support/saw.h"
#include "support/stored_settings.h"

static void toggle_blade(Saw& saw)
{
    saw.press(Button::Start);
    saw.run_ms(800);
}

TEST_SUITE("air coolant and lights")
{
    TEST_CASE("the on position opens the valves with or without the blade")
    {
        Saw saw;
        saw.set_air(Mode::On);
        saw.run_ms(300);
        CHECK(saw.is_air_open());
        CHECK_FALSE(saw.is_coolant_open());
        CHECK(saw.shows(Button::Air, Tab::On));
        saw.set_coolant(Mode::On);
        saw.run_ms(300);
        CHECK(saw.is_coolant_open());
        CHECK(saw.shows(Button::Coolant, Tab::On));

        toggle_blade(saw);
        toggle_blade(saw);
        CHECK(saw.is_air_open());
        CHECK(saw.is_coolant_open());

        saw.set_air(Mode::Off);
        saw.set_coolant(Mode::Off);
        saw.run_ms(300);
        CHECK_FALSE(saw.is_air_open());
        CHECK_FALSE(saw.is_coolant_open());
        CHECK(saw.shows(Button::Air, Tab::Off));
        CHECK(saw.shows(Button::Coolant, Tab::Off));
    }

    TEST_CASE("the auto position follows the blade")
    {
        Saw saw;
        saw.set_air(Mode::Auto);
        saw.set_coolant(Mode::Auto);
        saw.run_ms(500);
        for(int i = 0; i < 3; i++)
        {
            CAPTURE(i);
            CHECK_FALSE(saw.is_air_open());
            CHECK_FALSE(saw.is_coolant_open());
            CHECK(saw.shows(Button::Air, Tab::Waiting));
            CHECK(saw.shows(Button::Coolant, Tab::Waiting));
            toggle_blade(saw);
            CHECK(saw.is_air_open());
            CHECK(saw.is_coolant_open());
            CHECK(saw.shows(Button::Air, Tab::On));
            CHECK(saw.shows(Button::Coolant, Tab::On));
            toggle_blade(saw);
        }
    }

    TEST_CASE("each valve has its own mode")
    {
        Saw saw;
        saw.set_air(Mode::Auto);
        saw.run_ms(300);
        toggle_blade(saw);
        CHECK(saw.is_air_open());
        CHECK_FALSE(saw.is_coolant_open());
        toggle_blade(saw);
        saw.set_air(Mode::Off);
        saw.set_coolant(Mode::Auto);
        saw.run_ms(300);
        toggle_blade(saw);
        CHECK_FALSE(saw.is_air_open());
        CHECK(saw.is_coolant_open());
    }

    TEST_CASE("auto closes at the end of a cut")
    {
        Saw saw({ .position = Saw::TRAVEL - 1000, .air = Mode::Auto, .coolant = Mode::Auto });
        saw.press(Button::Feed);
        saw.run_ms(2000);
        REQUIRE(saw.is_air_open());
        REQUIRE(saw.is_coolant_open());
        CHECK(saw.run_until([&] { return !saw.is_blade_on(); }));
        saw.run_ms(200);
        CHECK_FALSE(saw.is_air_open());
        CHECK_FALSE(saw.is_coolant_open());
    }

    TEST_CASE("turning from auto to on during a cut keeps the valve open")
    {
        Saw saw({ .air = Mode::Auto });
        toggle_blade(saw);
        saw.set_air(Mode::On);
        saw.run_ms(500);
        CHECK(saw.is_air_open());
        toggle_blade(saw);
        CHECK(saw.is_air_open());
    }

    TEST_CASE("turning air from auto to off during a cut closes it")
    {
        Saw saw({ .air = Mode::Auto });
        toggle_blade(saw);
        REQUIRE(saw.is_air_open());
        saw.set_air(Mode::Off);
        saw.run_ms(1000);
        CHECK_FALSE(saw.is_air_open());
        CHECK(saw.shows(Button::Air, Tab::Off));
    }

    TEST_CASE("turning coolant from auto to off during a cut closes it")
    {
        Saw saw({ .coolant = Mode::Auto });
        toggle_blade(saw);
        REQUIRE(saw.is_coolant_open());
        saw.set_coolant(Mode::Off);
        saw.run_ms(1000);
        CHECK_FALSE(saw.is_coolant_open());
        CHECK(saw.shows(Button::Coolant, Tab::Off));
    }

    TEST_CASE("turning one from auto to off during a cut leaves the other one on auto")
    {
        Saw saw({ .air = Mode::Auto, .coolant = Mode::Auto });
        toggle_blade(saw);
        saw.set_air(Mode::Off);
        saw.run_ms(1000);
        CHECK_FALSE(saw.is_air_open());
        CHECK(saw.is_coolant_open());
        toggle_blade(saw);
        CHECK_FALSE(saw.is_coolant_open());
    }

    TEST_CASE("the light strip comes on with the cold light only by default")
    {
        Saw saw;
        saw.set_light(Light::Cold);
        saw.run_ms(300);
        CHECK(saw.is_strip_on());
        CHECK(saw.shows(Button::Light, Tab::On));
        saw.set_light(Light::Off);
        saw.run_ms(300);
        CHECK_FALSE(saw.is_strip_on());
        CHECK(saw.shows(Button::Light, Tab::Off));
        saw.set_light(Light::Warm);
        saw.run_ms(300);
        CHECK_FALSE(saw.is_strip_on());
        CHECK(saw.shows(Button::Light, Tab::Waiting));
    }

    TEST_CASE("the settings decide which light switches on the strip")
    {
        store_settings<general_settings_t>("general", [](auto& s)
        {
            s.activate_backlight_with_cold_light = false;
            s.activate_backlight_with_warm_light = true;
        });
        Saw saw;
        saw.set_light(Light::Cold);
        saw.run_ms(300);
        CHECK_FALSE(saw.is_strip_on());
        saw.set_light(Light::Off);
        saw.run_ms(300);
        saw.set_light(Light::Warm);
        saw.run_ms(300);
        CHECK(saw.is_strip_on());
    }

    TEST_CASE("the light can be switched off during an emergency stop")
    {
        Saw saw({ .light = Light::Cold });
        REQUIRE(saw.is_strip_on());
        saw.set_emergency_stop(true);
        saw.run_ms(500);
        CHECK(saw.is_strip_on());               // it is still needed to see what is wrong
        saw.set_light(Light::Off);
        saw.run_ms(300);
        saw.set_emergency_stop(false);
        saw.run_ms(500);
        CHECK_FALSE(saw.is_strip_on());
    }
}
