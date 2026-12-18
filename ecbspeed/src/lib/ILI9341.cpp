#include "ILI9341.h"
#if defined(ECB_HAS_DISPLAY)

#if defined(ECB_RP2)
  #include <hardware/gpio.h>
  #include <hardware/pwm.h>
  #include <hardware/clocks.h>
  // On RP2 each write is wrapped in an SPI transaction (free on arduino-pico), so the bus can be shared with the touch controller.
  #define LCD_TX_BEGIN() _spi->beginTransaction(_spiSettings)
  #define LCD_TX_END()   _spi->endTransaction()
#else
  #define LCD_TX_BEGIN()
  #define LCD_TX_END()
#endif

static const uint32_t LCD_SPI_HZ = 40000000;

ILI9341Display::ILI9341Display(int8_t pin_mosi, int8_t pin_miso, int8_t pin_sclk,
                               int8_t pin_cs, int8_t pin_dc, int8_t pin_rst,
                               int8_t pin_bl, uint16_t width, uint16_t height)
    : DriverLCD(width, height),
      _mosi(pin_mosi), _miso(pin_miso), _sclk(pin_sclk),
      _cs(pin_cs), _dc(pin_dc), _rst(pin_rst), _bl(pin_bl),
      _spiSettings(LCD_SPI_HZ, MSBFIRST, SPI_MODE0)
{
#if defined(ECB_ESP32)
  #if defined(CONFIG_IDF_TARGET_ESP32C6) || defined(ESP32C6)
    _spi = &SPI;
    _ownSpi = false;
  #elif defined(VSPI)
    _spi = new SPIClass(VSPI);
    _ownSpi = true;
  #else
    _spi = &SPI;
    _ownSpi = false;
  #endif
#endif
    // RP2: _spi is chosen in init() from the pins
}

ILI9341Display::~ILI9341Display()
{
    if (_spi)
        _spi->end();
    if (_ownSpi)
        delete _spi;
}

void ILI9341Display::spiWrite(const uint8_t* data, size_t len)
{
#if defined(ECB_RP2)
    _spi->transfer(data, nullptr, len);
#else
    _spi->writeBytes(const_cast<uint8_t*>(data), (uint32_t)len);
#endif
}

void ILI9341Display::writeCommand(uint8_t cmd) {
    LCD_TX_BEGIN();
    digitalWrite(_dc, LOW);
    digitalWrite(_cs, LOW);
    _spi->transfer(cmd);
    digitalWrite(_cs, HIGH);
    LCD_TX_END();
}

void ILI9341Display::writeCommand(uint8_t cmd, const uint8_t* args, size_t n) {
    writeCommand(cmd);
    if (n > 0) writeData(args, n);
}

void ILI9341Display::writeData(const uint8_t* data, size_t len) {
    LCD_TX_BEGIN();
    digitalWrite(_dc, HIGH);
    digitalWrite(_cs, LOW);
    spiWrite(data, len);
    digitalWrite(_cs, HIGH);
    LCD_TX_END();
}

void ILI9341Display::reset() {
    if (_rst >= 0) {
        digitalWrite(_rst, LOW);
        delay(50);
        digitalWrite(_rst, HIGH);
        delay(50);
    }
}

bool ILI9341Display::init() {
#if defined(ECB_RP2)
    // Pin validation: SCK/MOSI/MISO must belong to the same SPI
    int bus = ecb_rp2_spi_bus(_sclk, _mosi, _miso);
    if (bus < 0) return false;
    if (!ecb_rp2_pin_ok(_cs) || !ecb_rp2_pin_ok(_dc)) return false;
    if (_rst >= 0 && !ecb_rp2_pin_ok(_rst)) return false;
    if (_bl  >= 0 && !ecb_rp2_pin_ok(_bl))  return false;
    _spi = (bus == 1) ? &SPI1 : &SPI;
#endif

    pinMode(_cs, OUTPUT);  digitalWrite(_cs, HIGH);
    pinMode(_dc, OUTPUT);  digitalWrite(_dc, LOW);
    if (_rst >= 0) { pinMode(_rst, OUTPUT); digitalWrite(_rst, HIGH); }
    if (_bl  >= 0) {
#if defined(ECB_RP2)
        // 10-bit PWM ~1 kHz via the SDK, independent of analogWriteRange() (global on arduino-pico, used by the pwm module).
        gpio_set_function(_bl, GPIO_FUNC_PWM);
        uint slice = pwm_gpio_to_slice_num(_bl);
        pwm_set_clkdiv(slice, (float)clock_get_hz(clk_sys) / (1024.0f * 1000.0f));
        pwm_set_wrap(slice, 1023);
        pwm_set_gpio_level(_bl, 1023);
        pwm_set_enabled(slice, true);
#else
        ledcAttach(_bl, 1000, 10);
        ledcWrite(_bl, 1023);
#endif
    }

#if defined(ECB_RP2)
    _spi->end();              // setSCK/setTX/setRX require a stopped bus
    _spi->setSCK(_sclk);
    _spi->setTX(_mosi);
    if (_miso >= 0) _spi->setRX(_miso);
    _spi->begin(false);       // CS handled by hand (digitalWrite)
#else
    _spi->begin(_sclk, _miso, _mosi, -1);
    _spi->setFrequency(LCD_SPI_HZ);
    _spi->setBitOrder(SPI_MSBFIRST);
    _spi->setDataMode(SPI_MODE0);
#endif

    reset();

    using namespace ILI9341_CMD;
    writeCommand(SWRESET); delay(120);

    { const uint8_t d[] = {0x00, 0xC1, 0x30}; writeCommand(PWCTRB, d, 3); }
    { const uint8_t d[] = {0x64, 0x03, 0x12, 0x81}; writeCommand(POSC, d, 4); }
    { const uint8_t d[] = {0x85, 0x00, 0x78}; writeCommand(DTCA, d, 3); }
    { const uint8_t d[] = {0x39, 0x2C, 0x00, 0x34, 0x02}; writeCommand(PWCTRA, d, 5); }
    { const uint8_t d[] = {0x20}; writeCommand(PUMPRC, d, 1); }
    { const uint8_t d[] = {0x00, 0x00}; writeCommand(DTCB, d, 2); }
    { const uint8_t d[] = {0x23}; writeCommand(PWCTR1, d, 1); }
    { const uint8_t d[] = {0x10}; writeCommand(PWCTR2, d, 1); }
    { const uint8_t d[] = {0x3E, 0x28}; writeCommand(VMCTR1, d, 2); }
    { const uint8_t d[] = {0x86}; writeCommand(VMCTR2, d, 1); }

    { const uint8_t d[] = {0x55}; writeCommand(PIXFMT, d, 1); }
    { const uint8_t d[] = {0x00, 0x18}; writeCommand(FRMCTR1, d, 2); }
    { const uint8_t d[] = {0x08, 0x82, 0x27}; writeCommand(DFUNCTR, d, 3); }
    { const uint8_t d[] = {0x00}; writeCommand(ENABLE3G, d, 1); }
    { const uint8_t d[] = {0x01}; writeCommand(GAMMASET, d, 1); }
    {
        const uint8_t d[] = {0x0F,0x31,0x2B,0x0C,0x0E,0x08,0x4E,0xF1,
                             0x37,0x07,0x10,0x03,0x0E,0x09,0x00};
        writeCommand(GMCTRP1, d, 15);
    }
    {
        const uint8_t d[] = {0x00,0x0E,0x14,0x03,0x11,0x07,0x31,0xC1,
                             0x48,0x08,0x0F,0x0C,0x31,0x36,0x0F};
        writeCommand(GMCTRN1, d, 15);
    }

    setRotation(0);

    writeCommand(SLPOUT); delay(120);
    writeCommand(DISPLAY_ON); delay(20);

    fillScreen(0x0000);
    return true;
}

void ILI9341Display::setAddrWindow(int16_t x0, int16_t y0, int16_t x1, int16_t y1) {
    using namespace ILI9341_CMD;

    if (_x_offset != 0 || _y_offset != 0) {
        x0 += _x_offset; x1 += _x_offset;
        y0 += _y_offset; y1 += _y_offset;
    }

    uint8_t col[4] = { (uint8_t)(x0 >> 8), (uint8_t)(x0 & 0xFF),
                       (uint8_t)(x1 >> 8), (uint8_t)(x1 & 0xFF) };
    writeCommand(SET_COLUMN, col, 4);
    uint8_t pg[4]  = { (uint8_t)(y0 >> 8), (uint8_t)(y0 & 0xFF),
                       (uint8_t)(y1 >> 8), (uint8_t)(y1 & 0xFF) };
    writeCommand(SET_PAGE, pg, 4);
    writeCommand(WRITE_RAM);
}

void ILI9341Display::pushColor(uint16_t color, uint32_t count) {
    uint8_t hi = color >> 8, lo = color & 0xFF;
    static uint8_t buf[512];
    for (uint32_t i = 0; i < 256 && i < count; i++) { buf[2*i] = hi; buf[2*i+1] = lo; }
    LCD_TX_BEGIN();
    digitalWrite(_dc, HIGH);
    digitalWrite(_cs, LOW);
    uint32_t remaining = count;
    while (remaining > 0) {
        uint32_t chunk = remaining > 256 ? 256 : remaining;
        spiWrite(buf, chunk * 2);
        remaining -= chunk;
    }
    digitalWrite(_cs, HIGH);
    LCD_TX_END();
}

void ILI9341Display::pushBuffer(const uint8_t* buf, size_t len) {
    writeData(buf, len);
}

void ILI9341Display::setLight(uint8_t percent) {
    if (_bl < 0) return;
    if (percent > 100) percent = 100;
    uint32_t duty = (uint32_t)percent * 1023 / 100;
#if defined(ECB_RP2)
    pwm_set_gpio_level(_bl, duty);
#else
    ledcWrite(_bl, duty);
#endif
}

void ILI9341Display::setRotation(uint8_t m) {
    m &= 0x03;
    switch (m) {
        case 0: _madctl = 0x88; _width = 320; _height = 240; break;
        case 1: _madctl = 0x28; _width = 240; _height = 320; break;
        case 2: _madctl = 0x08; _width = 320; _height = 240; break;
        case 3: _madctl = 0xA8; _width = 240; _height = 320; break;
    }

    uint8_t d[1] = { _madctl };
    writeCommand(ILI9341_CMD::MADCTL, d, 1);
    setAddrWindow(0, 0, _width - 1, _height - 1);
}

#endif // ECB_HAS_DISPLAY
