// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

#include <LovyanGFX.hpp>
#include <TMCStepper.h>
#include "support/saw.h"
#include "support/stored_settings.h"
#include "src/display/display.h"

static bool start_cut(Saw& saw)
{
    saw.press(Button::Feed);
    return saw.run_until([&] { return saw.is_moving(); }, 3000);
}

TEST_SUITE("cutting")
{
    TEST_CASE("the feed button starts the blade and then the feed")
    {
        Saw saw;
        sim.set_expander(0, LOW);
        REQUIRE(saw.run_until([&] { return saw.is_blade_on(); }, 3000));
        CHECK_FALSE(saw.is_motor_on());
        REQUIRE(saw.run_until([&] { return saw.is_moving(); }, 3000));
        sim.set_expander(0, HIGH);
        saw.run_ms(500);
        CHECK(saw.position() > 10000);
        CHECK(saw.is_blade_on());
        CHECK(saw.shows(Button::Feed, Tab::On));
        CHECK(saw.shows(Button::Start, Tab::On));
    }

    TEST_CASE("a cut can start with the blade already on")
    {
        Saw saw;
        saw.press(Button::Start);
        saw.run_ms(800);
        REQUIRE(start_cut(saw));
        CHECK(saw.is_blade_on());
    }

    TEST_CASE("the feed starts slowly and then runs at 400 steps per second")
    {
        Saw saw;
        REQUIRE(start_cut(saw));
        CHECK(sim.step_hz <= 56);
        saw.run_ms(1000);
        CHECK(sim.step_hz > 150);
        CHECK(sim.step_hz < 250);
        saw.run_ms(2000);
        CHECK(sim.step_hz == 400);
        CHECK(saw.shown_speed() == doctest::Approx(1.18));
    }

    TEST_CASE("the feed does not speed up again after the wheel has slowed it down during the start")
    {
        Saw saw;
        REQUIRE(start_cut(saw));
        REQUIRE(saw.run_until([&] { return sim.step_hz >= 350; }, 5000));
        saw.turn_wheel(8, 1);                   // quickly past the 400 steps per second at the end of the start
        saw.run_ms(500);
        CHECK(sim.step_hz > 400);
        saw.turn_wheel(-20, 2);
        const auto step_hz = sim.step_hz;
        CHECK(step_hz < 350);
        saw.run_ms(3000);
        CHECK(sim.step_hz == step_hz);
    }

    TEST_CASE("pressing feed again stops the feed and the blade")
    {
        Saw saw;
        REQUIRE(start_cut(saw));
        saw.run_ms(3000);
        saw.press(Button::Feed);
        saw.run_ms(1500);
        CHECK_FALSE(saw.is_blade_on());
        CHECK_FALSE(saw.is_motor_on());
        CHECK(saw.shows(Button::Feed, Tab::Off));
        CHECK(saw.shows(Button::Start, Tab::Off));
        const double position = saw.position();
        saw.run_ms(3000);
        CHECK(saw.position() == position);
        CHECK(saw.shown_speed() == 0);
        CHECK_FALSE(saw.has_logged("completed successfully"));
        CHECK_FALSE(saw.shows("completed successfully"));

        REQUIRE(start_cut(saw));                // still works afterwards
        CHECK(saw.is_blade_on());
    }

    TEST_CASE("the feed does not run on without the blade when a cut is stopped")
    {
        Saw saw;
        REQUIRE(start_cut(saw));
        saw.run_ms(3000);
        sim.set_expander(0, LOW);
        REQUIRE(saw.run_until([&] { return !saw.is_blade_on(); }, 200));
        CHECK_FALSE(saw.is_moving());
        saw.run_ms(3000);
        CHECK_FALSE(saw.is_motor_on());
    }

    TEST_CASE("a cut can be stopped right after it has started")
    {
        Saw saw;
        REQUIRE(start_cut(saw));
        saw.run_ms(100);
        saw.press(Button::Feed);
        saw.run_ms(100);
        CHECK_FALSE(saw.is_motor_on());
        CHECK_FALSE(saw.is_blade_on());
        const double position = saw.position();
        saw.run_ms(3000);
        CHECK(saw.position() == position);
        CHECK(saw.shows(Button::Feed, Tab::Off));
    }

    TEST_CASE("the feed and the blade stop at the feed limit")
    {
        Saw saw({ .position = Saw::TRAVEL - 1000 });
        REQUIRE(start_cut(saw));
        REQUIRE(saw.run_until([&] { return !saw.is_motor_on(); }));
        saw.run_ms(50);
        CHECK_FALSE(saw.is_blade_on());
        CHECK(saw.position() >= Saw::TRAVEL);
        CHECK(saw.position() < Saw::TRAVEL + 5);
        saw.run_ms(2000);
        CHECK_FALSE(saw.is_motor_on());
    }

    TEST_CASE("electrical noise just before the feed limit does not hide it")
    {
        Saw saw({ .position = Saw::TRAVEL - 1000 });
        REQUIRE(start_cut(saw));
        REQUIRE(saw.run_until([&] { return saw.position() > Saw::TRAVEL - 50; }));
        sim.set_pin(33, LOW);                   // the home switch
        sim.set_pin(33, HIGH);
        saw.run_ms(1000);
        CHECK_FALSE(saw.is_motor_on());
        CHECK_FALSE(saw.is_blade_on());
        CHECK(saw.position() < Saw::TRAVEL + 5);
    }

    TEST_CASE("the feed and the blade stop at the feed limit even if its interrupt is lost")
    {
        Saw saw({ .position = Saw::TRAVEL - 1000 });
        REQUIRE(start_cut(saw));
        sim.enable_interrupt(35, false);
        REQUIRE(saw.run_until([&] { return !saw.is_motor_on(); }));
        saw.run_ms(50);
        CHECK_FALSE(saw.is_blade_on());
        CHECK(saw.position() < Saw::TRAVEL + 40);
    }

    TEST_CASE("a finished cut stays on the screen until feed is pressed")
    {
        Saw saw({ .position = Saw::TRAVEL - 1000 });
        REQUIRE(start_cut(saw));
        REQUIRE(saw.run_until([&] { return !saw.is_motor_on(); }));
        REQUIRE(saw.run_until([&] { return saw.has_logged("Cutting completed successfully"); }, 2000));
        saw.run_ms(1000);
        CHECK(sim.has_task("cuttingChartRunner"));
        CHECK(saw.shows(Button::Start, Tab::Off));

        saw.press(Button::Feed);
        saw.run_ms(1500);
        CHECK_FALSE(sim.has_task("cuttingChartRunner"));
        CHECK(saw.shows(Button::Feed, Tab::Off));
        CHECK_FALSE(saw.is_blade_on());
        CHECK_FALSE(saw.is_motor_on());

        saw.press(Button::Home);                // the saw is ready for the next one
        saw.run_ms(1000);
        CHECK(saw.is_moving());
    }

    TEST_CASE("a finished cut is never reported as already at the feed limit")
    {
        Saw saw({ .position = Saw::TRAVEL - 1005 });
        REQUIRE(start_cut(saw));
        REQUIRE(saw.run_until([&] { return !saw.is_motor_on(); }));
        saw.run_ms(3000);
        CHECK_FALSE(saw.has_logged("Carriage already at feed limit"));
        CHECK(saw.shows("Automated cutting completed successfully."));
    }

    TEST_CASE("a cut does not start at the feed limit")
    {
        Saw saw({ .position = Saw::TRAVEL });
        saw.press(Button::Feed);
        saw.run_ms(3000);
        CHECK_FALSE(saw.is_blade_on());
        CHECK_FALSE(saw.is_motor_on());
        CHECK(saw.position() == Saw::TRAVEL);
        CHECK(saw.shows(Button::Feed, Tab::Off));
        CHECK(saw.shows(Button::Start, Tab::Off));

        saw.tap_alerts();
        CHECK(saw.shows("Unable to start the blade."));
    }

    TEST_CASE("the handwheel changes the feed speed within limits")
    {
        Saw saw;
        REQUIRE(start_cut(saw));
        saw.run_ms(2500);
        REQUIRE(sim.step_hz == 400);
        saw.turn_wheel(1, 20);
        CHECK(sim.step_hz == 408);
        saw.turn_wheel(-3, 20);
        CHECK(sim.step_hz == 384);
        saw.turn_wheel(-100, 1);
        CHECK(sim.step_hz == 48);
        saw.turn_wheel(200, 1);
        CHECK(sim.step_hz == 1000);
        saw.run_ms(200);
        CHECK(saw.shown_speed() == doctest::Approx(2.95));
        CHECK(saw.is_blade_on());
    }

    TEST_CASE("pressing feed while homing stops homing and starts the cut")
    {
        Saw saw;
        saw.press(Button::Home);
        saw.run_ms(1000);
        REQUIRE(saw.is_moving());
        saw.press(Button::Feed);
        saw.run_ms(4000);
        CHECK(saw.is_blade_on());
        CHECK(saw.is_moving());
        const double start = saw.position();
        saw.run_ms(1000);
        CHECK(saw.position() > start);
    }

    TEST_CASE("the feed does not start if the blade is stopped just before")
    {
        Saw saw;
        saw.tap(Button::Feed);                  // takes a moment to start, and the button below is read by another task
        REQUIRE(saw.run_until([&] { return saw.is_blade_on(); }, 1000));
        saw.press(Button::Start);
        saw.run_ms(3000);
        CHECK_FALSE(saw.is_blade_on());
        CHECK_FALSE(saw.is_motor_on());
        CHECK(saw.position() == 10000);
        CHECK(saw.shows(Button::Feed, Tab::Off));
        CHECK(start_cut(saw));                  // still works afterwards
    }

    TEST_CASE("feed on the screen and on the panel at the same time starts one cut")
    {
        Saw saw;
        saw.tap(Button::Feed);
        saw.press(Button::Feed);
        saw.run_ms(3000);
        CHECK(saw.is_blade_on());
        CHECK(saw.is_moving());
        CHECK(saw.logged_lines("Starting feeding and cutting task").size() == 1);
    }

    TEST_CASE("homing is refused during a cut")
    {
        Saw saw;
        REQUIRE(start_cut(saw));
        saw.run_ms(2500);
        const double position = saw.position();
        saw.press(Button::Home);
        saw.run_ms(1000);
        CHECK(saw.position() > position);
        CHECK(saw.is_blade_on());
        CHECK(saw.shows("Cannot start homing operation while blade is running"));
    }

    TEST_CASE("stall detection is only set up during a cut")
    {
        Saw saw;
        REQUIRE(start_cut(saw));
        saw.run_ms(500);
        CHECK(driver.spread_cycle);
        CHECK_FALSE(driver.autoscale);
        CHECK(driver.stall_threshold == 0);     // still too slow
        CHECK(driver.stall_min_speed == 0xFFFFF);
        saw.press(Button::Feed);
        saw.run_ms(1500);
        CHECK_FALSE(driver.spread_cycle);
        CHECK(driver.autoscale);
        CHECK(driver.stall_threshold == 0);
        CHECK(driver.stall_min_speed == 0);
    }

    TEST_CASE("the stall limit follows the feed speed")
    {
        // the lowest reading at each speed in a feed without stock, recorded on the saw on 2026-12-29
        struct { int hz; int lowest; } recorded[] = {{ 208, 40 }, { 224, 46 }, { 400, 92 }, { 608, 136 }, { 816, 174 }, { 1000, 200 }};
        Saw saw;
        REQUIRE(start_cut(saw));
        saw.run_ms(3000);
        for(const auto& r : recorded)
        {
            CAPTURE(r.hz);
            while(sim.step_hz != r.hz) saw.turn_wheel(sim.step_hz < r.hz ? 1 : -1);
            saw.run_ms(100);
            CHECK(driver.stall_threshold * 2 < r.lowest);           // no false alarm
            CHECK(driver.stall_threshold * 2 > r.lowest * 0.7);     // but close enough to be useful
        }
        while(sim.step_hz > 104) saw.turn_wheel(-1);
        saw.run_ms(100);
        CHECK(driver.stall_threshold == 0);
    }

    TEST_CASE("the stall limit can be changed in the settings")
    {
        store_settings<feeding_settings_t>("feeding", [](auto& s) { s.stall_limit_percent = 50; });
        Saw saw;
        REQUIRE(start_cut(saw));
        saw.run_ms(3000);
        CHECK(driver.stall_threshold == 25);    // half of 101, and the driver doubles it
    }

    TEST_CASE("the chart shows the speed and the load")
    {
        Saw saw;
        driver.load = 150;
        REQUIRE(start_cut(saw));
        saw.run_ms(5000);
        CHECK(saw.count_pixels(BORG_GREEN) > 40);       // speed
        CHECK(saw.count_pixels(LCARS_ORANGE) > 40);     // smoothed load
        const int points = saw.count_pixels(LCARS_ORANGE);
        saw.run_ms(3000);
        CHECK(saw.count_pixels(LCARS_ORANGE) > points);
        saw.run_ms(20000);                              // longer than the chart is wide
        CHECK(saw.count_pixels(LCARS_ORANGE) > 200);
    }

    TEST_CASE("the load log is off by default")
    {
        Saw saw;
        REQUIRE(start_cut(saw));
        saw.run_ms(3000);
        CHECK_FALSE(saw.has_logged("SG,"));
        CHECK_FALSE(saw.has_logged("MODE,"));
    }

    TEST_CASE("the load log has a line for each reading")
    {
        store_settings<job_settings_t>("jobs", [](auto& s) { s.log_feed_load = true; });
        Saw saw;
        driver.load = 900;                      // more than the chart can show
        REQUIRE(start_cut(saw));
        saw.run_ms(3000);
        CHECK(saw.logged_lines("SG,ms,hz,raw,smooth,period_ms,diag,blade,read_error,limit,risk").size() == 1);
        const auto lines = saw.logged_lines("SG,");
        CHECK(lines.size() == doctest::Approx(61).epsilon(0.05));       // 20 per second
        CAPTURE(lines.back());
        CHECK(lines.back().find(",400,900,255,50,0,1,0,70,0") != std::string::npos);
        CHECK(saw.logged_lines("MODE,feed,spread_flag=1,spread_pin=0,stealth=0,error=0").size() == 2);

        driver.is_disconnected = true;
        saw.run_ms(2100);
        CHECK(saw.logged_lines("SG,").back().find(",400,0,0,50,0,1,1,70,0") != std::string::npos);
        CHECK(saw.logged_lines("error=1").size() == 1);
    }

    TEST_CASE("the load log has the driver mode during homing")
    {
        store_settings<job_settings_t>("jobs", [](auto& s) { s.log_feed_load = true; });
        Saw saw;
        driver.spread_pin = true;               // turns the requested mode around
        saw.press(Button::Home);
        saw.run_ms(3000);
        CHECK(saw.logged_lines("MODE,home,spread_flag=0,spread_pin=1,stealth=0,error=0").size() == 1);
        CHECK_FALSE(saw.has_logged("SG,"));
    }

    TEST_CASE("the speed is 0 after a finished cut even if the handwheel turns")
    {
        Saw saw({ .position = Saw::TRAVEL - 1000 });
        REQUIRE(start_cut(saw));
        REQUIRE(saw.run_until([&] { return !saw.is_motor_on(); }));
        saw.run_ms(500);
        REQUIRE(saw.shown_speed() == 0);
        saw.turn_wheel(-1);
        CHECK_FALSE(saw.is_motor_on());
        CHECK(saw.shown_speed() == 0);
    }
}
