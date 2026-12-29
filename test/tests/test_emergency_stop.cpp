// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

#include <array>
#include "support/saw.h"

static void check_all_off(Saw& saw)
{
    CHECK_FALSE(saw.is_blade_on());
    CHECK_FALSE(saw.is_motor_on());
    CHECK_FALSE(saw.is_air_open());
    CHECK_FALSE(saw.is_coolant_open());
}

TEST_SUITE("emergency stop")
{
    TEST_CASE("it switches everything off within 100 ms")
    {
        Saw saw({ .air = Mode::On, .coolant = Mode::Auto });
        saw.press(Button::Feed);
        saw.run_ms(3000);
        REQUIRE(saw.is_blade_on());
        REQUIRE(saw.is_moving());
        REQUIRE(saw.is_air_open());
        REQUIRE(saw.is_coolant_open());
        saw.set_emergency_stop(true);
        saw.run_ms(100);
        check_all_off(saw);
        saw.run_ms(20000);
        check_all_off(saw);
    }

    TEST_CASE("nothing starts if it is pressed right after start or feed")
    {
        Saw saw({ .air = Mode::Auto, .coolant = Mode::Auto });
        for(int i = 0; i < 28; i++)
        {
            CAPTURE(i);
            const Button button = i % 2 ? Button::Start : Button::Feed;
            if(i % 4 < 2) saw.press(button);    // once with the button and once on the screen
            else saw.tap(button, 50);
            saw.run_ms(29 * i);
            saw.set_emergency_stop(true);
            saw.run_ms(50);
            for(int ms = 0; ms < 1500; ms++)
            {
                saw.run_ms(1);
                REQUIRE_FALSE(saw.is_blade_on());
                REQUIRE_FALSE(saw.is_motor_on());
            }
            check_all_off(saw);
            saw.set_emergency_stop(false);
            saw.run_ms(3000);
            check_all_off(saw);
        }
        saw.press(Button::Feed);
        saw.run_ms(3000);
        CHECK(saw.is_moving());
        CHECK(saw.is_air_open());
    }

    TEST_CASE("a short press stops everything for good at any moment")
    {
        Saw saw;
        for(int i = 0; i < 24; i++)
        {
            CAPTURE(i);
            const Button button = std::array{ Button::Feed, Button::Start, Button::Home }[i % 3];
            if(i % 2) saw.press(button);
            else saw.tap(button, 50);
            saw.run_ms(71 * i);
            saw.set_emergency_stop(true);
            saw.run_ms(30 + i % 7 * 25);
            saw.set_emergency_stop(false);
            check_all_off(saw);
            for(int ms = 0; ms < 4000; ms++)
            {
                saw.run_ms(1);
                REQUIRE_FALSE(saw.is_blade_on());
                REQUIRE_FALSE(saw.is_motor_on());
            }
            CHECK_FALSE(saw.shows_emergency());

            saw.press(Button::Start);           // and the saw can be used again
            saw.run_ms(800);
            REQUIRE(saw.is_blade_on());
            saw.press(Button::Start);
            saw.run_ms(800);
            REQUIRE_FALSE(saw.is_blade_on());
            if(saw.position() < 3000) { saw.turn_wheel(80, 40); saw.run_ms(6000); }
            if(saw.position() > 15000) { saw.turn_wheel(-80, 40); saw.run_ms(6000); }
        }
    }

    TEST_CASE("pressing it again while the release is processed stops everything")
    {
        Saw saw;
        for(int ms = 5; ms < 400; ms += 23)
        {
            CAPTURE(ms);
            saw.press(Button::Feed);
            saw.run_ms(1500);
            REQUIRE(saw.is_moving());
            saw.set_emergency_stop(true);
            saw.run_ms(60);
            saw.set_emergency_stop(false);
            saw.run_ms(ms);
            saw.set_emergency_stop(true);
            saw.run_ms(1000);
            saw.press(Button::Start);
            saw.press(Button::Home);
            saw.run_ms(1000);
            check_all_off(saw);
            saw.set_emergency_stop(false);
            saw.run_ms(2000);
            check_all_off(saw);
        }
    }

    TEST_CASE("a spike of a few milliseconds does not stop the saw")
    {
        Saw saw;
        saw.press(Button::Feed);
        saw.run_ms(3000);
        for(int i = 0; i < 20; i++)
        {
            saw.set_emergency_stop(true);
            saw.run_ms(5);
            saw.set_emergency_stop(false);
            saw.run_ms(50 + i * 7);
        }
        CHECK(saw.is_blade_on());
        CHECK(saw.is_moving());
    }

    TEST_CASE("the screen shows it")
    {
        Saw saw;
        saw.set_emergency_stop(true);
        saw.run_ms(600);
        CHECK(saw.shows_emergency());
        saw.run_ms(20000);
        CHECK(saw.shows_emergency());
    }

    TEST_CASE("the message about the cut does not cover the emergency screen")
    {
        Saw saw;
        saw.press(Button::Feed);
        saw.run_ms(3000);
        saw.set_emergency_stop(true);
        saw.run_ms(5000);
        CHECK(saw.shows_emergency());
    }

    TEST_CASE("nothing starts on its own after the release")
    {
        Saw saw;
        saw.press(Button::Feed);
        saw.run_ms(3000);
        saw.set_emergency_stop(true);
        saw.run_ms(3000);
        const double position = saw.position();
        saw.set_emergency_stop(false);
        saw.run_ms(5000);
        check_all_off(saw);
        CHECK(saw.position() == position);
        CHECK_FALSE(saw.shows_emergency());
        CHECK_FALSE(saw.shows(Button::Start, Tab::On));
        CHECK(saw.shows(Button::Feed, Tab::Off));
        CHECK(saw.shown_speed() == 0);

        saw.press(Button::Feed);                // still works afterwards
        saw.run_ms(3000);
        CHECK(saw.is_blade_on());
        CHECK(saw.position() > position);
    }

    TEST_CASE("the buttons and the handwheel do nothing during it")
    {
        Saw saw;
        saw.set_emergency_stop(true);
        saw.run_ms(1000);
        for(Button button : { Button::Start, Button::Feed, Button::Home })
        {
            saw.press(button);
            saw.tap(button);
            saw.run_ms(1000);
            check_all_off(saw);
        }
        saw.turn_wheel(20);
        saw.tap_settings();
        saw.tap_alerts();
        saw.run_ms(1000);
        check_all_off(saw);
        CHECK(saw.position() == 10000);
        CHECK(saw.shows_emergency());
    }

    TEST_CASE("it stops homing")
    {
        Saw saw;
        saw.press(Button::Home);
        saw.run_ms(1000);
        REQUIRE(saw.is_moving());
        saw.set_emergency_stop(true);
        saw.run_ms(100);
        CHECK_FALSE(saw.is_motor_on());
        saw.run_ms(4000);
        saw.set_emergency_stop(false);
        saw.run_ms(2000);
        CHECK_FALSE(saw.is_motor_on());
        saw.press(Button::Home);
        saw.run_ms(1000);
        CHECK(saw.is_moving());
    }

    TEST_CASE("the message about homing does not cover the emergency screen")
    {
        Saw saw;
        saw.press(Button::Home);
        saw.run_ms(1000);
        saw.set_emergency_stop(true);
        saw.run_ms(5000);
        CHECK(saw.shows_emergency());
    }

    TEST_CASE("it drops the movement that is left from the handwheel")
    {
        Saw saw;
        saw.turn_wheel(40, 10);                 // much more than the carriage has done by then
        REQUIRE(saw.is_moving());
        saw.set_emergency_stop(true);
        saw.run_ms(1000);
        CHECK_FALSE(saw.is_motor_on());
        const double position = saw.position();
        saw.set_emergency_stop(false);
        saw.run_ms(3000);
        CHECK(saw.position() == position);
        saw.turn_wheel(5);
        CHECK(saw.position() > position);
    }

    TEST_CASE("the handwheel cannot queue movement by turning while it is pressed")
    {
        Saw saw;
        for(int i = 0; i < 20; i++)
        {
            if(i == 10) saw.set_emergency_stop(true);
            saw.turn_wheel(1, 13);
        }
        saw.turn_wheel(20);
        const double position = saw.position();
        saw.set_emergency_stop(false);
        saw.run_ms(3000);
        CHECK(saw.position() == position);
    }

    TEST_CASE("air and coolant follow their switches again after the release")
    {
        Saw saw({ .air = Mode::On, .coolant = Mode::On });
        saw.set_emergency_stop(true);
        saw.run_ms(1000);
        saw.set_coolant(Mode::Off);             // moved during the emergency stop
        saw.run_ms(1000);
        saw.set_emergency_stop(false);
        saw.run_ms(1000);
        CHECK(saw.is_air_open());
        CHECK_FALSE(saw.is_coolant_open());
        CHECK(saw.shows(Button::Air, Tab::On));
        CHECK(saw.shows(Button::Coolant, Tab::Off));
    }

    TEST_CASE("switching air or coolant on during it has no effect")
    {
        Saw saw;
        saw.set_emergency_stop(true);
        saw.run_ms(500);
        saw.set_air(Mode::On);
        saw.set_coolant(Mode::On);
        saw.run_ms(2000);
        check_all_off(saw);
    }

    TEST_CASE("the display is started again in case of electrical noise")
    {
        Saw saw;
        REQUIRE(sim.screen_starts == 1);
        saw.set_emergency_stop(true);
        saw.run_ms(1000);
        CHECK(sim.screen_starts == 2);
        saw.run_ms(5000);
        CHECK(sim.screen_starts == 2);
    }

    TEST_CASE("it works while the settings are open")
    {
        Saw saw({ .air = Mode::On });
        saw.tap_settings();
        REQUIRE(saw.is_air_open());
        saw.set_emergency_stop(true);
        saw.run_ms(500);
        check_all_off(saw);
        CHECK(saw.shows_emergency());
        saw.set_emergency_stop(false);
        saw.run_ms(1000);
        CHECK(saw.shows(Button::Air, Tab::On));                     // back on the main screen
        saw.press(Button::Start);
        saw.run_ms(800);
        CHECK(saw.is_blade_on());
    }

    TEST_CASE("it works while a question is on the screen")
    {
        Saw saw({ .air = Mode::On });
        saw.tap_settings();
        saw.tap_line(0);                        // defaults, which need to be saved
        saw.tap_line(2);
        REQUIRE(saw.shows_dialog());
        saw.set_emergency_stop(true);
        saw.run_ms(300);
        check_all_off(saw);
        saw.tap_proceed();
        saw.run_ms(1000);
        check_all_off(saw);
        saw.press(Button::Start);
        saw.run_ms(1000);
        check_all_off(saw);
        saw.set_emergency_stop(false);
        saw.run_ms(3000);
        CHECK_FALSE(saw.is_blade_on());
        CHECK_FALSE(saw.is_motor_on());
        saw.press(Button::Start);
        saw.run_ms(800);
        CHECK(saw.is_blade_on());
    }

    TEST_CASE("the emergency screen replaces a question")
    {
        Saw saw;
        saw.tap_settings();
        saw.tap_line(0);
        saw.tap_line(2);
        REQUIRE(saw.shows_dialog());
        saw.set_emergency_stop(true);
        saw.run_ms(1000);
        CHECK(saw.shows_emergency());
        saw.tap_proceed();
        saw.run_ms(1000);
        CHECK(saw.shows_emergency());
        saw.set_emergency_stop(false);
        saw.run_ms(1000);
        CHECK(saw.shows(Button::Feed, Tab::Off));   // the main screen
        saw.press(Button::Start);
        saw.run_ms(800);
        CHECK(saw.is_blade_on());
    }

    TEST_CASE("the emergency screen replaces the question about the alerts")
    {
        Saw saw;
        saw.press(Button::Start);
        saw.run_ms(800);
        saw.press(Button::Home);                // adds an alert
        saw.press(Button::Start);
        saw.run_ms(4000);
        saw.tap_alerts();
        saw.tap_line(3);
        saw.tap_line(0);
        REQUIRE(saw.shows_dialog());
        saw.set_emergency_stop(true);
        saw.run_ms(1000);
        CHECK(saw.shows_emergency());
        saw.set_emergency_stop(false);
        saw.run_ms(1000);
        saw.tap_alerts();
        CHECK(saw.shows("Cannot start homing"));    // still there
    }

    TEST_CASE("a message that is on the screen does not disturb the emergency screen")
    {
        Saw saw;
        saw.press(Button::Start);
        saw.run_ms(800);
        saw.press(Button::Home);                // shows a message
        saw.set_emergency_stop(true);
        for(int i = 0; i < 50; i++)
        {
            saw.run_ms(100);
            if(i > 5) CHECK(saw.shows_emergency());
        }
    }
}
