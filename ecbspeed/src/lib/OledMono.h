#ifndef OLED_MONO_H
#define OLED_MONO_H

#include "ecb_platform.h"
#if defined(ECB_HAS_DISPLAY)

#include "driver_lcd.h"
#include <Wire.h>

// Common base of I2C monochrome OLEDs (SSD1306, SH1106): 1-bit framebuffer, I2C transport, and FULL support of the
// DriverLCD primitives (fillRect, drawHLine, text, drawBmp...) via setAddrWindow / pushColor / pushBuffer writing to the
// framebuffer. Subclasses only define init() and display().
class OledMono : public DriverLCD {
public:
    OledMono(int8_t sda, int8_t scl, uint8_t addr, uint16_t width, uint16_t height);
    ~OledMono() override;

    void setRotation(uint8_t m) override;   // 0 normal, 2 = 180 degres
    void setLight(uint8_t percent) override; // contraste 0..100 %

    void drawPixel(int16_t x, int16_t y, uint16_t color) override;
    void fillScreen(uint16_t color) override;

    void flush() override { display(); }
    virtual void display() = 0;              // sends the framebuffer

protected:
    void setAddrWindow(int16_t x0, int16_t y0, int16_t x1, int16_t y1) override;
    void pushColor(uint16_t color, uint32_t count) override;
    void pushBuffer(const uint8_t* buf, size_t len) override;

    // Initializes the I2C bus and checks that the display answers (ACK).
    bool beginBus();
    void sendCommand(uint8_t cmd);
    void sendData(const uint8_t* data, size_t len);

    int8_t   _sda, _scl;
    uint8_t  _addr;
    TwoWire* _wire;
    uint8_t* _buffer;
    size_t   _bufferSize;

private:
    inline void putPixel(int16_t x, int16_t y, bool on);

    // Current window (setAddrWindow) and fill cursor
    int16_t _wx0 = 0, _wy0 = 0, _wx1 = 0, _wy1 = 0, _cx = 0, _cy = 0;
    inline void advanceCursor();
};

#endif // ECB_HAS_DISPLAY
#endif // OLED_MONO_H
