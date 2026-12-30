// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

#ifndef _FEED_MODEL_H_
#define _FEED_MODEL_H_

#include "Arduino.h"
#include "src/config/config.h"

/**
 * @brief What keeps the feed from being any faster
 */
enum class FEED_LIMIT : uint8_t
{
    CHIP_LOAD,
    WIDEST_GAP,
    GULLET,
    FORCE,
    TOP_SPEED,          // of the saw
    TOO_SLOW,           // the saw cannot feed this slowly
    NO_BLADE_SPEED      // the blade speed has not been set
};
using feed_limit_t = FEED_LIMIT;

/**
 * @brief A cut, as entered in the feed setup
 */
typedef struct
{
    material_t material;
    blade_t blade;
    float blade_speed;          // feet per minute
    float aluminum_ipm;            // the fastest feed for aluminum of 1 inch on this saw
    float gullet_fill;          // how much of the square of the pitch a chip can fill, before it curls
    float height;               // of the stock, along the blade, in inches
    float min_ipm;              // what the saw can do
    float max_ipm;
} feed_input_t;

/**
 * @brief The feed for a cut
 */
typedef struct
{
    float ipm;                  // 0 if there is none
    feed_limit_t limit;
    float teeth_in_cut;
    float chip;                 // of an average tooth, in inches
    bool is_blade_too_fast;     // for the material
    bool has_few_teeth;         // in the cut
    bool is_chip_thin;
    bool is_usable() const { return ipm > 0; }
} feed_result_t;

/**
 * @brief Calculates the feed to start a cut with. It is the slowest of four:
 *          - the chip load of the material, for the average pitch
 *          - the chip behind the widest gap of a mixed pitch blade, which can be larger than the chip load
 *          - what fits into the smallest gullet on the way through the stock
 *          - the feed force that the saw can take. It grows with the feed, the height and the material.
 */
feed_result_t calculate_feed(const feed_input_t& input);

#endif // _FEED_MODEL_H_
