// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

#pragma once
#include "HardwareSerial.h"

#define UART_NUM_0 0
inline int uart_set_baudrate(int, uint32_t speed) { HardwareSerial::speed() = speed; return 0; }
