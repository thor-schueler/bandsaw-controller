// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

#include "support/saw.h"
#include "src/inputs/inputs.h"

TEST_SUITE("inputs")
{
    TEST_CASE("contact bounce does not count as several presses")
    {
        Saw saw;
        for(int i = 0; i < 10; i++)
        {
            CAPTURE(i);
            for(int bounce = 0; bounce < 6; bounce++)
            {
                sim.set_expander(1, bounce % 2);
                saw.run_ms(2);
            }
            sim.set_expander(1, LOW);
            saw.run_ms(200);
            for(int bounce = 0; bounce < 6; bounce++)
            {
                sim.set_expander(1, bounce % 2 == 0);
                saw.run_ms(2);
            }
            sim.set_expander(1, HIGH);
            saw.run_ms(900);
            CHECK(saw.is_blade_on() == (i % 2 == 0));
        }
    }

    TEST_CASE("a spike of a few milliseconds is ignored")
    {
        Saw saw;
        for(int i = 0; i < 20; i++)
        {
            saw.press(Button::Start, 5);
            CHECK_FALSE(saw.is_blade_on());
        }
    }

    TEST_CASE("several switches at the same time are all noticed")
    {
        Saw saw;
        saw.set_air(Mode::On);
        saw.set_coolant(Mode::On);
        saw.set_light(Light::Cold);
        sim.set_expander(EXT_GPIO_START_PIN, LOW);
        saw.run_ms(1500);
        CHECK(saw.is_air_open());
        CHECK(saw.is_coolant_open());
        CHECK(saw.is_strip_on());
        CHECK(saw.is_blade_on());
    }

    TEST_CASE("a switch that is moved while the firmware is busy is noticed")
    {
        Saw saw;
        sim.set_expander(EXT_GPIO_START_PIN, LOW);
        saw.run_ms(100);                        // starting the blade takes about half a second
        saw.set_air(Mode::On);
        saw.run_ms(1500);
        CHECK(saw.is_blade_on());
        CHECK(saw.is_air_open());
    }

    TEST_CASE("the handwheel reports each click with its direction")
    {
        Inputs inputs;
        inputs.begin();
        std::vector<int> directions, positions;
        inputs.register_wheel_callback([&](int direction, int position) { directions.push_back(direction); positions.push_back(position); });
        const auto turn = [](std::initializer_list<int> contacts)
        {
            for(int c : contacts) { sim.set_pin(WHEEL_A, c >> 1); sim.set_pin(WHEEL_B, c & 1); }
            sim.run_ms(2);
        };
        turn({ 0b10, 0b11, 0b01, 0b00 });
        turn({ 0b10, 0b11, 0b01, 0b00 });
        turn({ 0b01, 0b11, 0b10, 0b00 });
        CHECK(directions == std::vector<int>{ 1, 1, -1 });
        CHECK(positions == std::vector<int>{ 1, 2, 1 });

        turn({ 0b10, 0b00, 0b10, 0b00, 0b10, 0b00 });       // shakes between two positions
        CHECK(directions.size() == 3);
    }

    TEST_CASE("only inputs that exist can get a command")
    {
        Inputs inputs;
        inputs.register_command(0, 20, nullptr, nullptr, true);
        CHECK(HardwareSerial::output().find("GPIO 20 is invalid. Should be between 0 and 19") != std::string::npos);
        inputs.register_command(1, 4, nullptr, nullptr, "command", true);
        CHECK(HardwareSerial::output().find("GPIO 4 is invalid. Should be between 0 and 3") != std::string::npos);
    }

    TEST_CASE("a touch works only once until the finger is lifted")
    {
        Saw saw;
        saw.tap(30, 70, 5000);                  // the start button
        CHECK(saw.is_blade_on());
        saw.tap(30, 70);
        saw.run_ms(500);
        CHECK_FALSE(saw.is_blade_on());
    }

    TEST_CASE("touching where nothing is does nothing")
    {
        Saw saw;
        saw.tap(200, 20);
        saw.tap(250, 180);
        saw.tap(400, 310);
        saw.tap(Button::Air);                   // these only show the position of the switches
        saw.tap(Button::Coolant);
        saw.tap(Button::Light);
        CHECK_FALSE(saw.is_blade_on());
        CHECK_FALSE(saw.is_motor_on());
        CHECK_FALSE(saw.is_air_open());
        CHECK_FALSE(saw.is_coolant_open());
        CHECK_FALSE(saw.is_strip_on());
        saw.tap(Button::Start);                 // still works afterwards
        saw.run_ms(500);
        CHECK(saw.is_blade_on());
    }
}
