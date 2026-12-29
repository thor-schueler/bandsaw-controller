// Copyright (c) Thor Schueler. All rights reserved.
// SPDX-License-Identifier: MIT

#include <LovyanGFX.hpp>
#include "support/simulator.h"

namespace lgfx
{
    void Canvas::resize(int w, int h)
    {
        _w = w;
        _h = h;
        _pixels.assign(static_cast<size_t>(w) * h, 0);
        _texts.clear();
    }

    void Canvas::set(int x, int y, uint16_t color)
    {
        if(x >= 0 && x < _w && y >= 0 && y < _h) _pixels[static_cast<size_t>(y) * _w + x] = color;
    }

    /**
     * @brief Forgets the text whose center is in the area
     */
    void Canvas::forget_texts(int x, int y, int w, int h)
    {
        std::erase_if(_texts, [=](const Text& t)
        {
            const int cx = t.x + t.w / 2;
            const int cy = t.y + t.h / 2;
            return cx >= x && cx < x + w && cy >= y && cy < y + h;
        });
    }

    void Canvas::printf(const char* format, ...)
    {
        char text[128];
        va_list args;
        va_start(args, format);
        vsnprintf(text, sizeof(text), format, args);
        va_end(args);
        drawString(text, _cursor_x, _cursor_y);
        _cursor_x += textWidth(text);
    }

    void Canvas::drawString(const String& text, int x, int y)
    {
        const int w = textWidth(text);
        const int h = fontHeight();
        forget_texts(x, y, w, h);
        if(x < _w && y < _h) _texts.push_back({text.c_str(), x, y, w, h});
    }

    void Canvas::pushImage(int x, int y, int w, int h, const rgb565_t* image, uint32_t transparent)
    {
        forget_texts(x, y, w, h);
        for(int row = 0; row < h; row++)
        {
            for(int column = 0; column < w; column++)
            {
                const uint16_t color = image[row * w + column].raw;
                if(color != transparent) set(x + column, y + row, color);
            }
        }
    }

    void Canvas::fillRect(int x, int y, int w, int h, uint16_t color)
    {
        forget_texts(x, y, w, h);
        const int left = std::max(x, 0), right = std::min(x + w, _w);
        for(int row = std::max(y, 0); row < std::min(y + h, _h); row++)
        {
            if(left < right) std::fill_n(&_pixels[static_cast<size_t>(row) * _w + left], right - left, color);
        }
    }

    void Canvas::drawFastHLine(int x, int y, int w, uint16_t color) { for(int i = 0; i < w; i++) set(x + i, y, color); }
    void Canvas::drawFastVLine(int x, int y, int h, uint16_t color) { for(int i = 0; i < h; i++) set(x, y + i, color); }

    void Canvas::drawRect(int x, int y, int w, int h, uint16_t color)
    {
        drawFastHLine(x, y, w, color);
        drawFastHLine(x, y + h - 1, w, color);
        drawFastVLine(x, y, h, color);
        drawFastVLine(x + w - 1, y, h, color);
    }

    void Canvas::drawLine(int x1, int y1, int x2, int y2, uint16_t color)
    {
        const int steps = std::max({std::abs(x2 - x1), std::abs(y2 - y1), 1});
        for(int i = 0; i <= steps; i++) set(x1 + (x2 - x1) * i / steps, y1 + (y2 - y1) * i / steps, color);
    }

    void Canvas::drawCircle(int x, int y, int r, uint16_t color)
    {
        for(int degrees = 0; degrees < 360; degrees++)
        {
            set(x + static_cast<int>(std::lround(r * std::cos(degrees * DEG_TO_RAD))), y + static_cast<int>(std::lround(r * std::sin(degrees * DEG_TO_RAD))), color);
        }
    }

    void Canvas::fillCircle(int x, int y, int r, uint16_t color)
    {
        for(int dy = -r; dy <= r; dy++) for(int dx = -r; dx <= r; dx++) if(dx * dx + dy * dy <= r * r) set(x + dx, y + dy, color);
    }

    void Canvas::fillTriangle(int x1, int y1, int x2, int y2, int x3, int y3, uint16_t color)
    {
        // only used for a small one, so many lines from one corner to the opposite side are good enough
        const int steps = 2 * std::max({std::abs(x3 - x2), std::abs(y3 - y2), 1});
        for(int i = 0; i <= steps; i++) drawLine(x1, y1, x2 + (x3 - x2) * i / steps, y2 + (y3 - y2) * i / steps, color);
    }

    bool LGFX_Device::init()
    {
        resize(Simulator::SCREEN_W, Simulator::SCREEN_H);
        sim.screen = this;
        sim.screen_starts++;
        return true;
    }

    bool LGFX_Device::getTouch(uint16_t* x, uint16_t* y)
    {
        if(!sim.is_touched) return false;
        *x = sim.touch_x;
        *y = sim.touch_y;
        return true;
    }

    void LGFX_Device::readRect(int x, int y, int w, int h, uint16_t* pixels)
    {
        for(int row = 0; row < h; row++) for(int column = 0; column < w; column++) *pixels++ = pixel(x + column, y + row);
    }

    void* LGFX_Sprite::createSprite(int w, int h)
    {
        deleteSprite();
        const size_t bytes = static_cast<size_t>(w) * h * 2;
        for(size_t& block : sim.free_heap_blocks)
        {
            if(block < bytes) continue;
            block -= bytes;
            _heap_block = &block;
            resize(w, h);
            return getBuffer();
        }
        return nullptr;
    }

    void LGFX_Sprite::deleteSprite()
    {
        if(_heap_block != nullptr) *_heap_block += _pixels.size() * 2;
        _heap_block = nullptr;
        resize(0, 0);
    }

    void LGFX_Sprite::pushSprite(int x, int y, uint32_t transparent)
    {
        // code takes no time in the simulation, so nothing else can draw while this one does
        _parent->pushImage(x, y, _w, _h, reinterpret_cast<const rgb565_t*>(_pixels.data()), transparent);
        for(const Text& t : _texts) if(x + t.x < _parent->_w) _parent->_texts.push_back({t.text, x + t.x, y + t.y, t.w, t.h});
    }
}
