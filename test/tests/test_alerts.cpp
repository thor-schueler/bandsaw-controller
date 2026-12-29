// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

#include "support/saw.h"
#include "src/display/display.h"

/**
 * @brief Adds an alert, by asking for something that is refused
 */
static void refuse_homing(Saw& saw)
{
    saw.press(Button::Home);
    saw.run_ms(4000);
}
static void refuse_settings(Saw& saw)
{
    saw.tap_settings();
    saw.run_ms(4000);
}

/**
 * @brief Switches the blade on, adds alerts, and switches the blade off again
 */
static void add_alerts(Saw& saw, int count)
{
    saw.press(Button::Start);
    saw.run_ms(800);
    for(int i = 0; i < count; i++) i % 2 ? refuse_homing(saw) : refuse_settings(saw);
    saw.press(Button::Start);
    saw.run_ms(800);
}

TEST_SUITE("alerts")
{
    TEST_CASE("a message shows for 3 seconds and is kept as an alert")
    {
        Saw saw;
        CHECK(saw.shows(alerts_inactive, 415, 143, ALERTS_BADGE_W, ALERTS_BADGE_H));
        saw.press(Button::Start);
        saw.run_ms(800);
        saw.press(Button::Home);
        saw.run_ms(500);
        CHECK(saw.shows("Cannot start homing operation while blade is running"));
        CHECK(saw.shows(alerts_active, 415, 143, ALERTS_BADGE_W, ALERTS_BADGE_H));
        saw.run_ms(2000);
        CHECK(saw.shows("Cannot start homing operation while blade is running"));
        saw.run_ms(1500);
        CHECK_FALSE(saw.shows("Cannot start homing operation while blade is running"));

        saw.press(Button::Start);
        saw.run_ms(800);
        saw.tap_alerts();
        CHECK(saw.shows("Cannot start homing"));
        saw.tap_line(2);
        saw.run_ms(500);
        CHECK(saw.shows(alerts_inactive, 415, 143, ALERTS_BADGE_W, ALERTS_BADGE_H));     // they have been seen
    }

    TEST_CASE("a second message replaces the first one")
    {
        Saw saw;
        saw.press(Button::Start);
        saw.run_ms(800);
        saw.press(Button::Home);
        saw.run_ms(150);                        // it is still sliding in
        saw.tap_settings();
        saw.run_ms(500);
        CHECK(saw.shows("Cannot view settings while blade is running"));
        CHECK_FALSE(saw.shows("Cannot start homing"));
        saw.run_ms(3000);
        CHECK_FALSE(saw.shows("Cannot view settings"));
    }

    TEST_CASE("the screen says so when there are no alerts")
    {
        Saw saw;
        saw.tap_alerts();
        CHECK(saw.shows("There are no alerts"));
        saw.tap_line(0);                        // nothing to clear, so no question
        CHECK_FALSE(saw.shows_dialog());
        saw.turn_wheel(3);
        saw.tap_line(2);
        CHECK(saw.shows("Move the carriage using the wheel"));
    }

    TEST_CASE("the newest alert is at the top and the handwheel selects one")
    {
        Saw saw;
        add_alerts(saw, 2);                     // settings, then homing
        saw.tap_alerts();
        const auto y_of = [](const std::string& text)
        {
            for(const lgfx::Text& t : sim.screen->texts()) if(t.text.find(text) != std::string::npos) return t.y;
            return -1;
        };
        CHECK(y_of("Cannot start homing") < y_of("Cannot view settings"));

        // the text of the one that is selected is below the line
        const auto selected = []
        {
            for(const lgfx::Text& t : sim.screen->texts()) if(t.y > 95 + ALERTS_DETAIL_H && t.y < 95 + HOMING_H) return t.text;
            return std::string();
        };
        CHECK(selected().find("Cannot start") == 0);
        saw.turn_wheel(1);
        CHECK(selected().find("Cannot view") == 0);
        saw.turn_wheel(1);                      // starts over
        CHECK(selected().find("Cannot start") == 0);
        saw.turn_wheel(-1);
        CHECK(selected().find("Cannot view") == 0);
    }

    TEST_CASE("the alerts have pages")
    {
        Saw saw;
        add_alerts(saw, 8);
        saw.tap_alerts();
        CHECK(saw.shows("Page 1/2"));
        saw.tap(440, 143);                      // next
        CHECK(saw.shows("Page 2/2"));
        saw.tap(440, 143);
        saw.run_ms(500);
        CHECK(saw.shows("There are no more alerts pages to show"));
        CHECK(saw.shows("Page 2/2"));
        saw.tap(385, 143);                      // previous
        CHECK(saw.shows("Page 1/2"));
    }

    TEST_CASE("six alerts fit on one page")
    {
        Saw saw;
        add_alerts(saw, 6);
        saw.tap_alerts();
        CHECK(saw.shows("Page 1/1"));
    }

    TEST_CASE("more alerts than fit in memory do not break the list")
    {
        Saw saw;
        add_alerts(saw, 40);
        saw.tap_alerts();
        CHECK(saw.shows("Page 1/4"));
        for(int i = 0; i < 3; i++) saw.tap(440, 143);
        CHECK(saw.shows("Page 4/4"));
        saw.turn_wheel(10);
        CHECK(saw.shows("Cannot"));
    }

    TEST_CASE("the page is drawn again after the question")
    {
        Saw saw;
        add_alerts(saw, 2);
        saw.tap_alerts();
        saw.tap_line(0);
        saw.run_ms(300);
        REQUIRE(saw.shows_dialog());
        saw.tap_cancel();
        saw.run_ms(300);
        CHECK(saw.shows("Cannot start homing"));
        CHECK(saw.shows("Page 1/1"));
        CHECK(saw.shows(alerts_controls, 353, 58, 127, 143));

        saw.tap_line(0);
        saw.run_ms(300);
        REQUIRE(saw.shows_dialog());
        saw.tap_proceed();
        saw.run_ms(300);
        CHECK(saw.shows("There are no alerts"));
        CHECK(saw.shows(alerts_controls, 353, 58, 127, 143));
    }

    TEST_CASE("clearing the alerts asks first")
    {
        Saw saw;
        add_alerts(saw, 2);
        saw.tap_alerts();
        saw.tap_line(0);
        CHECK(saw.shows_dialog());
        CHECK(saw.shows("Clear and discard"));
        saw.tap_cancel();
        CHECK_FALSE(saw.shows_dialog());
        CHECK(saw.shows("Cannot start homing"));

        saw.tap_line(0);
        REQUIRE(saw.shows_dialog());
        saw.tap_proceed();
        CHECK_FALSE(saw.shows_dialog());
        CHECK(saw.shows("There are no alerts"));
    }

    TEST_CASE("touching beside the buttons of a question does nothing")
    {
        Saw saw;
        add_alerts(saw, 1);
        saw.tap_alerts();
        saw.tap_line(0);
        REQUIRE(saw.shows_dialog());
        for(const auto& [x, y] : { std::pair(170, 80), std::pair(10, 205), std::pair(176, 205), std::pair(400, 205), std::pair(90, 180), std::pair(90, 240) })
        {
            CAPTURE(x);
            CAPTURE(y);
            saw.tap(x, y);                      // 176 is between the two buttons
            CHECK(saw.shows_dialog());
        }
        saw.tap_cancel();
        CHECK_FALSE(saw.shows_dialog());
        CHECK(saw.shows("Cannot view settings"));
    }

    TEST_CASE("a question can be answered after a longer touch opened it")
    {
        Saw saw;
        add_alerts(saw, 1);
        saw.tap_alerts();
        saw.tap_line(0, 2000);
        REQUIRE(saw.shows_dialog());
        saw.tap_cancel();
        CHECK_FALSE(saw.shows_dialog());
        CHECK(saw.shows("Cannot view settings"));

        saw.tap_line(0, 2000);
        REQUIRE(saw.shows_dialog());
        saw.tap_proceed();
        CHECK(saw.shows("There are no alerts"));
    }

    // Known issue: the timer of the first message also removes the second one.
    TEST_CASE("a message stays for 3 seconds even if there was another one before" * doctest::should_fail())
    {
        Saw saw;
        saw.press(Button::Start);
        saw.run_ms(800);
        saw.press(Button::Home);
        saw.run_ms(2000);
        saw.tap_alerts();
        saw.run_ms(300);
        REQUIRE(saw.shows("Cannot view alerts while blade is running"));
        saw.run_ms(2000);
        CHECK(saw.shows("Cannot view alerts while blade is running"));
    }

    TEST_CASE("the alerts do not open while the saw is busy")
    {
        Saw saw;
        saw.press(Button::Start);
        saw.run_ms(800);
        saw.tap_alerts();
        saw.run_ms(500);
        CHECK(saw.shows("Cannot view alerts while blade is running"));
        saw.press(Button::Start);
        saw.run_ms(5000);
        saw.press(Button::Home);
        saw.run_ms(500);
        saw.tap_alerts();
        saw.run_ms(500);
        CHECK(saw.shows("Cannot view alerts while homing is in progress"));
        saw.run_until([&] { return !saw.is_motor_on(); });
        saw.run_ms(5000);
        saw.press(Button::Feed);
        saw.run_ms(1000);
        saw.tap_alerts();
        saw.run_ms(500);
        CHECK(saw.shows("Cannot view alerts while automated cutting is in progress"));
        CHECK(saw.is_moving());
    }

    TEST_CASE("the blade and the feed do not start while the alerts are open")
    {
        Saw saw;
        saw.tap_alerts();
        for(Button button : { Button::Start, Button::Feed, Button::Home })
        {
            saw.press(button);
            saw.run_ms(1000);
            CHECK_FALSE(saw.is_blade_on());
            CHECK_FALSE(saw.is_motor_on());
        }
        saw.tap_line(2);
        saw.press(Button::Start);
        saw.run_ms(800);
        CHECK(saw.is_blade_on());
    }
}
