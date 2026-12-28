// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

#include "push_button.h"

/**
 * @brief Renders the control into the viewport
 * @param sprite - the sprite to render into
 * @param top_x - Upper left x coordinate
 * @param top_y - Upper left y coordinate
 * @param width - The width available to render the control into
 * @return uint8_t the height required by the control. Can be used by the caller
 * to calculate the position of the next control
 */
uint8_t PushButton::show(LGFX_Sprite &sprite, uint16_t top_x, uint16_t top_y, uint16_t width) 
{
    // only the button itself reacts to a touch, not the space around it.
    IBase::show(sprite, top_x + 2, top_y + PUSH_BUTTON_PADDING, width - 4);
    this->_y2 = this->_y1 + PUSH_BUTTON_HEIGHT;

    sprite.drawRect(_x1, _y1, _x2 - _x1, PUSH_BUTTON_HEIGHT, BORG_GREEN);
    sprite.setTextColor(BORG_GREEN);
    sprite.setFont(&fonts::FreeSans9pt7b);
    sprite.setTextSize(1);
    sprite.drawCenterString(_description, (_x1 + _x2) / 2, _y1 + (PUSH_BUTTON_HEIGHT - sprite.fontHeight()) / 2);
    return this->height();
}

/**
 * @brief Process the touch event for this control. Calls on_change if the button was touched.
 * 
 * @param x - the x-coordinate for the touch event
 * @param y - the y-coordinate for the touch event
 */
void PushButton::process_touch(uint16_t x, uint16_t y) 
{
    if(this->_x1 > x || this->_x2 < x || this->_y1 > y || this->_y2 < y) return;
        // touch event is not for this control....

    if(this->on_change != nullptr) this->on_change(this);
}
