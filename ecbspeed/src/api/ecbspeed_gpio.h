#ifndef ECBSPEED_GPIO_H
#define ECBSPEED_GPIO_H

#include <Arduino.h>
#include "../../ecbspeed.h"

#include <Arduino.h>

#if defined(ARDUINO_ARCH_ESP32)
  #include "driver/gpio.h"
  #include "soc/gpio_periph.h"

  // ESP32 Core v3.x compatibility
  #ifndef GPIO_IS_VALID_GPIO
    #if defined(SOC_GPIO_PIN_COUNT)
      #define GPIO_IS_VALID_GPIO(p) ((p) >= 0 && (p) < SOC_GPIO_PIN_COUNT)
    #else
      #define GPIO_IS_VALID_GPIO(p) ((p) >= 0 && (p) < 40)
    #endif
  #endif

  #ifndef GPIO_IS_VALID_OUTPUT_GPIO
    #define GPIO_IS_VALID_OUTPUT_GPIO(p) (GPIO_IS_VALID_GPIO(p) && !((p) >= 34 && (p) <= 39))
  #endif

  #ifndef digitalPinIsValid
    #define digitalPinIsValid(pin) GPIO_IS_VALID_GPIO(pin)
  #endif

  #ifndef digitalPinCanOutput
    #define digitalPinCanOutput(pin) GPIO_IS_VALID_OUTPUT_GPIO(pin)
  #endif
#endif

extern const char *gpio_help_text;
extern const char *pwm_help_text;
extern const char *adc_help_text;
extern const char *ledrgb_help_text;

void luaRegisterGpio(lua_State *L);
void luaRegisterPwm(lua_State *L);
void luaRegisterAdc(lua_State *L);
void luaRegisterLedRGB(lua_State *L);
bool processGpio(void);
void stopGpio(void); // releases all gpio.onButton listeners (= gpio.releaseButtons())

#endif // ECBSPEED_GPIO_H