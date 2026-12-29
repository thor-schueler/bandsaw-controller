// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

#pragma once
#include <cstdint>
#include <cstring>
#include <vector>
#include <esp_crc.h>
#include "simulator.h"
#include "src/config/config.h"

/**
 * @brief Puts settings into the settings memory, like an earlier run of the controller would have. Do this before
 * creating the saw.
 * @param section - "general", "jobs", "feeding" or "timeouts"
 * @param change - changes the default settings
 */
template<typename T, typename F>
void store_settings(const char* section, F change)
{
    T settings;
    change(settings);

    // the check sum covers everything after itself
    std::vector<uint8_t> bytes(sizeof(T));
    const size_t crc_at = offsetof(settings_t, crc);
    const size_t start = crc_at + sizeof(uint32_t);
    memcpy(bytes.data(), &settings, sizeof(T));
    const uint32_t crc = esp_crc32_le(0, bytes.data() + start, static_cast<uint32_t>(sizeof(T) - start));
    memcpy(bytes.data() + crc_at, &crc, sizeof(crc));
    sim.flash[std::string("config/") + section] = bytes;
}

/**
 * @brief Reads settings from the settings memory. The defaults, if there are none.
 */
template<typename T>
T stored_settings(const char* section)
{
    T settings;
    const auto entry = sim.flash.find(std::string("config/") + section);
    if(entry != sim.flash.end() && entry->second.size() == sizeof(T)) memcpy(static_cast<void*>(&settings), entry->second.data(), sizeof(T));
    return settings;
}
