// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

// The PWM hardware, which makes the step pulses of the feed motor.
#pragma once
#include "Arduino.h"

enum ledc_mode_t { LEDC_HIGH_SPEED_MODE };
enum ledc_channel_t { LEDC_CHANNEL_0 };
enum ledc_timer_t { LEDC_TIMER_0 };
enum ledc_timer_bit_t { LEDC_TIMER_12_BIT = 12 };
enum ledc_clk_cfg_t { LEDC_USE_APB_CLK };
struct ledc_channel_config_t
{
    int gpio_num;
    ledc_mode_t speed_mode;
    ledc_channel_t channel;
    ledc_timer_t timer_sel;
    uint32_t duty;
    int hpoint;
};
struct ledc_timer_config_t
{
    ledc_mode_t speed_mode;
    ledc_timer_bit_t duty_resolution;
    ledc_timer_t timer_num;
    uint32_t freq_hz;
    ledc_clk_cfg_t clk_cfg;
};
esp_err_t ledc_timer_config(const ledc_timer_config_t* config);
esp_err_t ledc_channel_config(const ledc_channel_config_t* config);
esp_err_t ledc_set_freq(ledc_mode_t mode, ledc_timer_t timer, uint32_t hz);
uint32_t ledc_get_freq(ledc_mode_t mode, ledc_timer_t timer);
esp_err_t ledc_stop(ledc_mode_t mode, ledc_channel_t channel, uint32_t idle_level);
