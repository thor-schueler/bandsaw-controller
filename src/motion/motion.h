// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

#ifndef _MOTION_H_
#define _MOTION_H_

#include "Arduino.h"
#include <functional>
#include <atomic>
#include <TMCStepper.h>
#include "driver/ledc.h"
#include "src/logging/SerialLogger.h"

// UART pins (single-wire PDN_UART)
#define TMC_UART_TX   17   // ESP32 TX → module RX pad via 1K resistor (PDN_UART)
#define TMC_UART_RX   16   // ESP32 RX → module RX pad (PDN_UART)

// Step/Dir pins
#define STEP_PIN      2
#define DIR_PIN       15
#define EN_PIN        0
#define DIAG_PIN      13

// PWM channel
#define STEP_PWM_CHANNEL 0

// TMC2209 settings
#define R_SENSE       0.10f
#define DRIVER_ADDR   0b00
#define LIMIT_1_PIN 33
#define LIMIT_2_PIN 35
#define LIMIT_CONFIRM_US 20             // a limit switch must read closed twice, this far apart

#define SOLENOID_A_PIN 12
#define SOLENOID_B_PIN 14
#define POWER_RELAY_PIN 25

// motion parameters
#define MOTOR_CURRENT 2000
#define MOTOR_MICROSTEPS 4
#define MOTOR_STEPS_PER_REV 200.0f
#define LEADSCREW_LEAD_MM 4.0f
#define GEAR_RATIO 20.0f / 80.0f
#define MM_PER_INCH 25.4f

#define FREQUENCY_MAX 1500 * (MOTOR_MICROSTEPS == 0 ? 1 : MOTOR_MICROSTEPS) 
#define FREQUENCY_MIN 25 * (MOTOR_MICROSTEPS == 0 ? 1 : MOTOR_MICROSTEPS) 
#define FREQUENCY_HOME_INC 25 * (MOTOR_MICROSTEPS == 0 ? 1 : MOTOR_MICROSTEPS) 
#define FREQUENCY_HOME_MANUAL_INCREMENT 5 * (MOTOR_MICROSTEPS == 0 ? 1 : MOTOR_MICROSTEPS) 
#define FREQUENCY_HOME_START FREQUENCY_MIN
#define FREQUENCY_HOME 800 * (MOTOR_MICROSTEPS == 0 ? 1 : MOTOR_MICROSTEPS) 
#define FREQUENCY_BASE 400 * (MOTOR_MICROSTEPS == 0 ? 1 : MOTOR_MICROSTEPS) 

#define FREQUENCY_FEED_MIN 12 * (MOTOR_MICROSTEPS == 0 ? 1 : MOTOR_MICROSTEPS) 
#define FREQUENCY_FEED_MAX 250 * (MOTOR_MICROSTEPS == 0 ? 1 : MOTOR_MICROSTEPS) 
#define FREQUENCY_FEED 100 * (MOTOR_MICROSTEPS == 0 ? 1 : MOTOR_MICROSTEPS) 
#define FREQUENCY_FEED_START FREQUENCY_FEED_MIN
#define FREQUENCY_FEED_INCREMENT 2 * (MOTOR_MICROSTEPS == 0 ? 1 : MOTOR_MICROSTEPS)
#define FREQUENCY_STALL_MIN 50 * (MOTOR_MICROSTEPS == 0 ? 1 : MOTOR_MICROSTEPS)     // below, the load reading is too small and noisy to detect a stall

// wheel parameters
#define STEPS_PER_CLICK 100
#define PERIOD_OVERSHOOT_FACTOR 1.2f
#define FREQUENCY_MANUAL_MIN 12 * (MOTOR_MICROSTEPS == 0 ? 1 : MOTOR_MICROSTEPS) 
#define FREQUENCY_MANUAL_MAX 500 * (MOTOR_MICROSTEPS == 0 ? 1 : MOTOR_MICROSTEPS) 
#define ACCELERATION_ALPHA 0.2f
#define DECELERATION_ALPHA 0.6f
#define STEP_DECAY_BUFFER_PERIODS 250
#define STEP_DECAY_FACTOR 0.99f
#define STEP_DECAY_FLOOR 200
#define WHEEL_PAUSE_LATENCY 5000
#define MANUAL_SPEED_MONITORING_PERIOD 250

// load logging, switched on and off by the log_feed_load setting
#define LOG_DRIVER_MODE_SAMPLES 40      // log the driver mode every 40 samples, about every 2 seconds
#define MOTION_RUNNER_STACK 3072        // homing and cutting tasks, includes headroom for the load logging and for talking to the driver


enum class BLADE_STATE : bool {
    STOPPED,
    RUNNING
};
using blade_state_t = BLADE_STATE;

enum class AIR_STATE : uint8_t {
    OFF,
    ON,
    AUTO
};
using air_state_t = AIR_STATE;


enum class COOLANT_STATE : uint8_t {
    OFF,
    ON,
    AUTO
};
using coolant_state_t = COOLANT_STATE; 

enum class EMS_STATE : bool {
    RUNNING,
    SHUTDOWN
};
using ems_state_t = EMS_STATE; 

enum class MOTION_STATE : uint8_t {
    IDLE,
    HOMING,
    FEEDING,
    LOCKED,
    SHUTDOWN
};
using motion_state_t = MOTION_STATE;

/**
 * @brief How a homing or cutting run has ended
 */
enum class RUN_RESULT : uint8_t {
    COMPLETED,      // reached the limit switch
    AT_LIMIT,       // was already there, so it has not moved
    STOPPED,        // by the operator
    EMERGENCY       // by the emergency stop
};
using run_result_t = RUN_RESULT;


/**
 * @brief Manages the blade movement, feed movement and other ciritcal items for bandsaw.
 * 
 */
class Motion
{
    public:

        /**
         * @brief Construct a new Motion object
         * 
         */
        Motion();

        /**
         * @brief Destroy the Motion object and cleans up associated resources
         * 
         */
        ~Motion();

        /**
         * @brief Initializes key objects and structures and starts the execution
         * 
         */
        void begin();

        /**
         * @brief Get the status of the bandsaw blade (running or stopped)
         * 
         * @return blade_state_t 
         */
        blade_state_t get_blade_status();

        /**
         * @brief Activates the blade
         * 
         * @return blade_state_t containing the actual state of the blade after execution 
         * 
         * @remark The blade will not activate if the EMS is active. 
         */
        blade_state_t activate_blade();

        /**
         * @brief Deactivates the blade
         * 
         * @return blade_state_t containing the actual state of the blade after execution 
         */
        blade_state_t deactivate_blade();

        /**
         * @brief Sets a callback function to be called when the blade is stopped due to safety criteria
         * @param callback - the callback function to be called when the blade is stopped due to safety criteria
         */
        void set_blade_safety_stop_callback(std::function<void()> callback) { this->_blade_safetry_stop_callback = callback; }

        /**
         * @brief Sets the status flag callback. This should be called whenever a motion function is toggled
         * @param callback - callback to register. 
         * 
         * @remarks - The callback takes the folling arguments:
         *              op - the operation to perform. SET=0 or CLEAR=1.
         *              value - the bit mask for the flags. the bit mask has the following meaning:
         *                  bit 1 - blade is running
         *                  bit 2 - feed is engaged
         *                  bit 3 - coolant is engaged
         *                  bit 4 - airblast is engaged
         *                  bit 5,6 - stall guard margins: 
         *                      00 - stall guard off
         *                      01 - stall guard margin safe
         *                      10 - stall guard margin at risk
         *                      11 - stall guard stall detected
         */
        void set_status_flag_callback(std::function<void(uint8_t op, uint8_t value)> callback) { this->_status_flag_callback = callback; }

        /**
         * @brief Sets the callback to report the value portion of the status value. The value portion contains 
         * the stall guard value. 
         * 
         * @param callback - the callback to register.
         */
        void set_status_value_callback(std::function<void(uint8_t value)> callback) { this->_status_sg_value_callback = callback; }

        /**
         * @brief Manages the air blast solenoid based on the switch state
         * 
         * @param gpio_on - the state of the always on switch
         * @param gpio_auto - the state of the auto switch
         * @param indicator_callback - callback function invoked by the monitoring job when in AUTO mode
         * to set the correct indicator in the UI.
         * @return air_state_t - the actual state of the solenoid after the operation
         */
        air_state_t manage_air(uint8_t gpio_on, uint8_t gpio_auto, std::function<void(uint8_t, uint8_t)> indicator_callback);

        /**
         * @brief Manages the coolant solenoid based on the switch state
         * 
         * @param gpio_on - the state of the always on switch
         * @param gpio_auto - the state of the auto switch
         * @param indicator_callback - callback function invoked by the monitoring job when in AUTO mode
         * to set the correct indicator in the UI.
         * @return coolant_state_t - the actual state of the solenoid after the operation
         */
        coolant_state_t manage_coolant(uint8_t gpio_on, uint8_t gpio_auto, std::function<void(uint8_t, uint8_t)> indicator_callback);

        /**
         * @brief Manages the EMS shutdown and startup
         * 
         * @param gpio_state - the state of the EMS gpio pin
         * @param ems_count - only for the release: get_ems_count() from before gpio_state was read. If the emergency stop
         * was pressed again since then, the release is ignored.
         * @return ems_state_t - The actual EMS state
         * 
         * @remarks - the actual EMS shutdown is performed via physical switch. The handler is responsible
         * for auxiliary shutdowns such as air and lubricant and feed
         */
        ems_state_t manage_ems_state(uint8_t gpio_state, uint32_t ems_count = 0);

        /**
         * @brief Gets the current EMS state
         */
        ems_state_t get_ems_state() { return this->_ems_state; }

        /**
         * @brief Counts the emergency shutdowns. Something that takes a while can compare it with the value from its start
         * to find out if there was a shutdown in the meantime, even if that has already been cleared again.
         */
        uint32_t get_ems_count() { return this->_ems_count.load(); }

        /**
         * @brief Reports if the task for homing or cutting still exists.
         */
        bool has_feed_task() { return this->_homing_task != NULL || this->_cutting_task != NULL; }

        /**
         * @brief Starts the homing sequence
         * 
         * @param complete - function to call when it is complete. nullptr to stop instead.
         * @return false if it should stop, but the task has not ended in time. The motor is off even then. 
         */
        bool home(std::function<void(run_result_t)> complete);

        /**
         * @brief Starts the cutting and feeding sequence
         * 
         * @param complete - function to call when it is complete. nullptr to stop instead.
         * @return false if it should stop, but the task has not ended in time. The motor is off even then. 
         */
        bool feed(std::function<void(run_result_t)> complete);

        /**
         * @brief Gets the current state of the motion object
         * 
         * @return motion_state_t - a state enum class.
         */
        motion_state_t get_state() { return this->_state; }

        /**
        * @brief Gets the current feed rate.
        *
        * Assumptions:
        * - 200 step/rev motor
        * - 4 microsteps/full step
        * - 20T : 80T pulley ratio (4:1 reduction)
        * - TR8x4 leadscrew (4 mm lead)
        *
        * @return Feed rate in inches per minute.
        */
        float feed_rate_ipm();

        /**
         * @brief Gets the feed rate for a step frequency.
         * 
         * @param frequency - step frequency in Hz
         * @return float - the feed rate in inches per minute
         */
        static float frequency_to_ipm(float frequency);

        /**
         * @brief Sets the feed rate that the next cuts start with. The wheel can still change it during a cut. 
         * 
         * @param ipm - the feed rate in inches per minute. 0 goes back to the default.
         * @return float - the feed rate that is used, which is always one that the machine can do.
         */
        float set_starting_feed(float ipm);

        /**
         * @brief Gets the cutting metric for the current cut. If the machine is not in cutting mode, it will return 0. 
         * 
         * @return uint32_t - A compound of four different cutting indicators, each a uint8_t: 
         *          - bit 0...7     : Feed speed in 10 thou IPM
         *          - bit 8...15    : Stallguard value (stallguard theoretically gooes to 1023, but any meaningfull value is going to be below 255)
         *          - bit 16...23   : Stallguard smoothed value
         *          - bit 24...31   : Stallguard derivative
         */
        uint32_t get_cutting_metric();

        /**
         * @brief Processes wheel movement events and takes the appropriate actions depending on hte motion state.
         * @param direction - the direction of the wheel movement.
         * @param steps - the number of steps moved.
         */
        void process_wheel_movement(int direction, int steps); 

        /**
         * @brief Puts the machine into MOTION_STATE::LOCKED
         * 
         */
        void lock() { if(this->_ems_state != EMS_STATE::SHUTDOWN) this->_state = MOTION_STATE::LOCKED; }


        /**
         * @brief Puts the machine into MOTION_STATE::IDLE
         * 
         */
        void unlock() 
        { 
            this->_state = MOTION_STATE::IDLE; 
            if(this->_ems_state == EMS_STATE::SHUTDOWN) this->_state = MOTION_STATE::SHUTDOWN;      // only the release of the EMS ends the shutdown
        }

        /**
         * @brief Reports if the carriage is at the home limit. 
         * @return true if at home limit, false otherwise
         */
        bool is_home() { return !digitalRead(LIMIT_1_PIN); }

        /**
         * @brief Reports if the carriage is at the feed limit. 
         * @return true if at feed limit, false otherwise
         */
        bool is_feed_limit() { return !digitalRead(LIMIT_2_PIN); }

        /**
         * @brief Deterimes if feed is possible in a given direction
         * @param direction - Desired direction. False towards home, True towards the blade
         * @return True if feeding is allowed, false if not.
         */
        bool can_feed(bool direction) 
        {
            // diretion is low towards home and high towards the blade
            // LIMIT_PIN_1 is home, active low
            // LIMIT_PIN_2 is feed limit, active low
            if(!direction && digitalRead(LIMIT_1_PIN)) return true;
            if(direction && digitalRead(LIMIT_2_PIN)) return true;
            return false;
        }

        /**
         * @brief Logs the usage of the various task stacks to the console
         * 
         */
        void log_stack_usage();

    protected:

        /**
         * @brief Event handler watching TMC Stepper Diag pin for stall guard notifications
         * @param arg - argumnent passed to the handler, expected to be the instance of the calling object and can 
         * be cast to Motion*
         */
        static void IRAM_ATTR stall_isr(void * arg);

        /**
         * @brief Event handler watching the stepper limit switches.
         * @param arg - argumnent passed to the handler, expected to be the instance of the calling object and can 
         * be cast to Motion*
         */        
        static void IRAM_ATTR limit_isr(void * arg);

        /**
         * @brief Checks if a limit switch is closed. Can be called from an interrupt.
         * @param pin - LIMIT_1_PIN for home, LIMIT_2_PIN for the feed limit. Both are active low.
         * 
         * @remarks Reads twice, so that a spike of a few microseconds does not count as closed. 
         */
        static bool IRAM_ATTR is_limit_closed(uint8_t pin);

        /**
         * @brief Task function performing the homing to of the feed carriage
         * 
         * @param args - pointer to task arguments 
         */
        static void homing_runner(void * args);

        /**
         * @brief Task function performing the cutting with automatic feed
         * 
         * @param args - pointer to task arguments 
         */
        static void cutting_runner(void * args);

        /**
         * @brief Task function performing manual movement based on the wheel motion
         * 
         * @param args - pointer to task arguments 
         */
        static void manual_feed_runner(void* args);

        /**
         * @brief Task function monitoring the blade state to enable air and collant when on auto....
         * 
         * @param args - task arguments
         */
        static void blade_monitor(void * args);

        /**
         * @brief Task function monitoring the blade state with respect to end stop action and 
         * other situations that might require a stop
         * 
         * @param args - task arguments
         */
        static void blade_safety_monitor(void * args);

        /** 
         * @brief Monitors the feed speed in manual feeding mode.
         * 
         * @param args = task arguments
         */
        static void manual_speed_monitor(void *args);


    private:

        /**
         * @brief request a task to stop and wait for it to acknowledge exit.
         * 
         * This pattern is safer than simply toggling a volatile flag and spinning on the handle because
         * it ensures the task owns the shutdown path and the handle is cleared only after exit.
         * 
         * @return true if the task has ended, false if it is still running after the timeout. 
         */
        bool request_task_stop(TaskHandle_t& task_handle, std::atomic<bool>& stop_flag, const char* task_name, uint32_t timeout_ms = 0);

        /**
         * @brief Checks if the blade is allowed to run based on safety criteria
         * @return true if the blade is allowed to run, false otherwise
         */
        bool is_blade_allowed_to_run();

        /**
         * @brief Logs which chopper mode the TMC2209 is really using. Only reads from the driver, changes nothing.
         * @param when - label for the log line, for example "feed" or "home"
         */
        void log_driver_mode(const char* when);

        /**
         * @brief Gets the load reading to expect at a feed speed when nothing is being cut.
         * 
         * @param frequency - step frequency in Hz
         * @return uint16_t - the expected StallGuard reading
         */
        static uint16_t get_unloaded_reading(uint16_t frequency);

        /**
         * @brief Writes the complete basic configuration to the TMC2209.
         */
        void configure_driver();

        /**
         * @brief Checks before a movement if the TMC2209 still has its configuration, and writes it again if not.
         */
        void ensure_driver_configured();

        /**
         * @brief Waits until the handwheel task has let go of the stepper, and drops the steps it has left. 
         */
        void wait_for_manual_feed();

        /**
         * @brief Reserves the stepper for the handwheel task.
         * 
         * @return true if the handwheel can move the carriage, false if something else is using it. 
         */
        bool claim_manual_feed();

        HardwareSerial* _tmc_serial = nullptr;
        TMC2209Stepper* _tmc_driver = nullptr;
        std::atomic<uint16_t> _steps_taken{0};
        std::atomic<int32_t> _step_balance{0};
        std::atomic<bool> _is_manual_feed_moving{false};    // the handwheel task is using the stepper
        std::atomic<uint16_t> _manual_frequency{800};
        std::atomic<int64_t> _time_stamp{esp_timer_get_time()};
        std::atomic<uint16_t> _frequency{0};
        std::atomic<uint16_t> _starting_frequency{FREQUENCY_FEED};      // of a cut, after speeding up
        
        bool _should_use_task_for_manual_speed = true;
        volatile bool _home_limit = false;
        volatile bool _feed_limit = false;
        std::atomic<uint32_t> _ems_count{0};
        std::atomic<bool> _homing_runner_stop_requested{false};
        std::atomic<bool> _blade_monitor_stop_requested{false};
        std::atomic<bool> _blade_safety_monitor_stop_requested{false};
        std::atomic<bool> _speed_monitor_stop_requested{false};
        std::atomic<bool> _manual_feed_runner_stop_requested{false};
        std::atomic<bool> _cutting_runner_stop_requested{false};
        volatile bool _stall_alert = false;             // set by the driver's stall signal, cleared by the cutting task
        volatile uint32_t _stall_ms = 0;                // time of the last stall signal
        volatile float _manual_speed = 0;        
        volatile uint32_t _last_wheel_click = 0;
        volatile bool _blade_stop_requested = false;
        uint32_t _cutting_metric = 0;

        volatile motion_state_t _state = MOTION_STATE::IDLE;
        volatile ems_state_t _ems_state = EMS_STATE::RUNNING;
        volatile air_state_t _air_state = AIR_STATE::OFF;
        volatile coolant_state_t _coolant_state = COOLANT_STATE::OFF;
        TaskHandle_t _homing_task = NULL;
        TaskHandle_t _manual_feed_task = NULL;
        TaskHandle_t _manual_speed_task = NULL;
        TaskHandle_t _blade_task = NULL;
        TaskHandle_t _blade_safety_task = NULL;
        TaskHandle_t _cutting_task = NULL;

        std::function<void()> _blade_safetry_stop_callback = nullptr;
        std::function<void(uint8_t op, uint8_t value)> _status_flag_callback = nullptr;
        std::function<void(uint8_t value)> _status_sg_value_callback = nullptr;
};

struct TaskArgs
{
    Motion* self;
    std::function<void(run_result_t)> callback;
};

struct BladeTaskArgs
{
    Motion* self;
    std::function<void(uint8_t, uint8_t)> callback;
};



#endif // _MOTION_H_