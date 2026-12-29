// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

struct SimulatedTask;
struct SimulatedTimer;
namespace lgfx { class LGFX_Device; }

/**
 * @brief Simulates the ESP32 and what is connected to it: time, pins, interrupts, tasks, the step pulses, the settings
 * memory, the input expander and the touch screen.
 * @details Time only passes when a test calls run_ms(), or when setup() waits. The tasks of the firmware take turns: a
 * task runs until it waits for something, and its code takes no time at all. So every run gives the same result, and a
 * minute of simulated time takes a fraction of a second. It also means that problems that only occur when tasks
 * interrupt each other, or when code is slow, do not show up here.
 *
 * The firmware keeps a lot in global variables, which only a restart resets. So each test runs in a process of its own,
 * and there is no way to reset the simulator.
 */
class Simulator
{
public:
    static constexpr int PIN_COUNT = 40;
    static constexpr int SCREEN_W = 480;
    static constexpr int SCREEN_H = 320;
    static constexpr int EXPANDER_INTERRUPT_PIN = 34;

    /**
     * @brief Lets time pass
     */
    void run_ms(uint64_t ms);
    uint64_t now_ms() const { return _now_ms; }

    /**
     * @brief The time as the firmware sees it. Looking at the clock takes 1 us, as some code waits for it to move on.
     */
    int64_t read_clock_us();

    /**
     * @brief Sets the clock without running anything
     */
    void set_time_ms(uint64_t ms) { _now_ms = ms; }

    // pins
    bool pin(int pin) const { return _pins[pin].level; }
    void set_pin(int pin, bool level);          // runs the interrupt handler of the firmware, if there is one
    void attach_interrupt(int pin, std::function<void()> handler, int mode);
    void enable_interrupt(int pin, bool enable) { _pins[pin].interrupt_enabled = enable; }

    // tasks
    SimulatedTask* create_task(void (*function)(void*), void* args, unsigned int priority, const std::string& name);
    [[noreturn]] void end_task();               // ends the task that is running
    bool is_ended(const SimulatedTask* task) const;
    bool has_task(const std::string& name) const;
    void notify(SimulatedTask* task);
    uint32_t take_notification(uint32_t ticks);

    /**
     * @brief Lets the running task wait until something is true, or until the time is over
     * @return true if it is true, false if the time is over
     */
    bool wait(uint32_t ms, const std::function<bool()>& is_ready);

    // timers
    SimulatedTimer* create_timer(void (*callback)(void*), void* arg);

    // how often the firmware has restarted the ESP32. The simulation does not start again, it only ends the task.
    int restarts = 0;

    // step pulses for the feed motor
    uint32_t step_hz = 0;
    bool is_stepping = false;

    // settings memory, by namespace and key
    std::map<std::string, std::vector<uint8_t>> flash;
    int flash_writes = 0;

    // input expander. The inputs are high when nothing is connected.
    uint16_t expander() const { return _expander; }
    void set_expander(int input, bool level);
    uint16_t read_expander();

    // display and touch screen
    const lgfx::LGFX_Device* screen = nullptr;
    /**
     * @brief The free memory for sprites. A sprite needs a single block. These are the largest free blocks of the ESP32
     * after homing once, measured in an emulator, plus the sprites that always exist.
     */
    std::array<size_t, 3> free_heap_blocks = { 36000, 36852, 110580 };
    int screen_starts = 0;                      // how often it was initialized
    bool is_touched = false;
    uint16_t touch_x = 0;
    uint16_t touch_y = 0;

    std::function<void()> on_ms;                        // called every ms, before the tasks
    std::function<void(int pin, bool level)> on_pin;    // called when a pin changes, before the change

private:
    struct Pin
    {
        bool level = false;
        std::function<void()> handler;
        int mode = 0;
        bool interrupt_enabled = true;
    };

    void run_tasks();

    uint64_t _now_ms = 0;
    uint64_t _clock_reads = 0;                  // since the last ms
    Pin _pins[PIN_COUNT];
    uint16_t _expander = 0xffff;
    uint16_t _expander_read = 0xffff;           // what was last read from it
    std::vector<std::unique_ptr<SimulatedTask>> _tasks; // highest priority first. They stay in here when they end.
    std::vector<std::unique_ptr<SimulatedTimer>> _timers;
};
extern Simulator sim;

struct SimulatedTimer
{
    void (*callback)(void*) = nullptr;
    void* arg = nullptr;
    bool is_active = false;
    uint64_t due_ms = 0;
};

struct SimulatedMutex
{
    bool is_taken = false;
};
