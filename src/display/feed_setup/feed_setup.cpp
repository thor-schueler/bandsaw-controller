// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

#include "src/display/display.h"
#include "src/display/number/number.h"
#include "src/display/select/select.h"
#include "src/config/config.h"
#include "src/feed/feed_model.h"
#include "src/motion/motion.h"
#include <stdio.h>

const static uint8_t FEED_SETUP_X = 88;
const static uint8_t FEED_SETUP_Y = 95;
const static uint8_t LABEL_W = 75;

/** Everything on the screen. It only exists while the feed setup is open, and is protected by _feed_setup_mutex. */
struct feed_setup_t
{
    LGFX_Sprite sprite;
    Select material;
    Select blade;
    Number<uint16_t> height;
    IBase* focus = nullptr;
    bool needs_drawing = true;

    feed_setup_t(LGFX_Device* parent) :
        sprite(parent),
        material("material", "Material", MATERIAL_COUNT, material_name, LABEL_W),
        blade("blade", "Blade", BLADE_COUNT, [](uint8_t i) { return blade_name(i, Config::Blades().items[i]); }, LABEL_W),
        height("height_sixteenths", "Height (inch)", 1, 128, 1, format_height)
    {
        sprite.setColorDepth(16);
    }

    static String format_height(uint16_t sixteenths)
    {
        char text[12];
        const unsigned thousandths = (sixteenths * 1000u + 8) / 16;
        snprintf(text, sizeof(text), "%u.%03u", thousandths / 1000, thousandths % 1000);
        return text;
    }

    Select* open_list() { return material.is_open() ? &material : blade.is_open() ? &blade : nullptr; }

    feed_result_t calculate()
    {
        feed_input_t input = {};
        input.material = Config::Materials().items[material.value()];
        input.blade = Config::Blades().items[blade.value()];
        input.blade_speed = Config::Feeding().blade_speed;
        input.aluminum_ipm = Config::Feeding().aluminum_feed_x100 / 100.0f;
        input.gullet_fill = Config::Feeding().gullet_fill_percent / 100.0f;
        input.height = height.value() / 16.0f;
        input.min_ipm = Motion::frequency_to_ipm(FREQUENCY_FEED_MIN);
        input.max_ipm = Motion::frequency_to_ipm(FREQUENCY_FEED_MAX);
        return calculate_feed(input);
    }
};

static feed_setup_t* __setup = nullptr;

/**
 * @brief Gets the text for what limits the feed
 */
static const char* get_limit_text(feed_limit_t limit)
{
    switch(limit)
    {
        case FEED_LIMIT::CHIP_LOAD: return "Limited by the chip load";
        case FEED_LIMIT::WIDEST_GAP: return "Limited by the widest tooth gap";
        case FEED_LIMIT::GULLET: return "Limited by the space in the gullets";
        case FEED_LIMIT::FORCE: return "Limited by the feed force";
        case FEED_LIMIT::TOP_SPEED: return "Limited by the top speed of the saw";
        case FEED_LIMIT::TOO_SLOW: return "This cut is too slow for the saw";
        default: return "Set Blade Speed in the settings first,";
    }
}

/**
 * @brief Draws the result below the entries, with up to two notes
 */
static void draw_result(LGFX_Sprite& sprite, const feed_result_t& result)
{
    char text[48];
    sprite.drawFastHLine(0, 84, HOMING_W - 5, LCARS_BLUE);
    sprite.setTextColor(LCARS_ORANGE);
    sprite.setFont(&fonts::FreeSans12pt7b);
    // no %f, see write_fnumber_into_sprite
    const unsigned feed = lroundf(result.ipm * 100);
    if(result.is_usable()) snprintf(text, sizeof(text), "Feed: %u.%02u IPM", feed / 100, feed % 100);
    else snprintf(text, sizeof(text), "No feed");
    sprite.drawString(text, 0, 91);

    sprite.setFont(&fonts::Font2);
    sprite.setTextColor(LCARS_CYAN);
    sprite.drawString(get_limit_text(result.limit), 0, 118);
    if(result.limit == FEED_LIMIT::NO_BLADE_SPEED)
    {
        sprite.drawString("under Dynamic Feeding", 0, 134);
        return;
    }

    sprite.setTextColor(LCARS_ORANGE);
    int y = 134;
    const auto add_note = [&](const char* note)
    {
        if(y <= 150) sprite.drawString(note, 0, y);
        y += 16;
    };
    if(result.is_blade_too_fast) add_note("The blade is fast for this material");
    if(result.has_few_teeth)
    {
        const unsigned teeth = result.teeth_in_cut * 10;
        snprintf(text, sizeof(text), "%u.%u teeth in the cut, use a finer blade", teeth / 10, teeth % 10);
        add_note(text);
    }
    else if(result.is_chip_thin || result.limit == FEED_LIMIT::TOO_SLOW) add_note("Thin chips, use a coarser blade");
    if(result.is_usable() && result.ipm < Motion::frequency_to_ipm(FREQUENCY_STALL_MIN)) add_note("Too slow for the stall warning");
}

/**
 * @brief Opens the feed setup, which calculates a feed from the material, the blade and the height of the stock.
 */
void Display::open_feed_setup()
{
    this->pause_tasks();
    vTaskDelay(pdMS_TO_TICKS(100));
            // until the animation has freed its memory. There is not enough for both.
    if(this->_is_emergency.load()) return;          // the emergency screen is next
    this->release_settings();
    if(xSemaphoreTake(this->_feed_setup_mutex, portMAX_DELAY) == pdTRUE)
    {
        if(__setup == nullptr)
        {
            __setup = new feed_setup_t(this);
            __setup->material.load(Config::Setup().material);
            __setup->blade.load(Config::Setup().blade);
            __setup->height.load(Config::Setup().height_sixteenths);
            for(IBase* c : std::initializer_list<IBase*>{ &__setup->material, &__setup->blade, &__setup->height })
            {
                c->on_change = [](IBase*) { __setup->needs_drawing = true; };
                c->on_focus = [this](IBase* src, uint8_t status)
                {
                    __setup->focus = src;
                    __setup->needs_drawing = true;
                    this->_settings_status = status;
                };
            }
        }
        xSemaphoreGive(this->_feed_setup_mutex);
    }
    this->_settings_status = 0x00;
    this->_screen = SCREENS::FEED_SETUP;
    this->draw_canvas();
    this->set_workarea_title(nullptr, 0, "Feed Setup");
    if(xSemaphoreTake(this->_display_mutex, portMAX_DELAY) == pdTRUE)
    {
        this->pushImage(353, 58, 127, 143, (lgfx::rgb565_t*)feed_setup_controls);
        xSemaphoreGive(this->_display_mutex);
    }
}

/**
 * @brief Closes the feed setup and shows the main screen
 */
void Display::close_feed_setup()
{
    if(this->_is_emergency.load()) return;          // the emergency screen is next, and frees the memory
    this->_screen = SCREENS::MAIN;
    this->release_feed_setup();
    this->_settings_status = 0x00;
    this->draw_canvas();
    this->resume_tasks();
}

/**
 * @brief Frees the memory of the feed setup
 */
void Display::release_feed_setup()
{
    if(xSemaphoreTake(this->_feed_setup_mutex, portMAX_DELAY) != pdTRUE) return;
    if(__setup != nullptr)
    {
        __setup->sprite.deleteSprite();
        delete __setup;
        __setup = nullptr;
    }
    xSemaphoreGive(this->_feed_setup_mutex);
}

/**
 * @brief Gets the feed that the feed setup shows. Also remembers what it is based on for the next time.
 *
 * @return float - the feed in inches per minute, 0 if there is none for this cut
 */
float Display::use_feed_setup()
{
    if(xSemaphoreTake(this->_feed_setup_mutex, portMAX_DELAY) != pdTRUE) return 0;
    float ipm = 0;
    if(__setup != nullptr && __setup->open_list() == nullptr)
    {
        const feed_result_t result = __setup->calculate();
        ipm = result.ipm;
        setup_settings_t& last = Config::Setup();
        const bool is_new = last.material != __setup->material.value() || last.blade != __setup->blade.value() || last.height_sixteenths != __setup->height.value();
        if(result.is_usable())
        {
            last.material = __setup->material.value();
            last.blade = __setup->blade.value();
            last.height_sixteenths = __setup->height.value();
            if(is_new) Config::save();
            Logger.Info_f(F("Feed setup: %s, blade %s, height %s inch, blade speed %u feet per minute. Feed %u/100 IPM, chip %u millionths of an inch. %s."),
                material_names[last.material], blade_name(last.blade, Config::Blades().items[last.blade]).c_str(),
                feed_setup_t::format_height(last.height_sixteenths).c_str(), Config::Feeding().blade_speed,
                static_cast<unsigned>(lroundf(ipm * 100)), static_cast<unsigned>(lroundf(result.chip * 1e6f)), get_limit_text(result.limit));
        }
    }
    xSemaphoreGive(this->_feed_setup_mutex);
    return ipm;
}

/**
 * @brief Process touch input for the feed setup
 * @param x - touch x coordinate
 * @param y - touch y coordinate
 */
void Display::process_feed_setup_touch(uint16_t x, uint16_t y)
{
    if(xSemaphoreTake(this->_feed_setup_mutex, portMAX_DELAY) != pdTRUE) return;
    if(__setup != nullptr)
    {
        x -= FEED_SETUP_X;
        y -= FEED_SETUP_Y;
        Select* list = __setup->open_list();
        if(list != nullptr) list->process_touch(x, y);          // the open list covers everything else
        else for(IBase* c : std::initializer_list<IBase*>{ &__setup->material, &__setup->blade, &__setup->height }) c->process_touch(x, y);
    }
    xSemaphoreGive(this->_feed_setup_mutex);
}

/**
 * @brief Processes wheel movement events for the feed setup.
 * @param direction - the direction of the wheel movement.
 * @param steps - the number of steps moved.
 */
void Display::process_feed_setup_wheel_movement(int direction, int steps)
{
    if(this->_screen != SCREENS::FEED_SETUP) return;
    if(xSemaphoreTake(this->_feed_setup_mutex, portMAX_DELAY) != pdTRUE) return;
    if(__setup != nullptr && __setup->focus != nullptr) __setup->focus->process_wheel_movement(direction, steps);
    xSemaphoreGive(this->_feed_setup_mutex);
}

/**
 * @brief Draws the feed setup if something has changed. Only the status bar task calls this.
 */
void Display::render_feed_setup()
{
    if(xSemaphoreTake(this->_feed_setup_mutex, portMAX_DELAY) != pdTRUE) return;
    if(__setup != nullptr && __setup->needs_drawing && this->_screen == SCREENS::FEED_SETUP
        && (__setup->sprite.getBuffer() != nullptr || __setup->sprite.createSprite(HOMING_W, HOMING_H) != nullptr))
                // without enough memory, it tries again the next time.
    {
        LGFX_Sprite& sprite = __setup->sprite;
        Select* list = __setup->open_list();
        if(list != nullptr) list->show_list(sprite);
        else
        {
            sprite.fillSprite(TFT_BLACK);
            uint16_t y = __setup->material.show(sprite, 0, 0, HOMING_W);
            y += __setup->blade.show(sprite, 0, y, HOMING_W);
            __setup->height.show(sprite, 0, y, HOMING_W);
            draw_result(sprite, __setup->calculate());
        }
        if(xSemaphoreTake(this->_display_mutex, portMAX_DELAY) == pdTRUE)
        {
            sprite.pushSprite(FEED_SETUP_X, FEED_SETUP_Y);
            xSemaphoreGive(this->_display_mutex);
        }
        __setup->needs_drawing = false;
    }
    xSemaphoreGive(this->_feed_setup_mutex);
}
