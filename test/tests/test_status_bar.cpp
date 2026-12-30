// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

#include <TMCStepper.h>
#include "support/saw.h"
#include "support/stored_settings.h"
#include "src/display/display.h"

static bool shows_blade(Saw& saw)
{
    // The picture moves by one pixel at a time, so wait for it to come around.
    return saw.run_until([&] { return saw.shows_status(blade_running, 24); }, 2000);
}
static bool shows_carriage(Saw& saw) { return saw.shows_status(feed_running, 19); }

TEST_SUITE("status bar")
{
    TEST_CASE("it shows what is running")
    {
        Saw saw;
        CHECK(saw.shows("Move the carriage using the wheel"));
        CHECK_FALSE(shows_blade(saw));
        saw.press(Button::Start);
        saw.run_ms(800);
        CHECK(shows_blade(saw));
        CHECK_FALSE(shows_carriage(saw));
        CHECK_FALSE(saw.shows("Move the carriage using the wheel"));
        saw.turn_wheel(10);
        CHECK(shows_carriage(saw));
        saw.run_ms(3000);
        CHECK_FALSE(shows_carriage(saw));
        saw.press(Button::Start);
        saw.run_ms(800);
        CHECK(saw.shows("Move the carriage using the wheel"));
    }

    TEST_CASE("it shows air and coolant")
    {
        Saw saw;
        const auto shows_picture = [&](const uint16_t* image) { return saw.run_until([&] { return saw.shows_status(image, 15); }, 2000); };
        saw.set_air(Mode::On);
        saw.run_ms(300);
        CHECK(shows_picture(air_running));
        CHECK_FALSE(shows_picture(coolant_running));
        saw.set_coolant(Mode::On);
        saw.run_ms(300);
        CHECK(shows_picture(coolant_running));
        saw.set_emergency_stop(true);
        saw.run_ms(500);
        saw.set_air(Mode::Off);
        saw.set_coolant(Mode::Off);
        saw.set_emergency_stop(false);
        saw.run_ms(1000);
        CHECK_FALSE(shows_picture(air_running));
        CHECK_FALSE(shows_picture(coolant_running));
        CHECK(saw.shows("Move the carriage using the wheel"));
    }

    TEST_CASE("it shows the load margin during a cut")
    {
        Saw saw;
        CHECK_FALSE(saw.shows_status(stall_margin, 70));
        saw.press(Button::Feed);
        saw.run_ms(3000);
        CHECK(saw.shows_status(stall_margin, 70));
        CHECK(saw.shows_status(margin_safe, 83));
        saw.press(Button::Feed);
        saw.run_ms(1500);
        CHECK_FALSE(saw.shows_status(stall_margin, 70));
    }

    TEST_CASE("a stall shows as a risk and does not stop the feed")
    {
        // That it does not stop is a known issue. Change this test together with the feed control.
        Saw saw;
        saw.press(Button::Feed);
        saw.run_ms(3000);
        saw.stall();
        saw.run_ms(200);
        CHECK(saw.shows_status(margin_stall_risk, 83));
        CHECK_FALSE(saw.shows_status(margin_safe, 83));
        CHECK(saw.is_moving());
        CHECK(sim.step_hz == 400);

        saw.press(Button::Feed);                // the next cut starts without it
        saw.run_ms(1500);
        saw.press(Button::Feed);
        saw.run_ms(3000);
        CHECK(saw.shows_status(margin_safe, 83));
    }

    TEST_CASE("the stall risk goes away when the load has been low for a while")
    {
        Saw saw;                                // the reading without load is 101
        driver.load = 100;
        saw.press(Button::Feed);
        saw.run_ms(3000);
        driver.load = 60;
        saw.stall();
        saw.run_ms(5000);
        CHECK(saw.shows_status(margin_stall_risk, 83));

        driver.load = 80;                       // above the limit of 70, but not above 85
        saw.run_ms(5000);
        CHECK(saw.shows_status(margin_stall_risk, 83));

        driver.load = 100;
        saw.run_ms(1500);
        CHECK(saw.shows_status(margin_stall_risk, 83));
        saw.stall();                            // starts the time again
        saw.run_ms(1500);
        CHECK(saw.shows_status(margin_stall_risk, 83));
        saw.run_ms(1000);
        CHECK(saw.shows_status(margin_safe, 83));

        saw.stall();                            // and it works again
        saw.run_ms(200);
        CHECK(saw.shows_status(margin_stall_risk, 83));
    }

    TEST_CASE("the stall risk follows its settings")
    {
        store_settings<feeding_settings_t>("feeding", [](auto& s) { s.stall_limit_percent = 60; s.stall_clear_percent = 50; s.stall_clear_time = 5000; });
        Saw saw;
        saw.press(Button::Feed);
        driver.load = 55;                       // above 50, but it never clears below the limit
        saw.run_ms(3000);
        saw.stall();
        saw.run_ms(8000);
        CHECK(saw.shows_status(margin_stall_risk, 83));
        driver.load = 65;
        saw.run_ms(4500);
        CHECK(saw.shows_status(margin_stall_risk, 83));
        saw.run_ms(1500);
        CHECK(saw.shows_status(margin_safe, 83));
    }

    TEST_CASE("there is no stall margin while the feed is too slow for it")
    {
        Saw saw;
        saw.press(Button::Feed);
        saw.run_ms(3000);
        saw.stall();
        while(sim.step_hz > 104) saw.turn_wheel(-1);
        saw.run_ms(200);
        CHECK_FALSE(saw.shows_status(stall_margin, 70));
        saw.stall();
        saw.run_ms(200);
        CHECK_FALSE(saw.shows_status(stall_margin, 70));

        while(sim.step_hz < 400) saw.turn_wheel(1);
        saw.run_ms(200);
        CHECK(saw.shows_status(margin_safe, 83));
    }

    TEST_CASE("a stall outside of a cut is ignored")
    {
        Saw saw;
        saw.stall();
        saw.run_ms(200);
        CHECK(saw.shows("Move the carriage using the wheel"));
    }

    TEST_CASE("the digits of the stall margin are next to each other")
    {
        Saw saw;
        driver.load = 53;
        saw.press(Button::Feed);
        saw.run_ms(4000);
        const auto find = [&](const uint16_t* image)
        {
            for(int x = 88; x < 88 + STATUS_W - SD_WIDTH; x++) if(saw.shows(image, x, 281, SD_WIDTH, SD_HEIGHT)) return x;
            return -1;
        };
        REQUIRE(find(SD5) > 0);
        CHECK(find(SD3) - find(SD5) == SD_WIDTH - 2);
    }
}
