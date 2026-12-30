// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

#ifndef _CONTROLLER_H_
#define _CONTROLLER_H_

#include "Arduino.h"
#include <atomic>
#include "src/display/display.h"
#include "src/logging/SerialLogger.h"
#include "src/inputs/inputs.h"
#include "src/motion/motion.h"

#define LIGHT_STRIP_PIN 32

/**
 * @brief  This is the main class for the bandsaw controller, coordinating and managing the various 
 * components of the system. 
 * 
 */
class Controller 
{

    public:
        /** 
         * @brief Construct a new Controller object 
         */
        Controller();

        /** 
         * @brief Destroy the Controller object 
         */
        ~Controller();

        /** 
         * @brief Initialize the controller and its components and start the execution flow 
         */
        void begin();

        /**
         * @brief Logs the usage of the various task stacks to the console
         * 
         */
        void log_stack_usage();

    protected:

        /**
         * @brief Workflow to manage the lights (either warm or cold) off. The lights are actually directly activated
         * via the switch, so this is just reflecting the state on the display
         * 
         * @param gpio - GPIO for the light indicator (either warm or cold, depending on the invocation).
         * @param command - Command name passed in from the input watcher
         * 
         * @remarks - the function signature is a delegate for the input watcher
         */        
        void manage_lights(uint8_t gpio, const char* command);

        /**
         * @brief Workflow to toggle the saw blade on or off. 
         * 
         * @param gpio - GPIO for the start/stop toggle.
         * @param command - Command name passed in from the input watcher
         * 
         * @remarks - the function signature is a delegate for the input watcher
         */         
        void toggle_saw_blade(uint8_t gpio, const char* command);

        /**
         * @brief Workflow to toggle the feed carriage on or off. Will intrisically toggle the blade on or off as appropriate. 
         * 
         * @param gpio - GPIO for the engage toggle.
         * @param command - Command name passed in from the input watcher
         * 
         * @remarks - the function signature is a delegate for the input watcher
         */         
        void toggle_feed(uint8_t gpio, const char* command);

        /**
         * @brief Workflow to manage air blast. 
         * 
         * @param gpio - GPIO for the start/stop toggle.
         * @param command - Command name passed in from the input watcher
         * 
         * @remarks - the function signature is a delegate for the input watcher
         */ 
        void manage_air(uint8_t gpio, const char* command);

        /**
         * @brief Workflow to manage coolant mist. 
         * 
         * @param gpio - GPIO for the start/stop toggle.
         * @param command - Command name passed in from the input watcher
         * 
         * @remarks - the function signature is a delegate for the input watcher
         */ 
        void manage_coolant(uint8_t gpio, const char* command);

        /**
         * @brief Handles EMS button changes
         * 
         * @param gpio - GPIO for the start/stop toggle.
         * @param command - Command name passed in from the input watcher
         * 
         * @remarks - the actual EMS shutdown is performed via physical switch. The emergency watcher in Inputs has already
         * switched off everything else. This handler updates the display, and allows the saw to be used again after the release.
         */
        void EMS_change(uint8_t gpio, const char* command);

        /**
         * @brief Initiates the feed carriage homing process
         * 
         * @param gpio - GPIO for the home toggle.
         * @param command - Command name passed in from the input watcher
         */
        void home(uint8_t gpio, const char* command);

        /**
         * @brief Toggles the Alerts View if appropriate. Note that alerts might not be able to be engaged
         * during certain operations
         * 
         * @param gpio - GPIO for the home toggle.
         * @param command - Command name passed in from the input watcher
         */
        void view_alerts(uint8_t gpio, const char* command);

        /**
         * @brief Clears the alerts cache
         * 
         * @param gpio - GPIO for the light indicator (either warm or cold, depending on the invocation).
         * @param command - Command name passed in from the input watcher
         * 
         * @remarks - the function signature is a delegate for the input watcher 
         */
        void clear_alerts(uint8_t gpio, const char* command);

        /**
         * @brief Toggles the Settings View if appropriate. Note that settings might not be able to be engaged
         * during certain operations
         * 
         * @param gpio - GPIO for the home toggle.
         * @param command - Command name passed in from the input watcher
         */
        void view_settings(uint8_t gpio, const char* command);

        /**
         * @brief Opens the feed setup. Not possible during certain operations
         * 
         * @param gpio - ID of the touch area
         * @param command - Command name passed in from the input watcher
         */
        void view_feed_setup(uint8_t gpio, const char* command);

        /**
         * @brief Handles the buttons of the feed setup
         * 
         * @param gpio - 0: go back to the default feed, 1: use the feed that is shown, 2: leave without a change
         * @param command - Command name passed in from the input watcher
         */
        void manage_feed_setup(uint8_t gpio, const char* command);

    private:

        /**
         * @brief toggles a temporary button off.
         * 
         * @param gpio - GPIO for the start/stop toggle.
         * @param command - Command name passed in from the input watcher
         * 
         * @remarks - the function signature is a delegate for the input watcher
        */
        void toggle_off(uint8_t gpio, const char* command);

        /**
         * @brief Shows the emergency screen and pauses everything that draws on the main screen or reacts to the buttons.
         */
        void show_emergency();

        /**
         * @brief Makes the machine usable again after a screen that has locked it, and starts what draws on the main screen.
         */
        void resume_main_screen();

        Display* _display = nullptr;
        Inputs* _inputs = nullptr;
        Motion* _motion = nullptr;
        String _touch_command;
        bool _is_emergency_shown = false;
        std::atomic<bool> _is_command_running {false};

};




#endif // _CONTROLLER_H_