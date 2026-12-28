// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

// Connects the Arduino and ESP32 functions used by the firmware to the simulator.
#include <Arduino.h>
#include <Preferences.h>
#include <TMCStepper.h>
#include <Wire.h>
#include <driver/ledc.h>
#include <esp_crc.h>
#include "support/simulator.h"

EspClass ESP;
HardwareSerial Serial(0);
TwoWire Wire;
SimulatedDriver driver;

void EspClass::restart()
{
    sim.restarts++;
    sim.end_task();
}
size_t getArduinoLoopTaskStackSize() { return 3052; }

#pragma region pins and time
static int step_pin = -1;                       // the pin with the step pulses, once there is one

void pinMode(uint8_t pin, uint8_t mode)
{
    if(pin == step_pin && mode == OUTPUT) sim.is_stepping = false;      // takes the pin away from the PWM hardware
}
int digitalRead(uint8_t pin) { return sim.pin(pin); }
void digitalWrite(uint8_t pin, uint8_t level) { sim.set_pin(pin, level); }
void attachInterrupt(uint8_t pin, std::function<void(void)> handler, int mode) { sim.attach_interrupt(pin, std::move(handler), mode); }
void attachInterruptArg(uint8_t pin, void (*handler)(void*), void* arg, int mode) { sim.attach_interrupt(pin, [handler, arg] { handler(arg); }, mode); }
void detachInterrupt(uint8_t pin) { sim.attach_interrupt(pin, nullptr, 0); }
int gpio_intr_enable(gpio_num_t pin) { sim.enable_interrupt(pin, true); return ESP_OK; }
int gpio_intr_disable(gpio_num_t pin) { sim.enable_interrupt(pin, false); return ESP_OK; }
unsigned long millis() { return static_cast<uint32_t>(sim.now_ms()); }
int64_t esp_timer_get_time() { return sim.read_clock_us(); }
#pragma endregion

#pragma region tasks and mutexes
BaseType_t xTaskCreatePinnedToCore(void (*function)(void*), const char* name, uint32_t, void* args, UBaseType_t priority,
    TaskHandle_t* handle, BaseType_t)
{
    TaskHandle_t task = sim.create_task(function, args, priority, name);
    if(handle != nullptr) *handle = task;
    return pdPASS;
}
BaseType_t xTaskCreate(void (*function)(void*), const char* name, uint32_t stack_size, void* args, UBaseType_t priority, TaskHandle_t* handle)
{
    return xTaskCreatePinnedToCore(function, name, stack_size, args, priority, handle, 0);
}
void vTaskDelete(TaskHandle_t task)
{
    if(task == nullptr) sim.end_task();
    fprintf(stderr, "The simulator only supports tasks that delete themselves\n");
    abort();
}
void vTaskDelay(TickType_t ticks) { sim.wait(std::max<TickType_t>(ticks, 1), nullptr); }
eTaskState eTaskGetState(TaskHandle_t task) { return sim.is_ended(task) ? eDeleted : eBlocked; }
UBaseType_t uxTaskGetStackHighWaterMark(TaskHandle_t) { return 512; }
BaseType_t xTaskNotifyGive(TaskHandle_t task) { sim.notify(task); return pdPASS; }
void vTaskNotifyGiveFromISR(TaskHandle_t task, BaseType_t*) { sim.notify(task); }
uint32_t ulTaskNotifyTake(BaseType_t, TickType_t ticks) { return sim.take_notification(ticks); }

SemaphoreHandle_t xSemaphoreCreateMutex() { return new SimulatedMutex(); }
void vSemaphoreDelete(SemaphoreHandle_t mutex) { delete mutex; }
BaseType_t xSemaphoreTake(SemaphoreHandle_t mutex, TickType_t ticks)
{
    // like the real one, a task that already has it waits for itself
    if(!sim.wait(ticks, [mutex] { return !mutex->is_taken; })) return pdFALSE;
    mutex->is_taken = true;
    return pdTRUE;
}
BaseType_t xSemaphoreGive(SemaphoreHandle_t mutex) { mutex->is_taken = false; return pdTRUE; }
#pragma endregion

#pragma region timers
esp_err_t esp_timer_create(const esp_timer_create_args_t* args, esp_timer_handle_t* timer)
{
    *timer = sim.create_timer(args->callback, args->arg);
    return ESP_OK;
}
esp_err_t esp_timer_start_once(esp_timer_handle_t timer, uint64_t timeout_us)
{
    if(timer->is_active) return ESP_ERR_INVALID_STATE;
    timer->due_ms = sim.now_ms() + timeout_us / 1000;
    timer->is_active = true;
    return ESP_OK;
}
esp_err_t esp_timer_stop(esp_timer_handle_t timer)
{
    if(!timer->is_active) return ESP_ERR_INVALID_STATE;
    timer->is_active = false;
    return ESP_OK;
}
esp_err_t esp_timer_delete(esp_timer_handle_t) { return ESP_OK; }
bool esp_timer_is_active(esp_timer_handle_t timer) { return timer->is_active; }
#pragma endregion

#pragma region step pulses
esp_err_t ledc_timer_config(const ledc_timer_config_t* config) { return ledc_set_freq(config->speed_mode, config->timer_num, config->freq_hz); }
esp_err_t ledc_channel_config(const ledc_channel_config_t* config)
{
    step_pin = config->gpio_num;
    sim.is_stepping = true;
    return ESP_OK;
}
esp_err_t ledc_set_freq(ledc_mode_t, ledc_timer_t, uint32_t hz)
{
    if(hz == 0) return ESP_ERR_INVALID_ARG;
    sim.step_hz = hz;
    return ESP_OK;
}
uint32_t ledc_get_freq(ledc_mode_t, ledc_timer_t) { return sim.step_hz; }
esp_err_t ledc_stop(ledc_mode_t, ledc_channel_t, uint32_t) { sim.is_stepping = false; return ESP_OK; }
#pragma endregion

#pragma region serial port
std::string& HardwareSerial::output() { static std::string output; return output; }
unsigned long& HardwareSerial::speed() { static unsigned long speed = 0; return speed; }
void HardwareSerial::begin(unsigned long new_speed, uint32_t, int, int) { if(_port == 0) speed() = new_speed; }

size_t HardwareSerial::print(const char* text)
{
    if(_port == 0) output() += text;
    return strlen(text);
}

void HardwareSerial::printf(const char* format, ...)
{
    char text[256];
    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    print(text);
}
#pragma endregion

#pragma region settings memory
bool Preferences::begin(const char* name, bool read_only)
{
    _name = std::string(name) + "/";
    _read_only = read_only;
    const auto first = sim.flash.lower_bound(_name);
    const bool exists = first != sim.flash.end() && first->first.starts_with(_name);
    _open = exists || !read_only;               // reading does not create it
    return _open;
}

size_t Preferences::getBytesLength(const char* key)
{
    const auto entry = sim.flash.find(_name + key);
    return _open && entry != sim.flash.end() ? entry->second.size() : 0;
}

size_t Preferences::getBytes(const char* key, void* buffer, size_t size)
{
    const size_t length = getBytesLength(key);
    if(length == 0 || length > size) return 0;
    memcpy(buffer, sim.flash[_name + key].data(), length);
    return length;
}

size_t Preferences::putBytes(const char* key, const void* data, size_t size)
{
    if(!_open || _read_only) return 0;
    const uint8_t* bytes = static_cast<const uint8_t*>(data);
    sim.flash[_name + key].assign(bytes, bytes + size);
    sim.flash_writes++;
    return size;
}

uint32_t esp_crc32_le(uint32_t crc, const uint8_t* data, uint32_t size)
{
    crc = ~crc;
    while(size-- > 0)
    {
        crc ^= *data++;
        for(int i = 0; i < 8; i++) crc = crc & 1 ? crc >> 1 ^ 0xEDB88320u : crc >> 1;
    }
    return ~crc;
}
#pragma endregion

#pragma region input expander
uint8_t TwoWire::requestFrom(uint8_t, uint8_t size)
{
    _data = sim.read_expander();
    _available = size;
    return size;
}

int TwoWire::read()
{
    if(_available == 0) return -1;
    const int value = _data & 0xff;
    _data >>= 8;
    _available--;
    return value;
}
#pragma endregion
