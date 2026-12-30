// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

#include "support/saw.h"
#include "support/stored_settings.h"

TEST_SUITE("stored settings")
{
    TEST_CASE("stored settings are used after switching on")
    {
        store_settings<general_settings_t>("general", [](auto& s) { s.activate_backlight_with_warm_light = true; });
        store_settings<job_settings_t>("jobs", [](auto& s) { s.log_feed_load = true; });
        store_settings<timeout_settings_t>("timeouts", [](auto& s) { s.task_shutdown_timeout = 3300; });
        Config::initialize();
        CHECK(Config::General().activate_backlight_with_warm_light);
        CHECK(Config::General().activate_backlight_with_cold_light);
        CHECK(Config::Jobs().log_feed_load);
        CHECK(Config::Timeouts().task_shutdown_timeout == 3300);
        CHECK(Config::Feeding().stall_limit_percent == 70);     // not stored, like after an update that adds a section
        CHECK(HardwareSerial::output().find("[ERROR]") == std::string::npos);
    }

    TEST_CASE("a new controller uses the defaults and does not write anything")
    {
        Config::initialize();
        CHECK(Config::General().activate_backlight_with_cold_light);
        CHECK_FALSE(Config::General().activate_backlight_with_warm_light);
        CHECK_FALSE(Config::Jobs().use_task_for_manual_feeding);
        CHECK_FALSE(Config::Jobs().log_feed_load);
        CHECK(Config::Timeouts().task_shutdown_timeout == 2000);
        CHECK(sim.flash_writes == 0);
    }

    TEST_CASE("what is saved can be loaded again")
    {
        Config::initialize();
        Config::Timeouts().task_shutdown_timeout = 4100;
        Config::Jobs().log_feed_load = true;
        Config::save();
        const auto saved = sim.flash;
        REQUIRE(saved.size() == 7);

        // the tests make the same bytes from the same settings, and the test above shows that those can be loaded
        store_settings<general_settings_t>("general", [](auto&) {});
        store_settings<job_settings_t>("jobs", [](auto& s) { s.log_feed_load = true; });
        store_settings<timeout_settings_t>("timeouts", [](auto& s) { s.task_shutdown_timeout = 4100; });
        store_settings<feeding_settings_t>("feeding", [](auto&) {});
        store_settings<setup_settings_t>("setup", [](auto&) {});
        store_settings<material_settings_t>("materials", [](auto&) {});
        store_settings<blade_settings_t>("blades", [](auto&) {});
        const auto jobs = stored_settings<job_settings_t>("jobs");
        CHECK(jobs.log_feed_load);
        const size_t start = offsetof(settings_t, crc) + 4;
        for(const auto& [key, bytes] : saved)
        {
            CAPTURE(key);
            uint32_t crc;
            memcpy(&crc, bytes.data() + offsetof(settings_t, crc), sizeof(crc));
            CHECK(crc == esp_crc32_le(0, bytes.data() + start, static_cast<uint32_t>(bytes.size() - start)));
            CHECK(bytes.size() == sim.flash[key].size());
        }
    }

    TEST_CASE("a library item outside of its limits gets its own default back")
    {
        store_settings<blade_settings_t>("blades", [](auto& s) { s.items[2].teeth_per_inch_min = 0; s.items[2].teeth_per_inch_max = 11; });
        Config::initialize();
        CHECK(Config::Blades().items[2].teeth_per_inch_min == 6);
        CHECK(Config::Blades().items[2].teeth_per_inch_max == 11);
    }

    TEST_CASE("damaged settings are not used")
    {
        store_settings<timeout_settings_t>("timeouts", [](auto& s) { s.task_shutdown_timeout = 3300; });
        sim.flash["config/timeouts"].back() ^= 1;
        Config::initialize();
        CHECK(Config::Timeouts().task_shutdown_timeout == 2000);
        CHECK(HardwareSerial::output().find("CRC of stored timeouts does not match") != std::string::npos);
    }

    TEST_CASE("settings from another version are not used")
    {
        store_settings<timeout_settings_t>("timeouts", [](auto& s) { s.version = 2; s.task_shutdown_timeout = 3300; });
        Config::initialize();
        CHECK(Config::Timeouts().task_shutdown_timeout == 2000);
        CHECK(HardwareSerial::output().find("Version mismatch for settings timeouts") != std::string::npos);
    }

    TEST_CASE("settings of something else are not used")
    {
        store_settings<timeout_settings_t>("timeouts", [](auto& s) { s.magic = 1; s.task_shutdown_timeout = 3300; });
        Config::initialize();
        CHECK(Config::Timeouts().task_shutdown_timeout == 2000);
        CHECK(HardwareSerial::output().find("Magic cookie mismatch for settings timeouts") != std::string::npos);
    }

    TEST_CASE("settings with another size are not used")
    {
        store_settings<timeout_settings_t>("timeouts", [](auto& s) { s.task_shutdown_timeout = 3300; });
        sim.flash["config/timeouts"].push_back(0);
        Config::initialize();
        CHECK(Config::Timeouts().task_shutdown_timeout == 2000);
        CHECK(HardwareSerial::output().find("Length of settings section timeouts is incorrect. Expecting 80, got 81") != std::string::npos);
    }

    TEST_CASE("one bad section does not affect the others")
    {
        store_settings<job_settings_t>("jobs", [](auto& s) { s.log_feed_load = true; });
        sim.flash["config/general"] = { 1, 2, 3 };
        Config::initialize();
        CHECK(Config::Jobs().log_feed_load);
        CHECK(Config::General().activate_backlight_with_cold_light);
    }

    TEST_CASE("a number below its minimum gets the default")
    {
        store_settings<timeout_settings_t>("timeouts", [](auto& s) { s.task_shutdown_timeout = 1499; });
        Config::initialize();
        CHECK(Config::Timeouts().task_shutdown_timeout == 2000);
        CHECK(HardwareSerial::output().find("Stored value 1499 for task_shutdown_timeout") != std::string::npos);
    }

    TEST_CASE("a number above its maximum gets the default")
    {
        store_settings<timeout_settings_t>("timeouts", [](auto& s) { s.task_shutdown_timeout = 10001; });
        Config::initialize();
        CHECK(Config::Timeouts().task_shutdown_timeout == 2000);
    }

    TEST_CASE("the limits themselves are valid")
    {
        store_settings<timeout_settings_t>("timeouts", [](auto& s) { s.task_shutdown_timeout = 10000; });
        Config::initialize();
        CHECK(Config::Timeouts().task_shutdown_timeout == 10000);
    }

    TEST_CASE("a check box that was stored by an older version without it gets the default")
    {
        // those versions left the reserved bytes as they were
        store_settings<job_settings_t>("jobs", [](auto& s)
        {
            s.use_task_for_manual_feeding = true;
            memset(&s.log_feed_load, 0xA5, 1);
        });
        Config::initialize();
        CHECK(Config::Jobs().use_task_for_manual_feeding);
        CHECK_FALSE(Config::Jobs().log_feed_load);
    }

    TEST_CASE("the log lists all settings")
    {
        Config::initialize();
        Config::print();
        const std::string& log = HardwareSerial::output();
        for(const char* line : { "activate_backlight_with_cold_light: true", "activate_backlight_with_warm_light: false",
            "use_task_for_manual_feeding: false", "log_feed_load: false", "task_shutdown_timeout: 2000" })
        {
            CAPTURE(line);
            CHECK(log.find(line) != std::string::npos);
        }
        CHECK(log.find("configuration has not been loaded") == std::string::npos);
    }
}
