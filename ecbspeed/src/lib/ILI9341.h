#ifndef ILI9341_H
#define ILI9341_H

#include "ecb_platform.h"
#if defined(ECB_HAS_DISPLAY)

#include "driver_lcd.h"

namespace ILI9341_CMD {
    static const uint8_t SWRESET   = 0x01;
    static const uint8_t SLPOUT    = 0x11;
    static const uint8_t DISPLAY_OFF = 0x28;
    static const uint8_t DISPLAY_ON  = 0x29;
    static const uint8_t SET_COLUMN  = 0x2A;
    static const uint8_t SET_PAGE    = 0x2B;
    static const uint8_t WRITE_RAM   = 0x2C;
    static const uint8_t MADCTL      = 0x36;
    static const uint8_t PIXFMT      = 0x3A;
    static const uint8_t FRMCTR1     = 0xB1;
    static const uint8_t DFUNCTR     = 0xB6;
    static const uint8_t PWCTR1      = 0xC0;
    static const uint8_t PWCTR2      = 0xC1;
    static const uint8_t PWCTRA      = 0xCB;
    static const uint8_t PWCTRB      = 0xCF;
    static const uint8_t VMCTR1      = 0xC5;
    static const uint8_t VMCTR2      = 0xC7;
    static const uint8_t GMCTRP1     = 0xE0;
    static const uint8_t GMCTRN1     = 0xE1;
    static const uint8_t DTCA        = 0xE8;
    static const uint8_t DTCB        = 0xEA;
    static const uint8_t POSC        = 0xED;
    static const uint8_t ENABLE3G    = 0xF2;
    static const uint8_t GAMMASET    = 0x26;
    static const uint8_t PUMPRC      = 0xF7;
}

class ILI9341Display : public DriverLCD {
public:
    ILI9341Display(int8_t pin_mosi, int8_t pin_miso, int8_t pin_sclk,
                   int8_t pin_cs,   int8_t pin_dc,   int8_t pin_rst,
                   int8_t pin_bl,
                   uint16_t width = 320, uint16_t height = 240);
    ~ILI9341Display() override;

    bool init() override;
    void setRotation(uint8_t m) override;
    void setLight(uint8_t percent) override;

protected:
    void setAddrWindow(int16_t x0, int16_t y0, int16_t x1, int16_t y1) override;
    void pushColor(uint16_t color, uint32_t count) override;
    void pushBuffer(const uint8_t* buf, size_t len) override;

private:
    int8_t _mosi, _miso, _sclk, _cs, _dc, _rst, _bl;
    EcbSPIClass* _spi = nullptr;   // ESP32: created in the constructor; RP2: SPI or SPI1 chosen in init()
    bool _ownSpi = false;
    SPISettings _spiSettings;      // used on RP2 (transactions)
    uint8_t _madctl = 0x48;

    void writeCommand(uint8_t cmd);
    void writeCommand(uint8_t cmd, const uint8_t* args, size_t n);
    void writeData(const uint8_t* data, size_t len);
    void spiWrite(const uint8_t* data, size_t len);
    void reset();
};

#endif // ECB_HAS_DISPLAY
#endif // ILI9341_H
