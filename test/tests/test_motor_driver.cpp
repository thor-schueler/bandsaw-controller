// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

#include <LovyanGFX.hpp>
#include <TMCStepper.h>
#include "support/saw.h"

/**
 * @brief How far the carriage moves in 5 seconds of a feed at 400 steps per second
 */
static double feed_distance(Saw& saw)
{
    saw.press(Button::Feed);
    saw.run_ms(5000);
    const double start = saw.position();
    saw.run_ms(5000);
    return saw.position() - start;
}

TEST_SUITE("motor driver")
{
    // The driver gets its power from the saw, the ESP32 can also get it from USB.
    TEST_CASE("the feed has the right speed after the driver has lost its power")
    {
        Saw saw;
        driver.lose_power();
        CHECK(feed_distance(saw) == doctest::Approx(2000).epsilon(0.01));
        CHECK(driver.current_ma == 2000);
        CHECK(driver.stall_threshold == 50);
        CHECK(saw.has_logged("TMC2209 has lost its configuration"));
    }

    TEST_CASE("homing has the right speed after the driver has lost its power")
    {
        Saw saw({ .position = 15000 });
        driver.lose_power();
        saw.press(Button::Home);
        saw.run_ms(3000);
        const double start = saw.position();
        saw.run_ms(1000);
        CHECK(start - saw.position() == doctest::Approx(3200).epsilon(0.01));
    }

    TEST_CASE("the handwheel moves the carriage as far as before after the driver has lost its power")
    {
        Saw saw;
        saw.turn_wheel(10);
        saw.run_ms(3000);
        const double before = saw.position() - 10000;
        driver.lose_power();
        saw.turn_wheel(-1);
        saw.run_ms(6000);
        const double start = saw.position();
        saw.turn_wheel(10);
        saw.run_ms(3000);
        CHECK(saw.position() - start == doctest::Approx(before).epsilon(0.1));
    }

    TEST_CASE("the driver is set up at the first movement if it had no power at startup")
    {
        driver.is_disconnected = true;
        Saw saw;
        driver.is_disconnected = false;
        driver.lose_power();
        CHECK(feed_distance(saw) == doctest::Approx(2000).epsilon(0.01));
    }

    TEST_CASE("a driver that keeps its configuration is left alone")
    {
        Saw saw;
        CHECK(feed_distance(saw) == doctest::Approx(2000).epsilon(0.01));
        CHECK_FALSE(saw.has_logged("TMC2209 has lost its configuration"));
    }

    TEST_CASE("the log says so if the driver does not answer")
    {
        Saw saw;
        driver.is_disconnected = true;
        saw.press(Button::Feed);
        saw.run_ms(3000);
        CHECK(saw.has_logged("TMC2209 does not accept its configuration"));
    }
}
