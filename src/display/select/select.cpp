// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

#include "select.h"
#include <algorithm>

/**
 * @brief Renders the closed control into the viewport
 * @param sprite - the sprite to render into
 * @param top_x - Upper left x coordinate
 * @param top_y - Upper left y coordinate
 * @param width - The width available to render the control into
 * @return uint8_t the height required by the control.
 */
uint8_t Select::show(LGFX_Sprite &sprite, uint16_t top_x, uint16_t top_y, uint16_t width)
{
    IBase::show(sprite, top_x, top_y, width);
    this->_y2 = top_y + this->height() - 1;
    const int left = top_x + this->_box_x;
    const int right = this->_x2 - 5;

    sprite.setTextColor(BORG_GREEN);
    sprite.setFont(&fonts::FreeSans9pt7b);
    sprite.setTextSize(1);
    sprite.drawString(this->_description, top_x, top_y + 4);
    sprite.drawRect(left, top_y, right - left, SELECT_HEIGHT, BORG_GREEN);
    sprite.drawString(this->_get_text(this->_value), left + 5, top_y + 4);
    sprite.fillTriangle(right - 16, top_y + 8, right - 6, top_y + 8, right - 11, top_y + 14, BORG_GREEN);
    this->_has_changes = false;
    return this->height();
}

/**
 * @brief Renders the open list. It fills the whole sprite.
 */
void Select::show_list(LGFX_Sprite &sprite)
{
    sprite.fillSprite(TFT_BLACK);
    sprite.setFont(&fonts::FreeSans9pt7b);
    sprite.setTextSize(1);
    const uint8_t first = this->first_row();
    for(uint8_t row = 0; row < SELECT_ROWS && first + row < this->_count; row++)
    {
        const int y = row * SELECT_ROW_HEIGHT;
        const bool is_selected = first + row == this->_value;
        if(is_selected) sprite.fillRect(0, y, HOMING_W - 10, SELECT_ROW_HEIGHT - 2, BORG_GREEN);
        else sprite.drawRect(0, y, HOMING_W - 10, SELECT_ROW_HEIGHT - 2, LCARS_GRID);
        sprite.setTextColor(is_selected ? TFT_BLACK : BORG_GREEN);
        sprite.drawString(this->_get_text(first + row), 8, y + 5);
    }
    sprite.setTextColor(BORG_GREEN);

    // where the visible part is in the list
    const int h = SELECT_ROWS * SELECT_ROW_HEIGHT;
    if(this->_count > SELECT_ROWS) sprite.fillRect(HOMING_W - 6, first * h / this->_count, 4, SELECT_ROWS * h / this->_count, BORG_GREEN);
    this->_has_changes = false;
}

/**
 * @brief Process the touch event for this control. Opens the list, or selects an entry and closes it.
 */
void Select::process_touch(uint16_t x, uint16_t y)
{
    if(this->_is_open)
    {
        const int entry = this->first_row() + y / SELECT_ROW_HEIGHT;
        this->_is_open = false;
        if(this->on_focus != nullptr) this->on_focus(this, 0x20);
        if(y < SELECT_ROWS * SELECT_ROW_HEIGHT && entry < this->_count) this->select(entry);
        if(this->on_toggle != nullptr) this->on_toggle();
        return;
    }
    if(this->_x1 > x || this->_x2 < x || this->_y1 > y || this->_y2 < y) return;
        // touch event is not for this control....

    this->_is_open = true;
    if(this->on_focus != nullptr) this->on_focus(this, 0x20);
    if(this->on_toggle != nullptr) this->on_toggle();
}

/**
 * @brief Selects the next or the previous entry
 */
void Select::process_wheel_movement(int direction, int steps)
{
    if(direction > 0 && this->_value + 1 < this->_count) this->select(this->_value + 1);
    if(direction < 0 && this->_value > 0) this->select(this->_value - 1);
}

/**
 * @brief Gets the entry in the first row of the list. The selected one is always visible.
 */
uint8_t Select::first_row() const
{
    if(this->_count <= SELECT_ROWS) return 0;
    return std::clamp(this->_value - SELECT_ROWS / 2, 0, this->_count - SELECT_ROWS);
}

void Select::select(uint8_t value)
{
    if(value == this->_value) return;
    this->_value = value;
    this->_has_changes = true;
    if(this->on_change != nullptr) this->on_change(this);
}
