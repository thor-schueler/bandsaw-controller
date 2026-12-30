// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

#ifndef _CONFIG_H_
#define _CONFIG_H_


#include "Arduino.h"
#include <iterator>
#include <limits>
#include <type_traits>
#include "src/logging/SerialLogger.h"

enum class field_type_t
{
    bool_t,
    uint8_t,
    uint16_t,
    uint32_t,
    float_t
};

typedef struct FIELD_INFO
{
    const char* name;
    size_t offset;
    size_t size;
    field_type_t type;
    const char* format_string;
    uint32_t min;           // smallest permitted value (integer types only)
    uint32_t max;           // largest permitted value (integer types only)
    uint32_t step;          // amount a single wheel click changes the value (integer types only)
} field_info_t;
    
#define FIELD_bool  field_type_t::bool_t
#define FIELD_uint8_t  field_type_t::uint8_t
#define FIELD_uint16_t field_type_t::uint16_t
#define FIELD_uint32_t field_type_t::uint32_t
#define FIELD_float field_type_t::float_t


#define FIELD_bool_FORMAT      "   %s: %s"
#define FIELD_uint8_t_FORMAT   "   %s: %u"
#define FIELD_uint16_t_FORMAT  "   %s: %u"
#define FIELD_uint32_t_FORMAT  "   %s: %u"
#define FIELD_float_FORMAT     "   %s: %.3f"


/** Settings base structure. You should not use this directly. */
typedef struct SETTINGS
{
    uint32_t magic = 0xCAFEBABE;
    uint8_t version = 1;
    uint32_t crc = 0;
} settings_t;
struct GENERAL_SETTINGS;
struct TIMEOUT_SETTINGS;
struct JOB_SETTINGS;
struct FEEDING_SETTINGS;
struct SETUP_SETTINGS;

/*
 * Field definitions: X(settings_type, member_type, name, default, min, max, step)
 * Stored values outside of [min, max] are reset to the default when loading. step only applies to integer settings.
 * Boolean settings should use 0, 1, 1.
 */
#define DECLARE(settings_type, member_type, name, value, min_value, max_value, step_size) member_type name = value;
#define GENERAL_FIELDS(X)  \
    X(GENERAL_SETTINGS, bool, activate_backlight_with_cold_light , true, 0, 1, 1) \
    X(GENERAL_SETTINGS, bool, activate_backlight_with_warm_light, false, 0, 1, 1) 

/*
 * task_shutdown_timeout (ms): the homing and cutting tasks can sit in a 1000ms delay before they are able to exit, so 
 * the minimum needs to stay above that. The maximum bounds how long the UI can block on a task that does not exit.
 */
#define TIMEOUT_FIELDS(X) \
    X(TIMEOUT_SETTINGS, uint16_t, task_shutdown_timeout , 2000, 1500, 10000, 100) 

#define JOBS_FIELDS(X) \
    X(JOB_SETTINGS, bool, use_task_for_manual_feeding, false, 0, 1, 1) \
    X(JOB_SETTINGS, bool, log_feed_load, false, 0, 1, 1)

/*
 * All percentages are shares of the load reading without stock at the same feed speed. A lower reading means more load.
 * stall_limit_percent: a reading at or below this is a stall risk.
 * stall_clear_percent: the smoothed reading has to stay above this before the warning goes away. Never less than the limit.
 * stall_clear_time (ms): for how long.
 *
 * blade_speed (feet per minute): how fast the blade runs. The saw cannot measure or change it. 0 means not known yet, then
 * the feed setup does not suggest a feed.
 * aluminum_feed_x100 (1/100 inch per minute): the fastest feed at which this saw cuts aluminum of 1 inch without the 
 * slide binding or the blade drifting. The feed setup works out the limit for other materials and heights from it.
 * The default comes from a round bar of 2 inch: 0.8 IPM was fine, and 1.5 IPM deflected the slide.
 * gullet_fill_percent: how much of the square of the tooth pitch the chip of one tooth can fill, before it curls. A gullet has
 * about 30% of it, and the curled chip needs about ten times its own room. An estimate, but the cutting rates and pitches that
 * blade charts recommend for stock of 1 to 8 inches stay between 1% and 4% as well.
 */
#define FEEDING_FIELDS(X) \
    X(FEEDING_SETTINGS, uint8_t, stall_limit_percent, 70, 30, 90, 5) \
    X(FEEDING_SETTINGS, uint8_t, stall_clear_percent, 85, 40, 95, 5) \
    X(FEEDING_SETTINGS, uint16_t, stall_clear_time, 2000, 500, 10000, 500) \
    X(FEEDING_SETTINGS, uint16_t, blade_speed, 0, 0, 5000, 5) \
    X(FEEDING_SETTINGS, uint16_t, aluminum_feed_x100, 160, 15, 295, 5) \
    X(FEEDING_SETTINGS, uint8_t, gullet_fill_percent, 3, 1, 20, 1)

/*
 * What was used last in the feed setup. This section is not part of the settings screen.
 * material, blade: index in the libraries below.
 * height_sixteenths: height of the stock in 1/16 inch
 */
#define SETUP_FIELDS(X) \
    X(SETUP_SETTINGS, uint8_t, material, 0, 0, MATERIAL_COUNT - 1, 1) \
    X(SETUP_SETTINGS, uint8_t, blade, 3, 0, BLADE_COUNT - 1, 1) \
    X(SETUP_SETTINGS, uint16_t, height_sixteenths, 16, 1, 128, 1)

/*
 * The libraries for the feed setup. Each is a settings section with a list of items that all have the same fields:
 * X(item_type, member_type, name, min, max, step). The defaults are in MATERIAL_SETTINGS and BLADE_SETTINGS.
 *
 * chip_load_millionths (inch): the chip that a tooth should cut
 * max_blade_speed (feet per minute): the feed setup warns if the blade is faster. 0 means no limit.
 * feed_force_percent: how hard the stock has to be pushed for the same cut, compared with aluminum
 * min_chip_millionths (inch): the feed setup warns below this. The teeth start to rub instead of cutting. An
 * estimate: half of the chip load.
 */
#define MATERIAL_FIELDS(X) \
    X(material_t, uint16_t, chip_load_millionths, 10, 2000, 10) \
    X(material_t, uint16_t, max_blade_speed, 0, 5000, 10) \
    X(material_t, uint16_t, feed_force_percent, 5, 1000, 5) \
    X(material_t, uint16_t, min_chip_millionths, 0, 500, 10)

/*
 * teeth_per_inch_min, teeth_per_inch_max: the same value for a blade with an even pitch. 10 and 14 for a 10/14 blade.
 * widest_gap_percent: the chip behind the widest gap of a mixed pitch blade, compared with the chip load, can be this large
 * min_teeth_in_cut: the feed setup warns below this, because fewer teeth can catch on the stock
 */
#define BLADE_FIELDS(X) \
    X(blade_t, uint8_t, teeth_per_inch_min, 1, 32, 1) \
    X(blade_t, uint8_t, teeth_per_inch_max, 1, 32, 1) \
    X(blade_t, uint8_t, widest_gap_percent, 100, 250, 10) \
    X(blade_t, uint8_t, min_teeth_in_cut, 1, 12, 1)

/** The names belong to the items by position, so only add new ones at the end. Up to 16 fit without losing what is stored. */
inline constexpr const char* material_names[] = 
{
    "Aluminum", "Brass", "Mild Steel", "Carbon Steel", "Stainless Steel", "Plastic", "Alloy Steel", "Tool Steel", 
    "Cast Iron", "Bronze", "Copper", "Custom 1", "Custom 2", "Custom 3"
};
static constexpr uint8_t MATERIAL_COUNT = std::size(material_names);
static constexpr uint8_t MATERIAL_SLOTS = 16;
static constexpr uint8_t BLADE_COUNT = 8;
static_assert(MATERIAL_COUNT <= MATERIAL_SLOTS, "There is no room for more materials");

#define DECLARE_ITEM(item_type, member_type, name, min_value, max_value, step_size) member_type name;
typedef struct MATERIAL { MATERIAL_FIELDS(DECLARE_ITEM) } material_t;
typedef struct BLADE { BLADE_FIELDS(DECLARE_ITEM) } blade_t;
#undef DECLARE_ITEM

/**
 * Stores general settings
 */
typedef struct GENERAL_SETTINGS : SETTINGS
{
    GENERAL_FIELDS(DECLARE)

    uint8_t reserved[62] = {};
        // when adding new settings, remember to lower the dimension of the reserved 
        // array by the number of bytes of the new settings added to keep 
        // the overall size the same

} general_settings_t;

typedef struct TIMEOUT_SETTINGS : SETTINGS
{
    TIMEOUT_FIELDS(DECLARE)

    uint8_t reserved[63] = {};
        // when adding new settings, remember to lower the dimension of the reserved 
        // array by the number of bytes of the new settings added to keep 
        // the overall size the same
} timeout_settings_t;

typedef struct JOB_SETTINGS : SETTINGS
{
    JOBS_FIELDS(DECLARE)

    uint8_t reserved[62] = {};
        // when adding new settings, remember to lower the dimension of the reserved 
        // array by the number of bytes of the new settings added to keep 
        // the overall size the same
} job_settings_t;

typedef struct FEEDING_SETTINGS : SETTINGS
{
    FEEDING_FIELDS(DECLARE)

    uint8_t reserved[55] = {};
        // when adding new settings, remember to lower the dimension of the reserved 
        // array by the number of bytes of the new settings added to keep 
        // the overall size the same
} feeding_settings_t;

typedef struct SETUP_SETTINGS : SETTINGS
{
    SETUP_FIELDS(DECLARE)
} setup_settings_t;

/**
 * @brief The materials for the feed setup. 
 * 
 * @remarks Where the defaults come from:
 *  - Chip load of the steels: worked out from the cutting rates and blade speeds of a chart for bi-metal blades 
 *    (https://sawblade.com/tech-tips/band-saw-blade-speed-and-feed-chart), and rounded.
 *  - Chip load of the other metals: from Starrett bulletin 1037. Its rates are for production saws. They were scaled by what 
 *    gives the same value for mild steel in both charts, and then compared with the steels and rounded.
 *  - Blade speed: from the same charts.
 *  - Plastic and every feed force: estimates. Correct them once there are load readings from real cuts.
 */
typedef struct MATERIAL_SETTINGS : SETTINGS
{
    material_t items[MATERIAL_SLOTS] = 
    {
        { 200,   0, 100, 100 },      // aluminum
        { 200, 260, 100, 100 },      // brass
        { 200, 280, 250, 100 },      // mild steel
        { 170, 220, 275,  80 },      // carbon steel
        { 150, 120, 325,  70 },      // stainless steel
        { 300,   0,  25, 150 },      // plastic
        { 130, 280, 300,  60 },      // alloy steel
        {  90, 200, 375,  40 },      // tool steel
        { 200, 160, 200, 100 },      // cast iron
        { 200, 190, 150, 100 },      // bronze
        { 150, 180, 150,  70 },      // copper
        { 150, 120, 250,  70 },      // custom 1 to 3
        { 150, 120, 250,  70 },
        { 150, 120, 250,  70 },
        { 150, 120, 250,  70 },      // not used yet
        { 150, 120, 250,  70 }
    };
} material_settings_t;

/**
 * @brief The blades for the feed setup, with common pitches.
 */
typedef struct BLADE_SETTINGS : SETTINGS
{
    blade_t items[BLADE_COUNT] = 
    {
        { 3, 3, 150, 3 }, { 4, 6, 150, 3 }, { 6, 10, 150, 3 }, { 8, 12, 150, 3 }, 
        { 10, 14, 150, 3 }, { 14, 18, 150, 3 }, { 18, 18, 150, 3 }, { 24, 24, 150, 3 }
    };
} blade_settings_t;

#undef DECLARE

// a section with a different size is rejected when loading, which resets all of its settings.
static_assert(sizeof(general_settings_t) == 76 && sizeof(timeout_settings_t) == 80 && sizeof(job_settings_t) == 76 && sizeof(feeding_settings_t) == 76
    && sizeof(setup_settings_t) == 16 && sizeof(material_settings_t) == 140 && sizeof(blade_settings_t) == 44, "The size of a settings section must not change");

#define CHECK_LIMITS(settings_type, member_type, name, value, min_value, max_value, step_size) \
    static_assert((min_value) <= static_cast<uint32_t>(value) && static_cast<uint32_t>(value) <= (max_value) && (step_size) > 0 && (max_value) <= std::numeric_limits<member_type>::max(), "Invalid limits for setting " #name);
GENERAL_FIELDS(CHECK_LIMITS)
TIMEOUT_FIELDS(CHECK_LIMITS)
JOBS_FIELDS(CHECK_LIMITS)
FEEDING_FIELDS(CHECK_LIMITS)
SETUP_FIELDS(CHECK_LIMITS)
#undef CHECK_LIMITS

#define FIELD(settings_type, member_type, name, value, min_value, max_value, step_size) {#name, offsetof(settings_type, name), sizeof(member_type), FIELD_##member_type, FIELD_##member_type##_FORMAT, min_value, max_value, step_size},
inline field_info_t general_fields[] =
{
    GENERAL_FIELDS(FIELD)
};

inline field_info_t timeout_fields[] =
{
    TIMEOUT_FIELDS(FIELD)
};

inline field_info_t jobs_fields[] =
{
    JOBS_FIELDS(FIELD)
};

inline field_info_t feeding_fields[] =
{
    FEEDING_FIELDS(FIELD)
};

inline field_info_t setup_fields[] =
{
    SETUP_FIELDS(FIELD)
};

#undef FIELD

// the offsets are those of the first item. The others follow in steps of the size of an item.
#define ITEM_FIELD(settings_type, member_type, name, min_value, max_value, step_size) {#name, offsetof(settings_type, items) + offsetof(std::remove_all_extents_t<decltype(settings_type::items)>, name), sizeof(member_type), FIELD_##member_type, FIELD_##member_type##_FORMAT, min_value, max_value, step_size},
#define MATERIAL_ITEM_FIELD(item_type, ...) ITEM_FIELD(material_settings_t, __VA_ARGS__)
#define BLADE_ITEM_FIELD(item_type, ...) ITEM_FIELD(blade_settings_t, __VA_ARGS__)
inline field_info_t material_fields[] =
{
    MATERIAL_FIELDS(MATERIAL_ITEM_FIELD)
};

inline field_info_t blade_fields[] =
{
    BLADE_FIELDS(BLADE_ITEM_FIELD)
};
#undef MATERIAL_ITEM_FIELD
#undef BLADE_ITEM_FIELD
#undef ITEM_FIELD

/**
 * @brief Gets the name of a material
 */
inline String material_name(uint8_t index) { return index < MATERIAL_COUNT ? material_names[index] : ""; }

/**
 * @brief Gets the name of a blade, which is its place in the library and its pitch
 */
inline String blade_name(uint8_t index, const blade_t& blade)
{
    String name = String(index + 1) + ": " + String(blade.teeth_per_inch_min);
    if(blade.teeth_per_inch_max != blade.teeth_per_inch_min) name = name + "/" + String(blade.teeth_per_inch_max);
    return name + " TPI";
}

/**
 * @brief Manages the blade movement, feed movement and other ciritcal items for bandsaw.
 * 
 */
class Config
{
    public:

        /**
         * @brief Gets the General settings
         */
        static general_settings_t& General() { if(_instance == nullptr) _instance = new Config(); return _instance->general; }

        /**
         * @brief Gets the Job related settings
         */
        static job_settings_t& Jobs() { if(_instance == nullptr) _instance = new Config(); return _instance->jobs; }

        /**
         * @brief Gets the settings for dynamic feeding
         */
        static feeding_settings_t& Feeding() { if(_instance == nullptr) _instance = new Config(); return _instance->feeding; }

        /**
         * @brief Gets what was used last in the feed setup
         */
        static setup_settings_t& Setup() { if(_instance == nullptr) _instance = new Config(); return _instance->setup; }

        /**
         * @brief Gets the library of materials
         */
        static material_settings_t& Materials() { if(_instance == nullptr) _instance = new Config(); return _instance->materials; }

        /**
         * @brief Gets the library of blades
         */
        static blade_settings_t& Blades() { if(_instance == nullptr) _instance = new Config(); return _instance->blades; }

        /**
         * Gets the Timeout settings
         */
        static timeout_settings_t& Timeouts() { if(_instance == nullptr) _instance = new Config(); return _instance->timeouts; }

        /**
         * @brief Persists the settings and configuration to NVS.
         */
        static void save() { if(_instance == nullptr) _instance = new Config(); _instance->store(); } 

        /**
         * @brief Prints the settings to the console
         */
        static void print();

        /**
         * @brief Initializes the config from nvm.
         * 
         */
        static void initialize() { if(_instance == nullptr) _instance = new Config(); if(!_instance->_loaded) { _instance->load(); _instance->_loaded=true; }}


    protected:

        /**
         * Creates a new instance of the config class
         */
        Config();
        
        /**
         * @brief Destroy the Config object and clean up associated resources
         * 
         */
        ~Config();

        /**
         * @brief Loads the configuration and settings from NVS 
         */
        void load();

        /**
         * @brief Persists the settings and configuration to NVS.
         */
        void store();

    private:

        inline static Config* _instance = nullptr;

        general_settings_t general;
        job_settings_t jobs;
        feeding_settings_t feeding;
        setup_settings_t setup;
        material_settings_t materials;
        blade_settings_t blades;
        timeout_settings_t timeouts;
        bool _loaded = false;

};


#endif //_CONFIG_H_