#include "driver_lcd.h"
#include <cstring>

void DriverLCD::drawPixel(int16_t x, int16_t y, uint16_t color) {
    if (isOffGrid(x, y, x, y)) return;
    setAddrWindow(x, y, x, y);
    pushColor(color, 1);
}

void DriverLCD::drawHLine(int16_t x, int16_t y, int16_t w, uint16_t color) {
    if (w <= 0 || isOffGrid(x, y, x + w - 1, y)) return;
    setAddrWindow(x, y, x + w - 1, y);
    pushColor(color, w);
}

void DriverLCD::drawVLine(int16_t x, int16_t y, int16_t h, uint16_t color) {
    if (h <= 0 || isOffGrid(x, y, x, y + h - 1)) return;
    setAddrWindow(x, y, x, y + h - 1);
    pushColor(color, h);
}

void DriverLCD::drawLine(int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint16_t color) {
    if (y1 == y2) {
        if (x1 > x2) std::swap(x1, x2);
        drawHLine(x1, y1, x2 - x1 + 1, color);
        return;
    }
    if (x1 == x2) {
        if (y1 > y2) std::swap(y1, y2);
        drawVLine(x1, y1, y2 - y1 + 1, color);
        return;
    }
    if (isOffGrid(std::min(x1, x2), std::min(y1, y2), std::max(x1, x2), std::max(y1, y2))) return;

    int16_t dx = x2 - x1, dy = y2 - y1;
    bool is_steep = abs(dy) > abs(dx);
    if (is_steep) { std::swap(x1, y1); std::swap(x2, y2); }
    if (x1 > x2)  { std::swap(x1, x2); std::swap(y1, y2); }
    dx = x2 - x1; dy = y2 - y1;
    int16_t error = dx >> 1;
    int8_t ystep = (y1 < y2) ? 1 : -1;
    int16_t y = y1;
    for (int16_t x = x1; x <= x2; x++) {
        if (!is_steep) drawPixel(x, y, color);
        else           drawPixel(y, x, color);
        error -= abs(dy);
        if (error < 0) { y += ystep; error += dx; }
    }
}

void DriverLCD::drawRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) {
    int16_t x2 = x + w - 1, y2 = y + h - 1;
    drawHLine(x, y, w, color);
    drawHLine(x, y2, w, color);
    drawVLine(x, y, h, color);
    drawVLine(x2, y, h, color);
}

void DriverLCD::fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) {
    if (w <= 0 || h <= 0 || isOffGrid(x, y, x + w - 1, y + h - 1)) return;
    setAddrWindow(x, y, x + w - 1, y + h - 1);
    pushColor(color, (uint32_t)w * (uint32_t)h);
}

void DriverLCD::drawTriangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint16_t color) {
    drawLine(x0, y0, x1, y1, color);
    drawLine(x1, y1, x2, y2, color);
    drawLine(x2, y2, x0, y0, color);
}

void DriverLCD::fillTriangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint16_t color) {
    int16_t a, b, y, last;

    if (y0 > y1) { std::swap(y0, y1); std::swap(x0, x1); }
    if (y1 > y2) { std::swap(y2, y1); std::swap(x2, x1); }
    if (y0 > y1) { std::swap(y0, y1); std::swap(x0, x1); }

    if (y0 == y2) {
        a = b = x0;
        if (x1 < a)      a = x1;
        else if (x1 > b) b = x1;
        if (x2 < a)      a = x2;
        else if (x2 > b) b = x2;
        drawHLine(a, y0, b - a + 1, color);
        return;
    }

    int32_t dx01 = x1 - x0, dy01 = y1 - y0;
    int32_t dx02 = x2 - x0, dy02 = y2 - y0;
    int32_t dx12 = x2 - x1, dy12 = y2 - y1;
    int32_t sa   = 0,       sb   = 0;

    last = (y1 == y2) ? y1 : y1 - 1;

    for (y = y0; y <= last; y++) {
        a = x0 + sa / dy01;
        b = x0 + sb / dy02;
        sa += dx01;
        sb += dx02;
        if (a > b) std::swap(a, b);
        drawHLine(a, y, b - a + 1, color);
    }

    sa = (int32_t)dx12 * (y - y1);
    sb = (int32_t)dx02 * (y - y0);
    for (; y <= y2; y++) {
        a = x1 + sa / dy12;
        b = x0 + sb / dy02;
        sa += dx12;
        sb += dx02;
        if (a > b) std::swap(a, b);
        drawHLine(a, y, b - a + 1, color);
    }
}

void DriverLCD::drawCircle(int16_t x0, int16_t y0, int16_t r, uint16_t color) {
    int16_t f = 1 - r, ddx = 1, ddy = -r - r, x = 0, y = r;
    drawPixel(x0, y0 + r, color);
    drawPixel(x0, y0 - r, color);
    drawPixel(x0 + r, y0, color);
    drawPixel(x0 - r, y0, color);
    while (x < y) {
        if (f >= 0) { y--; ddy += 2; f += ddy; }
        x++; ddx += 2; f += ddx;
        drawPixel(x0 + x, y0 + y, color); drawPixel(x0 - x, y0 + y, color);
        drawPixel(x0 + x, y0 - y, color); drawPixel(x0 - x, y0 - y, color);
        drawPixel(x0 + y, y0 + x, color); drawPixel(x0 - y, y0 + x, color);
        drawPixel(x0 + y, y0 - x, color); drawPixel(x0 - y, y0 - x, color);
    }
}

void DriverLCD::fillCircle(int16_t x0, int16_t y0, int16_t r, uint16_t color) {
    int16_t f = 1 - r, ddx = 1, ddy = -r - r, x = 0, y = r;
    drawVLine(x0, y0 - r, 2 * r + 1, color);
    while (x < y) {
        if (f >= 0) { y--; ddy += 2; f += ddy; }
        x++; ddx += 2; f += ddx;
        drawVLine(x0 + x, y0 - y, 2 * y + 1, color);
        drawVLine(x0 - x, y0 - y, 2 * y + 1, color);
        drawVLine(x0 - y, y0 - x, 2 * x + 1, color);
        drawVLine(x0 + y, y0 - x, 2 * x + 1, color);
    }
}

void DriverLCD::drawRoundRect(int16_t x, int16_t y, int16_t w, int16_t h, int16_t r, uint16_t color) {
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    drawHLine(x + r, y, w - 2 * r, color);
    drawHLine(x + r, y + h - 1, w - 2 * r, color);
    drawVLine(x, y + r, h - 2 * r, color);
    drawVLine(x + w - 1, y + r, h - 2 * r, color);
    for (int16_t a = 0; a <= r; a++) {
        int16_t b = (int16_t)round(sqrt((double)r * r - (double)a * a));
        drawPixel(x + r - a,         y + r - b,         color);
        drawPixel(x + w - r - 1 + a, y + r - b,         color);
        drawPixel(x + r - a,         y + h - r - 1 + b, color);
        drawPixel(x + w - r - 1 + a, y + h - r - 1 + b, color);
    }
}

void DriverLCD::fillRoundRect(int16_t x, int16_t y, int16_t w, int16_t h, int16_t r, uint16_t color) {
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    fillRect(x + r, y, w - 2 * r, h, color);
    fillRect(x, y + r, r, h - 2 * r, color);
    fillRect(x + w - r, y + r, r, h - 2 * r, color);
    for (int16_t a = 0; a <= r; a++) {
        int16_t b = (int16_t)round(sqrt((double)r * r - (double)a * a));
        drawVLine(x + r - a,         y + r - b, b, color);
        drawVLine(x + w - r - 1 + a, y + r - b, b, color);
        drawVLine(x + r - a,         y + h - r, b, color);
        drawVLine(x + w - r - 1 + a, y + h - r, b, color);
    }
}

void DriverLCD::drawString(const char* text, int16_t x, int16_t y) {
    if (!_font || !text) return;
    uint8_t gh = _font->glyphHeight;
    uint8_t bytesPerCol = (gh + 7) / 8; // multi-byte
    int16_t cx = x;

    for (const char* p = text; *p; p++) {
        uint8_t gw = 0;
        const uint8_t* g = findGlyph(*_font, *p, gw);

        if (g) {
            for (uint8_t col = 0; col < gw; col++) {
                uint32_t colBits = 0;
                for (uint8_t b = 0; b < bytesPerCol; b++) {
                    colBits |= ((uint32_t)g[col * bytesPerCol + b]) << (b * 8);
                }

                for (uint8_t row = 0; row < gh; row++) {
                    // Determines the color: text or background
                    uint16_t color = (colBits & (1UL << row)) ? _fg : _bg;

                    if (_fontSize == 1) {
                        drawPixel(cx + col, y + row, color);
                    } else {
                        fillRect(cx + col * _fontSize, y + row * _fontSize, _fontSize, _fontSize, color);
                    }
                }
            }

            // Draws the separator space (1 logical pixel) in the background color
            if (_fontSize == 1) {
                for (uint8_t row = 0; row < gh; row++) {
                    drawPixel(cx + gw, y + row, _bg);
                }
            } else {
                fillRect(cx + gw * _fontSize, y, _fontSize, gh * _fontSize, _bg);
            }
        }
        
        cx += (gw * _fontSize) + _fontSize; // Espacement
    }
}

uint16_t DriverLCD::getTextWidth(const char* text) const {
    if (!_font || !text) return 0;
    uint16_t totalWidth = 0;

    for (const char* p = text; *p; p++) {
        uint8_t gw = 0;
        findGlyph(*_font, *p, gw);
        totalWidth += (gw * _fontSize) + _fontSize;
    }
    return totalWidth > 0 ? totalWidth - _fontSize : 0;
}

uint16_t DriverLCD::getTextHeight(void) const {
    if (!_font) return 0;
    return (uint16_t)(_font->glyphHeight * _fontSize);
}

static uint16_t rd16(fs::File* f) { uint8_t b0=f->read(), b1=f->read(); return b0 | (b1<<8); }
static uint32_t rd32(fs::File* f) { uint8_t b[4]; f->read(b,4); return (uint32_t)b[0]|((uint32_t)b[1]<<8)|((uint32_t)b[2]<<16)|((uint32_t)b[3]<<24); }

bool DriverLCD::drawBmp(fs::File* f, int16_t x, int16_t y) {
    if (!f || !*f) return false;
    f->seek(0);
    if (rd16(f) != 0x4D42) return false;
    rd32(f);
    rd32(f);
    uint32_t dataOffset = rd32(f);
    rd32(f);
    int32_t bw = (int32_t)rd32(f);
    int32_t bh = (int32_t)rd32(f);
    rd16(f);
    uint16_t bpp = rd16(f);
    uint32_t compression = rd32(f);
    if (bpp != 24 || compression != 0) return false;

    bool flip = bh > 0;
    int32_t height = flip ? bh : -bh;
    uint32_t rowSize = ((bw * 3 + 3) & ~3);

    uint8_t rowBuf[512 * 3];
    uint16_t out[512];
    if (bw > 512) return false;

    for (int32_t row = 0; row < height; row++) {
        int32_t srcRow = flip ? (height - 1 - row) : row;
        f->seek(dataOffset + (uint32_t)srcRow * rowSize);
        f->read(rowBuf, bw * 3);
        for (int32_t col = 0; col < bw; col++) {
            uint8_t b = rowBuf[col * 3 + 0];
            uint8_t g = rowBuf[col * 3 + 1];
            uint8_t r = rowBuf[col * 3 + 2];
            uint16_t c = color565(r, g, b);
            out[col] = (c >> 8) | (c << 8);
        }
        int16_t py = y + row;
        if (py < 0 || py >= (int16_t)_height) continue;
        int16_t x0 = x, x1 = x + bw - 1;
        if (x0 < 0 || x1 >= (int16_t)_width) continue;
        setAddrWindow(x0, py, x1, py);
        pushBuffer((uint8_t*)out, bw * 2);
    }
    return true;
}