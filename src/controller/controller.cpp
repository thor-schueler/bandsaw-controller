// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT
// IMPORTANT: LIBRARY MUST BE SPECIFICALLY CONFIGURED FOR EITHER TFT SHIELD
// OR BREAKOUT BOARD USAGE.

#include "src/config/config.h"
#include "controller.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>

/**
 * @brief Notices if a command is still running. The buttons and the touch screen have a task each, so the second 
 * command could otherwise start while the first one waits, and both would act on the same state. 
 */
struct CommandGuard
{
    explicit CommandGuard(std::atomic<bool>& is_running) : is_running(is_running), is_first(!is_running.exchange(true)) {}
    ~CommandGuard() { if(is_first) is_running.store(false); }
    std::atomic<bool>& is_running;
    const bool is_first;
};

/** 
 * @brief Construct a new Controller object 
 */
Controller::Controller()
{
    this->_display = new Display();
    this->_inputs = new Inputs();
    this->_motion = new Motion();
}

/** 
  * @brief Destroy the Controller object 
  */
Controller::~Controller() 
{
    if(this->_display != nullptr) delete this->_display;
    if(this->_inputs != nullptr) delete this->_inputs;
    if(this->_motion != nullptr) delete this->_motion;
    this->_display = nullptr;
    this->_inputs = nullptr;
    this->_motion = nullptr;
}

/**
 * @brief Logs the usage of the various task stacks to the console
 * 
 */
void Controller::log_stack_usage()
{
    if(this->_display != nullptr) this->_display->log_stack_usage();
    if(this->_motion != nullptr) this->_motion->log_stack_usage();
    if(this->_inputs != nullptr) this->_inputs->log_stack_usage();
}

/**
 * @brief Start the controller execution flow, which sets up various tasks and starts various components.
 * 
 */
void Controller::begin() 
{
    Logger.Info(F("... Begin input controller execution."));
    Logger.Info(F("...   Setup general GPIO for lights."));
    pinMode(LIGHT_STRIP_PIN, OUTPUT);
    digitalWrite(LIGHT_STRIP_PIN, LOW);

    this->_display->begin();
    this->_motion->begin();

    this->_inputs->register_command(SCREENS::MAIN, EXT_GPIO_START_PIN, std::bind(&Controller::toggle_saw_blade, this, std::placeholders::_1, std::placeholders::_2), std::bind(&Controller::toggle_off, this, std::placeholders::_1, std::placeholders::_2), true);
    this->_inputs->register_command(SCREENS::MAIN, EXT_GPIO_ENGAGE_PIN, std::bind(&Controller::toggle_feed, this, std::placeholders::_1, std::placeholders::_2), std::bind(&Controller::toggle_off, this, std::placeholders::_1, std::placeholders::_2), true);
    this->_inputs->register_command(SCREENS::MAIN, EXT_GPIO_HOME_PIN, std::bind(&Controller::home, this, std::placeholders::_1, std::placeholders::_2), std::bind(&Controller::toggle_off, this, std::placeholders::_1, std::placeholders::_2), true);
    this->_inputs->register_command(SCREENS::MAIN, EXT_GPIO_LIGHT_COLD, std::bind(&Controller::manage_lights, this, std::placeholders::_1, std::placeholders::_2), std::bind(&Controller::manage_lights, this, std::placeholders::_1, std::placeholders::_2), true);
    this->_inputs->register_command(SCREENS::MAIN, EXT_GPIO_LIGHT_WARM, std::bind(&Controller::manage_lights, this, std::placeholders::_1, std::placeholders::_2), std::bind(&Controller::manage_lights, this, std::placeholders::_1, std::placeholders::_2), true);
    this->_inputs->register_command(SCREENS::MAIN, EXT_GPIO_AIR_ON, std::bind(&Controller::manage_air, this, std::placeholders::_1, std::placeholders::_2), std::bind(&Controller::manage_air, this, std::placeholders::_1, std::placeholders::_2), true);
    this->_inputs->register_command(SCREENS::MAIN, EXT_GPIO_AIR_AUTO, std::bind(&Controller::manage_air, this, std::placeholders::_1, std::placeholders::_2), std::bind(&Controller::manage_air, this, std::placeholders::_1, std::placeholders::_2), true);
    this->_inputs->register_command(SCREENS::MAIN, EXT_GPIO_LUBE_ON, std::bind(&Controller::manage_coolant, this, std::placeholders::_1, std::placeholders::_2), std::bind(&Controller::manage_coolant, this, std::placeholders::_1, std::placeholders::_2), true);
    this->_inputs->register_command(SCREENS::MAIN, EXT_GPIO_LUBE_AUTO, std::bind(&Controller::manage_coolant, this, std::placeholders::_1, std::placeholders::_2), std::bind(&Controller::manage_coolant, this, std::placeholders::_1, std::placeholders::_2), true);
    this->_inputs->register_command(SCREENS::MAIN, EXT_GPIO_EMS, std::bind(&Controller::EMS_change, this, std::placeholders::_1, std::placeholders::_2), std::bind(&Controller::EMS_change, this, std::placeholders::_1, std::placeholders::_2), false);
    this->_inputs->register_command(SCREENS::MAIN, 16, std::bind(&Controller::view_settings, this, std::placeholders::_1, std::placeholders::_2), nullptr, true);
    this->_inputs->register_command(SCREENS::MAIN, 17, std::bind(&Controller::view_alerts, this, std::placeholders::_1, std::placeholders::_2), nullptr, true);

    this->_inputs->register_command(SCREENS::MAIN, 18, std::bind(&Controller::view_feed_setup, this, std::placeholders::_1, std::placeholders::_2), nullptr, true);

    this->_inputs->register_command(SCREENS::ALERTS, 3, std::bind(&Controller::view_alerts, this, std::placeholders::_1, std::placeholders::_2), nullptr, true);
    this->_inputs->register_command(SCREENS::ALERTS, 2, std::bind(&Controller::view_alerts, this, std::placeholders::_1, std::placeholders::_2), nullptr, true);
    this->_inputs->register_command(SCREENS::ALERTS, 1, std::bind(&Controller::view_alerts, this, std::placeholders::_1, std::placeholders::_2), nullptr, true);
    this->_inputs->register_command(SCREENS::ALERTS, 0, std::bind(&Controller::clear_alerts, this, std::placeholders::_1, std::placeholders::_2), nullptr, true);

    this->_inputs->register_command(SCREENS::SETTINGS, 0, std::bind(&Display::default_settings, this->_display, std::placeholders::_1, std::placeholders::_2), nullptr, true);
    this->_inputs->register_command(SCREENS::SETTINGS, 1, std::bind(&Display::save_settings, this->_display, std::placeholders::_1, std::placeholders::_2), nullptr, true);

    this->_inputs->register_command(SCREENS::SETTINGS, 2, std::bind(&Controller::view_settings, this, std::placeholders::_1, std::placeholders::_2), nullptr, true);
    this->_inputs->register_command(SCREENS::SETTINGS, 3, (this->_display->get_settings_screens())[0].entry, (this->_display->get_settings_screens())[0].exit, (this->_display->get_settings_screens())[0].name, false);
    this->_inputs->register_command(SCREENS::SETTINGS, 4, (this->_display->get_settings_screens())[1].entry, (this->_display->get_settings_screens())[1].exit, (this->_display->get_settings_screens())[1].name, false);
    this->_inputs->register_command(SCREENS::SETTINGS, 5, (this->_display->get_settings_screens())[2].entry, (this->_display->get_settings_screens())[2].exit, (this->_display->get_settings_screens())[2].name, false);
    this->_inputs->register_command(SCREENS::SETTINGS, 6, (this->_display->get_settings_screens())[3].entry, (this->_display->get_settings_screens())[3].exit, (this->_display->get_settings_screens())[3].name, false);
    this->_inputs->register_command(SCREENS::SETTINGS, 7, (this->_display->get_settings_screens())[4].entry, (this->_display->get_settings_screens())[4].exit, (this->_display->get_settings_screens())[4].name, false);
    this->_inputs->register_command(SCREENS::SETTINGS, 8, (this->_display->get_settings_screens())[5].entry, (this->_display->get_settings_screens())[5].exit, (this->_display->get_settings_screens())[5].name, false);

    this->_inputs->register_command(SCREENS::FEED_SETUP, 0, std::bind(&Controller::manage_feed_setup, this, std::placeholders::_1, std::placeholders::_2), nullptr, true);
    this->_inputs->register_command(SCREENS::FEED_SETUP, 1, std::bind(&Controller::manage_feed_setup, this, std::placeholders::_1, std::placeholders::_2), nullptr, true);
    this->_inputs->register_command(SCREENS::FEED_SETUP, 2, std::bind(&Controller::manage_feed_setup, this, std::placeholders::_1, std::placeholders::_2), nullptr, true);
    this->_inputs->begin();


    if(this->_inputs->digitalReadEx(EXT_GPIO_EMS))
    { 
        // only build canvas if EMS is not active
        this->_display->draw_canvas();
        this->_display->feeds_and_speeds_overlay(true, this->_motion->feed_rate_ipm(), true, [this](){ return this->_motion->feed_rate_ipm(); });
        this->_display->start_feed_animation([this](){ return this->_motion->feed_rate_ipm(); });
    }

    this->_inputs->register_emergency_callback([this](){ 
        this->_motion->manage_ems_state(LOW); 
        this->_display->set_emergency(true);        // closes an open question and keeps messages off the emergency screen
    });
    this->_inputs->register_wheel_callback([this](int dir, int steps){ _motion->process_wheel_movement(dir, steps);});
    this->_inputs->register_wheel_callback([this](int dir, int steps){ _display->process_alerts_wheel_movement(dir, steps);});
    this->_inputs->register_wheel_callback([this](int dir, int steps){ _display->process_settings_wheel_movement(dir, steps);});
    this->_inputs->register_wheel_callback([this](int dir, int steps){ _display->process_feed_setup_wheel_movement(dir, steps);});
    this->_inputs->start_monitoring();

    this->_motion->set_blade_safety_stop_callback([this](){ 
        this->_display->show_toast(F("Blade stopped due to safety criteria"));  
        if(this->_motion->deactivate_blade() == BLADE_STATE::STOPPED)
        {
            vTaskDelay(pdMS_TO_TICKS(250));
            this->_display->set_button_tab(EXT_GPIO_START_PIN, TOUCH_TAB_STATE::OFF);
            this->_display->actions_overlay(false);
        }
    });
    this->_motion->set_status_flag_callback([this](uint8_t op, uint8_t value){
        this->_display->set_status_flags((status_op_t)op, value);
    });
    this->_motion->set_status_value_callback([this](uint8_t value){
        this->_display->set_status_value(value);
    });

    Logger.Info(F("... Done."));
}

/**
 * @brief Clears the alerts cache
 * 
 * @param gpio - GPIO for the light indicator (either warm or cold, depending on the invocation).
 * @param command - Command name passed in from the input watcher
 * 
 * @remarks - the function signature is a delegate for the input watcher
 */
void Controller::clear_alerts(uint8_t gpio, const char* command)
{
    this->_display->clear_alerts();
}

/**
 * @brief Toggles the Alerts View if appropriate. Note that alerts might not be able to be engaged
 * during certain operations
 * 
 * @param gpio - GPIO for the light indicator (either warm or cold, depending on the invocation).
 * @param command - Command name passed in from the input watcher
 * 
 * @remarks - the function signature is a delegate for the input watcher
 */
void Controller::view_alerts(uint8_t gpio, const char* command)
{
    CommandGuard guard(this->_is_command_running);
    if(!guard.is_first)
    {
        Logger.Info(F("... Another command is still running. Ignoring..."));
        return;
    }
    const uint32_t ems_count = this->_motion->get_ems_count();
            // to notice an emergency stop while a question is open or the screen is being drawn.
    if(!this->_inputs->digitalReadEx(EXT_GPIO_EMS)) return;
            // do nothing when EMS (active low) is active. 
    if(this->_motion->get_state() == MOTION_STATE::HOMING)
    {
        this->_display->show_toast(F("Cannot view alerts while homing is in progress"));
        Logger.Info(F("... Cannot view alerts while homing is in progress. Ignore..."));
        return;
    }
    if(this->_motion->get_state() == MOTION_STATE::FEEDING)
    {
        this->_display->show_toast(F("Cannot view alerts while automated cutting is in progress"));
        Logger.Info(F("... Cannot view alerts while automated cutting is in progress. Ignore..."));
        return;
    }
    if(this->_motion->get_blade_status() == BLADE_STATE::RUNNING)
    {
        this->_display->show_toast(F("Cannot view alerts while blade is running"));
        Logger.Info(F("... Cannot view alerts while blade is running. Ignore..."));
        return;
    }

    if(gpio == 3 || gpio == 17)
    {
        //
        // switch to alert view
        //
        this->_display->toggle_alerts();
        if(this->_motion->get_ems_count() != ems_count) return;     // EMS_change takes care of the display
        if(this->_motion->get_state() != MOTION_STATE::LOCKED) this->_motion->lock();
        else
        {
            this->resume_main_screen();
        }
    }
    if(gpio == 2 || gpio == 1)
    {
        //
        // page alerts view
        //
        this->_display->page_alerts( gpio == 2 ? true : false);
    }
}

/**
 * @brief Toggles the Settings View if appropriate. Note that settings might not be able to be engaged
 * during certain operations
 * 
 * @param gpio - GPIO for the home toggle.
 * @param command - Command name passed in from the input watcher
 */
void Controller::view_settings(uint8_t gpio, const char* command)
{
    CommandGuard guard(this->_is_command_running);
    if(!guard.is_first)
    {
        Logger.Info(F("... Another command is still running. Ignoring..."));
        return;
    }
    const uint32_t ems_count = this->_motion->get_ems_count();
            // to notice an emergency stop while a question is open or the screen is being drawn.
    if(!this->_inputs->digitalReadEx(EXT_GPIO_EMS)) return;
            // do nothing when EMS (active low) is active.

    if(this->_motion->get_state() == MOTION_STATE::HOMING)
    {
        this->_display->show_toast(F("Cannot view settings while homing is in progress"));
        Logger.Info(F("... Cannot view settings while homing is in progress. Ignore..."));
        return;
    }
    if(this->_motion->get_state() == MOTION_STATE::FEEDING)
    {
        this->_display->show_toast(F("Cannot view settings while automated cutting is in progress"));
        Logger.Info(F("... Cannot view settings while automated cutting is in progress. Ignore..."));
        return;
    }
    if(this->_motion->get_blade_status() == BLADE_STATE::RUNNING)
    {
        this->_display->show_toast(F("Cannot view settings while blade is running"));
        Logger.Info(F("... Cannot view settings while blade is running. Ignore..."));
        return;
    }

    if(gpio == 2 || gpio == 16)
    {
        this->_display->toggle_settings();
        if(this->_motion->get_ems_count() != ems_count) return;     // EMS_change takes care of the display
            //
            // switch to settings view
            // this will also set current screen appropriately.
            //
        if(this->_display->get_current_screen() == SCREENS::SETTINGS)
        {
            if(this->_motion->get_state() != MOTION_STATE::LOCKED) this->_motion->lock();
        }       
        else
        {
            this->resume_main_screen();
        }
    }
}

/**
 * @brief Opens the feed setup. Not possible during certain operations
 * 
 * @param gpio - ID of the touch area
 * @param command - Command name passed in from the input watcher
 */
void Controller::view_feed_setup(uint8_t gpio, const char* command)
{
    CommandGuard guard(this->_is_command_running);
    if(!guard.is_first)
    {
        Logger.Info(F("... Another command is still running. Ignoring..."));
        return;
    }
    const uint32_t ems_count = this->_motion->get_ems_count();
            // to notice an emergency stop while the screen is being drawn.
    if(!this->_inputs->digitalReadEx(EXT_GPIO_EMS)) return;
            // do nothing when EMS (active low) is active.

    const char* refusal = nullptr;
    if(this->_motion->get_state() == MOTION_STATE::HOMING) refusal = "Cannot open the feed setup while homing is in progress";
    else if(this->_motion->get_state() == MOTION_STATE::FEEDING) refusal = "Cannot open the feed setup while automated cutting is in progress";
    else if(this->_motion->get_blade_status() == BLADE_STATE::RUNNING) refusal = "Cannot open the feed setup while blade is running";
    if(refusal != nullptr)
    {
        this->_display->show_toast(refusal);
        Logger.Info_f(F("... %s. Ignore..."), refusal);
        return;
    }
    if(this->_motion->get_state() != MOTION_STATE::IDLE) return;

    this->_display->open_feed_setup();
    if(this->_motion->get_ems_count() != ems_count) return;     // EMS_change takes care of the display
    this->_motion->lock();
}

/**
 * @brief Handles the buttons of the feed setup
 * 
 * @param gpio - 0: go back to the default feed, 1: use the feed that is shown, 2: leave without a change
 * @param command - Command name passed in from the input watcher
 */
void Controller::manage_feed_setup(uint8_t gpio, const char* command)
{
    CommandGuard guard(this->_is_command_running);
    if(!guard.is_first)
    {
        Logger.Info(F("... Another command is still running. Ignoring..."));
        return;
    }
    const uint32_t ems_count = this->_motion->get_ems_count();
            // to notice an emergency stop while the screen is being drawn.
    if(!this->_inputs->digitalReadEx(EXT_GPIO_EMS)) return;
            // do nothing when EMS (active low) is active.

    if(gpio == 1)
    {
        const float ipm = this->_display->use_feed_setup();
        if(ipm <= 0) return;                    // the screen says why there is no feed
        this->_display->show_starting_feed(this->_motion->set_starting_feed(ipm));
    }
    if(gpio == 0)
    {
        this->_motion->set_starting_feed(0);
        this->_display->show_starting_feed(0);
        Logger.Info(F("Feed setup: cuts start with the default feed again."));
    }
    this->_display->close_feed_setup();
    if(this->_motion->get_ems_count() != ems_count) return;     // EMS_change takes care of the display
    this->resume_main_screen();
}

/**
 * @brief Makes the machine usable again after a screen that has locked it, and starts what draws on the main screen.
 */
void Controller::resume_main_screen()
{
    this->_motion->unlock();
    this->manage_coolant(EXT_GPIO_LUBE_AUTO, "");       // force re-evaluation of coolant state
    this->manage_air(EXT_GPIO_AIR_AUTO, "");            // force re-evaluation of air state
    this->manage_lights(EXT_GPIO_LIGHT_COLD, "");       // force re-evaluation of light state
    this->_display->resume_tasks();
    this->_inputs->resume_monitoring();
    this->_display->feeds_and_speeds_overlay(true, this->_motion->feed_rate_ipm(), true, [this](){ return this->_motion->feed_rate_ipm(); });
    this->_display->start_feed_animation([this](){ return this->_motion->feed_rate_ipm(); });
}

/**
 * @brief Workflow to manage the lights (either warm or cold) off. The lights are actually directly activated
 * via the switch, so this is just reflecting the state on the display
 * 
 * @param gpio - GPIO for the light indicator (either warm or cold, depending on the invocation).
 * @param command - Command name passed in from the input watcher
 * 
 * @remarks - the function signature is a delegate for the input watcher
 */        
void Controller::manage_lights(uint8_t gpio, const char* command)
{
    uint8_t is_warm = !this->_inputs->digitalReadEx(EXT_GPIO_LIGHT_WARM);
    uint8_t is_cold = !this->_inputs->digitalReadEx(EXT_GPIO_LIGHT_COLD);
                                                // inputs are active low!
    
    if(!this->_inputs->digitalReadEx(EXT_GPIO_EMS))
    {
            // do nothing when EMS (active low) is active. 
            if(!is_warm && ! is_cold) digitalWrite(LIGHT_STRIP_PIN, LOW);
            return;
    } 
          
    if(!is_warm && ! is_cold)
    {
        digitalWrite(LIGHT_STRIP_PIN, LOW);
        this->_display->set_button(gpio, TOUCH_TAB_STATE::OFF);
        this->_display->set_button_tab(gpio, TOUCH_TAB_STATE::OFF);      
    }
    else if(is_warm)
    {
        this->_display->set_button(gpio, TOUCH_TAB_STATE::ON);    
        this->_display->set_button_tab(gpio, TOUCH_TAB_STATE::WAITING);
        if(Config::General().activate_backlight_with_warm_light) digitalWrite(LIGHT_STRIP_PIN, HIGH);
    }
    else if(is_cold)
    {
        this->_display->set_button(gpio, TOUCH_TAB_STATE::ON);    
        this->_display->set_button_tab(gpio, TOUCH_TAB_STATE::ON);
        if(Config::General().activate_backlight_with_cold_light) digitalWrite(LIGHT_STRIP_PIN, HIGH);
    }
}

/**
 * @brief Workflow to toggle the saw blade on or off. 
 * 
 * @param gpio - GPIO for the start/stop toggle.
 * @param command - Command name passed in from the input watcher
 * 
 * @remarks - the function signature is a delegate for the input watcher
 */         
void Controller::toggle_saw_blade(uint8_t gpio, const char* command)
{
    CommandGuard guard(this->_is_command_running);
    if(!guard.is_first && this->_motion->get_blade_status() == BLADE_STATE::STOPPED)          // it can always be stopped
    {
        Logger.Info(F("... Another command is still running. Ignoring..."));
        return;
    }
    const uint32_t ems_count = this->_motion->get_ems_count();
            // to notice an emergency stop while this is waiting, even if it has been released again.
    if(!this->_inputs->digitalReadEx(EXT_GPIO_EMS)) return;
            // do nothing when EMS (active low) is active. 
    
    if(this->_motion->get_state() == MOTION_STATE::LOCKED || this->_motion->get_state() == MOTION_STATE::SHUTDOWN)
    {
        if(this->_motion->get_blade_status() == BLADE_STATE::STOPPED)
        {
            this->_display->show_toast(F("Starting the saw blade while in Settings or Shutdown is not allowed."));
            Logger.Info(F("... Starting the saw blade while in Settings or Shutdown is not allowed. Ignoring..."));
            return;
        }
        if(this->_motion->get_blade_status() == BLADE_STATE::RUNNING)
        {
            this->_display->show_toast(F("Attempting to turn off running blade while in Settings or Shutdown. This should not happen. Forcing OFF."));
            Logger.Info(F("... Attempting to turn off running blade while in Settings or Shutdown. This should not happen. Forcing OFF..."));
                    // we'll proceed to turn off the blade below.
        }
    }
    if(this->_motion->get_state() == MOTION_STATE::HOMING)
    {
        this->_display->show_toast(F("Cannot engage blade during homing operation"));
        Logger.Info(F("... Cannot engage blade during homing operation. Ignore..."));
        return;
    }
    if(this->_motion->get_state() == MOTION_STATE::FEEDING)
    {
        if(this->_motion->get_blade_status() == BLADE_STATE::STOPPED)
        {
            Logger.Info(F("... Attempting to start blade during cutting or feeding. That should not happen, but still, it is allowed...."));
        }
        else
        {
            this->_display->show_toast(F("Cannot stop blade during cutting or feeding"));
            Logger.Info(F("... Attempting to stop blade during cutting or feeding. That is not allowed. Ignoring...."));
            return;               
        }
    }

    if(this->_motion->get_blade_status() == BLADE_STATE::STOPPED)
    {
        this->_display->set_button(gpio, TOUCH_TAB_STATE::ON); 
        
        // we first set the display state to show blade running. Then we delay for a little to give the spi
        // transaction an opportunity to complete before we toggle the blade. That is to prevent the EMI
        // pulse of the blade activating to interfere with SPI transaction and corrupting the screen.
        // we then delay another little it and check to make sure the blade is running. If it is not, we reset the 
        // display. 
        this->_display->set_button_tab(gpio, TOUCH_TAB_STATE::ON);
        this->_display->actions_overlay(true, blade_on, blade_on_size, "", action_green);
        vTaskDelay(pdMS_TO_TICKS(250));
        if(this->_motion->get_ems_count() != ems_count) return;     // EMS_change takes care of the display
        if(this->_motion->activate_blade() != BLADE_STATE::RUNNING)
        {
            vTaskDelay(pdMS_TO_TICKS(250)); 
            this->_display->set_button_tab(gpio, TOUCH_TAB_STATE::OFF);
            this->_display->actions_overlay(false);
        }
        else vTaskDelay(pdMS_TO_TICKS(250));
    }
    else 
    {
        this->_display->set_button(gpio, TOUCH_TAB_STATE::ON);

        // we first switch off the blade motor, then add a short delay to give the spi
        // transaction an opportunity to complete before we toggle the blade. That is to prevent the EMI
        // pulse of the blade activating to interfere with SPI transaction and corrupting the screen.
        // then we proceed with updating the display
        if(this->_motion->deactivate_blade() == BLADE_STATE::STOPPED)
        {
            vTaskDelay(pdMS_TO_TICKS(250));
            this->_display->set_button_tab(gpio, TOUCH_TAB_STATE::OFF);
            this->_display->actions_overlay(false);
        }
        else
        {
            this->_display->set_button_tab(gpio, TOUCH_TAB_STATE::ON);
            this->_display->actions_overlay(true, blade_on, blade_on_size, "", action_green);
        }
    }
}

/**
 * @brief Workflow to toggle the feed carriage on or off. Will intrisically toggle the blade on or off as appropriate. 
 * 
 * @param gpio - GPIO for the engage toggle.
 * @param command - Command name passed in from the input watcher
 * 
 * @remarks - the function signature is a delegate for the input watcher
 */         
void Controller::toggle_feed(uint8_t gpio, const char* command)
{
    CommandGuard guard(this->_is_command_running);
    if(!guard.is_first)
    {
        Logger.Info(F("... Another command is still running. Ignoring..."));
        return;
    }
    const uint32_t ems_count = this->_motion->get_ems_count();
            // to notice an emergency stop while this is waiting, even if it has been released again.
    if(!this->_inputs->digitalReadEx(EXT_GPIO_EMS)) return;
            // do nothing when EMS (active low) is active. 

    if(this->_motion->get_state() == MOTION_STATE::LOCKED || this->_motion->get_state() == MOTION_STATE::SHUTDOWN)
    {
        this->_display->show_toast(F("Cannot toggle feed while in Settings or Shutdown state"));
        Logger.Info(F("... Toggle feed called while in SETTINGS or SHUTDOWN state. Ignoring..."));
        return;
    }
    if(this->_motion->get_state() == MOTION_STATE::IDLE || this->_motion->get_state() == MOTION_STATE::HOMING)
    {
        if(this->_motion->get_state() == MOTION_STATE::HOMING)
        {
            // the homing task is in progress and we need to terminate it before we can start feeding...
            // we do this by simply simultaing the homing toggle
            this->_display->show_toast(F("Toggling Feeding during homing. Aborting homing."));
            if(!this->_motion->home(nullptr))
            {
                this->_display->show_toast(F("Homing did not stop in time. Cannot start feeding."));
                return;
            }
            vTaskDelay(pdMS_TO_TICKS(200));
        }

        // machine is idle, we need to ensure the blade is running and start feeding
        this->_display->feeding_complete();
        vTaskDelay(pdMS_TO_TICKS(200));
        if(this->_motion->get_ems_count() != ems_count) return;     // EMS_change takes care of the display
        this->_display->set_button(gpio, TOUCH_TAB_STATE::ON);
        this->_display->set_button_tab(gpio, TOUCH_TAB_STATE::ON); 
        if(this->_motion->get_blade_status() == BLADE_STATE::STOPPED)
        {
            // we first set the display state to show blade running. Then we delay for a little to give the spi
            // transaction an opportunity to complete before we toggle the blade. That is to prevent the EMI
            // pulse of the blade activating to interfere with SPI transaction and corrupting the screen.
            // we then delay another little it and check to make sure the blade is running. If it is not, we reset the 
            // display. 
            this->_display->set_button_tab(EXT_GPIO_START_PIN, TOUCH_TAB_STATE::ON);
            vTaskDelay(pdMS_TO_TICKS(250));
            if(this->_motion->get_ems_count() != ems_count) return;
            if(this->_motion->activate_blade() != BLADE_STATE::RUNNING)
            { 
                vTaskDelay(pdMS_TO_TICKS(250));
                if(this->_motion->get_ems_count() != ems_count) return;
                this->_display->set_button_tab(EXT_GPIO_START_PIN, TOUCH_TAB_STATE::OFF);
                this->_display->add_alert(F("Unable to start the blade. Cannot proceed feeding."));
                this->_display->set_button(gpio, TOUCH_TAB_STATE::OFF);
                this->_display->set_button_tab(gpio, TOUCH_TAB_STATE::OFF); 
                this->_display->start_feed_animation([this](){ return this->_motion->feed_rate_ipm(); });
                return;
            }
            vTaskDelay(pdMS_TO_TICKS(250));
        }

        if(this->_motion->get_ems_count() != ems_count) return;
        if(this->_motion->get_blade_status() != BLADE_STATE::RUNNING)
        {
            // it has been stopped while this was waiting. Never feed into a blade that does not run.
            this->_display->set_button_tab(EXT_GPIO_START_PIN, TOUCH_TAB_STATE::OFF);
            this->_display->set_button_tab(gpio, TOUCH_TAB_STATE::OFF);
            this->_display->show_toast(F("The blade was stopped. Cannot proceed feeding."));
            this->_display->start_feed_animation([this](){ return this->_motion->feed_rate_ipm(); });
            return;
        }
        this->_display->feeds_and_speeds_overlay(true, this->_motion->feed_rate_ipm(), true, [this](){ return this->_motion->feed_rate_ipm(); });
        this->_display->start_cutting_chart([this](){ return _motion->get_cutting_metric(); });
        this->_motion->feed([this, gpio](run_result_t result){ 
            if(result == RUN_RESULT::EMERGENCY)
            {
                this->_display->cutting_complete(false);        // EMS_change takes care of the rest of the display
                return;
            }
            this->_display->set_button_tab(EXT_GPIO_START_PIN, this->_motion->get_blade_status() == BLADE_STATE::STOPPED ? TOUCH_TAB_STATE::OFF : TOUCH_TAB_STATE::ON);
            if(result == RUN_RESULT::COMPLETED)
            {
                // the chart stays on the screen until feed is pressed again.
                this->_display->suspend_cutting_chart(true);
                this->_display->show_toast(F("Automated cutting completed successfully."), false);
                return;
            }
            if(result == RUN_RESULT::AT_LIMIT) this->_display->show_toast("Cannot engage feeding when already at feed limit.");
            this->_display->cutting_complete(false);
            this->_display->set_button_tab(gpio, TOUCH_TAB_STATE::OFF); 
            this->_display->set_workarea_title(nullptr, 0, "");
            vTaskDelay(pdMS_TO_TICKS(200));
            this->_display->start_feed_animation([this](){ return this->_motion->feed_rate_ipm(); });
        });
    }
    else if(this->_motion->get_state() == MOTION_STATE::FEEDING)
    {
        // machine is feeding, we need to stop feeding first and then switch off the blade. The cutting task does both, and
        // waits a little after it has switched off the blade. That is to prevent the EMI pulse of the blade to interfere with 
        // SPI transaction and corrupting the screen. Then we proceed with updating the display.
        const bool stopped = this->_motion->feed(nullptr);
        if(this->_motion->get_blade_status() != BLADE_STATE::STOPPED)
        {
            // the cutting task has already ended, or it does not react
            this->_motion->deactivate_blade();
            vTaskDelay(pdMS_TO_TICKS(250));
        }
        this->_display->set_button(gpio, TOUCH_TAB_STATE::ON);
        this->_display->set_button_tab(gpio, TOUCH_TAB_STATE::OFF); 
        if(!stopped) this->_display->add_alert(F("The feed task did not stop in time. Motor and blade are off."));
        this->_display->set_button_tab(EXT_GPIO_START_PIN, this->_motion->get_blade_status() == BLADE_STATE::STOPPED ? TOUCH_TAB_STATE::OFF : TOUCH_TAB_STATE::ON);
        this->_display->set_workarea_title(nullptr, 0, "");
        this->_display->cutting_complete(false);
        vTaskDelay(pdMS_TO_TICKS(200));
        this->_display->start_feed_animation([this](){ return this->_motion->feed_rate_ipm(); });
    }
}

/**
 * @brief Workflow to manage air blast. 
 * 
 * @param gpio - GPIO for the start/stop toggle.
 * @param command - Command name passed in from the input watcher
 * 
 * @remarks - the function signature is a delegate for the input watcher
 */ 
void Controller::manage_air(uint8_t gpio, const char* command)
{
    if(!this->_inputs->digitalReadEx(EXT_GPIO_EMS)) return;
            // do nothing when EMS (active low) is active. 

    uint8_t is_auto = !this->_inputs->digitalReadEx(EXT_GPIO_AIR_AUTO);
    uint8_t is_on = !this->_inputs->digitalReadEx(EXT_GPIO_AIR_ON);
                                                // inputs are active low!

    air_state_t s = this->_motion->manage_air(is_on, is_auto, [this](uint8_t gpio, uint8_t state){  this->_display->set_button_tab(gpio, (touch_tab_state_t)state); });
    if(s == AIR_STATE::ON)
    {
        this->_display->set_button(gpio, TOUCH_TAB_STATE::ON); 
        this->_display->set_button_tab(gpio, TOUCH_TAB_STATE::ON);  
    }   
    else if (s == AIR_STATE::OFF)
    {
        this->_display->set_button(gpio, TOUCH_TAB_STATE::OFF);
        this->_display->set_button_tab(gpio, TOUCH_TAB_STATE::OFF); 
    } 
    else 
    {
        this->_display->set_button(gpio, TOUCH_TAB_STATE::ON);
        this->_display->set_button_tab(gpio, TOUCH_TAB_STATE::WAITING);   
    }
}

/**
 * @brief Workflow to manage coolant mist. 
 * 
 * @param gpio - GPIO for the start/stop toggle.
 * @param command - Command name passed in from the input watcher
 * 
 * @remarks - the function signature is a delegate for the input watcher
 */ 
void Controller::manage_coolant(uint8_t gpio, const char* command)
{
    if(!this->_inputs->digitalReadEx(EXT_GPIO_EMS)) return;
            // do nothing when EMS (active low) is active. 

    uint8_t is_auto = !this->_inputs->digitalReadEx(EXT_GPIO_LUBE_AUTO);
    uint8_t is_on = !this->_inputs->digitalReadEx(EXT_GPIO_LUBE_ON);
                                                // inputs are active low!

    coolant_state_t s = this->_motion->manage_coolant(is_on, is_auto, [this](uint8_t gpio, uint8_t state){  this->_display->set_button_tab(gpio, (touch_tab_state_t)state); });
    if(s == COOLANT_STATE::ON)
    {
        this->_display->set_button(gpio, TOUCH_TAB_STATE::ON); 
        this->_display->set_button_tab(gpio, TOUCH_TAB_STATE::ON);  
    }   
    else if (s == COOLANT_STATE::OFF)
    {
        this->_display->set_button(gpio, TOUCH_TAB_STATE::OFF);
        this->_display->set_button_tab(gpio, TOUCH_TAB_STATE::OFF); 
    } 
    else 
    {
        this->_display->set_button(gpio, TOUCH_TAB_STATE::ON);
        this->_display->set_button_tab(gpio, TOUCH_TAB_STATE::WAITING);   
    }
}

/**
 * @brief Toggles a temporary button off.
 * 
 * @param gpio - GPIO for the start/stop toggle.
 * @param command - Command name passed in from the input watcher
 * 
 * @remarks - the function signature is a delegate for the input watcher
 */
void Controller::toggle_off(uint8_t gpio, const char* command)
{
    this->_display->set_button(gpio, TOUCH_TAB_STATE::OFF);
}

/**
 * @brief Handles EMS button changes
 * 
 * @param gpio - GPIO for the start/stop toggle.
 * @param command - Command name passed in from the input watcher
 * 
 * @remarks - the actual EMS shutdown is performed via physical switch. The emergency watcher in Inputs has already
 * switched off everything else. This handler updates the display, and allows the saw to be used again after the release.
 */
void Controller::EMS_change(uint8_t gpio, const char* command)
{
    if(this->_motion->get_ems_state() != EMS_STATE::SHUTDOWN) return;       // not pressed for long enough
    if(!this->_is_emergency_shown) this->show_emergency();
    if(!this->_inputs->digitalReadEx(gpio)) return;                         // still pressed

    // Homing or cutting only notices the shutdown after a moment. Only clear it once that has ended, otherwise it
    // could go on, or change the state to shutdown afterwards.
    uint32_t ems_count;
    do
    {
        while(this->_motion->has_feed_task() || !this->_inputs->digitalReadEx(gpio)) vTaskDelay(pdMS_TO_TICKS(50));
        ems_count = this->_motion->get_ems_count();
    }
    while(!this->_inputs->digitalReadEx(gpio) || this->_motion->manage_ems_state(HIGH, ems_count) == EMS_STATE::SHUTDOWN);

    this->_is_emergency_shown = false;
    this->_display->set_emergency(false);
    this->_display->ems_overlay(false);
    if(this->_motion->get_ems_state() == EMS_STATE::SHUTDOWN) this->_display->set_emergency(true);      // pressed again just now
    this->manage_coolant(EXT_GPIO_LUBE_AUTO, "");       // force re-evaluation of coolant state
    this->manage_air(EXT_GPIO_AIR_AUTO, "");            // force re-evaluation of air state
    this->manage_lights(EXT_GPIO_LIGHT_COLD, "");       // force re-evaluation of light state
    this->_display->resume_tasks();
    this->_inputs->resume_monitoring();
    this->_display->feeds_and_speeds_overlay(true, this->_motion->feed_rate_ipm(), true, [this](){ return this->_motion->feed_rate_ipm(); });
    this->_display->start_feed_animation([this](){ return this->_motion->feed_rate_ipm(); });
}

/**
 * @brief Shows the emergency screen and pauses everything that draws on the main screen or reacts to the buttons.
 */
void Controller::show_emergency()
{
    this->_is_emergency_shown = true;
    this->_inputs->pause_monitoring();
    this->_display->pause_tasks();
    this->_display->set_button_tab(EXT_GPIO_START_PIN, TOUCH_TAB_STATE::OFF);
    this->_display->set_button_tab(EXT_GPIO_HOME_PIN, TOUCH_TAB_STATE::OFF);
    this->_display->set_button_tab(EXT_GPIO_ENGAGE_PIN, TOUCH_TAB_STATE::OFF);

    this->_display->set_button_tab(EXT_GPIO_LUBE_AUTO, (!this->_inputs->digitalReadEx(EXT_GPIO_LUBE_AUTO) || !this->_inputs->digitalReadEx(EXT_GPIO_LUBE_ON)) ? TOUCH_TAB_STATE::WAITING : TOUCH_TAB_STATE::OFF);
    this->_display->set_button_tab(EXT_GPIO_AIR_AUTO, (!this->_inputs->digitalReadEx(EXT_GPIO_AIR_AUTO) || !this->_inputs->digitalReadEx(EXT_GPIO_AIR_ON)) ? TOUCH_TAB_STATE::WAITING : TOUCH_TAB_STATE::OFF);
    vTaskDelay(pdMS_TO_TICKS(75));
    this->_display->ems_overlay(true);
}

/**
 * @brief Initiates the feed carriage homing process
 * 
 * @param gpio - GPIO for the home toggle.
 * @param command - Command name passed in from the input watcher
 */
void Controller::home(uint8_t gpio, const char* command)
{
    CommandGuard guard(this->_is_command_running);
    if(!guard.is_first)
    {
        Logger.Info(F("... Another command is still running. Ignoring..."));
        return;
    }
    const uint32_t ems_count = this->_motion->get_ems_count();
            // to notice an emergency stop while this is waiting, even if it has been released again.
    if(!this->_inputs->digitalReadEx(EXT_GPIO_EMS)) return;
            // do nothing when EMS (active low) is active. 
        
    this->_display->set_button(gpio, TOUCH_TAB_STATE::ON); 
    if(this->_motion->get_blade_status() == BLADE_STATE::RUNNING)
    {
        this->_display->show_toast(F("Cannot start homing operation while blade is running"));
        Logger.Info(F("... Homing aborted because blade is running"));
        this->_display->set_button_tab(gpio, TOUCH_TAB_STATE::OFF);
        return;
    }
    if(this->_motion->get_state() == MOTION_STATE::FEEDING)
    {
        this->_display->show_toast(F("Cannot start homing operation while feeding"));
        Logger.Info(F("... Homing aborted because the feed carriage is currently feeding"));
        this->_display->set_button_tab(gpio, TOUCH_TAB_STATE::OFF);
        return;
    }
    if(this->_motion->get_state() == MOTION_STATE::LOCKED || this->_motion->get_state() == MOTION_STATE::SHUTDOWN)
    {
        this->_display->show_toast(F("Cannot start feeding while in SETTINGS or SHUTDOWN"));
        Logger.Info(F("... Toggle feed called while in SETTINGS or SHUTDOWN state. Ignoring..."));
        return;
    }

    this->_display->set_button_tab(gpio, TOUCH_TAB_STATE::ON);
    if(this->_motion->get_state() == MOTION_STATE::IDLE)
    {
        this->_display->feeding_complete();
        vTaskDelay(pdMS_TO_TICKS(200));
        if(this->_motion->get_ems_count() != ems_count) return;     // EMS_change takes care of the display
        this->_display->set_workarea_title(homing_title, homing_title_size, "");
        this->_display->feeds_and_speeds_overlay(true, this->_motion->feed_rate_ipm(), true, [this](){ return this->_motion->feed_rate_ipm(); });
        this->_display->start_homing_animation();
        this->_motion->home([this](run_result_t result){ 
            this->_display->homing_complete(result == RUN_RESULT::COMPLETED || result == RUN_RESULT::AT_LIMIT); 
            if(result == RUN_RESULT::EMERGENCY) return;         // EMS_change takes care of the rest of the display
            this->_display->set_workarea_title(nullptr, 0, "");
            vTaskDelay(pdMS_TO_TICKS(200));
            this->_display->start_feed_animation([this](){ return this->_motion->feed_rate_ipm(); });
        }); 
    }
    else if (this->_motion->get_state() == MOTION_STATE::HOMING)
    {
        this->_display->set_workarea_title(nullptr, 0, "");
        if(!this->_motion->home(nullptr)) this->_display->add_alert(F("The homing task did not stop in time. The motor is off."));
        vTaskDelay(pdMS_TO_TICKS(200));
        this->_display->start_feed_animation([this](){ return this->_motion->feed_rate_ipm(); });
    }
}    
