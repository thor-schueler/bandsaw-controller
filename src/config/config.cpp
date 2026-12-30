// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

#include "config.h"
#include "src/logging/SerialLogger.h"
#include <Preferences.h>
#include <esp_crc.h>

/**
 * @brief Calculates the CRC of a settings derived object. 
 */
template<typename T>
uint32_t calculate_crc(const T& s)
{
    static_assert(std::is_base_of_v<settings_t, T>, "T must derive from settings_t");

    const uint8_t* start = reinterpret_cast<const uint8_t*>(&s.crc) + sizeof(s.crc);
    size_t length = sizeof(T)
            - (reinterpret_cast<const uint8_t*>(&s.crc) + sizeof(s.crc)
            - reinterpret_cast<const uint8_t*>(&s));
    return esp_crc32_le(0, start, length);
}

/** 
 * @brief Reads a settings section and does some basic validation.
 */
template<typename T>
bool read_config_section(const char* name, T& s)
{
    static_assert(std::is_base_of_v<settings_t, T>, "T must derive from settings_t");

    T temp; 
    Preferences prefs;
    prefs.begin("config", true);
    size_t len = prefs.getBytesLength(name); 
    if (len == 0) Logger.Info_f(F("Settings section %s has not been saved yet. Using the defaults."), name);        // new controller or new section
    else if (len != sizeof(T)) Logger.Error_f(F("Length of settings section %s is incorrect. Expecting %u, got %u."), name, sizeof(T), len);
    else
    {
        prefs.getBytes(name, &temp, sizeof(T));
        if(s.version != temp.version) Logger.Error_f(F("Version mismatch for settings %s. Expected version %u, actual version %u."), name, s.version, temp.version);
        else if (s.magic != temp.magic) Logger.Error_f(F("Magic cookie mismatch for settings %s. Expected 0x%04X, actual 0x%04X."), name, s.magic, temp.magic);
        else if(temp.crc != calculate_crc(temp)) Logger.Error_f(F("CRC of stored %s does not match indicating settings corruption"), name);
        else
        {
            s = temp;
            prefs.end();
            return true;
        }
    }
    return false;
}

/**
 * @brief Resets boolean and integer settings that are outside of their permitted range to their default value. 
 * 
 * @param name - name of the settings section, used for logging
 * @param s - the settings section to check
 * @param f - the field definitions for the section
 * @param items - the number of items, for a library
 * @param item_size - the size of an item in bytes, for a library
 * @remarks Only the in-memory settings are corrected. NVS is updated the next time the settings are saved.
 */
template<typename T, typename FI>
void sanitize_section(const char* name, T& s, const FI& f, size_t items = 1, size_t item_size = 0)
{
    static_assert(std::is_base_of_v<settings_t, T>, "T must derive from settings_t");

    T defaults;
    for (size_t i = 0; i < items; ++i) for (const auto& field : f)
    {
        const size_t offset = field.offset + i * item_size;
        uint8_t* ptr = reinterpret_cast<uint8_t*>(&s) + offset;
        uint32_t value = 0;
        switch(field.type)
        {
            case field_type_t::bool_t:      // a setting added later takes over a reserved byte, which older versions stored uninitialized
            case field_type_t::uint8_t: value = *ptr; break;
            case field_type_t::uint16_t: value = *reinterpret_cast<const uint16_t*>(ptr); break;
            case field_type_t::uint32_t: value = *reinterpret_cast<const uint32_t*>(ptr); break;
            default: continue;
        }
        if(value >= field.min && value <= field.max) continue;

        Logger.Error_f(F("Stored value %u for %s in settings %s is outside of %u to %u. Using the default."), value, field.name, name, field.min, field.max);
        memcpy(ptr, reinterpret_cast<const uint8_t*>(&defaults) + offset, field.size);
    }
}

template<typename T, typename FI>
void print_section(const char* name, const T& s, const FI& f)
{
    static_assert(std::is_base_of_v<settings_t, T>, "T must derive from settings_t");
    Logger.Info_f(F("Setting for section %s"), name);
    Logger.Info_f(F("   Settings Version: %u"), s.version);
    Logger.Info_f(F("   Magic cookie: 0x%04X"), s.magic);

    for (const auto& field : f) 
    {
        const uint8_t* ptr = reinterpret_cast<const uint8_t*>(&s) + field.offset;
        switch(field.type)
        {
            case field_type_t::bool_t:
                Logger.Info_f(field.format_string, field.name, *reinterpret_cast<const bool*>(ptr) ? "true" : "false");
                break;
            case field_type_t::uint8_t:
                Logger.Info_f(field.format_string, field.name, *reinterpret_cast<const uint8_t*>(ptr));
                break; 
            case field_type_t::uint16_t:
                Logger.Info_f(field.format_string, field.name, *reinterpret_cast<const uint16_t*>(ptr));
                break;     
            case field_type_t::uint32_t:
                Logger.Info_f(field.format_string, field.name, *reinterpret_cast<const uint32_t*>(ptr));
                break;            
            case field_type_t::float_t:
                Logger.Info_f(field.format_string, field.name, *reinterpret_cast<const float*>(ptr));
                break;
            default:
                Logger.Info_f(F("   %s: %u (unknown type, assuming one byte value)"), field.name, *ptr);
        }
    }

    Logger.Info(F(""));
}

/**
 * Creates a new instance of the config class
 */
Config::Config() { }

/**
 * @brief Destroy the Config object and clean up associated resources
 * 
 */
Config::~Config()
{
    this->store();
}

/**
 * @brief Loads the configuration and settings from NVS 
 */
void Config::load()
{
    read_config_section("general", general);
    read_config_section("jobs", jobs);
    read_config_section("feeding", feeding);
    read_config_section("setup", setup);
    read_config_section("materials", materials);
    read_config_section("blades", blades);
    read_config_section("timeouts", timeouts);

    sanitize_section("general", general, general_fields);
    sanitize_section("jobs", jobs, jobs_fields);
    sanitize_section("feeding", feeding, feeding_fields);
    sanitize_section("setup", setup, setup_fields);
    sanitize_section("materials", materials, material_fields, MATERIAL_SLOTS, sizeof(material_t));
    sanitize_section("blades", blades, blade_fields, BLADE_COUNT, sizeof(blade_t));
    sanitize_section("timeouts", timeouts, timeout_fields);
}

/**
 * @brief Persists the settings and configuration to NVS.
 */
void Config::store()
{
    this->general.crc = calculate_crc(this->general);
    this->jobs.crc = calculate_crc(this->jobs);
    this->feeding.crc = calculate_crc(this->feeding);
    this->setup.crc = calculate_crc(this->setup);
    this->materials.crc = calculate_crc(this->materials);
    this->blades.crc = calculate_crc(this->blades);
    this->timeouts.crc = calculate_crc(this->timeouts);

    Preferences prefs;
    prefs.begin("config", false);
    prefs.putBytes("general", &general, sizeof(general));
    prefs.putBytes("jobs", &jobs, sizeof(jobs));
    prefs.putBytes("feeding", &feeding, sizeof(feeding));
    prefs.putBytes("setup", &setup, sizeof(setup));
    prefs.putBytes("materials", &materials, sizeof(materials));
    prefs.putBytes("blades", &blades, sizeof(blades));
    prefs.putBytes("timeouts", &timeouts, sizeof(timeouts));
    prefs.end();
}

/**
 * @brief Prints the settings to the console
 */
void Config::print()
{
    if(Config::_instance == nullptr) Config::_instance = new Config();
    print_section("General", Config::General(), general_fields);
    print_section("Jobs", Config::Jobs(), jobs_fields);
    print_section("Dynamic Feeding", Config::Feeding(), feeding_fields);
    print_section("Feed Setup", Config::Setup(), setup_fields);
    Logger.Info(F("Materials: chip load (millionths of an inch), highest blade speed (feet per minute), feed force (percent of aluminum), thinnest chip (millionths of an inch)"));
    for(uint8_t i = 0; i < MATERIAL_COUNT; i++)
    {
        const material_t& m = Config::Materials().items[i];
        Logger.Info_f(F("   %s: %u, %u, %u, %u"), material_names[i], m.chip_load_millionths, m.max_blade_speed, m.feed_force_percent, m.min_chip_millionths);
    }
    Logger.Info(F("Blades: chip behind the widest gap (percent of the chip load), fewest teeth in the cut"));
    for(uint8_t i = 0; i < BLADE_COUNT; i++)
    {
        const blade_t& b = Config::Blades().items[i];
        Logger.Info_f(F("   %s: %u, %u"), blade_name(i, b).c_str(), b.widest_gap_percent, b.min_teeth_in_cut);
    }
    Logger.Info(F(""));
    print_section("Timeouts", Config::Timeouts(), timeout_fields);
    if(!Config::_instance->_loaded) Logger.Info("WARNING: configuration has not been loaded!");
}
