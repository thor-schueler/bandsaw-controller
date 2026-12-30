// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

#include <cassert>
#include "motion.h"
#include "src/config/config.h"

ledc_channel_config_t _channel_config = {
    .gpio_num   = STEP_PIN,
    .speed_mode = LEDC_HIGH_SPEED_MODE,
    .channel    = LEDC_CHANNEL_0,
    .timer_sel  = LEDC_TIMER_0,
    .duty       = 512,  // 50% duty cycle on 12-bit resolution
    .hpoint     = 0
 };

/**
 * @brief Construct a new Motion object
 * 
 */
Motion::Motion()
{
    this->_tmc_serial = new HardwareSerial(2);
    this->_tmc_driver = new TMC2209Stepper(this->_tmc_serial, R_SENSE, DRIVER_ADDR);
}

/**
 * @brief Destroy the Motion object and cleans up associated resources
 * 
 */
Motion::~Motion()
{
    this->request_task_stop(this->_blade_task, this->_blade_monitor_stop_requested, "bladeMonitor");
    this->request_task_stop(this->_blade_safety_task, this->_blade_safety_monitor_stop_requested, "bladeSafetyMonitor");        
    this->request_task_stop(this->_manual_speed_task, this->_speed_monitor_stop_requested, "manualSpeedMonitor");
    this->request_task_stop(this->_manual_feed_task, this->_manual_feed_runner_stop_requested, "manualFeedRunner");
    this->request_task_stop(this->_homing_task, this->_homing_runner_stop_requested, "homingRunner");
    this->request_task_stop(this->_cutting_task, this->_cutting_runner_stop_requested, "cuttingRunner");
              
    delete this->_tmc_driver;
    this->_tmc_serial->end();
    delete this->_tmc_serial;
}

/**
 * @brief Logs the usage of the various task stacks to the console
 * 
 */
void Motion::log_stack_usage()
{
    if(this->_homing_task != NULL)      Logger.Info_f(F("Motion: Homing runner High Water Mark:         %u"), uxTaskGetStackHighWaterMark(this->_homing_task));
    if(this->_manual_feed_task != NULL) Logger.Info_f(F("Motion: Manual feed runner High Water Mark:    %u"), uxTaskGetStackHighWaterMark(this->_manual_feed_task));
    if(this->_manual_speed_task != NULL)Logger.Info_f(F("Motion: Manual speed task High Water Mark:     %u"), uxTaskGetStackHighWaterMark(this->_manual_speed_task));
    if(this->_blade_task != NULL)       Logger.Info_f(F("Motion: Blade Monitor High Water Mark:         %u"), uxTaskGetStackHighWaterMark(this->_blade_task));
    if(this->_blade_safety_task != NULL)Logger.Info_f(F("Motion: Blade Safety High Water Mark:          %u"), uxTaskGetStackHighWaterMark(this->_blade_safety_task));
    if(this->_cutting_task != NULL)     Logger.Info_f(F("Motion: Cutting Task High Water Mark:          %u"), uxTaskGetStackHighWaterMark(this->_cutting_task));
}

/**
 * @brief Logs which chopper mode the TMC2209 is really using. Only reads from the driver, changes nothing.
 * 
 * @param when - label for the log line, for example "feed" or "home"
 * 
 * @remarks The SPREAD pin is high on this board and inverts the en_spreadCycle flag. This is used on purpose:
 * en_spreadCycle(true) selects StealthChop for the feed, because StallGuard only works there. en_spreadCycle(false) selects
 * SpreadCycle for homing and the handwheel, which is smooth and quiet at higher speeds. The fields are:
 *          - spread_flag : en_spreadCycle as reported by the driver. On this board that is the opposite of what was written
 *          - spread_pin  : level of the SPREAD pin
 *          - stealth     : 1 = driver is running StealthChop, 0 = driver is running SpreadCycle
 *          - error       : 1 = at least one of the reads failed, ignore the line
 */
void Motion::log_driver_mode(const char* when)
{
    bool error = false;
    const bool spread_flag = this->_tmc_driver->en_spreadCycle();
    error |= this->_tmc_driver->CRCerror;
    const bool spread_pin = this->_tmc_driver->spread_en();
    error |= this->_tmc_driver->CRCerror;
    const bool stealth = this->_tmc_driver->stealth();
    error |= this->_tmc_driver->CRCerror;
    Logger.Info_f(F("MODE,%s,spread_flag=%d,spread_pin=%d,stealth=%d,error=%d"), when, spread_flag, spread_pin, stealth, error);
}

/**
 * @brief Gets the load reading to expect at a feed speed when nothing is being cut.
 * 
 * @param frequency - step frequency in Hz
 * @return uint16_t - the expected StallGuard reading
 * 
 * @remarks Average readings of a feed without stock on 2026-12-29, straight lines in between. Record them again with the 
 * log_feed_load setting after changes to the motor, its current, the microsteps, the supply voltage or the mechanics.
 */
uint16_t Motion::get_unloaded_reading(uint16_t frequency)
{
    static constexpr struct { uint16_t frequency; uint16_t reading; } BASELINE[] =
        {{ 48, 1 }, { 104, 19 }, { 208, 53 }, { 400, 101 }, { 608, 153 }, { 816, 198 }, { 1000, 233 }};

    if(frequency <= BASELINE[0].frequency) return BASELINE[0].reading;
    for(size_t i = 1; i < std::size(BASELINE); i++)
    {
        const auto& a = BASELINE[i-1];
        const auto& b = BASELINE[i];
        if(frequency <= b.frequency) return a.reading + (b.reading - a.reading) * (frequency - a.frequency) / (b.frequency - a.frequency);
    }
    return BASELINE[std::size(BASELINE) - 1].reading;
}

/**
 * @brief Writes the complete basic configuration to the TMC2209.
 * 
 * @remarks The driver forgets all of it when it loses its power, while the ESP32 can keep running from USB. Without it
 * the driver takes a different number of microsteps, by default 256 instead of 4, and uses a different current.
 */
void Motion::configure_driver()
{
    this->_tmc_driver->begin();
    this->_tmc_driver->toff(4);
    this->_tmc_driver->blank_time(24);
    this->_tmc_driver->rms_current(MOTOR_CURRENT);      // Maximum Stepper current
    this->_tmc_driver->microsteps(MOTOR_MICROSTEPS);    // Microsteps per step
    this->_tmc_driver->intpol(true);

    //
    // StallGuard configuration
    //
    this->_tmc_driver->en_spreadCycle(false);           // SpreadCycle, inverted by the SPREAD pin, see log_driver_mode
    this->_tmc_driver->pwm_autoscale(true);
    this->_tmc_driver->TCOOLTHRS(0);                    // Stallguard disabled at this time
    this->_tmc_driver->SGTHRS(0);                       // Stallguard disabled at this time
    this->_tmc_driver->irun(31);                        // Running current ratio, 31 = 100%
    this->_tmc_driver->ihold(31);                       // Holding current ratio, 31 = 100%

    this->_tmc_driver->GSTAT(0b111);                    // clears the reset flag, so that it shows the next loss of power
}

/**
 * @brief Checks before a movement if the TMC2209 still has its configuration, and writes it again if not. 
 * 
 * @remarks Call this only while the stepper is disabled. It takes about 5ms if the configuration is still there.
 */
void Motion::ensure_driver_configured()
{
    if(!(this->_tmc_driver->GSTAT() & 0x01) && !this->_tmc_driver->CRCerror) return;

    Logger.Info(F("... TMC2209 has lost its configuration or does not answer. Configuring it again."));
    this->configure_driver();
    if((this->_tmc_driver->GSTAT() & 0x01) || this->_tmc_driver->CRCerror)
        Logger.Error(F("TMC2209 does not accept its configuration. The feed speed will be wrong."));
}

/**
 * @brief Initializes key objects and structures and starts the execution
 * 
 */
void Motion::begin()
{
    Logger.Info(F("... Begin motion controller execution."));
    // Blade Motor pin
    Logger.Info(F("...   Configure saw blade GPIO."));
    pinMode(POWER_RELAY_PIN, OUTPUT);
    digitalWrite(POWER_RELAY_PIN, HIGH);

    // Configure Solenoid pins
    Logger.Info(F("...   Configure solenoid GPIO."));
    pinMode(SOLENOID_A_PIN, OUTPUT);
    pinMode(SOLENOID_B_PIN, OUTPUT);
    digitalWrite(SOLENOID_A_PIN, LOW);                      // active high
    digitalWrite(SOLENOID_B_PIN, LOW);                      // active high

     // Attach limit switches
    Logger.Info(F("...   Configure end stop limit switches."));
    pinMode(LIMIT_1_PIN, INPUT);
    pinMode(LIMIT_2_PIN, INPUT);
    attachInterruptArg(LIMIT_1_PIN, limit_isr, this, CHANGE);  
    attachInterruptArg(LIMIT_2_PIN, limit_isr, this, CHANGE); 

    // Stepper pins
    Logger.Info(F("...   Configure stepper pins GPIO."));
    pinMode(DIR_PIN, OUTPUT);
    pinMode(EN_PIN, OUTPUT);
    pinMode(DIAG_PIN, INPUT_PULLUP);
    digitalWrite(EN_PIN, HIGH);                             // disable stepper initially  
    digitalWrite(DIR_PIN, HIGH);                            // initialize feed direction towards blade       
    attachInterruptArg(DIAG_PIN, stall_isr, this, RISING);  // or FALLING depending on polarity

    // PWM configuration
    Logger.Info(F("...   Configure PWM for stepper."));
    ledc_timer_config_t _timer_config = {
        .speed_mode      = LEDC_HIGH_SPEED_MODE,
        .duty_resolution = LEDC_TIMER_12_BIT,
        .timer_num       = LEDC_TIMER_0,
        .freq_hz         = FREQUENCY_BASE,
        .clk_cfg         = LEDC_USE_APB_CLK,
    };

    esp_err_t r = ledc_timer_config(&_timer_config);
    if(r != ESP_OK) Logger.Error_f(F("PWM timer configuration failed with 0x%04X"), r);
    r = ledc_channel_config(&_channel_config);
    if(r != ESP_OK) Logger.Error_f(F("PWM channel configuration failed with 0x%04X"), r);
    r = ledc_stop(LEDC_HIGH_SPEED_MODE, LEDC_CHANNEL_0, 0); 
    pinMode(STEP_PIN, OUTPUT); 
    this->_frequency = 0;
                // Stop LEDC PWM for now, force STEP low this allow for manual control. 
                // we are only using PWM feed for homing and feeding. 
    if(r != ESP_OK) Logger.Error_f(F("PWM pausing failed with 0x%04X"), r);

    // Task Registration
    Logger.Info(F("...   Starting motion management tasks."));
    xTaskCreatePinnedToCore(manual_feed_runner, "manualFeedRunner", 2560, this, 1, &_manual_feed_task, 1);
    xTaskCreatePinnedToCore(blade_safety_monitor, "bladeSafetyMonitor", 2048, this, 5, &_blade_safety_task, 1);

    // Start driver serial
    Logger.Info(F("...   Starting TMC2209 driver."));
    this->_tmc_serial->begin(115200, SERIAL_8N1, TMC_UART_RX, TMC_UART_TX);
    this->configure_driver();

    Logger.Info(F("...   TMC2209 initialized with StallGuard."));
    Logger.Info_f(F("...   PWM freq: %u"), ledc_get_freq(LEDC_HIGH_SPEED_MODE, LEDC_TIMER_0));
    Logger.Info_f(F("...   Driver IHold/IRun: 0x%08X"), this->_tmc_driver->IHOLD_IRUN());
    Logger.Info_f(F("...   Driver TPowerDown: 0x%08X"), this->_tmc_driver->TPOWERDOWN());
    Logger.Info_f(F("...   Driver Config: 0x%08X"), this->_tmc_driver->GCONF());
    Logger.Info_f(F("...   Driver Status: 0x%08X"), this->_tmc_driver->DRV_STATUS());
    Logger.Info(F("...   Done."));
}

/**
 * @brief request a task to stop and wait for it to acknowledge exit.
 * 
 * This pattern is safer than simply toggling a volatile flag and spinning on the handle because
 * it ensures the task owns the shutdown path and the handle is cleared only after exit.
 * 
 * @return true if the task has ended, false if it is still running after the timeout. 
 * 
 * @remarks Every task clears its own handle at the end, so do not use the handle in here. It can become invalid at 
 * any moment. 
 */
bool Motion::request_task_stop(TaskHandle_t& task_handle, std::atomic<bool>& stop_flag, const char* task_name, uint32_t timeout_ms)
{
    if(task_handle == NULL) return true;
    if(timeout_ms == 0) timeout_ms = Config::Timeouts().task_shutdown_timeout;

    stop_flag.store(true, std::memory_order_release);
    const uint32_t start_ms = millis();
    while(task_handle != NULL && (millis() - start_ms) < timeout_ms)
    {
        vTaskDelay(pdMS_TO_TICKS(10));
    }

    if(task_handle != NULL)
    {
        Logger.Info_f(F("... Motion: timed out waiting for %s task to exit; task owns shutdown path and retains control."), task_name);
        return false;
    }
    return true;
}

/**
 * @brief Event handler watching TMC Stepper Diag pin for stall guard notifications
 * @param arg - argumnent passed to the handler, expected to be the instance of the calling object and can 
 * be cast to Motion*
 */
void IRAM_ATTR Motion::stall_isr(void * arg) 
{
    Motion *_this = reinterpret_cast<Motion *>(arg);
    if(_this->_state == MOTION_STATE::FEEDING && _this->_frequency.load() >= FREQUENCY_STALL_MIN) 
    {
        // only when stallguard is running during cutting motion. The cutting task updates the display. 
        _this->_stall_ms = millis();
        _this->_stall_alert = true;
    }
}

/**
 * @brief Checks if a limit switch is closed. Can be called from an interrupt.
 * @param pin - LIMIT_1_PIN for home, LIMIT_2_PIN for the feed limit. Both are active low.
 * 
 * @remarks Reads twice, so that a spike of a few microseconds does not count as closed. 
 */
bool IRAM_ATTR Motion::is_limit_closed(uint8_t pin)
{
    assert(pin == LIMIT_1_PIN || pin == LIMIT_2_PIN);
    if(digitalRead(pin)) return false;
    delayMicroseconds(LIMIT_CONFIRM_US);
    return !digitalRead(pin);
}

/**
 * @brief Event handler watching the stepper limit switches.
 * @param arg - argumnent passed to the handler, expected to be the instance of the calling object and can 
 * be cast to Motion*
 * 
 * @remarks There is no debouncing on purpose. A bouncing switch only repeats the stop, but ignoring edges for a while 
 * can miss the one that matters. The limit flags stay set until the next homing or cutting run, because the contact 
 * can open again right after the motor has been stopped. 
 */ 
void IRAM_ATTR Motion::limit_isr(void * arg) 
{    
    Motion *_this = reinterpret_cast<Motion *>(arg);
    const bool home = is_limit_closed(LIMIT_1_PIN);
    const bool feed = is_limit_closed(LIMIT_2_PIN);
    const bool dir = digitalRead(DIR_PIN);                      // low - towards home, high - towards feed

    if((home && !dir) || (feed && dir))
    {
        digitalWrite(EN_PIN, HIGH);  // disable Stepper
        if(home && !dir) _this->_home_limit = true;
        if(feed && dir) _this->_feed_limit = true;
        if(_this->_status_flag_callback != nullptr) _this->_status_flag_callback(1, 0x02);
    }
    if(feed) _this->_blade_stop_requested = true;               // force blade off if feed limit is reached. This is a safety feature to prevent the blade from running when the feed is at the end of travel.
}

/**
 * @brief Checks if the blade is allowed to run based on safety criteria
 * @return true if the blade is allowed to run, false otherwise
 */
bool Motion::is_blade_allowed_to_run()
{
    if(this->_ems_state == EMS_STATE::SHUTDOWN) return false;
    if(this->_state == MOTION_STATE::HOMING) return false;
    if(this->_state == MOTION_STATE::LOCKED) return false;
    if(this->_state == MOTION_STATE::SHUTDOWN) return false;
    if(this->_blade_stop_requested) return false;
    if(!digitalRead(LIMIT_2_PIN)) return false;
        // this reads the feed limit switch and disallows the blade
        // to run once the feed limit is reached.
    return true;
}

/**
 * @brief Get the status of the bandsaw blade (running or stopped)
 * 
 * @return blade_state_t 
 */
blade_state_t Motion::get_blade_status()
{
    return digitalRead(POWER_RELAY_PIN) ? BLADE_STATE::STOPPED : BLADE_STATE::RUNNING;
        // The relay to switch on the blade is active low...
}

/**
 * @brief Activates the blade
 * 
 * @return blade_state_t containing the actual state of the blade after execution 
 * 
 * @remark The blade will not activate if the EMS is active. 
 */
blade_state_t Motion::activate_blade()
{
    if(!this->is_blade_allowed_to_run())
    {
        Logger.Info(F("... Received request to activate blade, but safety criteria not met. Ignore..."));
        return BLADE_STATE::STOPPED;
    }
    if(this->_ems_state == EMS_STATE::SHUTDOWN) 
    {
        digitalWrite(POWER_RELAY_PIN, HIGH);
        Logger.Info(F("... Received request to activate blade, but EMS is toggled. Ignore..."));
        return BLADE_STATE::STOPPED;
    }
    if(this->get_blade_status() == BLADE_STATE::RUNNING)
    {
        Logger.Info(F("... Received request to activate blade, blade is already running. Ignore..."));
        return BLADE_STATE::RUNNING;    
    }
    digitalWrite(POWER_RELAY_PIN, LOW);
    if(this->_ems_state == EMS_STATE::SHUTDOWN)
    {
        // the emergency stop was pressed after the check above
        digitalWrite(POWER_RELAY_PIN, HIGH);
        return BLADE_STATE::STOPPED;
    }
    Logger.Info(F("... Saw blade has been actviated."));
    return BLADE_STATE::RUNNING;
}

/**
 * @brief Deactivates the blade
 * 
 * @return blade_state_t containing the actual state of the blade after execution 
 */
blade_state_t Motion::deactivate_blade()
{
    if(this->get_blade_status() == BLADE_STATE::STOPPED)
    {
        Logger.Info(F("... Received request to deactivate blade, blade is already stopped. Ignore..."));
        return BLADE_STATE::STOPPED;    
    }
    digitalWrite(POWER_RELAY_PIN, HIGH);
    Logger.Info(F("... Saw blade has been stopped."));
    return BLADE_STATE::STOPPED;
}

/**
 * @brief Task function monitoring the blade state to enable air and collant when on auto....
 * 
 * @param args - task arguments
 */
void Motion::blade_monitor(void * args)
{
    BladeTaskArgs* _args = static_cast<BladeTaskArgs*>(args);
    Motion* _this = _args->self;
    Logger.Info(F("... Starting blade monitoring task"));
    _this->_blade_monitor_stop_requested.store(false, std::memory_order_release);
    for(;;)
    {
        if(_this->_blade_monitor_stop_requested.load(std::memory_order_acquire))
        {
            Logger.Info(F("... Blade monitor task received termination request"));
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(50));
        if(_this->get_blade_status() == BLADE_STATE::STOPPED)
        {
            if(_this->_status_flag_callback != nullptr) _this->_status_flag_callback(1, 0x01);
            if(_this->_air_state == AIR_STATE::AUTO && digitalRead(SOLENOID_A_PIN) == HIGH)
            {
                if(_this->_status_flag_callback != nullptr) _this->_status_flag_callback(1, 0x08);
                digitalWrite(SOLENOID_A_PIN, LOW);
                _args->callback(5, 2);
            } 
            if(_this->_coolant_state == COOLANT_STATE::AUTO && digitalRead(SOLENOID_B_PIN) == HIGH)
            {
                if(_this->_status_flag_callback != nullptr) _this->_status_flag_callback(1, 0x04);
                digitalWrite(SOLENOID_B_PIN, LOW); 
                _args->callback(7, 2);
            }
        }
        else 
        {
            if(_this->_status_flag_callback != nullptr) _this->_status_flag_callback(0, 0x01);
            if(_this->_air_state == AIR_STATE::AUTO && digitalRead(SOLENOID_A_PIN) == LOW) 
            {
                if(_this->_status_flag_callback != nullptr) _this->_status_flag_callback(0, 0x08);
                digitalWrite(SOLENOID_A_PIN, HIGH);
                _args->callback(5, 0);
            }
            if(_this->_coolant_state == COOLANT_STATE::AUTO && digitalRead(SOLENOID_B_PIN) == LOW)
            {   
                if(_this->_status_flag_callback != nullptr) _this->_status_flag_callback(0, 0x04);
                digitalWrite(SOLENOID_B_PIN, HIGH);
                _args->callback(7, 0);
            }  
        }
    }
    Logger.Info(F("... Blade monitoring task complete"));
    _this->_blade_task = NULL;
    _this->_blade_monitor_stop_requested.store(false, std::memory_order_release);
    delete _args;
    vTaskDelete(NULL);
}

/**
 * @brief Task function monitoring the blade state with respect to end stop action and 
 * other situations that might require a stop
 * 
 * @param args - task arguments
 */
void Motion::blade_safety_monitor(void * args)
{
    Motion* _this = static_cast<Motion*>(args);
    Logger.Info(F("... Starting blade safety monitoring task"));
    _this->_blade_safety_monitor_stop_requested.store(false, std::memory_order_release);
    for(;;)
    {
        if(!_this->is_blade_allowed_to_run())
        {
            if(_this->get_blade_status() == BLADE_STATE::RUNNING)
            {
                _this->deactivate_blade();
                if(_this->_blade_safetry_stop_callback != nullptr) _this->_blade_safetry_stop_callback();
                Logger.Info(F("... Blade stop requested, deactivating blade."));
            }
            _this->_blade_stop_requested = false;
        }
        if(_this->get_blade_status() == BLADE_STATE::RUNNING && _this->_status_flag_callback != nullptr) _this->_status_flag_callback(0, 0x01);
        if(_this->get_blade_status() == BLADE_STATE::STOPPED && _this->_status_flag_callback != nullptr) _this->_status_flag_callback(1, 0x01);
        if(_this->_blade_safety_monitor_stop_requested.load(std::memory_order_acquire))
        {
            Logger.Info(F("... Blade safety monitor task received termination request"));
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    Logger.Info(F("... Blade safety monitoring task complete"));
    _this->_blade_safety_task = NULL;
    _this->_blade_safety_monitor_stop_requested.store(false, std::memory_order_release);
    vTaskDelete(NULL);
}

/**
 * @brief Manages the air blast solenoid based on the switch state
 * 
 * @param gpio_on - the state of the always on switch
 * @param gpio_auto - the state of the auto switch
 * @param indicator_callback - callback function invoked by the monitoring job when in AUTO mode
 * to set the correct indicator in the UI.
 * @return air_state_t - the actual state of the solenoid after the operation
 */
air_state_t Motion::manage_air(uint8_t gpio_on, uint8_t gpio_auto, std::function<void(uint8_t, uint8_t)> indicator_callback)
{
    if(gpio_auto == LOW && gpio_on == LOW)
    {
        // Leave auto first, then stop the monitor, and only then close the valve. The monitor opens it while the blade runs
        // for as long as this is on auto, and it finishes its current pass before it stops.
        this->_air_state = AIR_STATE::OFF;
        if(this->_blade_task != NULL && this->_coolant_state != COOLANT_STATE::AUTO)
        {
            this->request_task_stop(this->_blade_task, this->_blade_monitor_stop_requested, "bladeMonitor");
        }
        digitalWrite(SOLENOID_A_PIN, LOW);
        Logger.Info(F("... Air blast solendoid switched off"));
        if(this->_status_flag_callback != nullptr) this->_status_flag_callback(1, 0x08);
    }
    if(gpio_on == HIGH)
    {
        if(this->_blade_task != NULL && this->_coolant_state != COOLANT_STATE::AUTO)
        {
            this->request_task_stop(this->_blade_task, this->_blade_monitor_stop_requested, "bladeMonitor");
        }

        if(this->_ems_state == EMS_STATE::SHUTDOWN)
        {
            Logger.Info(F("... Air blast activation request received, but EMS is active. Ignoring..."));
            this->_air_state = AIR_STATE::AUTO;   
            return this->_air_state;
        }

        digitalWrite(SOLENOID_A_PIN, HIGH);
        if(this->_ems_state == EMS_STATE::SHUTDOWN) digitalWrite(SOLENOID_A_PIN, LOW);      // pressed after the check above
        Logger.Info(F("... Air blast solendoid switched on"));
        if(this->_status_flag_callback != nullptr) this->_status_flag_callback(0, 0x08);
        this->_air_state = AIR_STATE::ON;
    }
    if(gpio_auto)
    {
        digitalWrite(SOLENOID_A_PIN, LOW);
        Logger.Info(F("... Air blast solendoid switched to auto. Monitoring has started"));

        if(this->_blade_task == NULL) 
        {
            this->_blade_monitor_stop_requested.store(false, std::memory_order_release);
            BladeTaskArgs *args = new BladeTaskArgs{ this, indicator_callback };
            xTaskCreatePinnedToCore(blade_monitor, "bladeMonitor", 2048, args, 1, &_blade_task, 1);
        }

        this->_air_state =  AIR_STATE::AUTO;       
    }
    return this->_air_state;
}

/**
 * @brief Manages the coolant solenoid based on the switch state
 * 
 * @param gpio_on - the state of the always on switch
 * @param gpio_auto - the state of the auto switch
 * @param indicator_callback - callback function invoked by the monitoring job when in AUTO mode
 * to set the correct indicator in the UI.
 * @return coolant_state_t - the actual state of the solenoid after the operation
 */
coolant_state_t Motion::manage_coolant(uint8_t gpio_on, uint8_t gpio_auto, std::function<void(uint8_t, uint8_t)> indicator_callback)
{
    if(gpio_auto == LOW && gpio_on == LOW)
    {
        // Leave auto first, then stop the monitor, and only then close the valve. The monitor opens it while the blade runs
        // for as long as this is on auto, and it finishes its current pass before it stops.
        this->_coolant_state = COOLANT_STATE::OFF;
        if(this->_blade_task != NULL && this->_air_state != AIR_STATE::AUTO)
        {
            this->request_task_stop(this->_blade_task, this->_blade_monitor_stop_requested, "bladeMonitor");
        }
        digitalWrite(SOLENOID_B_PIN, LOW);
        Logger.Info(F("... Coolant solendoid switched off"));
        if(this->_status_flag_callback != nullptr) this->_status_flag_callback(1, 0x04);
    }
    if(gpio_on == HIGH)
    {
        if(this->_blade_task != NULL && this->_air_state != AIR_STATE::AUTO)
        {
            this->request_task_stop(this->_blade_task, this->_blade_monitor_stop_requested, "bladeMonitor");
        }

        if(this->_ems_state == EMS_STATE::SHUTDOWN)
        {
            Logger.Info(F("... Coolant activation request received, but EMS is active. Ignoring..."));
            this->_coolant_state = COOLANT_STATE::AUTO;  
            return this->_coolant_state; 
        }
        
        digitalWrite(SOLENOID_B_PIN, HIGH);
        if(this->_ems_state == EMS_STATE::SHUTDOWN) digitalWrite(SOLENOID_B_PIN, LOW);      // pressed after the check above
        Logger.Info(F("... Coolant solendoid switched on"));
        if(this->_status_flag_callback != nullptr) this->_status_flag_callback(0, 0x04);
        this->_coolant_state = COOLANT_STATE::ON;
    }
    if(gpio_auto)
    {
        digitalWrite(SOLENOID_B_PIN, LOW);
        Logger.Info(F("... Coolant solendoid switched to auto. Monitoring has started"));

        if(this->_blade_task == NULL) 
        {
            this->_blade_monitor_stop_requested.store(false, std::memory_order_release);
            BladeTaskArgs *args = new BladeTaskArgs{ this, indicator_callback };
            xTaskCreatePinnedToCore(blade_monitor, "Blade Monitor", 2048, args, 1, &_blade_task, 1);
        }
        this->_coolant_state = COOLANT_STATE::AUTO;       
    }
    return this->_coolant_state;
}

/**
 * @brief Manages the EMS shutdown and startup
 * 
 * @param gpio_state - the state of the EMS gpio pin
 * @param ems_count - only for the release: get_ems_count() from before gpio_state was read. If the emergency stop
 * was pressed again since then, the release is ignored.
 * @return ems_state_t - The actual EMS state (active low)
 * 
 * @remarks - the actual EMS shutdown is performed via physical switch. The handler is responsible
 * for auxiliary shutdowns such as air and lubricant and feed
 */
ems_state_t Motion::manage_ems_state(uint8_t gpio_state, uint32_t ems_count)
{
    if(!gpio_state)
    {
        // set the state before switching anything off, so that a task that is just enabling the stepper
        // sees the shutdown and disables it again.
        this->_ems_count.fetch_add(1);
        this->_ems_state = EMS_STATE::SHUTDOWN;
        this->_state = MOTION_STATE::SHUTDOWN;

        // shudown feed first
        digitalWrite(EN_PIN, HIGH);             // active low
        this->_step_balance.store(0);           // drop queued wheel steps, they must not run after the shutdown

        // shutdown pwoer relay 
        digitalWrite(POWER_RELAY_PIN, HIGH);    // active low
                                                // the power is already physically  disconnected 
                                                // physically via the EMS switch

        // shutdown solenoids
        digitalWrite(SOLENOID_A_PIN, LOW);      // active high
        digitalWrite(SOLENOID_B_PIN, LOW);      // active high
        if(this->_status_flag_callback != nullptr) this->_status_flag_callback(1, 0x0C);
                                                // clear the coolant and air flags here. The blade monitor only clears
                                                // them when it switches the solenoids off itself.
        Logger.Info(F("... Emergency shutdown performed, blade, feed and solenoids have been shutdown."));
        this->_frequency = 0;
    }
    else
    {
        this->_ems_state = EMS_STATE::RUNNING;
        if(this->_ems_count.load() != ems_count)
        {
            // another task has just processed a new press. It counts before it sets the state, so this can only
            // confirm the shutdown but never clear it.
            this->_ems_state = EMS_STATE::SHUTDOWN;
            return EMS_STATE::SHUTDOWN;
        }
        this->_frequency = 0;
        this->_state = MOTION_STATE::IDLE;
        this->_blade_stop_requested = false;
        Logger.Info(F("... Emergency shutdown cleared"));
    }
    return this->_ems_state;
}

/**
 * @brief Waits until the handwheel task has let go of the stepper, and drops the steps it has left. 
 * 
 * @remarks Homing and cutting call this once they have set the state. The handwheel task stops as soon as the state 
 * is not idle any more. Without waiting, it could reverse the run that has just started or switch off its motor. 
 */
void Motion::wait_for_manual_feed()
{
    const uint32_t start_ms = millis();
    while(this->_is_manual_feed_moving.load() && (millis() - start_ms) < 1000) vTaskDelay(1);
    if(this->_is_manual_feed_moving.load()) Logger.Error(F("The handwheel task did not stop in time."));
    this->_step_balance.store(0);
}

/**
 * @brief Reserves the stepper for the handwheel task.
 * 
 * @return true if the handwheel can move the carriage, false if something else is using it. 
 */
bool Motion::claim_manual_feed()
{
    // set this before looking at the state. Homing and cutting do it the other way round, so one of them always notices.
    this->_is_manual_feed_moving.store(true);
    if(this->_state == MOTION_STATE::IDLE) return true;
    this->_is_manual_feed_moving.store(false);
    return false;
}

/**
 * @brief Starts the homing sequence
 * 
 * @param complete - function to call when the homing is complete. nullptr to stop instead.
 * @return false if it should stop, but the task has not ended in time. The motor is off even then. 
 */
bool Motion::home(std::function<void(run_result_t)> complete)
{
    if(this->_homing_task != NULL || complete == nullptr)
    {
        if(this->_homing_task != NULL)
        {
            // switch the motor off right here. The task only notices the request in its next pass. 
            this->_homing_runner_stop_requested.store(true, std::memory_order_release);
            digitalWrite(EN_PIN, HIGH);
        }
        if(!this->request_task_stop(this->_homing_task, this->_homing_runner_stop_requested, "homingRunner")) return false;
                                        // the task still runs, and sets the state once it ends.
        if(_state == MOTION_STATE::HOMING) _state = MOTION_STATE::IDLE;
    }
    else
    {
        this->_homing_runner_stop_requested.store(false, std::memory_order_release);
        TaskArgs* args = new TaskArgs { this, std::move(complete) };
        xTaskCreatePinnedToCore(homing_runner, "homingRunner", MOTION_RUNNER_STACK, args, 1, &_homing_task, 1);
    }
    return true;
}

/**
 * @brief Starts the cutting and feeding sequence
 * 
 * @param complete - function to call when the homing is complete. nullptr to stop instead.
 * @return false if it should stop, but the task has not ended in time. The motor is off even then. 
 */
bool Motion::feed(std::function<void(run_result_t)> complete)
{
    if(this->_cutting_task != NULL || complete == nullptr)
    {
        if(this->_cutting_task != NULL)
        {
            // switch the motor off right here. The task only notices the request in its next pass, and then stops the blade. 
            this->_cutting_runner_stop_requested.store(true, std::memory_order_release);
            digitalWrite(EN_PIN, HIGH);
        }
        if(!this->request_task_stop(this->_cutting_task, this->_cutting_runner_stop_requested, "cuttingRunner")) return false;
                                        // the task still runs, and sets the state once it ends.
        if(_state == MOTION_STATE::FEEDING) _state = MOTION_STATE::IDLE;
    }
    else
    {
        this->_cutting_runner_stop_requested.store(false, std::memory_order_release);
        TaskArgs* args = new TaskArgs { this, std::move(complete) };
        xTaskCreatePinnedToCore(cutting_runner, "cuttingRunner", MOTION_RUNNER_STACK, args, 1, &_cutting_task, 1);
    }    
    return true;
}

/**
 * @brief Task function performing the homing to of the feed carriage
 * 
 * @param args - pointer to task arguments 
 */
void Motion::homing_runner(void * args)
{
    TaskArgs* _args = static_cast<TaskArgs*>(args);
    Motion* _this = _args->self;
    uint16_t i=0;
    uint16_t _s = _this->_frequency;
    bool startup_complete = false;

    Logger.Info(F("... Starting homing task"));
    _this->_state = MOTION_STATE::HOMING;
    _this->wait_for_manual_feed();
    _this->ensure_driver_configured();
    _this->_frequency = FREQUENCY_HOME_START;

    esp_err_t r = ledc_channel_config(&_channel_config);
    if(r != ESP_OK) Logger.Error_f(F("PWM channel configuration failed with 0x%04X"), r);
    r = ledc_set_freq(LEDC_HIGH_SPEED_MODE, LEDC_TIMER_0, _this->_frequency); 
    if(r != ESP_OK) Logger.Error_f(F("PWM frequency configuration failed with 0x%04X"), r);
            // enable PWM to drive the stepper

    Logger.Info_f(F("...   PWM freq: %u"), ledc_get_freq(LEDC_HIGH_SPEED_MODE, LEDC_TIMER_0));
    digitalWrite(DIR_PIN, LOW);         // set direction towards home
    _this->_home_limit = is_limit_closed(LIMIT_1_PIN);
                                        // forget the last run. If we are already home, we can skip the homing sequence.
    if(!_this->_home_limit && _this->_ems_state != EMS_STATE::SHUTDOWN) digitalWrite(EN_PIN, LOW);     // enable stepper
    if(is_limit_closed(LIMIT_1_PIN) || _this->_ems_state == EMS_STATE::SHUTDOWN || _this->_homing_runner_stop_requested.load()) digitalWrite(EN_PIN, HIGH);
                                        // the switch was closed, or the emergency stop or the button was pressed in between
    if(_this->_status_flag_callback != nullptr) _this->_status_flag_callback(0, 0x02);
    while(!_this->_home_limit && !is_limit_closed(LIMIT_1_PIN))       // also look at the switch itself, in case its interrupt got lost
    {
        if(_this->_ems_state == EMS_STATE::SHUTDOWN)  break;
        if(_this->_frequency >= FREQUENCY_HOME) startup_complete = true;    // the wheel can get there first
        if(!startup_complete) 
        {
            _this->_frequency += FREQUENCY_HOME_INC;
            if(_this->_frequency >= FREQUENCY_HOME) 
            {
                _this->_frequency = FREQUENCY_HOME;
                startup_complete = true;
            }
            ledc_set_freq(LEDC_HIGH_SPEED_MODE, LEDC_TIMER_0, _this->_frequency); 
            if(startup_complete && Config::Jobs().log_feed_load) _this->log_driver_mode("home");
        }
        if(_this->_homing_runner_stop_requested.load(std::memory_order_acquire))
        {
            Logger.Info(F("...   Homing task received termination request"));
            break;
        }

        vTaskDelay(50);                     // delay 100ms. There is no risk here as the interrupt handler will
                                            // disable the stepper as soon as the home limit has been hit. 
        i++;
    } 

    digitalWrite(EN_PIN, HIGH);             // disable the stepper in case we terminated due to EMS or user termination.
    if(_this->_status_flag_callback != nullptr) _this->_status_flag_callback(1, 0x02);
                

    r = ledc_set_freq(LEDC_HIGH_SPEED_MODE, LEDC_TIMER_0, _s < FREQUENCY_MIN ? FREQUENCY_MIN : _s); 
    if(r != ESP_OK) Logger.Error_f(F("PWM frequency configuration failed with 0x%04X"), r);
    r = ledc_stop(LEDC_HIGH_SPEED_MODE, LEDC_CHANNEL_0, 0);
    pinMode(STEP_PIN, OUTPUT); 
                // Stop LEDC PWM for now, force STEP low this allow for manual control. 
                // we are only using PWM feed for homing and feeding. 
    if(r != ESP_OK) Logger.Error_f(F("PWM channel pausing failed with 0x%04X"), r);
    _this->_frequency = 0;


    if(_this->_ems_state == EMS_STATE::SHUTDOWN) 
    {
        _args->callback(RUN_RESULT::EMERGENCY);
        Logger.Info(F("...   Homing task terminated due to EMS shutdown.")); 
        _this->_state = MOTION_STATE::SHUTDOWN;
    }
    else if(_this->_homing_runner_stop_requested.load(std::memory_order_acquire))
    {
        _args->callback(RUN_RESULT::STOPPED);
        Logger.Info(F("...   Homing task terminated due to user request.")); 
        _this->_state = MOTION_STATE::IDLE;
    }
    else
    {    
        if(i == 0) { vTaskDelay(pdMS_TO_TICKS(1000)); Logger.Info(F("...   Carriage already home.")); }
        if(i > 0) Logger.Info(F("...   Homing successful, carriage home."));
        _args->callback(i == 0 ? RUN_RESULT::AT_LIMIT : RUN_RESULT::COMPLETED);
        Logger.Info(F("...   Homing task complete."));
        _this->_state = MOTION_STATE::IDLE;
    }
    _this->_homing_task = NULL;
    _this->_homing_runner_stop_requested.store(false, std::memory_order_release);
    delete _args;
    vTaskDelete(NULL);
}

/**
 * @brief Task function performing the cutting with automatic feed
 * 
 * @param args - pointer to task arguments 
 */
void Motion::cutting_runner(void * args)
{
    static constexpr uint8_t N = 5;
    TaskArgs* _args = static_cast<TaskArgs*>(args);
    Motion* _this = _args->self;
    uint32_t last = 0;
    uint16_t _s = _this->_frequency;
    uint16_t i=0;
    uint16_t sg_sum = 0;
    uint16_t sg_d = 0;
    uint8_t sg = 0;    
    uint8_t sg_smooth = 0;
    uint8_t sg_a[N] = {0,0,0,0,0};
    uint32_t period = UINT8_MAX;
    bool startup_complete = false;    
    bool has_moved = false;
    uint32_t samples = 0;
    uint8_t stall_threshold = 0;
    uint8_t stall_status = 0;                               // what the display shows: 0x00 - nothing, 0x10 - safe, 0x20 - at risk
    uint32_t last_loaded_ms = 0;                            // when the load was last too high to clear a stall alert
    const uint8_t stall_limit_percent = Config::Feeding().stall_limit_percent;
    const uint8_t stall_clear_percent = std::max(stall_limit_percent, Config::Feeding().stall_clear_percent);
    const uint32_t stall_clear_time = Config::Feeding().stall_clear_time;
    const uint16_t starting_frequency = _this->_starting_frequency.load();
    const bool log_load = Config::Jobs().log_feed_load;     // read once, so that a feed is either logged completely or not at all

    Logger.Info(F("... Starting feeding and cutting task"));
    _this->_state = MOTION_STATE::FEEDING;
    _this->_stall_alert = false;
    _this->wait_for_manual_feed();

    _this->ensure_driver_configured();

    // configure TMC2209 for stall guard. This means we need to run at lower speed, but that is fine :)
    _this->_tmc_driver->en_spreadCycle(true);               // StealthChop, inverted by the SPREAD pin. StallGuard needs it, see log_driver_mode
    _this->_tmc_driver->pwm_autoscale(false);               // fixed amplitude, the load readings were recorded with it
    _this->_tmc_driver->TCOOLTHRS(0xFFFFF);                 // Sets the minimum speed at which StallGuard and CoolStep are active. Range from 0...0xffff
    _this->_tmc_driver->SGTHRS(0);                          // Threshold value where the stall interrupt is called. The value is 0...255.
                                                            // the driver signals a stall when the reading is not above twice this value.
                                                            // The reading rises with the speed, so the loop below sets it to match.
    if(_this->_status_flag_callback != nullptr) _this->_status_flag_callback(1, 0x30);
                                                            // reset stallguard flags. The loop switches them on when the feed is fast enough

    _this->_frequency = FREQUENCY_FEED_START;
    esp_err_t r = ledc_channel_config(&_channel_config);
    if(r != ESP_OK) Logger.Error_f(F("PWM channel configuration failed with 0x%04X"), r);
    r = ledc_set_freq(LEDC_HIGH_SPEED_MODE, LEDC_TIMER_0, _this->_frequency); 
    if(r != ESP_OK) Logger.Error_f(F("PWM frequency configuration failed with 0x%04X"), r);
            // enable PWM to drive the stepper

    Logger.Info_f(F("...   PWM freq: %u"), ledc_get_freq(LEDC_HIGH_SPEED_MODE, LEDC_TIMER_0));
    digitalWrite(DIR_PIN, HIGH);        // set direction towards the blade
    _this->_feed_limit = is_limit_closed(LIMIT_2_PIN);
                                        // forget the last run. If we are already at feed limit, we can skip the feeding sequence.
    if(!_this->_feed_limit && _this->_ems_state != EMS_STATE::SHUTDOWN) digitalWrite(EN_PIN, LOW);     // enable stepper
    if(is_limit_closed(LIMIT_2_PIN) || _this->_ems_state == EMS_STATE::SHUTDOWN || _this->_cutting_runner_stop_requested.load()) digitalWrite(EN_PIN, HIGH);
                                        // the switch was closed, or the emergency stop or the button was pressed in between
    if(_this->_status_flag_callback != nullptr) _this->_status_flag_callback(0, 0x02);
    if(log_load) Logger.Info(F("SG,ms,hz,raw,smooth,period_ms,diag,blade,read_error,limit,risk"));
    while(!_this->_feed_limit && !is_limit_closed(LIMIT_2_PIN))       // also look at the switch itself, in case its interrupt got lost
    {
        if(_this->_ems_state == EMS_STATE::SHUTDOWN)  break;
        if(_this->_cutting_runner_stop_requested.load(std::memory_order_acquire))
        {
            Logger.Info(F("...   Cutting task received termination request"));
            break;
        }
        has_moved = true;

        if(_this->_frequency >= starting_frequency) startup_complete = true;    // the wheel can get there first
        if(!startup_complete)                                           // ramp up feed from 0
        {                                                               // to avoid shocking the motor
            _this->_frequency += FREQUENCY_FEED_INCREMENT;
            if(_this->_frequency >= starting_frequency) 
            {
                _this->_frequency = starting_frequency;
                startup_complete = true;
            }
            ledc_set_freq(LEDC_HIGH_SPEED_MODE, LEDC_TIMER_0, _this->_frequency); 
        }

        // let the stall limit follow the speed. The wheel can change it at any time.
        const uint16_t frequency = _this->_frequency.load();
        const bool monitor = frequency >= FREQUENCY_STALL_MIN;
        const uint8_t threshold = monitor ? get_unloaded_reading(frequency) * stall_limit_percent / 200 : 0;
        if(threshold != stall_threshold)
        {
            _this->_tmc_driver->SGTHRS(threshold);
            stall_threshold = threshold;
        }

        float s = _this->feed_rate_ipm() * 100;
        uint32_t now = millis();
        if(last > 0) period = now - last;
        last = now;
        const uint16_t sg_result = _this->_tmc_driver->SG_RESULT();
        const bool sg_read_error = _this->_tmc_driver->CRCerror;
        sg = static_cast<uint8_t>(std::min<uint16_t>(UINT8_MAX, sg_result));
        sg_sum -= sg_a[i];
        sg_a[i] = sg;
        sg_sum += sg;
        sg_smooth = sg_sum / N;
        sg_d = abs((int16_t)sg_smooth - static_cast<int16_t>(((_this->_cutting_metric >> 16) & 0xFF)));
        sg_d = std::min<uint16_t>(UINT8_MAX, sg_d * 1000 / std::clamp<uint32_t>(period, 1, UINT8_MAX)); 

        uint32_t r = 0;
        r |= s > 255.0f ? 255: static_cast<uint8_t>(s);
        r |= sg_a[i] << 8;
        r |= sg_smooth << 16;
        r |= static_cast<uint8_t>(sg_d) << 24;
        _this->_cutting_metric = r;
        if(_this->_status_sg_value_callback != nullptr) _this->_status_sg_value_callback(sg_smooth);

        // clear a stall alert once the load has been low for long enough. A failed read counts as loaded.
        if(!monitor) _this->_stall_alert = false;
        else if(_this->_stall_alert)
        {
            const uint32_t stall_ms = _this->_stall_ms;     // before getting the time, because the next signal can come at any moment
            const uint32_t t = millis();
            if(sg_read_error || sg <= threshold * 2 || sg_smooth <= get_unloaded_reading(frequency) * stall_clear_percent / 100) last_loaded_ms = t;
            if(t - stall_ms >= stall_clear_time && t - last_loaded_ms >= stall_clear_time) _this->_stall_alert = false;
        }
        const uint8_t status = !monitor ? 0x00 : _this->_stall_alert ? 0x20 : 0x10;
        if(status != stall_status)
        {
            if(_this->_status_flag_callback != nullptr) _this->_status_flag_callback(1, 0x30);
            if(status != 0 && _this->_status_flag_callback != nullptr) _this->_status_flag_callback(0, status);
            stall_status = status;
        }

        if(log_load)
        {
            // sg_result is the full 10 bit value, the chart and the smoothed value are limited to 255.
            Logger.Info_f(F("SG,%lu,%u,%u,%u,%u,%d,%d,%d,%u,%d"),
                static_cast<unsigned long>(now),
                static_cast<unsigned>(_this->_frequency.load()),
                static_cast<unsigned>(sg_result),
                static_cast<unsigned>(sg_smooth),
                static_cast<unsigned>(period),
                digitalRead(DIAG_PIN),
                _this->get_blade_status() == BLADE_STATE::RUNNING ? 1 : 0,
                sg_read_error ? 1 : 0,
                static_cast<unsigned>(stall_threshold * 2),
                stall_status == 0x20 ? 1 : 0);
            if(samples++ % LOG_DRIVER_MODE_SAMPLES == 0) _this->log_driver_mode("feed");
        }

        vTaskDelay(50);                                     // delay 100ms. There is no risk here as the interrupt handler will
                                                            // disable the stepper as soon as the home limit has been hit. 
        i = (i + 1) % N;
    
    }
    digitalWrite(EN_PIN, HIGH);                             // disable the stepper in case we terminated due to EMS or user termination.
    if(_this->_status_flag_callback != nullptr) _this->_status_flag_callback(1, 0x02);
                                                            // reset TMC2209 stall guard configuration.
    _this->_tmc_driver->en_spreadCycle(false);              // back to SpreadCycle
    _this->_tmc_driver->pwm_autoscale(true);
    _this->_tmc_driver->TCOOLTHRS(0);                       // Stallguard disabled at this time
    _this->_tmc_driver->SGTHRS(0);                          // Stallguard disabled at this time
    _this->_cutting_metric = 0;
    if(_this->_status_flag_callback != nullptr) _this->_status_flag_callback(1, 0x30);
                                                            // reset stall guard flags

    r = ledc_set_freq(LEDC_HIGH_SPEED_MODE, LEDC_TIMER_0, _s < FREQUENCY_MIN ? FREQUENCY_MIN : _s); 
    if(r != ESP_OK) Logger.Error_f(F("PWM frequency configuration failed with 0x%04X"), r);
    r = ledc_stop(LEDC_HIGH_SPEED_MODE, LEDC_CHANNEL_0, 0);
    pinMode(STEP_PIN, OUTPUT); 
                // Stop LEDC PWM for now, force STEP low this allow for manual control. 
                // we are only using PWM feed for homing and feeding. 
    if(r != ESP_OK) Logger.Error_f(F("PWM channel pausing failed with 0x%04X"), r);
    _this->_frequency = 0;

    if(_this->get_blade_status() == BLADE_STATE::RUNNING)
    {
        // the feed has stopped, so the blade can stop as well. Then wait a little before the callback uses the display, 
        // because the EMI pulse of the blade can disturb the SPI transactions. 
        _this->deactivate_blade();
        vTaskDelay(pdMS_TO_TICKS(250));
    }
    if(_this->_ems_state == EMS_STATE::SHUTDOWN) 
    {
        Logger.Info(F("...   Cutting task terminated due to EMS shutdown.")); 
        _args->callback(RUN_RESULT::EMERGENCY);
        _this->_state = MOTION_STATE::SHUTDOWN;
    }
    else if(_this->_cutting_runner_stop_requested.load(std::memory_order_acquire))
    {
        Logger.Info(F("...   Cutting task terminated due to user request.")); 
        _args->callback(RUN_RESULT::STOPPED);
        _this->_state = MOTION_STATE::IDLE;
    }
    else
    {    
        if(!has_moved) 
        { 
            vTaskDelay(pdMS_TO_TICKS(1000)); 
            Logger.Info(F("...   Carriage already at feed limit.")); 
            _args->callback(RUN_RESULT::AT_LIMIT);
            _this->_state = MOTION_STATE::IDLE;
        }
        else
        {
            Logger.Info(F("...   Cutting completed successfully, feed endstop reached."));
            _args->callback(RUN_RESULT::COMPLETED);
            _this->_state = MOTION_STATE::FEEDING;
            // retain feeding state to retain the display annimation and force the user to 
            // toggle out of feeding mode after cutting is complete.
        }
        Logger.Info(F("...   Cutting task complete."));    
    }
    _this->_cutting_task = NULL;
    _this->_cutting_runner_stop_requested.store(false, std::memory_order_release);
    delete _args;
    vTaskDelete(NULL);
}

/**
 * @brief Task function performing manual movement based on the wheel motion
 * 
 * @param args - pointer to task arguments 
 */
void Motion::manual_feed_runner(void* args)
{
    constexpr int32_t DEAD_BAND = 20;
    int32_t balance = 0;
    uint8_t idle_counter = 0;
    bool running = false;
    bool direction = true;

    uint64_t last_us = esp_timer_get_time();
    uint32_t last_stopped = 0;
    float fractional_steps = 0.0f;

    Motion* _this = static_cast<Motion*>(args);
    Logger.Info(F("... Start manual feed runner task"));
    _this->limit_isr(_this);
    _this->_manual_feed_runner_stop_requested.store(false, std::memory_order_release);
    for(;;)
    {
        uint64_t now_us = esp_timer_get_time();
        float dt = static_cast<float>(now_us - last_us) / 1000000.0f;
        last_us = now_us;
        _this->_should_use_task_for_manual_speed = Config::Jobs().use_task_for_manual_feeding;

        // a wheel click that was being processed when the EMS was pressed can still queue steps, so keep
        // the queue empty for as long as the EMS is active. The same goes for homing, cutting, settings and alerts: 
        // turns from before must not run during or after them. 
        if(_this->_ems_state == EMS_STATE::SHUTDOWN || _this->_state != MOTION_STATE::IDLE) _this->_step_balance.store(0);

        if(balance != _this->_step_balance.load() || !running || abs(balance) < STEP_DECAY_FLOOR)
        {
            balance = _this->_step_balance.load(); 
            idle_counter = 0;
        }
        else
        {
            // no new steps have come in since the last 5 iteration. That means operator might have stopped 
            // spinning the wheel so we want to decay the remaining steps
            if(idle_counter++ > STEP_DECAY_BUFFER_PERIODS)
            {
                balance = static_cast<int32_t>(static_cast<float>(balance) * STEP_DECAY_FACTOR);
                _this->_step_balance.store(balance);
            }  
        }
        bool desired_direction = direction;
        if(balance > DEAD_BAND) desired_direction = true;
        if(balance < -DEAD_BAND) desired_direction = false;

        //
        // Discard turns against a closed limit switch. Otherwise the carriage would make them once the switch opens.
        //
        if(!running && abs(balance) > DEAD_BAND && !_this->can_feed(desired_direction))
        {
            _this->_step_balance.fetch_sub(balance);
            balance = 0;
        }

        // 
        // Start motion
        //
        if(!running && _this->_ems_state != EMS_STATE::SHUTDOWN && abs(balance) > DEAD_BAND && _this->can_feed(desired_direction) && _this->claim_manual_feed())
        {
            if(_this->_should_use_task_for_manual_speed && _this->_manual_speed_task == NULL) xTaskCreate(manual_speed_monitor, "manualSpeedMonitor", 2048, _this, 1, &_this->_manual_speed_task);
            _this->ensure_driver_configured();
            digitalWrite(DIR_PIN, desired_direction);
            direction = desired_direction;
            ledc_set_freq(LEDC_HIGH_SPEED_MODE, LEDC_TIMER_0, _this->_manual_frequency.load());
            ledc_channel_config(&_channel_config);
            digitalWrite(EN_PIN, LOW);
            if(_this->_ems_state == EMS_STATE::SHUTDOWN) digitalWrite(EN_PIN, HIGH);    // it was pressed in between
            running = true;
            fractional_steps = 0.0f;
            dt = 0.0f;                                      // the stepper has not moved yet, so do not count the time before
            last_us = esp_timer_get_time();                 // the start as steps. That would swallow part of the click or all of it.
            if(_this->_status_flag_callback != nullptr) _this->_status_flag_callback(0, 0x02);
            Logger.Info(F("... Manual feed runner motion started"));
        }

        //
        // Direction change
        //
        if(running && desired_direction != direction && abs(balance) > DEAD_BAND)
        {
            ledc_stop(LEDC_HIGH_SPEED_MODE, LEDC_CHANNEL_0, 0);
            digitalWrite(DIR_PIN, desired_direction);
            direction = desired_direction;
            ledc_channel_config(&_channel_config);
            fractional_steps = 0.0f;
            Logger.Info(F("... Manual feed runner direction changed"));
        }

        //
        // Account for emitted steps
        //
        if(running)
        {
            float emitted = static_cast<float>(_this->_manual_frequency.load()) * dt + fractional_steps;
            int32_t whole_steps = static_cast<int32_t>(emitted);
            fractional_steps = emitted - static_cast<float>(whole_steps);
            if(whole_steps > 0)
            {
                if(direction) _this->_step_balance.fetch_sub(whole_steps);
                else _this->_step_balance.fetch_add(whole_steps);
                _this->_steps_taken.fetch_add(whole_steps);
            }
            //
            // Evaluate Stop hystereis
            //
            balance = _this->_step_balance.load();
            if(abs(balance) < DEAD_BAND || !_this->can_feed(direction) || _this->_ems_state == EMS_STATE::SHUTDOWN || _this->_state != MOTION_STATE::IDLE)
            {
                ledc_stop(LEDC_HIGH_SPEED_MODE, LEDC_CHANNEL_0, 0);
                digitalWrite(EN_PIN, HIGH);
                if(_this->_status_flag_callback != nullptr) _this->_status_flag_callback(1, 0x02);
                _this->_is_manual_feed_moving.store(false);     // from here on, homing or cutting can use the stepper
                if(_this->_should_use_task_for_manual_speed && _this->_manual_speed_task != NULL)
                {
                    _this->request_task_stop(_this->_manual_speed_task, _this->_speed_monitor_stop_requested, "manualSpeedMonitor");
                }
                if(abs(balance) < DEAD_BAND) _this->_step_balance.fetch_sub(balance);   // keeps a click that has just come in
                else _this->_step_balance.store(0);
                balance = 0;
                fractional_steps = 0.0f;
                running = false;
                last_stopped = millis();
                Logger.Info(F("... Manual feed runner motion stopped"));
            }
            taskYIELD();
        }
        else
        {
            if((last_stopped !=0) && (millis() - last_stopped > WHEEL_PAUSE_LATENCY)) _this->_steps_taken.store(0);  
            vTaskDelay(pdMS_TO_TICKS(50));
        }

        if(_this->_manual_feed_runner_stop_requested.load(std::memory_order_acquire))
        {
            Logger.Info(F("... Manual feed runner received termination request"));
            break;
        }
    }
    Logger.Info(F("... Manual feed runner task complete."));
    _this->_manual_feed_task = NULL;
    _this->_manual_feed_runner_stop_requested.store(false, std::memory_order_release);
    vTaskDelete(NULL);
}

/**
 * @brief Gets the feed rate for a step frequency.
 * 
 * @param frequency - step frequency in Hz
 * @return float - the feed rate in inches per minute
 */
float Motion::frequency_to_ipm(float frequency)
{
    const float microsteps_per_rev = MOTOR_STEPS_PER_REV * (MOTOR_MICROSTEPS == 0 ? 1 : MOTOR_MICROSTEPS);
    const float screw_rev_per_microstep = GEAR_RATIO / microsteps_per_rev;
    return frequency * screw_rev_per_microstep * LEADSCREW_LEAD_MM * 60.0f / MM_PER_INCH;
}

/**
 * @brief Sets the feed rate that the next cuts start with. The wheel can still change it during a cut. 
 * 
 * @param ipm - the feed rate in inches per minute. 0 goes back to the default.
 * @return float - the feed rate that is used, which is always one that the machine can do.
 */
float Motion::set_starting_feed(float ipm)
{
    const long frequency = ipm > 0 ? static_cast<long>(ipm / frequency_to_ipm(1)) : FREQUENCY_FEED;      // rounded down
    this->_starting_frequency.store(constrain(frequency, static_cast<long>(FREQUENCY_FEED_MIN), static_cast<long>(FREQUENCY_FEED_MAX)));
    return frequency_to_ipm(this->_starting_frequency.load());
}

/**
 * @brief Gets the current feed rate.
 *
 *      Assumptions:
 *          - 200 step/rev motor
 *          - 4 microsteps/full step
 *          - 20T : 80T pulley ratio (4:1 reduction)
 *          - TR8x4 leadscrew (4 mm lead)
 *
 * @return Feed rate in inches per minute.
 */
float Motion::feed_rate_ipm()
{
    const float microsteps_per_rev = MOTOR_STEPS_PER_REV * (MOTOR_MICROSTEPS == 0 ? 1 : MOTOR_MICROSTEPS);
    const float screw_rev_per_microstep = GEAR_RATIO / microsteps_per_rev;
    const float mm_per_microstep = screw_rev_per_microstep * LEADSCREW_LEAD_MM;

    if(this->_state == MOTION_STATE::HOMING || this->_state == MOTION_STATE::FEEDING)
    {
        const float mm_per_min = this->_frequency * mm_per_microstep * 60.0f;
        return mm_per_min / MM_PER_INCH;  
    }
    else
    {
        if(this->_manual_speed_task != NULL) return this->_manual_speed;
        else
        {
            const uint64_t elapsed = esp_timer_get_time() - this->_time_stamp;
            const float mm_per_sec = (this->_steps_taken.load() * mm_per_microstep * 1000000.0f ) / elapsed;
            if(millis() - this->_last_wheel_click > WHEEL_PAUSE_LATENCY) this->_steps_taken.store(0);
            return 60.0f * mm_per_sec / MM_PER_INCH;
        }
    }
}


/**
 * @brief Gets the cutting metric for the current cut. If the machine is not in cutting mode, it will return 0. 
 * 
 * @return uint32_t - A compound of four different cutting indicators, each a uint8_t: 
 *          - bit 0...7     : Feed speed in 10 thou IPM
 *          - bit 8...15    : Stallguard value (stallguard theoretically gooes to 1023, but any meaningfull value is going to be below 255)
 *          - bit 16...23   : Stallguard smoothed value
 *          - bit 24...31   : Stallguard derivative
 */
uint32_t Motion::get_cutting_metric()
{
    return this->_cutting_metric;
}

/** 
 * @brief Monitors the feed speed in manual feeding mode.
 * 
 * @param args = task arguments
 */
void Motion::manual_speed_monitor(void *args)
{
    Motion* _this = static_cast<Motion*>(args);
    Logger.Info(F("... Start manual feed speed monitoring task"));
    const float microsteps_per_rev = MOTOR_STEPS_PER_REV * (MOTOR_MICROSTEPS == 0 ? 1 : MOTOR_MICROSTEPS);
    const float screw_rev_per_microstep = GEAR_RATIO / microsteps_per_rev;
    const float mm_per_microstep = screw_rev_per_microstep * LEADSCREW_LEAD_MM;
    _this->_speed_monitor_stop_requested.store(false, std::memory_order_release);
    for(;;)
    {
        if(_this->_speed_monitor_stop_requested.load(std::memory_order_acquire))
        {
            Logger.Info(F("... Blade monitor task received termination request"));
            break;
        }

        const uint64_t elapsed = esp_timer_get_time() - _this->_time_stamp;
        if(elapsed == 0) continue;

        const float mm_per_sec = (_this->_steps_taken.load() * mm_per_microstep * 1000000.0f ) / elapsed;
        float speed = 60.0f * mm_per_sec / MM_PER_INCH;
        if(true) speed = (_this->_manual_speed * 0.80f) + (speed * 0.20f);
        _this->_steps_taken.store(0);
        _this->_time_stamp = esp_timer_get_time();
        _this->_manual_speed = speed;

        vTaskDelay(pdMS_TO_TICKS(MANUAL_SPEED_MONITORING_PERIOD));
    }
    Logger.Info(F("... Manual feed speed monitoring stopped"));
    _this->_speed_monitor_stop_requested.store(false, std::memory_order_release);
    _this->_manual_speed_task = NULL;
    vTaskDelete(NULL);
}


/**
 * @brief Processes wheel movement events and takes the appropriate actions depending on hte motion state.
 * @param direction - the direction of the wheel movement.
 * @param steps - the number of steps moved.
 */
void Motion::process_wheel_movement(int direction, int steps) 
{ 
    static int previous_direction = 0;
    if(this->_state == MOTION_STATE::SHUTDOWN) return;
    if(this->_state == MOTION_STATE::LOCKED) return;
        // Motion evaluation during locked state (settings, alerts) is done by the didplay, so we do nothing here....

    if(this->_state == MOTION_STATE::HOMING || this->_state == MOTION_STATE::FEEDING)
    {
        // when homing or feeding, the wheel will increase and decrease the 
        // homing speed....
        // the frequency is 0 before the run has started, and after a cut has finished but is still on the screen.
        if(this->_frequency.load() == 0) return;
        uint16_t f = this->_frequency.load() + direction * (this->_state == MOTION_STATE::HOMING ? FREQUENCY_HOME_MANUAL_INCREMENT : FREQUENCY_FEED_INCREMENT); 
        if(f < (this->_state == MOTION_STATE::HOMING ? FREQUENCY_MIN : FREQUENCY_FEED_MIN)) f = this->_state == MOTION_STATE::HOMING ? FREQUENCY_MIN : FREQUENCY_FEED_MIN;
        if(f > (this->_state == MOTION_STATE::HOMING ? FREQUENCY_MAX : FREQUENCY_FEED_MAX)) f = this->_state == MOTION_STATE::HOMING ? FREQUENCY_MAX : FREQUENCY_FEED_MAX;
        if(f != this->_frequency.load())
        {
            this->_frequency.store(f);
            ledc_set_freq(LEDC_HIGH_SPEED_MODE, LEDC_TIMER_0, f);
            //Logger.Info_f(F("... Manual pulse %u"), ledc_get_freq(LEDC_HIGH_SPEED_MODE, LEDC_TIMER_0));
        } 
    }
    
    if(this->_state == MOTION_STATE::IDLE)
    {
        // when idle the wheel will manually feed the carriage in that case, we will 
        // need to manaully derive frequency, manage queued steps, etc.  
        const uint32_t period = millis() - this->_last_wheel_click;
                                        // reset accumulated steps if no wheel ticks have come in for some time.
        if(this->_steps_taken.load() == 0) this->_time_stamp = esp_timer_get_time();
                                        // reset the effective speed timer when there are no more steps to be taken
                                        //
                                        // when we continuoulsy move into one direction, we simply build up a step balance
                                        // however, when the oeprator moves the wheel the other direction, we do not want the
                                        // original motion to continue, so we use the first click to cancel the move into the 
                                        // original direction.
        if(previous_direction != 0 && previous_direction != direction && this->_step_balance.load() != 0)
        {
            this->_step_balance.store(0);
            this->_manual_frequency.store(FREQUENCY_MANUAL_MIN);
        }
        else
        {
            if(period > 0)
            {
                this->_step_balance.fetch_add(direction > 0 ? STEPS_PER_CLICK : -STEPS_PER_CLICK);
            
                uint16_t of = this->_manual_frequency.load();
                uint32_t tf = STEPS_PER_CLICK *  1000 / static_cast<uint32_t>((static_cast<float>(period) * PERIOD_OVERSHOOT_FACTOR));
                                            // give a 20% margin on the period to allow buildup of a step backlog to 
                                            // prevent the motor shutting down and starting up too often.
                
        
                float alpha = tf > of ? ACCELERATION_ALPHA : DECELERATION_ALPHA;
                                            // adjust alpha to accelerate slowly but decelerate more rapidely.                                 
            
                if(period > 2000) alpha = 1.0f;
                tf = constrain(static_cast<uint32_t>((_manual_frequency.load() * (1.0f - alpha)) + (tf * alpha)), FREQUENCY_MANUAL_MIN, FREQUENCY_MANUAL_MAX);
                if(of != tf)
                {
                    this->_manual_frequency.store(tf);
                    ledc_set_freq(LEDC_HIGH_SPEED_MODE, LEDC_TIMER_0, this->_manual_frequency.load());
                    //Logger.Info_f(F("... Manual feed frequency changed to %u"), tf);
                }
            }
        }
    }
    this->_last_wheel_click = millis();
    previous_direction = direction;
}
