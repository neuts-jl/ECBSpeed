#include "xpt2046.h"

#define CMD_X 0xD0 // 0b11010000 (X position, 12-bit, differential mode)
#define CMD_Y 0x90 // 0b10010000 (Y position, 12-bit, differential mode)

XPT2046::XPT2046(EcbSPIClass& spi, int8_t cs, int8_t irq)
    : _spi(spi), _cs(cs), _irq(irq) {}

void XPT2046::begin(uint16_t width, uint16_t height) {
    _width = width;
    _height = height;
    pinMode(_cs, OUTPUT);
    digitalWrite(_cs, HIGH);
    if (_irq >= 0) {
        pinMode(_irq, INPUT_PULLUP);
    }
}

void XPT2046::setCalib(uint16_t xmin, uint16_t xmax, uint16_t ymin, uint16_t ymax) {
    _xmin = xmin; _xmax = xmax;
    _ymin = ymin; _ymax = ymax;
}

void XPT2046::setRotation(uint8_t rotation) {
    _rotation = rotation & 3;
}

void XPT2046::setOrientation(bool swap_xy, bool inv_x, bool inv_y) {
    _swap_xy = swap_xy;
    _inv_x = inv_x;
    _inv_y = inv_y;
}

uint16_t XPT2046::readADC(uint8_t cmd) {
    // XPT2046 max frequency: 2.5 MHz
    _spi.beginTransaction(SPISettings(2000000, MSBFIRST, SPI_MODE0));
    digitalWrite(_cs, LOW);

    _spi.transfer(cmd);
    uint8_t h = _spi.transfer(0x00);
    uint8_t l = _spi.transfer(0x00);

    digitalWrite(_cs, HIGH);
    _spi.endTransaction();

    return ((uint16_t)h << 5) | (l >> 3); // 12-bit alignment
}

bool XPT2046::getTouch(uint16_t& outX, uint16_t& outY) {
    uint16_t rawX, rawY;
    if (!getRaw(rawX, rawY)) return false;

    if (rawX < _xmin || rawX > _xmax || rawY < _ymin || rawY > _ymax) {
        return false;
    }

    // Normalization from the calibration. If the panel's raw axes are swapped relative to the screen (swap_xy), the roles
    // of the raw measurements AND the scaling dimensions are swapped here, to land directly in the right frame.
    int32_t nx, ny;
    if (!_swap_xy) {
        nx = (int32_t)(rawX - _xmin) * _width  / (_xmax - _xmin);
        ny = (int32_t)(rawY - _ymin) * _height / (_ymax - _ymin);
    } else {
        nx = (int32_t)(rawY - _ymin) * _width  / (_ymax - _ymin);
        ny = (int32_t)(rawX - _xmin) * _height / (_xmax - _xmin);
    }

    if (nx < 0) nx = 0; if (nx >= (int32_t)_width)  nx = _width - 1;
    if (ny < 0) ny = 0; if (ny >= (int32_t)_height) ny = _height - 1;

    if (_inv_x) nx = (_width  - 1) - nx;
    if (_inv_y) ny = (_height - 1) - ny;

    // Ajustement de l'orientation (rotation d'affichage)
    switch (_rotation) {
        case 0: outX = nx; outY = ny; break;
        case 1: outX = ny; outY = _width - 1 - nx; break;
        case 2: outX = _width - 1 - nx; outY = _height - 1 - ny; break;
        case 3: outX = _height - 1 - ny; outY = nx; break;
    }

    return true;
}

// Local helper (not a class method, so the .h is untouched): median of 3 samples. The XPT2046 is a resistive ADC very
// sensitive to electrical noise (PWM backlight, supply shared with the display...): an isolated sample can be far off.
// The median removes that spike, unlike an average which stays polluted by the outlier.
static uint16_t medianOf3(uint16_t a, uint16_t b, uint16_t c) {
    if (a > b) { uint16_t t = a; a = b; b = t; }
    if (b > c) { uint16_t t = b; b = c; c = t; }
    if (a > b) { uint16_t t = a; a = b; b = t; }
    return b;
}

bool XPT2046::getRaw(uint16_t& rawX, uint16_t& rawY) {
    // Check via the IRQ pin if defined
    if (_irq >= 0 && digitalRead(_irq) == HIGH) {
        return false;
    }

    // 3 samples per axis, median to filter parasitic spikes.
    uint16_t x1 = readADC(CMD_X);
    uint16_t y1 = readADC(CMD_Y);
    uint16_t x2 = readADC(CMD_X);
    uint16_t y2 = readADC(CMD_Y);
    uint16_t x3 = readADC(CMD_X);
    uint16_t y3 = readADC(CMD_Y);

    // The finger may have lifted while sampling (6 SPI transfers are not instant): the last readings are then invalid
    // (often near 0 or 4095). Re-check the IRQ and reject the point rather than return garbage.
    if (_irq >= 0 && digitalRead(_irq) == HIGH) {
        return false;
    }

    rawX = medianOf3(x1, x2, x3);
    rawY = medianOf3(y1, y2, y3);
    return true;
}
