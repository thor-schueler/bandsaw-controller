// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

#include "simulator.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <semaphore>
#include <stdexcept>
#include <thread>
#include <Arduino.h>

Simulator sim;

// Each task has its own thread, but only one of them, or the test, is ever running. The threads are never ended: the
// program just exits when the test is over.
struct SimulatedTask
{
    std::string name;
    unsigned int priority = 0;
    uint64_t wake_ms = 0;
    std::function<bool()> is_ready;             // empty if it only waits for the time
    uint32_t notifications = 0;
    bool ended = false;
    std::binary_semaphore resume{0};
};

namespace
{
    constexpr uint64_t NEVER = UINT64_MAX;
    constexpr uint32_t FOREVER = portMAX_DELAY;
    thread_local SimulatedTask* current_task = nullptr;
    std::binary_semaphore task_paused{0};
}

#pragma region time and tasks
int64_t Simulator::read_clock_us()
{
    if(_clock_reads < 999) _clock_reads++;
    return static_cast<int64_t>(_now_ms * 1000 + _clock_reads);
}

void Simulator::run_ms(uint64_t ms)
{
    if(current_task != nullptr) throw std::logic_error("Only the test itself can let time pass");
    run_tasks();                                // whatever the test has just changed is noticed right away
    for(const uint64_t end = _now_ms + ms; _now_ms < end;)
    {
        _now_ms++;
        _clock_reads = 0;
        if(on_ms) on_ms();
        run_tasks();
    }
}

void Simulator::run_tasks()
{
    // A task can wake up others, so go on until none of them has anything left to do.
    for(bool has_run = true; has_run;)
    {
        has_run = false;
        for(size_t i = 0; i < _tasks.size(); i++)   // running one can add more of them
        {
            SimulatedTask* task = _tasks[i].get();
            if(task->ended || !(task->wake_ms <= _now_ms || (task->is_ready && task->is_ready()))) continue;
            task->resume.release();
            task_paused.acquire();
            has_run = true;
            break;                                  // start over, as one with a higher priority may be ready now
        }
    }
}

bool Simulator::wait(uint32_t ms, const std::function<bool()>& is_ready)
{
    if(is_ready && is_ready()) return true;
    if(current_task == nullptr)
    {
        // setup(), or a test that calls the firmware directly
        const uint64_t end = _now_ms + (ms == FOREVER ? 60000 : ms);
        while(_now_ms < end)
        {
            run_ms(1);
            if(is_ready && is_ready()) return true;
        }
        if(ms == FOREVER) throw std::runtime_error("The firmware waits for something that never happens");
        return false;
    }

    current_task->is_ready = is_ready;
    current_task->wake_ms = ms == FOREVER ? NEVER : _now_ms + ms;
    task_paused.release();
    current_task->resume.acquire();
    current_task->is_ready = nullptr;
    return is_ready && is_ready();
}

SimulatedTask* Simulator::create_task(void (*function)(void*), void* args, unsigned int priority, const std::string& name)
{
    auto task = std::make_unique<SimulatedTask>();
    SimulatedTask* handle = task.get();
    handle->name = name;
    handle->priority = priority;
    handle->wake_ms = _now_ms;
    std::thread([handle, function, args]
    {
        current_task = handle;
        handle->resume.acquire();
        function(args);
        fprintf(stderr, "The task %s has returned. FreeRTOS does not allow this and would restart the controller.\n", handle->name.c_str());
        abort();
    }).detach();

    const auto position = std::find_if(_tasks.begin(), _tasks.end(), [priority](const auto& other) { return other->priority < priority; });
    _tasks.insert(position, std::move(task));
    return handle;
}

void Simulator::end_task()
{
    if(current_task == nullptr) throw std::logic_error("Only a task can end itself");
    current_task->ended = true;
    task_paused.release();
    for(;;) current_task->resume.acquire();
}

bool Simulator::is_ended(const SimulatedTask* task) const { return task->ended; }

bool Simulator::has_task(const std::string& name) const
{
    return std::any_of(_tasks.begin(), _tasks.end(), [&](const auto& task) { return !task->ended && task->name == name; });
}

void Simulator::notify(SimulatedTask* task) { task->notifications++; }

uint32_t Simulator::take_notification(uint32_t ticks)
{
    SimulatedTask* task = current_task;
    if(task == nullptr) throw std::logic_error("Only a task can wait for a notification");
    wait(ticks, [task] { return task->notifications > 0; });
    const uint32_t count = task->notifications;
    task->notifications = 0;
    return count;
}

SimulatedTimer* Simulator::create_timer(void (*callback)(void*), void* arg)
{
    // all timers share one task, like on the ESP32
    if(_timers.empty()) create_task([](void*)
    {
        for(;;)
        {
            SimulatedTimer* due = nullptr;
            sim.wait(FOREVER, [&due]
            {
                for(const auto& timer : sim._timers) if(timer->is_active && timer->due_ms <= sim._now_ms) { due = timer.get(); return true; }
                return false;
            });
            due->is_active = false;
            due->callback(due->arg);
        }
    }, nullptr, 22, "esp_timer");

    _timers.push_back(std::make_unique<SimulatedTimer>());
    _timers.back()->callback = callback;
    _timers.back()->arg = arg;
    return _timers.back().get();
}
#pragma endregion

#pragma region pins and expander
void Simulator::set_pin(int pin, bool level)
{
    Pin& p = _pins[pin];
    if(p.level == level) return;
    if(on_pin) on_pin(pin, level);
    p.level = level;
    if(p.handler && p.interrupt_enabled && (p.mode == CHANGE || p.mode == (level ? RISING : FALLING))) p.handler();
}

void Simulator::attach_interrupt(int pin, std::function<void()> handler, int mode)
{
    _pins[pin].handler = std::move(handler);
    _pins[pin].mode = mode;
}

// The expander pulls its interrupt pin low while an input differs from what was last read.
void Simulator::set_expander(int input, bool level)
{
    const uint16_t mask = static_cast<uint16_t>(1u << input);
    _expander = static_cast<uint16_t>(level ? _expander | mask : _expander & ~mask);
    set_pin(EXPANDER_INTERRUPT_PIN, _expander == _expander_read);
}

uint16_t Simulator::read_expander()
{
    _expander_read = _expander;
    set_pin(EXPANDER_INTERRUPT_PIN, true);
    return _expander;
}
#pragma endregion
