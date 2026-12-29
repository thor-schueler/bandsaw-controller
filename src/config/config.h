// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

#ifndef _CONFIG_H_
#define _CONFIG_H_


#include "Arduino.h"
#include <limits>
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
 */
#define FEEDING_FIELDS(X) \
    X(FEEDING_SETTINGS, uint8_t, stall_limit_percent, 70, 30, 90, 5) \
    X(FEEDING_SETTINGS, uint8_t, stall_clear_percent, 85, 40, 95, 5) \
    X(FEEDING_SETTINGS, uint16_t, stall_clear_time, 2000, 500, 10000, 500)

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

    uint8_t reserved[60] = {};
        // when adding new settings, remember to lower the dimension of the reserved 
        // array by the number of bytes of the new settings added to keep 
        // the overall size the same
} feeding_settings_t;

#undef DECLARE

// a section with a different size is rejected when loading, which resets all of its settings.
static_assert(sizeof(general_settings_t) == 76 && sizeof(timeout_settings_t) == 80 && sizeof(job_settings_t) == 76 && sizeof(feeding_settings_t) == 76, "The size of a settings section must not change");

#define CHECK_LIMITS(settings_type, member_type, name, value, min_value, max_value, step_size) \
    static_assert((min_value) <= static_cast<uint32_t>(value) && static_cast<uint32_t>(value) <= (max_value) && (step_size) > 0 && (max_value) <= std::numeric_limits<member_type>::max(), "Invalid limits for setting " #name);
GENERAL_FIELDS(CHECK_LIMITS)
TIMEOUT_FIELDS(CHECK_LIMITS)
JOBS_FIELDS(CHECK_LIMITS)
FEEDING_FIELDS(CHECK_LIMITS)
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

#undef FIELD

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
        timeout_settings_t timeouts;
        bool _loaded = false;

};


#endif //_CONFIG_H_