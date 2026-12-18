#ifndef XPT2046_H
#define XPT2046_H

#include <Arduino.h>
#include <SPI.h>
#include "ecb_platform.h"

class XPT2046 {
public:
    XPT2046(EcbSPIClass& spi, int8_t cs, int8_t irq = -1);

    void begin(uint16_t width = 320, uint16_t height = 240);
    void setCalib(uint16_t xmin, uint16_t xmax, uint16_t ymin, uint16_t ymax);
    void setRotation(uint8_t rotation);

    // Raw panel orientation relative to the screen.
    // swap_xy: the controller's raw X/Y axes are swapped relative to the screen's (common, depending on mounting).
    // inv_x/inv_y: invert an axis after the possible swap.
    void setOrientation(bool swap_xy, bool inv_x = false, bool inv_y = false);

    bool getTouch(uint16_t& x, uint16_t& y);

    // Raw read (before calibration/orientation): handy for a calibration script. Only filters on contact (IRQ),
    // not on xmin/xmax/ymin/ymax (which do not exist yet during a calibration).
    bool getRaw(uint16_t& rawX, uint16_t& rawY);

private:
    EcbSPIClass& _spi;
    int8_t _cs;
    int8_t _irq;
    uint16_t _width = 320, _height = 240;
    uint16_t _xmin = 300, _xmax = 3900, _ymin = 200, _ymax = 3700;
    uint8_t _rotation = 0;
    bool _swap_xy = false;
    bool _inv_x = false;
    bool _inv_y = false;

    uint16_t readADC(uint8_t cmd);
};

#endif // XPT2046_H
