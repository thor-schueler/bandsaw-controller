// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

#include "dialog.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <FunctionalInterrupt.h>

/**
 * @brief Construct a new Dialog object
 * 
 * @param parent - Pointer to the parent, which should be an LGFX_Device or derived class.
 */
Dialog::Dialog(LGFX_Device *parent) : _sprite(parent)
{
    this->_parent = parent;
    this->_mutex = xSemaphoreCreateMutex(); 
    this->_sprite.setColorDepth(16);
}

/**
 * @brief Destroy the Dialog object
 * 
 */
Dialog::~Dialog()
{
    this->hide();
    if(this->_sprite.getBuffer() != nullptr) _sprite.deleteSprite();
    if(this->_mutex != NULL)
    {
        vSemaphoreDelete(this->_mutex);
        this->_mutex = NULL;
    }
}

/**
 * @brief Shows the dialog
 * 
 * @param message - Message to display in the body of the dialog. 
 * @param cancel - closes the dialog without an answer as soon as this is true. Optional. 
 * @return true - if the user taps the Proceed button
 * @return false - if the user taps the Cancel button, or if it was closed without an answer
 * @remark This is a blocking call. All other display and touch activity is suspended. 
 */
bool Dialog::show(const char *message, const std::atomic<bool>* cancel)
{
    bool status = false;
    uint16_t tx = UINT16_MAX;
    uint16_t ty = UINT16_MAX;
    this->_showing.store(true);
    this->_request_exit.store(false);
    
    if(this->_sprite.getBuffer() == nullptr && this->_sprite.createSprite(D_WIDTH, SPRITE_H) == nullptr)
    {
        // Do not wait for an answer to a question that nobody can see.
        Logger.Error(F("Not enough memory to show a confirmation."));
        this->_showing.store(false);
        return false;
    }
    for(uint8_t i=0; i< (D_HEIGHT/SPRITE_H); i++)
    {
        // draw everything in each strip. What is outside of it is cut off.
        const int top = i * SPRITE_H;
        this->_sprite.fillSprite(TFT_BLACK);
        this->_sprite.pushImage(0, 0, D_WIDTH, SPRITE_H, (lgfx::rgb565_t*)(dialog_sprite + D_WIDTH * top));
        this->_sprite.setTextSize(1);
        this->_sprite.setTextColor(TFT_WHITE, TFT_BLACK);
        this->_sprite.setFont(&fonts::FreeSans12pt7b);
        this->draw_wrapped_text(this->_sprite, message, 50, MESSAGE_Y - top, D_WIDTH - 50 -20);
        this->_sprite.pushImage(PROCEED_X, PROCEED_Y - top, PROCEED_W, PROCEED_H, (lgfx::rgb565_t*)proceed_sprite);
        this->_sprite.pushImage(CANCEL_X, CANCEL_Y - top, CANCEL_W, CANCEL_H, (lgfx::rgb565_t*)cancel_sprite);
        if (xSemaphoreTake(this->_mutex, portMAX_DELAY) == pdTRUE)
        { 
            this->_sprite.pushSprite(SHOW_X, SHOW_Y + top);
            this->_sprite.waitDMA();
            xSemaphoreGive(this->_mutex);
        }
    }
    this->_sprite.deleteSprite();           // the caller needs the memory to draw its screen again.

    bool should_break = false;
    while(!this->_request_exit.load() && !should_break)
    {
        // poll the touch interface here for a proceed/cancel
        vTaskDelay(pdMS_TO_TICKS(50));
        if(cancel != nullptr && cancel->load()) break;
        if (xSemaphoreTake(this->_mutex, portMAX_DELAY) == pdTRUE)
        {
            const bool has_touch = _parent->getTouch(&tx, &ty);
            xSemaphoreGive(this->_mutex);

            // Anything beside the buttons is ignored. That includes the finger that is still on the button that has
            // opened the dialog.
            if(has_touch && ty >= T_B1_Y && ty <= T_B1_Y + T_B1_H)
            {
                if(tx >= T_B1_X && tx <= T_B1_X + T_B1_W) { status = true; should_break = true; }
                else if(tx >= T_B2_X && tx <= T_B2_X + T_B2_W) should_break = true;
            }
        }
    }

    if (xSemaphoreTake(this->_mutex, portMAX_DELAY) == pdTRUE)
    {
        this->_parent->fillRect(SHOW_X, SHOW_Y, D_WIDTH, D_HEIGHT, TFT_BLACK);
        xSemaphoreGive(this->_mutex);
    }
    this->_showing.store(false);
    return status;
}

/**
 * @brief Can be use to exit the dialog. Essentially calling hide() meassages show() and instructs it to exist. 
 * Show will return false in this case. 
 */
void Dialog::hide() 
{ 
    if(_showing.load()) 
    { 
        _request_exit.store(true); 
        while(_showing.load()) vTaskDelay(pdMS_TO_TICKS(10)); 
        this->_request_exit.store(false); 
    }
}

/**
 * @brief Draws word wrapped text into the sprite
 * 
 * @param sprite - The sprite hosting the canvas to draw into
 * @param text - The text to draw
 * @param x - The x coordinate for the start
 * @param y - The y coordinate for the end
 * @param maxWidth - The width to fit the text into 
 * 
 * @remarks The method will not check for vertical overrun. Vertical overrung will simply be truncated.
 */
void Dialog::draw_wrapped_text(LGFX_Sprite& sprite, const char* text, int x, int y, int maxWidth)
{
    String t(text);
    String line;
    int lineHeight = sprite.fontHeight();
    int currentY = y;
    int start = 0;

    while (start < t.length())
    {
        int end = t.indexOf(' ', start);
        if (end == -1) end = t.length();

        String word = t.substring(start, end);
        String candidate = line.length() ? line + " " + word : word;

        if (sprite.textWidth(candidate) <= maxWidth) line = candidate;
        else
        {
            sprite.drawString(line, x, currentY);
            currentY += lineHeight + 2;
            line = word;
        }
        start = end + 1;
    }
    if (line.length()) sprite.drawString(line, x, currentY);
}
