#include "ecbspeed_dio.h"
#include "../lib/ecb_platform.h"

// dio: Chacon DiO 1.0 (HomeEasy / KaKu "new" protocol, 433 MHz)
// 32 data bits, Manchester coded, MSB first: bits 0..25 emitter, 26 group, 27 on/off, 28..31 unit.
// Timings (us) from Charles Grassin's DiOremote library: latch H220/L2675, bit0 H220/L350,
// bit1 H220/L1400, end H220/L10600. Other models use 275/275/1225, so RX tolerances are wide.

const char *dio_help_text =
    "dio        : Chacon DiO 1.0 (433 MHz, HomeEasy / KaKu new protocol)\r\n"
    "dio.enableTransmit(pin)             : Set the TX data pin (OOK transmitter)\r\n"
    "dio.disableTransmit()               : Release the TX pin\r\n"
    "dio.send(emitter, unit, state, [group=false]) : Send a command (emitter 0..67108863, unit 0..15)\r\n"
    "dio.sendCode(code)                  : Send a raw 32-bit code (integer or '0x...' string, e.g. recorded with DiOremote)\r\n"
    "dio.setRepeat(n)                    : TX repetitions 1..20 (default 5)\r\n"
    "dio.enableReceive(pin)              : Start receiving on pin (interrupt driven)\r\n"
    "dio.disableReceive()                : Stop receiving\r\n"
    "dio.onReceive(callback)             : callback(emitter, unit, state, group, hex) on each message (nil = remove)\r\n"
    "dio.available()                     : true if a received message is waiting\r\n"
    "dio.get()                           : Return {emitter,unit,state,group,hex,code} and clear it (nil if none)\r\n"
    "dio.setDebounce(ms)                 : Ignore identical messages repeated within ms (default 400, 0 = off)\r\n"
    "dio.close()                         : Stop TX and RX, release callback\r\n"
    "\r\n"
    "Example:\r\n"
    "  dio.enableReceive(5)\r\n"
    "  dio.onReceive(function(emitter, unit, state, group)\r\n"
    "    print(emitter, unit, state, group)\r\n"
    "  end)\r\n"
    "  dio.enableTransmit(4)\r\n"
    "  dio.send(11833462, 1, true)   -- use the emitter code learned from your remote\r\n";

#if defined(ARDUINO_ARCH_ESP32)
#define DIO_ISR IRAM_ATTR
#include "hal/gpio_ll.h"
#include "soc/gpio_struct.h"
// Direct GPIO register read (inline, so in IRAM with the ISR): digitalRead() is not in IRAM.
static inline int DIO_ISR dioReadPin(int pin)
{
  return gpio_ll_get_level(&GPIO, (uint32_t)pin);
}
#else
#define DIO_ISR
static inline int dioReadPin(int pin)
{
  return digitalRead(pin);
}
#endif

#define DIO_HIGH       220   // us, high pulse of each bit and of the latch
#define DIO_LOW0       350   // low of a wire bit 0
#define DIO_LOW1       1400  // low of a wire bit 1
#define DIO_LATCH_LOW  2675  // low of the start latch
#define DIO_GAP        10600 // low at end of message

static int txPin = -1;
static int txRepeat = 5;

static volatile int rxPin = -1; // read by the ISR
static int rxCbRef = LUA_NOREF;
static uint32_t debounceMs = 400;

static volatile bool rxAvailable = false;
static volatile uint32_t rxCode = 0; // 32 data bits (emitter<<6 | group<<5 | on<<4 | unit)

// ---- RX (ISR) ----

static inline bool DIO_ISR dioIn(unsigned int v, unsigned int lo, unsigned int hi)
{
  return v >= lo && v <= hi;
}

static void DIO_ISR dioHandleInterrupt()
{
  static unsigned long lastTime = 0;
  static unsigned int highWidth = 0;
  static bool inFrame = false;
  static uint8_t wireCount = 0;   // wire bits received (0..63)
  static uint8_t firstWire = 0;
  static uint8_t dataCount = 0;
  static uint32_t code = 0;

  const unsigned long now = micros();
  const unsigned int width = (unsigned int)(now - lastTime);
  lastTime = now;

  if (!dioReadPin(rxPin))
  {
    // falling edge: a high pulse width was just measured
    highWidth = width;
    return;
  }

  // rising edge: a low width was just measured
  const unsigned int low = width;

  if (dioIn(highWidth, 150, 450) && dioIn(low, 2200, 3300))
  {
    // latch
    inFrame = true;
    wireCount = 0;
    dataCount = 0;
    code = 0;
    return;
  }

  if (!inFrame)
    return;

  uint8_t w;
  if (!dioIn(highWidth, 150, 450))
  {
    inFrame = false;
    return;
  }
  if (dioIn(low, 150, 450))
    w = 0;
  else if (dioIn(low, 900, 1600))
    w = 1;
  else
  {
    inFrame = false;
    return;
  }

  if ((wireCount & 1) == 0)
    firstWire = w;
  else
  {
    if (firstWire == 0 && w == 1)
      code <<= 1;            // data 0
    else if (firstWire == 1 && w == 0)
      code = (code << 1) | 1; // data 1
    else
    {
      inFrame = false; // invalid Manchester pair
      return;
    }
    dataCount++;
    if (dataCount == 32)
    {
      if (!rxAvailable)
      {
        rxCode = code;
        rxAvailable = true;
      }
      inFrame = false;
      return;
    }
  }
  wireCount++;
}

// ---- TX ----

static inline bool dioPinOk(int p)
{
#if defined(ECB_RP2)
  return ecb_rp2_pin_ok(p);
#else
  return p >= 0;
#endif
}

static void dioPulse(uint32_t hi, uint32_t lo)
{
  digitalWrite(txPin, HIGH);
  delayMicroseconds(hi);
  digitalWrite(txPin, LOW);
  delayMicroseconds(lo);
}

static inline void dioWire(bool one)
{
  dioPulse(DIO_HIGH, one ? DIO_LOW1 : DIO_LOW0);
}

static inline void dioDataBit(bool b)
{
  if (b)
  {
    dioWire(true);
    dioWire(false);
  }
  else
  {
    dioWire(false);
    dioWire(true);
  }
}

static void dioSendCode(uint32_t code)
{
  const bool rxWasOn = (rxPin >= 0);
  if (rxWasOn)
    detachInterrupt(digitalPinToInterrupt(rxPin));

  for (int r = 0; r < txRepeat; r++)
  {
    dioPulse(DIO_HIGH, DIO_LATCH_LOW); // start latch
    for (int i = 31; i >= 0; i--)
      dioDataBit((code >> i) & 1);
    dioPulse(DIO_HIGH, DIO_GAP);       // end + silence
  }
  digitalWrite(txPin, LOW);

  if (rxWasOn)
    attachInterrupt(digitalPinToInterrupt(rxPin), dioHandleInterrupt, CHANGE);
}

static int lua_dio_enable_transmit(lua_State *L)
{
  int pin = (int)luaL_checkinteger(L, 1);
  if (!dioPinOk(pin))
    return push_error_result(L, "Invalid pin");
  if (pin == rxPin)
    return push_error_result(L, "Pin already used for receive");
  if (txPin >= 0 && txPin != pin)
    pinMode(txPin, INPUT);
  txPin = pin;
  pinMode(txPin, OUTPUT);
  digitalWrite(txPin, LOW);
  return push_success_result(L);
}

static int lua_dio_disable_transmit(lua_State *L)
{
  if (txPin >= 0)
    pinMode(txPin, INPUT);
  txPin = -1;
  return push_success_result(L);
}

static int lua_dio_set_repeat(lua_State *L)
{
  int n = (int)luaL_checkinteger(L, 1);
  if (n < 1 || n > 20)
    return push_error_result(L, "Repeat must be 1..20");
  txRepeat = n;
  return push_success_result(L);
}

static int lua_dio_set_debounce(lua_State *L)
{
  lua_Integer ms = luaL_checkinteger(L, 1);
  if (ms < 0 || ms > 10000)
    return push_error_result(L, "Debounce must be 0..10000 ms");
  debounceMs = (uint32_t)ms;
  return push_success_result(L);
}

static int lua_dio_send(lua_State *L)
{
  if (txPin < 0)
    return push_error_result(L, "Transmit not enabled (call dio.enableTransmit)");

  lua_Integer emitter = luaL_checkinteger(L, 1);
  lua_Integer unit = luaL_checkinteger(L, 2);
  luaL_checkany(L, 3);
  bool on = lua_toboolean(L, 3) != 0;
  bool group = lua_toboolean(L, 4) != 0;

  if (emitter < 0 || emitter > 67108863)
    return push_error_result(L, "Emitter must be 0..67108863 (26 bits)");
  if (unit < 0 || unit > 15)
    return push_error_result(L, "Unit must be 0..15");

  uint32_t code = ((uint32_t)emitter << 6) | ((uint32_t)group << 5) | ((uint32_t)on << 4) | (uint32_t)unit;
  dioSendCode(code);
  return push_success_result(L);
}

// Sends a raw 32-bit code (integer or "0x..." string, e.g. DiOremote RecordCode or a received code/hex).
static int lua_dio_send_code(lua_State *L)
{
  if (txPin < 0)
    return push_error_result(L, "Transmit not enabled (call dio.enableTransmit)");
  uint32_t code;
  if (lua_type(L, 1) == LUA_TSTRING)
  {
    const char *str = lua_tostring(L, 1);
    char *end = nullptr;
    unsigned long v = strtoul(str, &end, 0);
    if (end == str || *end != '\0')
      return push_error_result(L, "Invalid code string");
    code = (uint32_t)v;
  }
  else
    code = (uint32_t)luaL_checkinteger(L, 1);
  dioSendCode(code);
  return push_success_result(L);
}

// ---- Lua RX ----

static int lua_dio_enable_receive(lua_State *L)
{
  int pin = (int)luaL_checkinteger(L, 1);
  if (!dioPinOk(pin))
    return push_error_result(L, "Invalid pin");
  if (pin == txPin)
    return push_error_result(L, "Pin already used for transmit");
  if (digitalPinToInterrupt(pin) < 0)
    return push_error_result(L, "Pin has no interrupt support");

  if (rxPin >= 0)
    detachInterrupt(digitalPinToInterrupt(rxPin));

  rxPin = pin;
  rxAvailable = false;
  pinMode(rxPin, INPUT);
  attachInterrupt(digitalPinToInterrupt(rxPin), dioHandleInterrupt, CHANGE);
  return push_success_result(L);
}

static int lua_dio_disable_receive(lua_State *L)
{
  if (rxPin >= 0)
    detachInterrupt(digitalPinToInterrupt(rxPin));
  rxPin = -1;
  rxAvailable = false;
  return push_success_result(L);
}

static int lua_dio_on_receive(lua_State *L)
{
  if (lua_isfunction(L, 1))
  {
    if (rxCbRef != LUA_NOREF)
      luaL_unref(L, LUA_REGISTRYINDEX, rxCbRef);
    lua_pushvalue(L, 1);
    rxCbRef = luaL_ref(L, LUA_REGISTRYINDEX);
  }
  else if (lua_isnil(L, 1) || lua_isnone(L, 1))
  {
    if (rxCbRef != LUA_NOREF)
    {
      luaL_unref(L, LUA_REGISTRYINDEX, rxCbRef);
      rxCbRef = LUA_NOREF;
    }
  }
  else
    return push_error_result(L, "Callback must be a function or nil");
  return push_success_result(L);
}

static int lua_dio_available(lua_State *L)
{
  lua_pushboolean(L, rxAvailable ? 1 : 0);
  return 1;
}

// Takes the received message (atomic); false if none or a duplicate within the debounce window.
static bool dioTake(uint32_t *code)
{
  static uint32_t lastCode = 0;
  static uint32_t lastMs = 0;
  static bool haveLast = false;

  noInterrupts();
  bool ok = rxAvailable;
  if (ok)
  {
    *code = rxCode;
    rxAvailable = false;
  }
  interrupts();
  if (!ok)
    return false;

  uint32_t now = (uint32_t)millis();
  bool dup = haveLast && *code == lastCode && debounceMs > 0 && (uint32_t)(now - lastMs) < debounceMs;
  lastCode = *code;
  lastMs = now;
  haveLast = true;
  return !dup;
}

static void dioPushFields(lua_State *L, uint32_t code)
{
  lua_pushinteger(L, (lua_Integer)(code >> 6));        // emitter
  lua_pushinteger(L, (lua_Integer)(code & 0xF));       // unit
  lua_pushboolean(L, (code >> 4) & 1);                 // state
  lua_pushboolean(L, (code >> 5) & 1);                 // group
  char buf[11];
  snprintf(buf, sizeof(buf), "0x%08lX", (unsigned long)code);
  lua_pushstring(L, buf);
}

static int lua_dio_get(lua_State *L)
{
  uint32_t code;
  if (!dioTake(&code))
  {
    lua_pushnil(L);
    return 1;
  }
  lua_newtable(L);
  dioPushFields(L, code); // emitter, unit, state, group, hex
  lua_setfield(L, -6, "hex");
  lua_setfield(L, -5, "group");
  lua_setfield(L, -4, "state");
  lua_setfield(L, -3, "unit");
  lua_setfield(L, -2, "emitter");
  lua_pushinteger(L, (lua_Integer)code);
  lua_setfield(L, -2, "code");
  return 1;
}

bool processDio(void)
{
  if (rxPin < 0 || rxCbRef == LUA_NOREF || !rxAvailable)
    return false;

  uint32_t code;
  if (!dioTake(&code))
    return false;

  lua_State *L = get_global_lua_state();
  if (L == nullptr)
    return false;

  lua_rawgeti(L, LUA_REGISTRYINDEX, rxCbRef);
  dioPushFields(L, code);
  callLuaFunction(L, 5, 0);
  return true;
}

// ---- Stop / module ----

void stopDio(void)
{
  if (rxPin >= 0)
  {
    detachInterrupt(digitalPinToInterrupt(rxPin));
    rxPin = -1;
  }
  rxAvailable = false;

  if (rxCbRef != LUA_NOREF)
  {
    lua_State *L_global = get_global_lua_state();
    if (L_global)
      luaL_unref(L_global, LUA_REGISTRYINDEX, rxCbRef);
    rxCbRef = LUA_NOREF;
  }

  if (txPin >= 0)
  {
    pinMode(txPin, INPUT);
    txPin = -1;
  }
}

static int lua_dio_close(lua_State *L)
{
  stopDio();
  return push_success_result(L);
}

// clang-format off
static const luaL_Reg dio_lib[] = {
    {"enableTransmit",  lua_dio_enable_transmit},
    {"disableTransmit", lua_dio_disable_transmit},
    {"send",            lua_dio_send},
    {"sendCode",        lua_dio_send_code},
    {"setRepeat",       lua_dio_set_repeat},
    {"enableReceive",   lua_dio_enable_receive},
    {"disableReceive",  lua_dio_disable_receive},
    {"onReceive",       lua_dio_on_receive},
    {"available",       lua_dio_available},
    {"get",             lua_dio_get},
    {"setDebounce",     lua_dio_set_debounce},
    {"close",           lua_dio_close},
    {NULL, NULL}};
// clang-format on

void luaRegisterDio(lua_State *L)
{
  luaL_newlib(L, dio_lib);
  lua_setglobal(L, "dio");
}
