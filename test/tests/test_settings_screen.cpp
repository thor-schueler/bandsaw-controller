// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

#include "support/saw.h"
#include "support/stored_settings.h"
#include "src/display/display.h"

static void open_general(Saw& saw) { saw.tap_settings(); saw.tap(135, 135); }
static void open_jobs(Saw& saw) { saw.tap_settings(); saw.tap(220, 135); }
static void open_timeouts(Saw& saw) { saw.tap_settings(); saw.tap(305, 135); }
static void open_dynamic_feeding(Saw& saw) { saw.tap_settings(); saw.tap(135, 210); }
static void tap_first(Saw& saw) { saw.tap(150, 105); }      // the first setting in a section
static void tap_second(Saw& saw) { saw.tap(150, 165); }
static void tap_defaults(Saw& saw) { saw.tap_line(0); }
static void tap_save(Saw& saw) { saw.tap_line(1); }
static void tap_return(Saw& saw) { saw.tap_line(2); }
static void tap_restart(Saw& saw, int ms = 100) { saw.tap(150, 215, ms); }
static bool is_on_main_screen(Saw& saw) { return saw.shows("Move the carriage using the wheel"); }

TEST_SUITE("settings screen")
{
    TEST_CASE("the sections open and return leads back")
    {
        Saw saw;
        saw.tap_settings();
        CHECK(saw.shows(settings_general, 88 + 8, 95 + 8, 59, 59));
        CHECK_FALSE(is_on_main_screen(saw));
        for(const auto& [x, title, setting] : { std::tuple(135, " - General", "Backlight"), std::tuple(220, " - Jobs", "Log"), std::tuple(305, " - Timeouts", "Timeout") })
        {
            CAPTURE(title);
            saw.tap(x, 135);
            CHECK(saw.shows(title));
            CHECK(saw.shows(setting));
            tap_return(saw);
            CHECK_FALSE(saw.shows(title));
            CHECK(saw.shows(settings_general, 88 + 8, 95 + 8, 59, 59));
        }
        tap_return(saw);
        saw.run_ms(500);
        CHECK(is_on_main_screen(saw));
        CHECK(sim.flash_writes == 0);
    }

    TEST_CASE("a check box can be changed and saved")
    {
        Saw saw;
        open_jobs(saw);
        tap_second(saw);                        // log feed load
        CHECK(sim.flash_writes == 0);
        tap_save(saw);
        CHECK(saw.shows("Settings have been saved"));
        CHECK(stored_settings<job_settings_t>("jobs").log_feed_load);
        CHECK_FALSE(stored_settings<job_settings_t>("jobs").use_task_for_manual_feeding);
        CHECK(stored_settings<timeout_settings_t>("timeouts").task_shutdown_timeout == 2000);
        saw.run_ms(3500);
        CHECK_FALSE(saw.shows("Settings have been saved"));

        tap_return(saw);
        tap_return(saw);
        CHECK_FALSE(saw.shows_dialog());        // nothing left to save
        saw.press(Button::Feed);                // and it is used right away
        saw.run_ms(2000);
        CHECK(saw.has_logged("SG,"));
    }

    TEST_CASE("the handwheel changes a number after it was touched")
    {
        Saw saw;
        open_timeouts(saw);
        CHECK(saw.shows("2000"));
        saw.turn_wheel(1);                      // not touched yet
        CHECK(saw.shows("2000"));
        tap_first(saw);
        saw.run_ms(100);
        CHECK(saw.shows("Use the wheel to increment/decrement the value"));
        saw.turn_wheel(3);
        CHECK(saw.shows("2300"));
        saw.turn_wheel(-1);
        CHECK(saw.shows("2200"));
        tap_save(saw);
        CHECK(stored_settings<timeout_settings_t>("timeouts").task_shutdown_timeout == 2200);
        CHECK(saw.position() == 10000);
    }

    TEST_CASE("a number stops at its limits")
    {
        Saw saw;
        open_timeouts(saw);
        tap_first(saw);
        saw.turn_wheel(-50, 10);
        CHECK(saw.shows("1500"));
        saw.turn_wheel(200, 10);
        CHECK(saw.shows("10000"));
        tap_save(saw);
        CHECK(stored_settings<timeout_settings_t>("timeouts").task_shutdown_timeout == 10000);
    }

    TEST_CASE("leaving with changes asks first")
    {
        Saw saw;
        open_general(saw);
        tap_first(saw);
        tap_return(saw);
        CHECK_FALSE(saw.shows_dialog());        // only when leaving the settings
        tap_return(saw);
        REQUIRE(saw.shows_dialog());
        CHECK(saw.shows("Discard changes and"));
        saw.tap_cancel();
        CHECK_FALSE(saw.shows_dialog());
        CHECK_FALSE(is_on_main_screen(saw));
        tap_save(saw);                          // the change is still there
        CHECK_FALSE(stored_settings<general_settings_t>("general").activate_backlight_with_cold_light);
    }

    TEST_CASE("a changed number can be discarded")
    {
        Saw saw;
        open_timeouts(saw);
        tap_first(saw);
        saw.turn_wheel(3);
        REQUIRE(saw.shows("2300"));
        tap_return(saw);
        tap_return(saw);
        saw.run_ms(300);
        REQUIRE(saw.shows_dialog());            // was missing on the saw, and the screen did not react any more
        saw.tap_proceed();
        saw.run_ms(500);
        CHECK(is_on_main_screen(saw));
        CHECK(sim.flash_writes == 0);
    }

    TEST_CASE("the screen does not wait for an answer if there is no memory for the question")
    {
        Saw saw;
        open_general(saw);
        tap_first(saw);
        tap_return(saw);
        sim.free_heap_blocks = {};
        tap_return(saw);
        saw.run_ms(300);
        CHECK_FALSE(saw.shows_dialog());
        CHECK(saw.has_logged("Not enough memory"));
        tap_save(saw);                          // still works
        CHECK(sim.flash_writes > 0);
    }

    TEST_CASE("discarded changes are gone")
    {
        Saw saw;
        open_general(saw);
        tap_first(saw);
        tap_return(saw);
        tap_return(saw);
        REQUIRE(saw.shows_dialog());
        saw.tap_proceed();
        saw.run_ms(500);
        CHECK(is_on_main_screen(saw));
        CHECK(sim.flash_writes == 0);
        saw.set_light(Light::Cold);
        saw.run_ms(300);
        CHECK(saw.is_strip_on());

        open_general(saw);                      // change only the other one
        tap_second(saw);
        tap_save(saw);
        CHECK(stored_settings<general_settings_t>("general").activate_backlight_with_cold_light);
        CHECK(stored_settings<general_settings_t>("general").activate_backlight_with_warm_light);
    }

    TEST_CASE("defaults are restored in all sections but need to be saved")
    {
        store_settings<job_settings_t>("jobs", [](auto& s) { s.log_feed_load = true; });
        store_settings<timeout_settings_t>("timeouts", [](auto& s) { s.task_shutdown_timeout = 5000; });
        Saw saw;
        saw.tap_settings();
        tap_defaults(saw);
        CHECK(saw.shows("Defaults have been restored. Save is required."));
        CHECK(sim.flash_writes == 0);
        saw.run_ms(3500);
        tap_save(saw);
        CHECK(saw.shows("Settings have been saved"));
        CHECK_FALSE(stored_settings<job_settings_t>("jobs").log_feed_load);
        CHECK(stored_settings<timeout_settings_t>("timeouts").task_shutdown_timeout == 2000);
    }

    TEST_CASE("saving right after restoring the defaults is confirmed")
    {
        Saw saw;
        saw.tap_settings();
        tap_defaults(saw);
        tap_save(saw);
        REQUIRE(sim.flash_writes > 0);
        CHECK(saw.shows("Settings have been saved"));
    }

    TEST_CASE("defaults are visible in the open section")
    {
        store_settings<timeout_settings_t>("timeouts", [](auto& s) { s.task_shutdown_timeout = 5000; });
        Saw saw;
        open_timeouts(saw);
        REQUIRE(saw.shows("5000"));
        tap_defaults(saw);
        CHECK(saw.shows("2000"));
    }

    TEST_CASE("save does nothing without changes")
    {
        Saw saw;
        saw.tap_settings();
        tap_save(saw);
        CHECK(sim.flash_writes == 0);
    }

    TEST_CASE("the settings do not open while the saw is busy")
    {
        Saw saw;
        saw.press(Button::Home);
        saw.run_ms(500);
        saw.tap_settings();
        saw.run_ms(500);
        CHECK(saw.shows("Cannot view settings while homing is in progress"));
        saw.run_until([&] { return !saw.is_motor_on(); });
        saw.run_ms(5000);                       // the message is gone
        saw.press(Button::Feed);
        saw.run_ms(1500);
        saw.tap_settings();
        saw.run_ms(500);
        CHECK(saw.shows("Cannot view settings while automated cutting is in progress"));
        CHECK(saw.is_moving());
    }

    TEST_CASE("the blade and the feed do not start while the settings are open")
    {
        Saw saw;
        saw.tap_settings();
        for(Button button : { Button::Start, Button::Feed, Button::Home })
        {
            saw.press(button);
            saw.run_ms(1000);
            CHECK_FALSE(saw.is_blade_on());
            CHECK_FALSE(saw.is_motor_on());
        }
        tap_return(saw);
        saw.press(Button::Start);
        saw.run_ms(800);
        CHECK(saw.is_blade_on());
    }

    TEST_CASE("the controller restarts after a confirmation")
    {
        Saw saw;
        open_general(saw);
        CHECK(saw.shows("Restart Controller"));
        tap_restart(saw);
        saw.run_ms(200);
        CHECK(saw.shows_dialog());
        CHECK(saw.shows("Restart the"));
        CHECK(sim.restarts == 0);
        saw.tap_proceed();
        saw.run_ms(200);
        CHECK(sim.restarts == 1);
        CHECK(sim.flash_writes == 0);
        CHECK(saw.has_logged("Restarting the controller"));
    }

    TEST_CASE("cancel leads back to the general settings and keeps the changes")
    {
        Saw saw;
        open_general(saw);
        tap_first(saw);
        tap_restart(saw);
        saw.run_ms(200);
        CHECK(saw.shows("Discard changes and"));
        saw.tap_cancel();
        saw.run_ms(500);
        CHECK_FALSE(saw.shows_dialog());
        CHECK(saw.shows("Restart Controller"));
        CHECK(saw.shows(settings_controls, 353, 58, 127, 143));
        CHECK(sim.restarts == 0);
        tap_save(saw);
        CHECK_FALSE(stored_settings<general_settings_t>("general").activate_backlight_with_cold_light);
        tap_return(saw);
        tap_return(saw);
        saw.run_ms(500);
        CHECK(is_on_main_screen(saw));
    }

    TEST_CASE("a long touch on restart does not answer the confirmation")
    {
        Saw saw;
        open_general(saw);
        saw.tap(100, 215, 1500);                // Proceed appears at the same place
        saw.run_ms(300);
        CHECK(sim.restarts == 0);
        CHECK(saw.shows_dialog());
    }

    TEST_CASE("an emergency stop while the restart is confirmed stays on the display")
    {
        Saw saw;
        open_general(saw);
        tap_restart(saw);
        saw.run_ms(200);
        saw.set_emergency_stop(true);
        saw.run_ms(500);
        saw.tap_cancel();
        saw.run_ms(500);
        CHECK(sim.restarts == 0);
        CHECK(saw.shows_emergency());
    }

    TEST_CASE("the dynamic feeding settings can be changed and saved")
    {
        Saw saw;
        saw.tap_settings();
        CHECK(saw.shows(settings_dynamic_feeding, 88 + 8, 95 + 8 + 75, 59, 59));
        tap_return(saw);
        open_dynamic_feeding(saw);
        CHECK(saw.shows(" - Dynamic Feeding"));
        CHECK(saw.shows("Stall Limit Percent"));
        CHECK(saw.shows("70"));
        CHECK(saw.shows("85"));
        CHECK(saw.shows("2000"));
        CHECK(saw.shows("Aluminum Feed X100"));
        CHECK(saw.shows("160"));
        CHECK(saw.shows("Gullet Fill Percent"));
        saw.tap(315, 95 + 125 + 10);            // the last one is still inside of the work area
        saw.turn_wheel(2);
        CHECK(saw.shows("5"));
        saw.tap(315, 105);
        saw.turn_wheel(1);
        CHECK(saw.shows("75"));
        tap_save(saw);
        CHECK(stored_settings<feeding_settings_t>("feeding").stall_limit_percent == 75);
        CHECK(stored_settings<feeding_settings_t>("feeding").gullet_fill_percent == 5);
        CHECK(Config::Feeding().stall_limit_percent == 75);
        tap_defaults(saw);
        tap_save(saw);
        CHECK(stored_settings<feeding_settings_t>("feeding").stall_limit_percent == 70);
        CHECK(stored_settings<feeding_settings_t>("feeding").stall_clear_time == 2000);
    }

    TEST_CASE("the materials can be changed and saved")
    {
        Saw saw;
        saw.tap_settings();
        CHECK(saw.shows(settings_materials, 88 + 8 + 87, 95 + 8 + 75, 59, 59));
        saw.tap(220, 210);
        CHECK(saw.shows(" - Materials"));
        CHECK(saw.shows("Aluminum"));
        CHECK(saw.shows("Chip Load Millionths"));
        CHECK(saw.shows("200"));
        saw.tap(250, 105);                      // open the list
        CHECK(saw.shows("Plastic"));
        CHECK_FALSE(saw.shows("Chip Load Millionths"));
        saw.tap(150, 95 + 14 + 28 * 4);
        CHECK(saw.shows("Stainless Steel"));
        CHECK(saw.shows("150"));
        CHECK(saw.shows("120"));
        saw.tap(315, 137);                      // chip load
        saw.turn_wheel(-2);
        CHECK(saw.shows("130"));
        tap_save(saw);
        const auto stored = stored_settings<material_settings_t>("materials");
        CHECK(stored.items[4].chip_load_millionths == 130);
        CHECK(stored.items[4].max_blade_speed == 120);
        CHECK(stored.items[0].chip_load_millionths == 200);
        CHECK(Config::Materials().items[4].chip_load_millionths == 130);
        tap_defaults(saw);
        CHECK(saw.shows("Stainless Steel"));    // still the same material
        CHECK(saw.shows("150"));
        tap_save(saw);
        CHECK(stored_settings<material_settings_t>("materials").items[4].chip_load_millionths == 150);
        CHECK(stored_settings<material_settings_t>("materials").items[5].chip_load_millionths == 300);
    }

    TEST_CASE("the name of a blade follows its teeth")
    {
        Saw saw;
        saw.tap_settings();
        CHECK(saw.shows(settings_blades, 88 + 8 + 174, 95 + 8 + 75, 59, 59));
        saw.tap(305, 210);
        CHECK(saw.shows("1: 3 TPI"));
        saw.tap(250, 105);
        saw.turn_wheel(7);
        saw.tap(150, 95 + 14 + 28 * 5);
        CHECK(saw.shows("8: 24 TPI"));
        saw.tap(315, 137);
        saw.turn_wheel(-4);
        CHECK(saw.shows("8: 20/24 TPI"));
        tap_save(saw);
        CHECK(stored_settings<blade_settings_t>("blades").items[7].teeth_per_inch_min == 20);
        CHECK(stored_settings<blade_settings_t>("blades").items[0].teeth_per_inch_min == 3);
        tap_return(saw);
        tap_return(saw);
        saw.run_ms(500);
        CHECK(is_on_main_screen(saw));
    }

    TEST_CASE("looking at the libraries does not change anything")
    {
        Saw saw;
        saw.tap_settings();
        saw.tap(220, 210);
        saw.tap(250, 105);
        saw.turn_wheel(3);
        saw.tap(150, 95 + 14);
        tap_return(saw);
        tap_return(saw);
        saw.run_ms(500);
        CHECK_FALSE(saw.shows_dialog());
        CHECK(is_on_main_screen(saw));
    }

    TEST_CASE("only the general settings have the restart button")
    {
        Saw saw;
        open_jobs(saw);
        CHECK_FALSE(saw.shows("Restart Controller"));
        tap_restart(saw);
        tap_return(saw);
        open_timeouts(saw);
        tap_restart(saw);
        saw.run_ms(200);
        CHECK_FALSE(saw.shows_dialog());
    }

    TEST_CASE("the switches do not draw over the settings")
    {
        Saw saw;
        saw.tap_settings();
        REQUIRE(saw.shows(settings_jobs, 88 + 8 + 87, 95 + 8, 59, 59));
        saw.set_air(Mode::On);
        saw.run_ms(300);
        CHECK(saw.is_air_open());
        CHECK(saw.shows(settings_jobs, 88 + 8 + 87, 95 + 8, 59, 59));
    }
}
