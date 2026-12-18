#ifndef ECB_PLATFORM_H
#define ECB_PLATFORM_H

// ----------------------------------------------------------------------------
// Platform detection shared by the display / touch libs.
//   ECB_ESP32       : ESP32 (arduino-esp32)
//   ECB_RP2         : RP2040 / RP2350 (arduino-pico) -> Pico W, Pico 2 W
//   ECB_HAS_DISPLAY: platform supported by lcd / touch
// ----------------------------------------------------------------------------
#include <Arduino.h>
#include <SPI.h>

#if defined(ARDUINO_ARCH_RP2040) || defined(ARDUINO_ARCH_RP2350)
  #define ECB_RP2 1
#endif
#if defined(ARDUINO_ARCH_ESP32)
  #define ECB_ESP32 1
#endif
#if defined(ECB_RP2) || defined(ECB_ESP32)
  #define ECB_HAS_DISPLAY 1
#endif

// Concrete SPI type: on arduino-pico, setSCK/setTX/setRX only exist on SPIClassRP2040 (see also ecbspeed_spi.cpp).
#if defined(ECB_RP2)
  typedef SPIClassRP2040 EcbSPIClass;
#else
  typedef SPIClass EcbSPIClass;
#endif

#if defined(ECB_RP2)
// ----------------------------------------------------------------------------
// Pin validation on Pico / Pico 2 W. GPIO 23, 24, 25 and 29 are reserved for the CYW43 Wi-Fi module and refused.
// ----------------------------------------------------------------------------
static inline bool ecb_rp2_pin_ok(int p)
{
    return p >= 0 && p <= 29 && p != 23 && p != 24 && p != 25 && p != 29;
}

static inline bool ecb_pin_in(int p, const int8_t *list, size_t n)
{
    for (size_t i = 0; i < n; i++)
        if (list[i] == p)
            return true;
    return false;
}

// Returns 0 (SPI), 1 (SPI1) or -1 if the pin combination is not feasible. rx < 0 = no MISO (write-only display).
static inline int ecb_rp2_spi_bus(int sck, int tx, int rx)
{
    static const int8_t sck0[] = {2, 6, 18, 22};
    static const int8_t tx0[]  = {3, 7, 19};
    static const int8_t rx0[]  = {0, 4, 16, 20};
    static const int8_t sck1[] = {10, 14, 26};
    static const int8_t tx1[]  = {11, 15, 27};
    static const int8_t rx1[]  = {8, 12, 28};
#define ECB_IN(p, l) ecb_pin_in((p), (l), sizeof(l))
    if (ECB_IN(sck, sck0) && ECB_IN(tx, tx0) && (rx < 0 || ECB_IN(rx, rx0)))
        return 0;
    if (ECB_IN(sck, sck1) && ECB_IN(tx, tx1) && (rx < 0 || ECB_IN(rx, rx1)))
        return 1;
#undef ECB_IN
    return -1;
}

// Returns 0 (Wire), 1 (Wire1) or -1.
// I2C0 : SDA = 0,4,8,12,16,20  SCL = 1,5,9,13,17,21
// I2C1 : SDA = 2,6,10,14,18,26 SCL = 3,7,11,15,19,27
static inline int ecb_rp2_i2c_bus(int sda, int scl)
{
    if (!ecb_rp2_pin_ok(sda) || !ecb_rp2_pin_ok(scl))
        return -1;
    if ((sda & 3) == 0 && (scl & 3) == 1)
        return 0;
    if ((sda & 3) == 2 && (scl & 3) == 3)
        return 1;
    return -1;
}
#endif // ECB_RP2

#endif // ECB_PLATFORM_H
