// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

#include <doctest.h>
#include <regex>
#include "support/simulator.h"
#include "src/logging/SerialLogger.h"

extern void* (*gen_malloc)(size_t);         // from SerialLogger.cpp

/**
 * @brief Returns what was written to the serial port since the last call
 */
static std::string sent()
{
    std::string text;
    std::swap(text, HardwareSerial::output());
    return text;
}

static bool is_line(const std::string& text, const std::string& level_and_message)
{
    static const std::regex TIME(R"(^; \d{4}/\d{1,2}/\d{1,2} \d{2}:\d{2}:\d{2} )");
    return std::regex_search(text, TIME) && std::regex_replace(text, TIME, "") == level_and_message + "\r\n";
}

TEST_SUITE("logger")
{
    TEST_CASE("a line has the time and the level and the message")
    {
        sent();
        Logger.Info("hi");
        CHECK(is_line(sent(), "[INFO] hi"));
        Logger.Error("oh no");
        CHECK(is_line(sent(), "[ERROR] oh no"));
        CHECK(Logger.Info_f("%s %d", "ab", 42) == 5);
        CHECK(is_line(sent(), "[INFO] ab 42"));
        CHECK(Logger.Error_f("0x%04X", 0xBE) == 6);
        CHECK(is_line(sent(), "[ERROR] 0x00BE"));
        Logger.Info("");
        CHECK(is_line(sent(), "[INFO] "));
    }

    TEST_CASE("percent signs in a message are not a format")
    {
        sent();
        Logger.Info("100% fine %s");
        CHECK(is_line(sent(), "[INFO] 100% fine %s"));
    }

    TEST_CASE("lines of any length are complete")
    {
        sent();
        for(size_t length = 0; length < 700; length++)
        {
            CAPTURE(length);
            const std::string message(length, 'q');
            REQUIRE(Logger.Info_f("%s", message.c_str()) == length);
            REQUIRE(is_line(sent(), "[INFO] " + message));
        }
    }

    TEST_CASE("the speed is 115200 baud and can be changed")
    {
        CHECK(HardwareSerial::speed() == 115200);
        Logger.SetSpeed(921600);
        CHECK(HardwareSerial::speed() == 921600);
    }

    // Known issue: the lock is not given back, so the next message waits forever.
    TEST_CASE("the logger still works after it ran out of memory" * doctest::should_fail())
    {
        gen_malloc = [](size_t) -> void* { return nullptr; };
        CHECK(Logger.Info_f("%d", 1) == 0);
        gen_malloc = malloc;
        sent();
        Logger.Info("hi");                      // throws, as the simulator notices the wait
        CHECK(is_line(sent(), "[INFO] hi"));
    }
}
