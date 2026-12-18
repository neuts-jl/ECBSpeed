#ifndef DRIVER_LCD_H
#define DRIVER_LCD_H

#include <Arduino.h>
#include <SPI.h>
#include <FS.h>
#include <cmath>
#include <algorithm>
#include <utility>

#include "font.h"
#include "font/font3x5.h"

// Raw BGR565 color utility (no byte-swap)
static inline uint16_t color565(uint8_t r, uint8_t g, uint8_t b) {
    uint16_t r5 = (r * 31) / 255;
    uint16_t g6 = (g * 63) / 255;
    uint16_t b5 = (b * 31) / 255;
    return (b5 << 11) | (g6 << 5) | r5;
}

class DriverLCD {
public:
    DriverLCD(uint16_t width, uint16_t height)
        : _width(width), _height(height), _font(&Font3x5) {}
    virtual ~DriverLCD() {}

    // false if pins/bus invalid or device absent
    virtual bool init() = 0;
    virtual void setRotation(uint8_t m) = 0;
    virtual void setLight(uint8_t percent) = 0;
    // Framebuffer displays (OLED): sends the buffer to the screen. No-op otherwise.
    virtual void flush() {}

    virtual void drawPixel(int16_t x, int16_t y, uint16_t color);
    virtual void drawHLine(int16_t x, int16_t y, int16_t w, uint16_t color);
    virtual void drawVLine(int16_t x, int16_t y, int16_t h, uint16_t color);
    virtual void drawLine(int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint16_t color);
    virtual void drawRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color);
    virtual void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color);
    virtual void drawRoundRect(int16_t x, int16_t y, int16_t w, int16_t h, int16_t r, uint16_t color);
    virtual void fillRoundRect(int16_t x, int16_t y, int16_t w, int16_t h, int16_t r, uint16_t color);
    virtual void drawTriangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint16_t color);
    virtual void fillTriangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint16_t color);
    virtual void drawCircle(int16_t x0, int16_t y0, int16_t r, uint16_t color);
    virtual void fillCircle(int16_t x0, int16_t y0, int16_t r, uint16_t color);

    virtual void setTextColor(uint16_t fg, uint16_t bg = 0x0000) { _fg = fg; _bg = bg; }
    virtual void drawString(const char* text, int16_t x, int16_t y);
    virtual void fillScreen(uint16_t color) { fillRect(0, 0, _width, _height, color); }
    virtual void setOffset(int16_t x_offset, int16_t y_offset) { _x_offset = x_offset; _y_offset = y_offset; }

    virtual void setFont(const Font* font) { if (font) _font = font; }
    virtual const Font* getFont() const { return _font; }
    virtual void setFontSize(uint8_t size) { _fontSize = (size > 0) ? size : 1; }
    virtual uint8_t getFontSize() const { return _fontSize; }
    virtual uint16_t getTextWidth(const char* text) const;
    virtual uint16_t getTextHeight(void) const;

    virtual bool drawBmp(fs::File* f, int16_t x, int16_t y);
    virtual bool drawPng(fs::File* f, int16_t x, int16_t y) { (void)f; (void)x; (void)y; return false; }
    virtual bool drawJpg(fs::File* f, int16_t x, int16_t y) { (void)f; (void)x; (void)y; return false; }

    uint16_t width() const { return _width; }
    uint16_t height() const { return _height; }

protected:
    uint16_t _width, _height;
    uint16_t _fg = 0xFFFF, _bg = 0x0000;
    int16_t  _x_offset = 0, _y_offset = 0;
    const Font* _font;
    uint8_t  _fontSize = 1;

    virtual void setAddrWindow(int16_t x0, int16_t y0, int16_t x1, int16_t y1) = 0;
    virtual void pushColor(uint16_t color, uint32_t count) = 0;
    virtual void pushBuffer(const uint8_t* buf, size_t len) = 0;

    bool isOffGrid(int16_t xmin, int16_t ymin, int16_t xmax, int16_t ymax) {
        return (xmin < 0 || ymin < 0 || xmax >= (int16_t)_width || ymax >= (int16_t)_height);
    }
};

#endif // DRIVER_LCD_H