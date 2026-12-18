#include "OledMono.h"
#if defined(ECB_HAS_DISPLAY)

#include <new>
#include <cstring>

// Luminance threshold (0..255) above which a color pixel (BMP image) is lit on the OLED.
static const int OLED_LUMA_THRESHOLD = 110;

OledMono::OledMono(int8_t sda, int8_t scl, uint8_t addr, uint16_t width, uint16_t height)
    : DriverLCD(width, height), _sda(sda), _scl(scl), _addr(addr),
      _wire(nullptr), _buffer(nullptr), _bufferSize(0)
{
    _bufferSize = ((size_t)width * height) / 8;
    _buffer = new (std::nothrow) uint8_t[_bufferSize];
    if (_buffer)
        memset(_buffer, 0, _bufferSize);
    else
        _bufferSize = 0;
}

OledMono::~OledMono()
{
    delete[] _buffer;
}

bool OledMono::beginBus()
{
    if (!_buffer)
        return false;

#if defined(ECB_RP2)
    int bus = ecb_rp2_i2c_bus(_sda, _scl);
    if (bus < 0)
        return false; // pins not usable for I2C on the RP2040/RP2350
    _wire = (bus == 1) ? &Wire1 : &Wire;
    _wire->end();     // setSDA/setSCL only apply before begin()
    _wire->setSDA(_sda);
    _wire->setSCL(_scl);
    _wire->begin();
    _wire->setClock(400000);
#else
    _wire = &Wire;
    _wire->begin(_sda, _scl, 400000);
#endif

    // The display must ACK its address
    _wire->beginTransmission(_addr);
    return _wire->endTransmission() == 0;
}

void OledMono::sendCommand(uint8_t cmd)
{
    _wire->beginTransmission(_addr);
    _wire->write((uint8_t)0x00); // Co=0, D/C#=0: command
    _wire->write(cmd);
    _wire->endTransmission();
}

void OledMono::sendData(const uint8_t* data, size_t len)
{
    // 16 data bytes + 1 control byte: fits the I2C buffer of all cores (older ESP32 cores default to 32).
    const size_t chunk = 16;
    while (len > 0)
    {
        size_t n = len > chunk ? chunk : len;
        _wire->beginTransmission(_addr);
        _wire->write((uint8_t)0x40); // Co=0, D/C#=1: RAM data
        _wire->write(data, n);
        _wire->endTransmission();
        data += n;
        len -= n;
    }
}

inline void OledMono::putPixel(int16_t x, int16_t y, bool on)
{
    if (!_buffer || (uint16_t)x >= _width || (uint16_t)y >= _height)
        return;
    uint8_t* p = &_buffer[(size_t)x + (size_t)(y >> 3) * _width];
    uint8_t m = (uint8_t)(1u << (y & 7));
    if (on)
        *p |= m;
    else
        *p &= (uint8_t)~m;
}

void OledMono::drawPixel(int16_t x, int16_t y, uint16_t color)
{
    putPixel(x, y, color != 0);
}

void OledMono::fillScreen(uint16_t color)
{
    if (_buffer)
        memset(_buffer, color != 0 ? 0xFF : 0x00, _bufferSize);
}

// --- Window / fill: lets fillRect, drawHLine, drawBmp... work on a framebuffer display ---
void OledMono::setAddrWindow(int16_t x0, int16_t y0, int16_t x1, int16_t y1)
{
    _wx0 = x0; _wy0 = y0; _wx1 = x1; _wy1 = y1;
    _cx = x0;  _cy = y0;
}

inline void OledMono::advanceCursor()
{
    if (++_cx > _wx1)
    {
        _cx = _wx0;
        if (++_cy > _wy1)
            _cy = _wy0;
    }
}

void OledMono::pushColor(uint16_t color, uint32_t count)
{
    bool on = (color != 0);
    while (count--)
    {
        putPixel(_cx, _cy, on);
        advanceCursor();
    }
}

void OledMono::pushBuffer(const uint8_t* buf, size_t len)
{
    // RGB565 pixels (driver format, most significant byte first)
    for (size_t i = 0; i + 1 < len; i += 2)
    {
        uint16_t c = ((uint16_t)buf[i] << 8) | buf[i + 1];
        // the driver's color565() orders the components as B(5) G(6) R(5)
        int b = ((c >> 11) & 0x1F) << 3;
        int g = ((c >> 5) & 0x3F) << 2;
        int r = (c & 0x1F) << 3;
        int luma = (r * 77 + g * 150 + b * 29) >> 8;
        putPixel(_cx, _cy, luma >= OLED_LUMA_THRESHOLD);
        advanceCursor();
    }
}

void OledMono::setRotation(uint8_t m)
{
    if (!_wire)
        return;
    if (m == 0)
    {
        sendCommand(0xA1); // Segment remap
        sendCommand(0xC8); // COM scan inverse
    }
    else if (m == 2)
    {
        sendCommand(0xA0);
        sendCommand(0xC0);
    }
}

void OledMono::setLight(uint8_t percent)
{
    if (!_wire)
        return;
    if (percent > 100)
        percent = 100;
    sendCommand(0x81);
    sendCommand((uint8_t)((percent * 255) / 100));
}

#endif // ECB_HAS_DISPLAY
