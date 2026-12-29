// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

// Stands in for the LovyanGFX library. Images, lines and rectangles are really drawn, into memory. Text is not: a list
// keeps which text is where, and forgets it when something is drawn over it. That way the tests can ask for a text
// instead of comparing letters. The widths of the characters are only close to the real ones.
#pragma once
#include "Arduino.h"

#define SPI2_HOST 1

namespace lgfx
{
    struct rgb565_t { uint16_t raw; };

    struct Font { int width; int height; };
    namespace fonts
    {
        inline const Font Font0{6, 8};
        inline const Font Font2{7, 16};
        inline const Font FreeSans9pt7b{9, 22};
        inline const Font FreeSans12pt7b{12, 29};
    }

    struct Text
    {
        std::string text;
        int x, y, w, h;
    };

    /**
     * @brief Something that can be drawn on: the display or a sprite
     */
    class Canvas
    {
    public:
        static constexpr uint32_t OPAQUE_IMAGE = 0xffffffff;

        int32_t width() const { return _w; }
        int32_t height() const { return _h; }
        uint16_t pixel(int x, int y) const { return _pixels[static_cast<size_t>(y) * _w + x]; }
        const std::vector<Text>& texts() const { return _texts; }

        void setTextColor(uint16_t) {}
        void setTextColor(uint16_t, uint16_t) {}
        void setTextSize(int size) { _text_size = size; }
        void setFont(const Font* font) { _font = font; }
        void setCursor(int x, int y) { _cursor_x = x; _cursor_y = y; }
        int32_t getCursorX() const { return _cursor_x; }
        int32_t fontHeight() const { return _font->height * _text_size; }
        int32_t textWidth(const String& text) const { return static_cast<int32_t>(text.length()) * _font->width * _text_size; }
        void printf(const char* format, ...);
        void drawString(const String& text, int x, int y);
        void drawCenterString(const String& text, int x, int y) { drawString(text, x - textWidth(text) / 2, y); }
        void drawNumber(long value, int x, int y) { drawString(String(value), x, y); }

        void pushImage(int x, int y, int w, int h, const rgb565_t* image, uint32_t transparent = OPAQUE_IMAGE);
        void fillRect(int x, int y, int w, int h, uint16_t color);
        void drawRect(int x, int y, int w, int h, uint16_t color);
        void drawLine(int x1, int y1, int x2, int y2, uint16_t color);
        void drawFastHLine(int x, int y, int w, uint16_t color);
        void drawFastVLine(int x, int y, int h, uint16_t color);
        void drawCircle(int x, int y, int r, uint16_t color);
        void fillCircle(int x, int y, int r, uint16_t color);
        void fillRoundRect(int x, int y, int w, int h, int, uint16_t color) { fillRect(x, y, w, h, color); }
        void fillTriangle(int x1, int y1, int x2, int y2, int x3, int y3, uint16_t color);

    protected:
        void resize(int w, int h);
        void set(int x, int y, uint16_t color);
        void forget_texts(int x, int y, int w, int h);

        int _w = 0;
        int _h = 0;
        std::vector<uint16_t> _pixels;
        std::vector<Text> _texts;

    private:
        const Font* _font = &fonts::Font0;
        int _text_size = 1;
        int _cursor_x = 0;
        int _cursor_y = 0;
        friend class LGFX_Sprite;
    };

    struct Bus_SPI
    {
        struct config_t { int spi_host, spi_mode; uint32_t freq_write, freq_read; int pin_sclk, pin_mosi, pin_miso, pin_dc; };
        config_t config() const { return {}; }
        void config(const config_t&) {}
    };
    struct Touch_XPT2046
    {
        struct config_t { int spi_host; uint32_t freq; int pin_sclk, pin_mosi, pin_miso, pin_cs, pin_int, x_min, x_max, y_min, y_max; bool bus_shared; };
        config_t config() const { return {}; }
        void config(const config_t&) {}
    };
    struct Panel_ST7796
    {
        struct config_t
        {
            int pin_cs, pin_rst, pin_busy, memory_width, memory_height, panel_width, panel_height, offset_x, offset_y, offset_rotation;
            bool readable, invert, rgb_order, dlen_16bit, bus_shared;
        };
        config_t config() const { return {}; }
        void config(const config_t&) {}
        void setBus(Bus_SPI*) {}
        void setTouch(Touch_XPT2046*) {}
    };

    /**
     * @brief The display. What it shows is on sim.screen as well.
     */
    class LGFX_Device : public Canvas
    {
    public:
        void setPanel(Panel_ST7796*) {}
        bool init();
        void setRotation(int) {}
        void fillScreen(uint16_t color) { fillRect(0, 0, _w, _h, color); }
        bool getTouch(uint16_t* x, uint16_t* y);
        bool isReadable() const { return true; }
        void readRect(int x, int y, int w, int h, uint16_t* pixels);
        void writeCommand(uint8_t) {}
        uint8_t readData8(int) { return 0; }
    };

    class LGFX_Sprite : public Canvas
    {
    public:
        explicit LGFX_Sprite(LGFX_Device* parent) : _parent(parent) {}
        LGFX_Sprite(const LGFX_Sprite&) = delete;
        ~LGFX_Sprite() { deleteSprite(); }
        void setColorDepth(int) {}
        void* createSprite(int w, int h);       // fails if no block of the simulated heap is large enough
        void deleteSprite();
        void* getBuffer() { return _pixels.empty() ? nullptr : _pixels.data(); }
        void fillSprite(uint16_t color) { fillRect(0, 0, _w, _h, color); }
        void pushSprite(int x, int y, uint32_t transparent = OPAQUE_IMAGE);
        void waitDMA() {}

    private:
        LGFX_Device* _parent;
        size_t* _heap_block = nullptr;          // where its memory comes from
    };

    namespace spi
    {
        inline void beginTransaction(int, uint32_t, int) {}
        inline void endTransaction(int) {}
        inline void writeBytes(int, const uint8_t*, size_t) {}
    }
    inline void gpio_lo(int) {}
    inline void gpio_hi(int) {}
}
using lgfx::LGFX_Device;
using lgfx::LGFX_Sprite;
namespace fonts = lgfx::fonts;

static constexpr uint16_t TFT_BLACK = 0x0000;
static constexpr uint16_t TFT_WHITE = 0xFFFF;
static constexpr uint16_t TFT_RED = 0xF800;
static constexpr uint16_t TFT_GREEN = 0x07E0;
static constexpr uint16_t TFT_CYAN = 0x07FF;
static constexpr uint16_t TFT_ORANGE = 0xFDA0;
static constexpr uint16_t TFT_PLUM = 0xDD1B;
