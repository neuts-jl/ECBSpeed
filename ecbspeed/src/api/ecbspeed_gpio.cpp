#include "ecbspeed_gpio.h"

const char *gpio_help_text =
    "gpio       : Card input/ouput management module\r\n"
    "gpio.mode(pin, mode)           : Configure pin mode (gpio.INPUT, gpio.OUTPUT, gpio.INPUT_PULLUP, gpio.INPUT_PULLDOWN)\r\n"
    "  gpio.INPUT                   : 0 Plain input\r\n"
    "  gpio.OUTPUT                  : 1 Output\r\n"
    "  gpio.INPUT_PULLUP            : 2 Input with internal pull-up\r\n"
    "  gpio.INPUT_PULLDOWN          : 3 Input with internal pull-down\r\n"
    "  gpio.HIGH                    : 1 Logic high\r\n"
    "  gpio.LOW                     : 0 Logic low\r\n"
    "  gpio.LED_BUILTIN             : Onboard LED pin (64 on Pico W/2W, 2 on ESP32 WROOM, -1 if none)\r\n"
    "gpio.write(pin, val)           : Set pin state (gpio.HIGH, gpio.LOW)\r\n"
    "gpio.toggle(pin)               : Invert output pin state (returns new state 0 or 1)\r\n"
    "gpio.read(pin)                 : Read digital pin state (returns 0 or 1)\r\n"
    "gpio.onButton(pin, short_cb, long_cb, [short_ms=50], [long_ms=5000], [active_low=true]) : Register button events\r\n"
    "gpio.releaseButtons([pin])     : Release all button listeners (or only the one of [pin]) and free their callbacks\r\n";

const char *adc_help_text =
    "adc        : Analog input\r\n"
    "adc.read(pin)                  : Read raw ADC value (0-4095)\r\n"
    "adc.readMilliVolts(pin)        : Read pin voltage in millivolts (mV)";

const char *pwm_help_text =
    "pwm        : Pulsed output\r\n"
    "pwm.setup(pin, freq, [res])    : Setup PWM on pin (default freq=5000Hz, res=8 bits)\r\n"
    "pwm.write(pin, duty)           : Set PWM duty cycle (0-255)\r\n"
    "pwm.detach(pin)                : Detach PWM from pin";

const char *ledrgb_help_text =
    "ledRGB     : RGB LED\r\n"
    "ledRGB.new(pinR, pinG, pinB, [active_low=false]) : Create RGB LED object\r\n"
    "led = ledRGB.new(pinR, pinG, pinB, [active_low=false])\r\n"
    "ledRGB.color(obj, r, g, b)     : Set RGB color (0-255)";

// ---- Pin validity checks ----

#define PINCHK_IN 0x01  // pin must be readable
#define PINCHK_OUT 0x02 // pin must be drivable (output / PWM)
#define PINCHK_ADC 0x04 // pin must have an analog input

// Returns NULL if the pin is fine, else an error message (static buffer).
static const char *checkPin(int pin, int need)
{
  static char msg[64];

#if defined(ARDUINO_ARCH_ESP32)
#if defined(RGB_BUILTIN)
  // Built-in RGB LED (ESP32-C6, S3...): exposed as a virtual pin (SOC_GPIO_PIN_COUNT + n) that
  // pinMode/digitalWrite accept but digitalPinIsValid() rejects. Output only, no ADC.
  if (pin == RGB_BUILTIN)
  {
    if (need & (PINCHK_ADC | PINCHK_IN))
    {
      snprintf(msg, sizeof(msg), "pin %d is the RGB LED (output only)", pin);
      return msg;
    }
    return NULL;
  }
#endif
  if (!digitalPinIsValid(pin))
  {
    snprintf(msg, sizeof(msg), "invalid pin %d", pin);
    return msg;
  }
#if defined(CONFIG_IDF_TARGET_ESP32)
  // GPIO 6 to 11: wired to the SPI flash on classic ESP32
  if (pin >= 6 && pin <= 11)
  {
    snprintf(msg, sizeof(msg), "pin %d is used by flash", pin);
    return msg;
  }
#endif
  if ((need & PINCHK_OUT) && !digitalPinCanOutput(pin))
  {
    snprintf(msg, sizeof(msg), "pin %d is input only", pin);
    return msg;
  }
  if ((need & PINCHK_ADC) && digitalPinToAnalogChannel(pin) < 0)
  {
    snprintf(msg, sizeof(msg), "pin %d has no ADC", pin);
    return msg;
  }
#else
  // RP2040 / RP2350 (Pico W / Pico 2 W)
  if (pin == 64)
  {
    // Board LED: on the CYW43, output/read only
    if (need & PINCHK_ADC)
    {
      snprintf(msg, sizeof(msg), "pin %d has no ADC", pin);
      return msg;
    }
    return NULL;
  }
  if (pin < 0 || pin > 28)
  {
    snprintf(msg, sizeof(msg), "invalid pin %d (0-22, 26-28, 64=LED)", pin);
    return msg;
  }
  if (pin >= 23 && pin <= 25)
  {
    snprintf(msg, sizeof(msg), "pin %d is reserved for WiFi/BT chip", pin);
    return msg;
  }
  if ((need & PINCHK_ADC) && pin < 26)
  {
    snprintf(msg, sizeof(msg), "pin %d has no ADC (use 26-28)", pin);
    return msg;
  }
#endif
  return NULL;
}

#define CHECK_PIN_OR_RETURN(L, pin, need)     \
  do                                          \
  {                                           \
    const char *_e = checkPin((pin), (need)); \
    if (_e)                                   \
      return push_error_result((L), _e);      \
  } while (0)

#define MAX_BUTTONS 8

typedef struct
{
  int pin;
  int short_ref;
  int long_ref;
  uint32_t short_ms;
  uint32_t long_ms;
  bool active_low;
  bool last_state;
  bool long_triggered;
  uint32_t press_time;
  bool active;
} ButtonBinding;

static ButtonBinding buttons[MAX_BUTTONS];

static int lua_gpio_mode(lua_State *L)
{
  int pin = (int)luaL_checkinteger(L, 1);
  int mode = (int)luaL_checkinteger(L, 2);
  CHECK_PIN_OR_RETURN(L, pin, (mode == 1) ? PINCHK_OUT : PINCHK_IN);
  uint8_t m = INPUT;
  if (mode == 1)
    m = OUTPUT;
  else if (mode == 2)
    m = INPUT_PULLUP;
  else if (mode == 3)
    m = INPUT_PULLDOWN;
  pinMode(pin, m);
  return push_success_result(L);
}

// 128: also covers the virtual pin of the RGB LED (e.g. 97 on ESP32-S3)
static uint8_t outState[128];

static int lua_gpio_write(lua_State *L)
{
  int pin = (int)luaL_checkinteger(L, 1);
  CHECK_PIN_OR_RETURN(L, pin, PINCHK_OUT);
  int val = (int)luaL_checkinteger(L, 2) ? 1 : 0;
  digitalWrite(pin, val ? HIGH : LOW);
  outState[pin] = val;
  return push_success_result(L);
}

static int lua_gpio_toggle(lua_State *L)
{
  int pin = (int)luaL_checkinteger(L, 1);
  CHECK_PIN_OR_RETURN(L, pin, PINCHK_OUT);
  outState[pin] = outState[pin] ? 0 : 1;
  digitalWrite(pin, outState[pin] ? HIGH : LOW);
  lua_pushinteger(L, outState[pin]); // new state
  return 1;
}

static int lua_gpio_read(lua_State *L)
{
  int pin = (int)luaL_checkinteger(L, 1);
  CHECK_PIN_OR_RETURN(L, pin, PINCHK_IN);
  lua_pushinteger(L, digitalRead(pin));
  return 1;
}

static int lua_gpio_on_button(lua_State *L)
{
  int pin = (int)luaL_checkinteger(L, 1);
  CHECK_PIN_OR_RETURN(L, pin, PINCHK_IN);

  int short_ref = LUA_NOREF;
  int long_ref = LUA_NOREF;

  if (lua_isfunction(L, 2))
  {
    lua_pushvalue(L, 2);
    short_ref = luaL_ref(L, LUA_REGISTRYINDEX);
  }

  if (lua_isfunction(L, 3))
  {
    lua_pushvalue(L, 3);
    long_ref = luaL_ref(L, LUA_REGISTRYINDEX);
  }

  uint32_t short_ms = (uint32_t)luaL_optinteger(L, 4, 50);
  uint32_t long_ms = (uint32_t)luaL_optinteger(L, 5, 5000);
  bool active_low = lua_isboolean(L, 6) ? lua_toboolean(L, 6) : true;

  int slot = -1;
  for (int i = 0; i < MAX_BUTTONS; i++)
  {
    if (buttons[i].active && buttons[i].pin == pin)
    {
      slot = i;
      if (buttons[i].short_ref != LUA_NOREF)
        luaL_unref(L, LUA_REGISTRYINDEX, buttons[i].short_ref);
      if (buttons[i].long_ref != LUA_NOREF)
        luaL_unref(L, LUA_REGISTRYINDEX, buttons[i].long_ref);
      break;
    }
    if (!buttons[i].active && slot == -1)
      slot = i;
  }

  if (slot == -1)
    return push_error_result(L, "Maximum button listeners reached");

  buttons[slot].pin = pin;
  buttons[slot].short_ref = short_ref;
  buttons[slot].long_ref = long_ref;
  buttons[slot].short_ms = short_ms;
  buttons[slot].long_ms = long_ms;
  buttons[slot].active_low = active_low;
  buttons[slot].last_state = false;
  buttons[slot].long_triggered = false;
  buttons[slot].press_time = 0;
  buttons[slot].active = true;

  return push_success_result(L);
}

// Releases button listeners (gpio.onButton): pin < 0 = all, else that pin's. Returns the number released.
static int releaseButtons(int pin)
{
  lua_State *L = get_global_lua_state();
  int released = 0;
  for (int i = 0; i < MAX_BUTTONS; i++)
  {
    if (!buttons[i].active || (pin >= 0 && buttons[i].pin != pin))
      continue;
    if (L)
    {
      if (buttons[i].short_ref != LUA_NOREF)
        luaL_unref(L, LUA_REGISTRYINDEX, buttons[i].short_ref);
      if (buttons[i].long_ref != LUA_NOREF)
        luaL_unref(L, LUA_REGISTRYINDEX, buttons[i].long_ref);
    }
    buttons[i].short_ref = LUA_NOREF;
    buttons[i].long_ref = LUA_NOREF;
    buttons[i].last_state = false;
    buttons[i].long_triggered = false;
    buttons[i].active = false;
    released++;
  }
  return released;
}

// Stops the gpio system task (stopFunc callback of luaModules)
void stopGpio(void)
{
  int n = releaseButtons(-1);
  if (n > 0)
    TRACE(TL_INFO, "[gpio] %d button listener(s) released.", n);
}

// gpio.releaseButtons([pin]): releases all button listeners, or the pin's
static int lua_gpio_release_buttons(lua_State *L)
{
  int pin = lua_isnoneornil(L, 1) ? -1 : (int)luaL_checkinteger(L, 1);
  lua_pushboolean(L, true);
  lua_pushinteger(L, releaseButtons(pin));
  return 2;
}

bool processGpio(void)
{
  bool active = false;
  uint32_t now = millis();

  for (int i = 0; i < MAX_BUTTONS; i++)
  {
    if (!buttons[i].active)
      continue;
    active = true;
    int raw = digitalRead(buttons[i].pin);
    bool pressed = buttons[i].active_low ? (raw == LOW) : (raw == HIGH);

    if (pressed && !buttons[i].last_state)
    {
      buttons[i].press_time = now;
      buttons[i].long_triggered = false;
      buttons[i].last_state = true;
    }
    else if (pressed && buttons[i].last_state)
    {
      if (!buttons[i].long_triggered && (now - buttons[i].press_time >= buttons[i].long_ms))
      {
        buttons[i].long_triggered = true;
        if (buttons[i].long_ref != LUA_NOREF)
        {
          lua_State *L = get_global_lua_state();
          lua_rawgeti(L, LUA_REGISTRYINDEX, buttons[i].long_ref);
          lua_pushinteger(L, buttons[i].pin);
          callLuaFunction(L, 1, 0);
        }
      }
    }
    else if (!pressed && buttons[i].last_state)
    {
      uint32_t duration = now - buttons[i].press_time;
      if (!buttons[i].long_triggered && duration >= buttons[i].short_ms)
      {
        if (buttons[i].short_ref != LUA_NOREF)
        {
          lua_State *L = get_global_lua_state();
          lua_rawgeti(L, LUA_REGISTRYINDEX, buttons[i].short_ref);
          lua_pushinteger(L, buttons[i].pin);
          callLuaFunction(L, 1, 0);
        }
      }
      buttons[i].last_state = false;
    }
  }
  return active;
}

static const luaL_Reg gpio_lib[] = {
    {"mode", lua_gpio_mode},
    {"write", lua_gpio_write},
    {"toggle", lua_gpio_toggle},
    {"read", lua_gpio_read},
    {"onButton", lua_gpio_on_button},
    {"releaseButtons", lua_gpio_release_buttons},
    {NULL, NULL}};

static int lua_adc_read(lua_State *L)
{
  int pin = (int)luaL_checkinteger(L, 1);
  CHECK_PIN_OR_RETURN(L, pin, PINCHK_ADC);
  lua_pushinteger(L, analogRead(pin));
  return 1;
}

static int lua_adc_readMilliVolts(lua_State *L)
{
  int pin = (int)luaL_checkinteger(L, 1);
  CHECK_PIN_OR_RETURN(L, pin, PINCHK_ADC);
#if defined(ARDUINO_ARCH_ESP32)
  lua_pushinteger(L, analogReadMilliVolts(pin));
#else
  // No 'analogReadMilliVolts' on RP2040: rebuilt from analogRead() assuming a 3.3V reference and the
  // core's default 10-bit resolution (unless analogReadResolution() was called).
  long mv = (long)analogRead(pin) * 3300L / 1023L;
  lua_pushinteger(L, (lua_Integer)mv);
#endif
  return 1;
}

static const luaL_Reg adc_lib[] = {
    {"read", lua_adc_read},
    {"readMilliVolts", lua_adc_readMilliVolts},
    {NULL, NULL}};

static int lua_pwm_setup(lua_State *L)
{
  int pin = (int)luaL_checkinteger(L, 1);
  uint32_t freq = (uint32_t)luaL_checkinteger(L, 2);
  uint8_t res = (uint8_t)luaL_optinteger(L, 3, 8);
  CHECK_PIN_OR_RETURN(L, pin, PINCHK_OUT);
#if defined(ARDUINO_ARCH_ESP32)
  bool ok = ledcAttach(pin, freq, res);
#else
  // RP2040: no channel to attach/detach, hardware PWM is driven via analogWrite(). NOTE: freq/resolution
  // are global on this core (shared by all PWM pins), unlike the per-channel ESP32 LEDC.
  pinMode(pin, OUTPUT);
  analogWriteFreq(freq);
  analogWriteRange((1u << res) - 1);
  bool ok = true;
#endif
  return ok ? push_success_result(L) : push_error_result(L, "Failed to setup PWM pin");
}

static int lua_pwm_write(lua_State *L)
{
  int pin = (int)luaL_checkinteger(L, 1);
  uint32_t duty = (uint32_t)luaL_checkinteger(L, 2);
  CHECK_PIN_OR_RETURN(L, pin, PINCHK_OUT);
#if defined(ARDUINO_ARCH_ESP32)
  ledcWrite(pin, duty);
#else
  analogWrite(pin, duty);
#endif
  return push_success_result(L);
}

static int lua_pwm_detach(lua_State *L)
{
  int pin = (int)luaL_checkinteger(L, 1);
  CHECK_PIN_OR_RETURN(L, pin, PINCHK_OUT);
#if defined(ARDUINO_ARCH_ESP32)
  ledcDetach(pin);
#else
  pinMode(pin, INPUT);
#endif
  return push_success_result(L);
}

static const luaL_Reg pwm_lib[] = {
    {"setup", lua_pwm_setup},
    {"write", lua_pwm_write},
    {"detach", lua_pwm_detach},
    {NULL, NULL}};

// ---- RGB LED Lua module ----

#define ECBSPEED_LEDRGB_HANDLE "LedRGBMetatable"

typedef struct
{
  int pinR;
  int pinG;
  int pinB;
  bool active_low;
} LedRGB;

// Cross-platform wrappers: dedicated LEDC channels on ESP32, direct analogWrite() on RP2040.
static inline void ledRGBAttach(int pin)
{
#if defined(ARDUINO_ARCH_ESP32)
  ledcAttach(pin, 5000, 8);
#else
  pinMode(pin, OUTPUT);
#endif
}

static inline void ledRGBWrite(int pin, int value)
{
#if defined(ARDUINO_ARCH_ESP32)
  ledcWrite(pin, value);
#else
  analogWrite(pin, value);
#endif
}

static inline void ledRGBDetach(int pin)
{
#if defined(ARDUINO_ARCH_ESP32)
  ledcDetach(pin);
#else
  pinMode(pin, INPUT);
#endif
}

static int lua_ledrgb_color(lua_State *L)
{
  LedRGB *led = (LedRGB *)luaL_checkudata(L, 1, ECBSPEED_LEDRGB_HANDLE);
  int r = (int)luaL_checkinteger(L, 2);
  int g = (int)luaL_checkinteger(L, 3);
  int b = (int)luaL_checkinteger(L, 4);

  r = constrain(r, 0, 255);
  g = constrain(g, 0, 255);
  b = constrain(b, 0, 255);

  if (led->active_low)
  {
    r = 255 - r;
    g = 255 - g;
    b = 255 - b;
  }

  ledRGBWrite(led->pinR, r);
  ledRGBWrite(led->pinG, g);
  ledRGBWrite(led->pinB, b);

  return push_success_result(L);
}

static int lua_ledrgb_gc(lua_State *L)
{
  LedRGB *led = (LedRGB *)luaL_checkudata(L, 1, ECBSPEED_LEDRGB_HANDLE);
  ledRGBDetach(led->pinR);
  ledRGBDetach(led->pinG);
  ledRGBDetach(led->pinB);
  return 0;
}

static int lua_ledrgb_init(lua_State *L)
{
  int pinR = (int)luaL_checkinteger(L, 1);
  int pinG = (int)luaL_checkinteger(L, 2);
  int pinB = (int)luaL_checkinteger(L, 3);
  bool active_low = lua_isboolean(L, 4) ? lua_toboolean(L, 4) : false;

  CHECK_PIN_OR_RETURN(L, pinR, PINCHK_OUT);
  CHECK_PIN_OR_RETURN(L, pinG, PINCHK_OUT);
  CHECK_PIN_OR_RETURN(L, pinB, PINCHK_OUT);

  ledRGBAttach(pinR);
  ledRGBAttach(pinG);
  ledRGBAttach(pinB);

  LedRGB *led = (LedRGB *)lua_newuserdata(L, sizeof(LedRGB));
  led->pinR = pinR;
  led->pinG = pinG;
  led->pinB = pinB;
  led->active_low = active_low;

  luaL_getmetatable(L, ECBSPEED_LEDRGB_HANDLE);
  lua_setmetatable(L, -2);

  ledRGBWrite(pinR, active_low ? 255 : 0);
  ledRGBWrite(pinG, active_low ? 255 : 0);
  ledRGBWrite(pinB, active_low ? 255 : 0);

  return 1;
}

static const luaL_Reg ledrgb_methods[] = {
    {"color", lua_ledrgb_color},
    {"__gc", lua_ledrgb_gc},
    {NULL, NULL}};

static const luaL_Reg ledrgb_module[] = {
    {"new", lua_ledrgb_init},
    {"color", lua_ledrgb_color},
    {NULL, NULL}};

void luaRegisterLedRGB(lua_State *L)
{
  luaL_newmetatable(L, ECBSPEED_LEDRGB_HANDLE);
  lua_pushvalue(L, -1);
  lua_setfield(L, -2, "__index");
  luaL_setfuncs(L, ledrgb_methods, 0);
  lua_pop(L, 1);

  luaL_newlib(L, ledrgb_module);
  lua_setglobal(L, "ledRGB");
}

// ============================================================================

void luaRegisterGpio(lua_State *L)
{
  for (int i = 0; i < MAX_BUTTONS; i++)
  {
    buttons[i].active = false;
    buttons[i].short_ref = LUA_NOREF;
    buttons[i].long_ref = LUA_NOREF;
  }

  luaL_newlib(L, gpio_lib);

  lua_pushinteger(L, 0);
  lua_setfield(L, -2, "INPUT");
  lua_pushinteger(L, 1);
  lua_setfield(L, -2, "OUTPUT");
  lua_pushinteger(L, 2);
  lua_setfield(L, -2, "INPUT_PULLUP");
  lua_pushinteger(L, 3);
  lua_setfield(L, -2, "INPUT_PULLDOWN");
  lua_pushinteger(L, 1);
  lua_setfield(L, -2, "HIGH");
  lua_pushinteger(L, 0);
  lua_setfield(L, -2, "LOW");
#ifdef LED_BUILTIN
  lua_pushinteger(L, LED_BUILTIN);
#elif defined(CONFIG_IDF_TARGET_ESP32)
  // The generic "ESP32 Dev Module" does not define LED_BUILTIN; most WROOM DevKits have a blue LED on GPIO2.
  lua_pushinteger(L, 2);
#else
  lua_pushinteger(L, -1); // no built-in LED on this board
#endif
  lua_setfield(L, -2, "LED_BUILTIN");

  lua_setglobal(L, "gpio");
}

void luaRegisterAdc(lua_State *L)
{
  luaL_newlib(L, adc_lib);
  lua_setglobal(L, "adc");
}

void luaRegisterPwm(lua_State *L)
{
  luaL_newlib(L, pwm_lib);
  lua_setglobal(L, "pwm");
}