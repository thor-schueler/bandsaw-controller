// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

#pragma once

#define SOC_MOD_CLK_APB 0
#define UART_LL_GET_HW(port) (port)
inline void uart_ll_set_sclk(int, int) {}
