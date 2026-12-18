#ifndef SH1106_H
#define SH1106_H

#include "OledMono.h"
#if defined(ECB_HAS_DISPLAY)

// OLED SH1106 (typiquement 1.3" 128x64) en I2C.
// Differences with the SSD1306: 132-column RAM (the 128 px panel is shifted by 2 columns) and page addressing only.
class SH1106Display : public OledMono {
public:
    SH1106Display(int8_t sda, int8_t scl, uint8_t addr = 0x3C,
                  uint16_t width = 128, uint16_t height = 64,
                  uint8_t colOffset = 2)
        : OledMono(sda, scl, addr, width, height), _colOffset(colOffset) {}

    bool init() override;
    void display() override;

private:
    uint8_t _colOffset;
};

#endif // ECB_HAS_DISPLAY
#endif // SH1106_H
