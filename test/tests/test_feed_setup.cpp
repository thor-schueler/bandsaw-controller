// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

#include "support/saw.h"
#include "support/stored_settings.h"
#include "src/display/display.h"

static void set_blade_speed(uint16_t speed) { store_settings<feeding_settings_t>("feeding", [=](auto& s) { s.blade_speed = speed; }); }
static void open_setup(Saw& saw) { saw.tap(385, 168); }
static void tap_reset(Saw& saw) { saw.tap_line(0); }
static void tap_use(Saw& saw) { saw.tap_line(1); }
static void tap_return(Saw& saw) { saw.tap_line(2); }
static void tap_material(Saw& saw) { saw.tap(250, 105); }
static void tap_blade(Saw& saw) { saw.tap(250, 132); }
static void tap_height(Saw& saw) { saw.tap(310, 160); }
static void tap_row(Saw& saw, int row) { saw.tap(150, 95 + 14 + row * 28); }
static bool is_open(Saw& saw) { return saw.shows(feed_setup_controls, 353, 58, 127, 143); }

static uint32_t cut_speed(Saw& saw, int ms = 6000)
{
    saw.press(Button::Feed);
    saw.run_ms(ms);
    return sim.step_hz;
}

TEST_SUITE("feed setup")
{
    TEST_CASE("the gear symbol opens it and return leads back without a change")
    {
        set_blade_speed(100);
        Saw saw;
        open_setup(saw);
        CHECK(is_open(saw));
        CHECK(saw.shows("Feed Setup"));
        CHECK(saw.shows("Aluminum"));
        CHECK(saw.shows("4: 8/12 TPI"));
        CHECK(saw.shows("1.000"));
        CHECK(saw.shows("Feed: 1.60 IPM"));
        CHECK(saw.shows("Limited by the feed force"));
        tap_return(saw);
        saw.run_ms(500);
        CHECK_FALSE(is_open(saw));
        CHECK(saw.shows("Move the carriage using the wheel"));
        CHECK(sim.flash_writes == 0);
        CHECK(cut_speed(saw) == 400);
    }

    TEST_CASE("material and blade and height change the feed and the next cut uses it")
    {
        set_blade_speed(100);
        Saw saw;
        open_setup(saw);
        tap_material(saw);
        CHECK(saw.shows("Mild Steel"));
        CHECK_FALSE(saw.shows("TPI"));
        tap_row(saw, 4);
        CHECK(saw.shows("Stainless Steel"));
        CHECK_FALSE(saw.shows("Mild Steel"));
        CHECK(saw.shows("Feed: 0.49 IPM"));
        tap_blade(saw);
        tap_row(saw, 2);
        CHECK(saw.shows("3: 6/10 TPI"));
        CHECK(saw.shows("Feed: 0.49 IPM"));     // 1.6 IPM / 325%
        tap_height(saw);
        saw.turn_wheel(16);
        CHECK(saw.shows("2.000"));
        CHECK(saw.shows("Feed: 0.25 IPM"));
        CHECK(saw.shows("Thin chips, use a coarser blade"));
        saw.turn_wheel(32);
        CHECK(saw.shows("4.000"));
        CHECK(saw.shows("This cut is too slow for the saw"));
        saw.turn_wheel(-32);
        saw.turn_wheel(-24);
        CHECK(saw.shows("0.500"));
        CHECK(saw.shows("Feed: 0.98 IPM"));
        saw.turn_wheel(-6);
        CHECK(saw.shows("0.125"));
        CHECK(saw.shows("Feed: 1.44 IPM"));     // 150 millionths * 8 * 1200 in/min
        CHECK(saw.shows("Limited by the chip load"));
        saw.turn_wheel(6);
        saw.clear_log();
        tap_use(saw);
        CHECK(saw.has_logged("Feed setup: Stainless Steel, blade 3: 6/10 TPI, height 0.500 inch"));
        saw.run_ms(300);
        CHECK(saw.shows("The next cut starts with 0.98 IPM"));
        CHECK(cut_speed(saw) == 333);
        CHECK(saw.shown_speed() == doctest::Approx(0.98));

        saw.turn_wheel(-5);                     // the wheel still changes it
        CHECK(sim.step_hz == 333 - 5 * 8);
        saw.run_ms(500);
        CHECK(sim.step_hz == 333 - 5 * 8);
    }

    TEST_CASE("the feed follows the aluminum feed in the settings")
    {
        store_settings<feeding_settings_t>("feeding", [](auto& s) { s.blade_speed = 100; s.aluminum_feed_x100 = 60; });
        Saw saw;
        open_setup(saw);
        CHECK(saw.shows("Feed: 0.60 IPM"));
    }

    TEST_CASE("the feed follows the gullet limit in the settings")
    {
        store_settings<feeding_settings_t>("feeding", [](auto& s) { s.blade_speed = 100; s.aluminum_feed_x100 = 295; s.gullet_fill_percent = 1; });
        Saw saw;
        open_setup(saw);
        CHECK(saw.shows("Limited by the space in the gullets"));
        CHECK(saw.shows("Feed: 1.00 IPM"));     // 1% / 12 teeth * 1200 in/min
    }

    TEST_CASE("a feed above the default is used as well")
    {
        set_blade_speed(300);
        Saw saw;
        open_setup(saw);
        tap_height(saw);
        saw.turn_wheel(-12);
        CHECK(saw.shows("Feed: 2.95 IPM"));
        CHECK(saw.shows("Limited by the top speed of the saw"));
        tap_use(saw);
        CHECK(cut_speed(saw, 8000) == 1000);
    }

    TEST_CASE("reset goes back to the default feed")
    {
        set_blade_speed(100);
        Saw saw;
        open_setup(saw);
        tap_use(saw);
        open_setup(saw);
        tap_reset(saw);
        saw.run_ms(300);
        CHECK(saw.shows("Move the carriage using the wheel"));
        CHECK(cut_speed(saw) == 400);
    }

    TEST_CASE("the last cut is remembered but its feed is not used after a restart")
    {
        set_blade_speed(100);
        store_settings<setup_settings_t>("setup", [](auto& s) { s.material = 1; s.blade = 5; s.height_sixteenths = 2; });
        Saw saw;
        CHECK(saw.shows("Move the carriage using the wheel"));
        open_setup(saw);
        CHECK(saw.shows("Brass"));
        CHECK(saw.shows("6: 14/18 TPI"));
        CHECK(saw.shows("0.125"));
        CHECK(saw.shows("2.0 teeth in the cut, use a finer blade"));
        tap_use(saw);
        CHECK(sim.flash_writes == 0);           // nothing new to remember
        open_setup(saw);
        tap_height(saw);
        saw.turn_wheel(4);
        tap_use(saw);
        CHECK(stored_settings<setup_settings_t>("setup").height_sixteenths == 6);
        CHECK(stored_settings<setup_settings_t>("setup").material == 1);
    }

    TEST_CASE("without a blade speed there is no feed to use")
    {
        Saw saw;
        open_setup(saw);
        CHECK(saw.shows("No feed"));
        CHECK(saw.shows("Set Blade Speed in the settings first"));
        tap_use(saw);
        CHECK(is_open(saw));
        tap_return(saw);
        CHECK(cut_speed(saw) == 400);
    }

    TEST_CASE("the wheel goes through an open list")
    {
        set_blade_speed(100);
        Saw saw;
        open_setup(saw);
        tap_material(saw);
        CHECK(saw.shows("Touch an entry or use the wheel"));
        CHECK_FALSE(saw.shows("Custom 3"));
        saw.turn_wheel(20);
        CHECK(saw.shows("Custom 3"));
        CHECK_FALSE(saw.shows("Aluminum"));
        tap_row(saw, 5);
        CHECK(saw.shows("Custom 3"));
        CHECK(saw.shows("Limited by"));
        CHECK(saw.position() == 10000);         // the carriage does not move meanwhile
    }

    TEST_CASE("it does not open while the blade runs")
    {
        Saw saw;
        saw.press(Button::Start);
        saw.run_ms(800);
        open_setup(saw);
        saw.run_ms(500);
        CHECK_FALSE(is_open(saw));
        CHECK(saw.has_logged("Cannot open the feed setup while blade is running"));
    }

    TEST_CASE("nothing starts while it is open")
    {
        Saw saw;
        open_setup(saw);
        saw.press(Button::Start);
        saw.press(Button::Feed);
        saw.press(Button::Home);
        saw.run_ms(1500);
        CHECK_FALSE(saw.is_blade_on());
        CHECK_FALSE(saw.is_motor_on());
    }

    TEST_CASE("an emergency stop closes it")
    {
        set_blade_speed(100);
        Saw saw;
        open_setup(saw);
        tap_material(saw);
        saw.set_emergency_stop(true);
        saw.run_ms(500);
        CHECK(saw.shows_emergency());
        saw.turn_wheel(3);
        CHECK(saw.shows_emergency());
        saw.set_emergency_stop(false);
        saw.run_ms(1000);
        CHECK(saw.shows("Move the carriage using the wheel"));
        open_setup(saw);
        CHECK(saw.shows("Feed: 1.60 IPM"));
    }

    TEST_CASE("an emergency stop while it opens or closes shows the emergency screen")
    {
        set_blade_speed(100);
        Saw saw;
        for(const bool is_opening : { true, false })
        {
            CAPTURE(is_opening);
            if(!is_opening) open_setup(saw);
            sim.touch_x = is_opening ? 385 : 410;
            sim.touch_y = is_opening ? 168 : 178;
            sim.is_touched = true;
            sim.set_pin(TOUCH_IRQ_PIN, LOW);
            saw.run_ms(30);
            saw.set_emergency_stop(true);
            sim.is_touched = false;
            sim.set_pin(TOUCH_IRQ_PIN, HIGH);
            saw.run_ms(1000);
            CHECK(saw.shows_emergency());
            saw.set_emergency_stop(false);
            saw.run_ms(1500);
            CHECK(saw.shows("Move the carriage using the wheel"));
            CHECK_FALSE(is_open(saw));
        }
        CHECK(cut_speed(saw) == 400);
    }

    TEST_CASE("it can be opened many times without losing memory")
    {
        set_blade_speed(100);
        Saw saw;
        for(int i = 0; i < 20; i++)
        {
            open_setup(saw);
            REQUIRE(saw.shows("Feed: 1.60 IPM"));
            tap_return(saw);
            saw.run_ms(300);
            REQUIRE(saw.count_pixels(LCARS_POLAR) + saw.count_pixels(LCARS_GRID) > 0);
        }
    }
}
