// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

// Stands in for the Arduino core, FreeRTOS and ESP-IDF when the firmware is built for the tests. Only has what the
// firmware uses. The functions are in fakes.cpp, and most of them only talk to the simulator.
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <type_traits>
#include <vector>

#define ESP32
#define ARDUINO 10800
#define PROGMEM
#define IRAM_ATTR
#define F(text) (text)
#define LOW 0
#define HIGH 1
#define INPUT 0x01
#define OUTPUT 0x03
#define INPUT_PULLUP 0x05
#define RISING 0x01
#define FALLING 0x02
#define CHANGE 0x03
#define BIN 2
#define SDA 21
#define SCL 22
#define DEG_TO_RAD 0.017453292519943295
#define bit(n) (1UL << (n))
#define constrain(value, low, high) ((value) < (low) ? (low) : ((value) > (high) ? (high) : (value)))
using std::abs;
using std::max;
using std::min;

#pragma region String
class String
{
public:
    String(const char* text = "") : _text(text == nullptr ? "" : text) {}
    String(const std::string& text) : _text(text) {}
    template<class T, class = std::enable_if_t<std::is_integral_v<T>>> explicit String(T value) : _text(std::to_string(value)) {}

    const char* c_str() const { return _text.c_str(); }
    unsigned int length() const { return static_cast<unsigned int>(_text.size()); }
    bool isEmpty() const { return _text.empty(); }
    int indexOf(char c, unsigned int from = 0) const
    {
        const size_t position = _text.find(c, from);
        return position == std::string::npos ? -1 : static_cast<int>(position);
    }
    String substring(unsigned int from, unsigned int to) const { return _text.substr(from, to - from); }
    void remove(unsigned int index) { if(index < _text.size()) _text.erase(index); }
    char* begin() { return _text.data(); }
    char* end() { return _text.data() + _text.size(); }

    friend String operator+(const String& a, const String& b) { return a._text + b._text; }
    friend bool operator==(const String& a, const String& b) { return a._text == b._text; }

private:
    std::string _text;
};
#pragma endregion

#pragma region pins and time
void pinMode(uint8_t pin, uint8_t mode);
void digitalWrite(uint8_t pin, uint8_t level);
int digitalRead(uint8_t pin);
inline void delayMicroseconds(uint32_t) {}     // code takes no time in the simulation
#define digitalPinToInterrupt(pin) (pin)
void attachInterrupt(uint8_t pin, std::function<void(void)> handler, int mode);
void attachInterruptArg(uint8_t pin, void (*handler)(void*), void* arg, int mode);
void detachInterrupt(uint8_t pin);
typedef int gpio_num_t;
int gpio_intr_enable(gpio_num_t pin);
int gpio_intr_disable(gpio_num_t pin);
unsigned long millis();
size_t getArduinoLoopTaskStackSize();
#pragma endregion

#pragma region FreeRTOS
typedef int BaseType_t;
typedef unsigned int UBaseType_t;
typedef uint32_t TickType_t;
struct SimulatedTask;
typedef SimulatedTask* TaskHandle_t;
struct SimulatedMutex;
typedef SimulatedMutex* SemaphoreHandle_t;
enum eTaskState { eRunning, eReady, eBlocked, eSuspended, eDeleted };

#define pdFALSE 0
#define pdTRUE 1
#define pdPASS 1
#define portMAX_DELAY 0xffffffffu
#define pdMS_TO_TICKS(ms) (ms)
#define portYIELD_FROM_ISR(woken) (void)(woken)
#define taskYIELD() vTaskDelay(1)       // code takes no time in the simulation, so a yield has to

BaseType_t xTaskCreatePinnedToCore(void (*function)(void*), const char* name, uint32_t stack_size, void* args,
    UBaseType_t priority, TaskHandle_t* handle, BaseType_t core);
BaseType_t xTaskCreate(void (*function)(void*), const char* name, uint32_t stack_size, void* args,
    UBaseType_t priority, TaskHandle_t* handle);
void vTaskDelete(TaskHandle_t task);
void vTaskDelay(TickType_t ticks);
eTaskState eTaskGetState(TaskHandle_t task);
UBaseType_t uxTaskGetStackHighWaterMark(TaskHandle_t task);
BaseType_t xTaskNotifyGive(TaskHandle_t task);
void vTaskNotifyGiveFromISR(TaskHandle_t task, BaseType_t* woken);
uint32_t ulTaskNotifyTake(BaseType_t clear, TickType_t ticks);
SemaphoreHandle_t xSemaphoreCreateMutex();
void vSemaphoreDelete(SemaphoreHandle_t mutex);
BaseType_t xSemaphoreTake(SemaphoreHandle_t mutex, TickType_t ticks);
BaseType_t xSemaphoreGive(SemaphoreHandle_t mutex);
#pragma endregion

#pragma region ESP-IDF
typedef int esp_err_t;
#define ESP_OK 0
#define ESP_ERR_INVALID_ARG 0x102
#define ESP_ERR_INVALID_STATE 0x103

int64_t esp_timer_get_time();
struct SimulatedTimer;
typedef SimulatedTimer* esp_timer_handle_t;
enum esp_timer_dispatch_t { ESP_TIMER_TASK };
struct esp_timer_create_args_t
{
    void (*callback)(void*);
    void* arg;
    esp_timer_dispatch_t dispatch_method;
    const char* name;
};
esp_err_t esp_timer_create(const esp_timer_create_args_t* args, esp_timer_handle_t* timer);
esp_err_t esp_timer_start_once(esp_timer_handle_t timer, uint64_t timeout_us);
esp_err_t esp_timer_stop(esp_timer_handle_t timer);
esp_err_t esp_timer_delete(esp_timer_handle_t timer);
bool esp_timer_is_active(esp_timer_handle_t timer);
#pragma endregion

inline bool psramFound() { return false; }
inline void* ps_malloc(size_t size) { return malloc(size); }

#include "Esp.h"
#include "HardwareSerial.h"
#include "esp_heap_caps.h"
