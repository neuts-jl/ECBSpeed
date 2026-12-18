#ifndef SSD1306_H
#define SSD1306_H

#include "OledMono.h"
#if defined(ECB_HAS_DISPLAY)

// SSD1306 128x32 / 128x64 OLED over I2C (ESP32 and RP2040/RP2350)
class SSD1306Display : public OledMono {
public:
    SSD1306Display(int8_t sda, int8_t scl, uint8_t addr = 0x3C,
                   uint16_t width = 128, uint16_t height = 32)
        : OledMono(sda, scl, addr, width, height) {}

    bool init() override;
    void display() override;
};

#endif // ECB_HAS_DISPLAY
#endif // SSD1306_H
