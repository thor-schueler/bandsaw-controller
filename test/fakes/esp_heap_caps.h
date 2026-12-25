// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

#pragma once
#include <cstddef>

inline void heap_caps_malloc_extmem_enable(size_t) {}
inline bool heap_caps_check_integrity_all(bool) { return true; }
