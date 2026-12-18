#ifndef SH1106_H
#define SH1106_H

#include "driver_lcd.h"
#include <Wire.h>

class SH1106Display : public DriverLCD {
public:
    SH1106Display(int8_t sda, int8_t scl, uint8_t addr = 0x3C,
                  uint16_t width = 128, uint16_t height = 64);
    ~SH1106Display() override;

    void init() override;
    void setRotation(uint8_t m) override;
    void setLight(uint8_t percent) override;
    void drawPixel(int16_t x, int16_t y, uint16_t color) override;
    void fillScreen(uint16_t color) override;

    void display();

protected:
    void setAddrWindow(int16_t x0, int16_t y0, int16_t x1, int16_t y1) override {}
    void pushColor(uint16_t color, uint32_t count) override {}
    void pushBuffer(const uint8_t* buf, size_t len) override {}

private:
    int8_t _sda, _scl;
    uint8_t _addr;
    uint8_t* _buffer;
    size_t _bufferSize;

    void sendCommand(uint8_t cmd);
};

#endif