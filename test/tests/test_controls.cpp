// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

#include <cstdint>
#include <doctest.h>
#include <LovyanGFX.hpp>
#include "src/display/checkbox/checkbox.h"
#include "src/display/number/number.h"

namespace
{
    /**
     * @brief A control on an empty screen, and what it has reported
     */
    template<typename Control>
    struct Shown
    {
        template<typename... Args>
        explicit Shown(Args... args) : control("a_name", "A description", args...), sprite(nullptr)
        {
            sprite.createSprite(255, 170);
            control.on_change = [this](IBase*) { changes++; };
            control.on_focus = [this](IBase*, uint8_t status) { focused++; last_status = status; };
        }
        bool shows(const std::string& text) const
        {
            for(const lgfx::Text& t : sprite.texts()) if(t.text == text) return true;
            return false;
        }

        Control control;
        LGFX_Sprite sprite;
        int changes = 0;
        int focused = 0;
        uint8_t last_status = 0;
    };
}

template<typename T>
static void check_number()
{
    const T highest = std::numeric_limits<T>::max();

    SUBCASE("moves by its step")
    {
        Shown<Number<T>> n(T(10), T(100), T(20));
        n.control.load(50);
        n.control.process_wheel_movement(1, 1);
        CHECK(n.control.value() == 70);
        n.control.process_wheel_movement(-1, 1);
        n.control.process_wheel_movement(-1, 1);
        CHECK(n.control.value() == 30);
        CHECK(n.changes == 3);
        CHECK(n.control.has_changes());
    }
    SUBCASE("stops at its limits, even if they are not a whole number of steps away")
    {
        Shown<Number<T>> n(T(10), T(100), T(40));
        n.control.load(50);
        for(int i = 0; i < 5; i++) n.control.process_wheel_movement(1, 1);
        CHECK(n.control.value() == 100);
        CHECK(n.changes == 2);
        for(int i = 0; i < 5; i++) n.control.process_wheel_movement(-1, 1);
        CHECK(n.control.value() == 10);
        CHECK(n.changes == 5);
    }
    SUBCASE("does not wrap around")
    {
        Shown<Number<T>> n(T(0), highest, T(7));
        n.control.load(static_cast<T>(highest - 3));
        n.control.process_wheel_movement(1, 1);
        CHECK(n.control.value() == highest);
        n.control.process_wheel_movement(1, 1);
        CHECK(n.control.value() == highest);
        n.control.load(3);
        n.control.process_wheel_movement(-1, 1);
        CHECK(n.control.value() == 0);
        n.control.process_wheel_movement(-1, 1);
        CHECK(n.control.value() == 0);
    }
    SUBCASE("comes back into its range")
    {
        Shown<Number<T>> n(T(10), T(100), T(20));
        n.control.load(200);
        n.control.process_wheel_movement(1, 1);
        CHECK(n.control.value() == 100);
        n.control.load(0);
        n.control.process_wheel_movement(-1, 1);
        CHECK(n.control.value() == 10);
    }
    SUBCASE("can be copied")
    {
        Shown<Number<T>> n(T(0), highest, T(1));
        const T source = static_cast<T>(highest - 1);
        T target = 0;
        n.control.copy_from(&source);
        n.control.copy_to(&target);
        CHECK(target == source);
        CHECK_FALSE(n.control.has_changes());
    }
}

TEST_SUITE("controls")
{
    TEST_CASE("an 8 bit number stays within its limits") { check_number<uint8_t>(); }
    TEST_CASE("a 16 bit number stays within its limits") { check_number<uint16_t>(); }
    TEST_CASE("a 32 bit number stays within its limits") { check_number<uint32_t>(); }

    TEST_CASE("a number shows its value and takes the focus when it is touched")
    {
        Shown<Number<uint16_t>> n(uint16_t(0), uint16_t(1000), uint16_t(5));
        n.control.load(120);
        const int height = n.control.show(n.sprite, 0, 40, 255);
        CHECK(n.shows("120"));
        CHECK(n.shows("A description"));

        n.control.process_touch(100, 39);
        n.control.process_touch(100, static_cast<uint16_t>(40 + height + 1));
        CHECK(n.focused == 0);
        n.control.process_touch(100, 50);
        CHECK(n.focused == 1);
        CHECK(n.last_status == 0x10);
        CHECK(n.changes == 0);

        n.control.process_wheel_movement(1, 1);
        n.control.redraw_volatiles(n.sprite);
        CHECK(n.shows("125"));
        CHECK_FALSE(n.shows("120"));
        CHECK_FALSE(n.control.has_changes());
    }

    TEST_CASE("a check box changes when it is touched")
    {
        Shown<Checkbox> c;
        c.control.load(false);
        const int height = c.control.show(c.sprite, 0, 40, 255);
        CHECK(c.shows("A description"));
        CHECK(c.sprite.pixel(12, 52) == TFT_BLACK);

        c.control.process_touch(100, 39);
        c.control.process_touch(100, static_cast<uint16_t>(40 + height + 1));
        CHECK(c.changes == 0);
        c.control.process_touch(100, 50);
        CHECK(c.changes == 1);
        CHECK(c.focused == 1);
        CHECK(c.control.value());
        CHECK(c.control.has_changes());
        c.control.redraw_volatiles(c.sprite);
        CHECK(c.sprite.pixel(12, 52) != TFT_BLACK);

        c.control.process_touch(100, 50);
        CHECK_FALSE(c.control.value());
        c.control.process_wheel_movement(1, 1);
        CHECK_FALSE(c.control.value());
    }

    TEST_CASE("a long description is wrapped and makes the control higher")
    {
        LGFX_Sprite sprite(nullptr);
        sprite.createSprite(255, 170);
        Checkbox low("a", "Short"), high("b", "A description that is much too long for a single line on this screen");
        const int low_height = low.show(sprite, 0, 0, 255);
        const int high_height = high.show(sprite, 0, 60, 255);
        CHECK(high_height > low_height + 40);
        for(const lgfx::Text& t : sprite.texts()) CHECK(t.x + t.w <= 255);
        CHECK(sprite.texts().size() >= 4);
    }
}
