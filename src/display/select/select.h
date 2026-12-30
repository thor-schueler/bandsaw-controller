// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

#ifndef _SELECT_H_
#define _SELECT_H_

#include <Arduino.h>
#include "src/display/display.h"
#include "src/display/control/control.h"

#define SELECT_HEIGHT 22
#define SELECT_PADDING 5
#define SELECT_ROW_HEIGHT 28
#define SELECT_ROWS 6

/**
 * @brief A drop down list. The value is the position in the list.
 * @remarks While it is open, the list covers the whole work area: whoever owns the control calls show_list instead of show
 * for all controls, and only passes touches on to this one.
 */
class Select : public IControl<uint8_t>
{
    public:
        /**
         * @brief Creates a new instance of Select.
         * @param name - the name of the variable the control is bound to
         * @param description - the text in front of the box
         * @param count - the number of entries
         * @param get_text - gets the text of an entry
         * @param box_x - where the box starts, from the left of the control
         */
        Select(String name, String description, uint8_t count, std::function<String(uint8_t)> get_text, uint16_t box_x)
            : IControl<uint8_t>(name, description), _count(count), _get_text(get_text), _box_x(box_x) {}

        /**
         * @brief Loads the control and initializes the view state
         */
        void load(uint8_t value) override { _value = value < _count ? value : 0; _has_changes = false; }

        /**
         * @brief Renders the closed control into the viewport
         * @param sprite - the sprite to render into
         * @param top_x - Upper left x coordinate
         * @param top_y - Upper left y coordinate
         * @param width - The width available to render the control into
         * @return uint8_t the height required by the control.
         */
        uint8_t show(LGFX_Sprite &sprite, uint16_t top_x, uint16_t top_y, uint16_t width) override;

        /**
         * @brief Renders the open list. It fills the whole sprite.
         */
        void show_list(LGFX_Sprite &sprite);

        /**
         * @brief Reports if the list is open
         */
        bool is_open() const { return _is_open; }

        /**
         * @brief Process the touch event for this control. Opens the list, or selects an entry and closes it.
         */
        void process_touch(uint16_t x, uint16_t y) override;

        /**
         * @brief Selects the next or the previous entry
         */
        void process_wheel_movement(int direction, int steps) override;

        /**
         * @brief Delegate to call when the list opens or closes
         */
        std::function<void()> on_toggle = nullptr;

        void redraw_volatiles(LGFX_Sprite &sprite) override {}
        bool has_changes() override { return _has_changes; }
        uint8_t value() override { return _value; }
        uint8_t height() override { return SELECT_HEIGHT + SELECT_PADDING; }

    private:
        /**
         * @brief Gets the entry in the first row of the list. The selected one is always visible.
         */
        uint8_t first_row() const;

        void select(uint8_t value);

        uint8_t _value = 0;
        const uint8_t _count;
        const std::function<String(uint8_t)> _get_text;
        const uint16_t _box_x;
        bool _has_changes = false;
        bool _is_open = false;
};

#endif // _SELECT_H_
