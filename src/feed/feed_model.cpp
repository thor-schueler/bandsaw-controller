// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

#include "feed_model.h"
#include <algorithm>

/**
 * @brief Calculates the feed to start a cut with.
 */
feed_result_t calculate_feed(const feed_input_t& input)
{
    // The two values can be entered in any order.
    const float coarse = std::min(input.blade.teeth_per_inch_min, input.blade.teeth_per_inch_max);
    const float fine = std::max(input.blade.teeth_per_inch_min, input.blade.teeth_per_inch_max);
    const float average = (coarse + fine) / 2;
    const float chip_load = input.material.chip_load_millionths / 1e6f;
    const float travel = input.blade_speed * 12;        // of the blade in inches per minute

    feed_result_t result = {};
    result.teeth_in_cut = input.height * average;
    result.is_blade_too_fast = input.material.max_blade_speed > 0 && input.blade_speed > input.material.max_blade_speed;
    result.has_few_teeth = result.teeth_in_cut < input.blade.min_teeth_in_cut;
    if(input.blade_speed <= 0)
    {
        result.limit = FEED_LIMIT::NO_BLADE_SPEED;
        return result;
    }

    // Each limit is a slope: how far the stock may move per inch that the blade travels. The chip of a tooth is the slope
    // times the gap in front of it.
    const struct { feed_limit_t limit; float slope; } limits[] =
    {
        { FEED_LIMIT::CHIP_LOAD, chip_load * average },
        { FEED_LIMIT::WIDEST_GAP, chip_load * input.blade.widest_gap_percent / 100.0f * coarse },
        { FEED_LIMIT::GULLET, input.gullet_fill / (input.height * fine) },
                // slope * pitch * height <= gullet_fill * pitch^2. The smallest gap fills up first.
        { FEED_LIMIT::FORCE, input.aluminum_ipm / travel * 100.0f / input.material.feed_force_percent / input.height }
                // the chips of all teeth in the cut add up to slope * height, whatever the pitch is. The saw takes as much force as
                // for the aluminum that aluminum_ipm was measured with. The blade speed cancels out.
    };
    const auto& lowest = *std::min_element(std::begin(limits), std::end(limits), [](const auto& a, const auto& b) { return a.slope < b.slope; });

    result.limit = lowest.limit;
    result.ipm = lowest.slope * travel;
    if(result.ipm > input.max_ipm)
    {
        result.limit = FEED_LIMIT::TOP_SPEED;
        result.ipm = input.max_ipm;
    }
    result.chip = result.ipm / travel / average;
    result.is_chip_thin = result.chip * 1e6f < input.material.min_chip_millionths;
    if(result.ipm < input.min_ipm)
    {
        result.limit = FEED_LIMIT::TOO_SLOW;
        result.ipm = 0;
    }
    return result;
}
