// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

#include <doctest.h>
#include "src/feed/feed_model.h"

/** 200 millionths of an inch per tooth, 10 teeth per inch, 100 feet per minute, 1 inch high. Nothing else limits it. */
static feed_input_t easy_cut()
{
    feed_input_t cut = {};
    cut.material = { .chip_load_millionths = 200, .max_blade_speed = 300, .feed_force_percent = 100, .min_chip_millionths = 50 };
    cut.blade = { .teeth_per_inch_min = 10, .teeth_per_inch_max = 10, .widest_gap_percent = 150, .min_teeth_in_cut = 3 };
    cut.blade_speed = 100;
    cut.aluminum_ipm = 50;
    cut.gullet_fill = 0.03f;
    cut.height = 1;
    cut.min_ipm = 0.14f;
    cut.max_ipm = 100;
    return cut;
}

TEST_SUITE("feed model")
{
    TEST_CASE("the feed is chip load times pitch times blade speed")
    {
        const feed_result_t result = calculate_feed(easy_cut());
        CHECK(result.ipm == doctest::Approx(0.0002 * 10 * 100 * 12));
        CHECK(result.limit == FEED_LIMIT::CHIP_LOAD);
        CHECK(result.teeth_in_cut == doctest::Approx(10));
        CHECK(result.chip == doctest::Approx(0.0002));
        CHECK_FALSE(result.is_blade_too_fast);
    }

    TEST_CASE("the height does not matter as long as the chip load is the limit")
    {
        feed_input_t cut = easy_cut();
        cut.height = 0.125f;
        CHECK(calculate_feed(cut).ipm == doctest::Approx(2.4));
        CHECK(calculate_feed(cut).teeth_in_cut == doctest::Approx(1.25));
    }

    TEST_CASE("a mixed pitch counts with its average in either order")
    {
        feed_input_t cut = easy_cut();
        cut.blade.teeth_per_inch_min = 8;
        cut.blade.teeth_per_inch_max = 12;
        CHECK(calculate_feed(cut).ipm == doctest::Approx(2.4));
        CHECK(calculate_feed(cut).limit == FEED_LIMIT::CHIP_LOAD);
        std::swap(cut.blade.teeth_per_inch_min, cut.blade.teeth_per_inch_max);
        CHECK(calculate_feed(cut).ipm == doctest::Approx(2.4));
    }

    TEST_CASE("a much wider gap slows the feed down")
    {
        feed_input_t cut = easy_cut();
        cut.blade.teeth_per_inch_min = 5;
        cut.blade.teeth_per_inch_max = 15;
        const feed_result_t result = calculate_feed(cut);
        CHECK(result.limit == FEED_LIMIT::WIDEST_GAP);
        CHECK(result.ipm / 1200 / 5 == doctest::Approx(0.0003));       // the chip behind the gap of 1/5 inch
    }

    TEST_CASE("tall stock is limited by the gullets")
    {
        feed_input_t cut = easy_cut();
        cut.height = 4;
        const feed_result_t result = calculate_feed(cut);
        CHECK(result.limit == FEED_LIMIT::GULLET);
        CHECK(result.chip * 4 == doctest::Approx(0.03 * 0.1 * 0.1));    // area of the chip and of the gullet
    }

    TEST_CASE("hard stock is limited by the feed force")
    {
        feed_input_t cut = easy_cut();
        cut.aluminum_ipm = 0.8f;
        CHECK(calculate_feed(cut).limit == FEED_LIMIT::FORCE);
        CHECK(calculate_feed(cut).ipm == doctest::Approx(0.8));
        cut.blade_speed = 250;                  // the feed was measured on the saw, whatever its blade speed is
        CHECK(calculate_feed(cut).ipm == doctest::Approx(0.8));
        cut.material.feed_force_percent = 200;
        cut.height = 2;
        CHECK(calculate_feed(cut).ipm == doctest::Approx(0.2));
    }

    TEST_CASE("the defaults cut aluminum of 2 inch with 0.8 IPM and steel slower")
    {
        feed_input_t cut = easy_cut();
        cut.material = material_settings_t().items[0];
        cut.blade = blade_settings_t().items[3];
        cut.aluminum_ipm = feeding_settings_t().aluminum_feed_x100 / 100.0f;
        cut.height = 2;
        for(const int speed : { 80, 100, 200, 300 })
        {
            CAPTURE(speed);
            cut.blade_speed = speed;
            CHECK(calculate_feed(cut).ipm == doctest::Approx(0.8));
            CHECK(calculate_feed(cut).is_chip_thin);        // as seen on the saw
        }
        cut.blade_speed = 100;
        cut.blade = blade_settings_t().items[1];
        CHECK(calculate_feed(cut).ipm == doctest::Approx(0.8));
        CHECK_FALSE(calculate_feed(cut).is_chip_thin);
        cut.height = 1;
        cut.material = material_settings_t().items[2];
        CHECK(calculate_feed(cut).ipm == doctest::Approx(0.64));
        cut.height = 0.125f;
        CHECK(calculate_feed(cut).limit == FEED_LIMIT::CHIP_LOAD);
    }

    TEST_CASE("the limits follow the settings")
    {
        feed_input_t cut = easy_cut();
        cut.height = 4;
        const float ipm = calculate_feed(cut).ipm;
        cut.gullet_fill = 0.02f;
        CHECK(calculate_feed(cut).ipm == doctest::Approx(ipm * 2 / 3));

        cut = easy_cut();
        cut.blade.teeth_per_inch_min = 5;
        cut.blade.teeth_per_inch_max = 15;
        cut.blade.widest_gap_percent = 100;
        CHECK(calculate_feed(cut).ipm == doctest::Approx(0.0002 * 5 * 1200));

        cut = easy_cut();
        CHECK_FALSE(calculate_feed(cut).has_few_teeth);
        cut.blade.min_teeth_in_cut = 11;
        CHECK(calculate_feed(cut).has_few_teeth);
        CHECK_FALSE(calculate_feed(cut).is_chip_thin);
        cut.material.min_chip_millionths = 210;
        CHECK(calculate_feed(cut).is_chip_thin);
    }

    TEST_CASE("the feed stays within what the saw can do")
    {
        feed_input_t cut = easy_cut();
        cut.max_ipm = 2;
        CHECK(calculate_feed(cut).ipm == doctest::Approx(2));
        CHECK(calculate_feed(cut).limit == FEED_LIMIT::TOP_SPEED);
        CHECK(calculate_feed(cut).chip == doctest::Approx(2.0 / 12000));
        cut.blade_speed = 5;
        CHECK(calculate_feed(cut).limit == FEED_LIMIT::TOO_SLOW);
        CHECK_FALSE(calculate_feed(cut).is_usable());
    }

    TEST_CASE("there is no feed without the blade speed")
    {
        feed_input_t cut = easy_cut();
        cut.blade_speed = 0;
        CHECK(calculate_feed(cut).limit == FEED_LIMIT::NO_BLADE_SPEED);
        CHECK_FALSE(calculate_feed(cut).is_usable());
    }

    TEST_CASE("a fast blade is reported unless the material has no limit")
    {
        feed_input_t cut = easy_cut();
        cut.blade_speed = 301;
        CHECK(calculate_feed(cut).is_blade_too_fast);
        cut.material.max_blade_speed = 0;
        CHECK_FALSE(calculate_feed(cut).is_blade_too_fast);
    }
}
