// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

// The settings memory (NVS). It keeps its contents in sim.flash.
#pragma once
#include "Arduino.h"

class Preferences
{
public:
    bool begin(const char* name, bool read_only = false);
    void end() { _open = false; }
    size_t getBytesLength(const char* key);
    size_t getBytes(const char* key, void* buffer, size_t size);
    size_t putBytes(const char* key, const void* data, size_t size);

private:
    std::string _name;
    bool _open = false;
    bool _read_only = false;
};
