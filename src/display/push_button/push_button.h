// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

#ifndef _PUSH_BUTTON_H_
#define _PUSH_BUTTON_H_

#include <Arduino.h>
#include "src/display/display.h"
#include "src/display/control/control.h"

#define PUSH_BUTTON_HEIGHT 32
#define PUSH_BUTTON_PADDING 8

/**
 * @brief A button that starts an action. It has no value, so there is nothing to save.
 */
class PushButton : public IBase
{
    public:
        /**
         * @brief Creates a new instance of PushButton. 
         * @param name - the name of the control
         * @param description - the text on the button
         */
        PushButton(String name, String description) : IBase(name, description) {}

        /**
         * @brief Renders the control into the viewport
         * @param sprite - the sprite to render into
         * @param top_x - Upper left x coordinate
         * @param top_y - Upper left y coordinate
         * @param width - The width available to render the control into
         * @return uint8_t the height required by the control. Can be used by the caller
         * to calculate the position of the next control
         */
        uint8_t show(LGFX_Sprite &sprite, uint16_t top_x, uint16_t top_y, uint16_t width) override;

        /**
         * @brief Process the touch event for this control. Calls on_change if the button was touched.
         * 
         * @param x - the x-coordinate for the touch event
         * @param y - the y-coordinate for the touch event
         */
        void process_touch(uint16_t x, uint16_t y) override;

        /**
         * @brief Gets the height of the control.
         */
        uint8_t height() override { return PUSH_BUTTON_HEIGHT + 2*PUSH_BUTTON_PADDING; }

        void redraw_volatiles(LGFX_Sprite &sprite) override {}
        bool has_changes() override { return false; }
        void copy_to(void* dst) override {}
        void copy_from(const void* src) override {}
};

#endif // _PUSH_BUTTON_H_
