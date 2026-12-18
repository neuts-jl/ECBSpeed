#include "ecbspeed_rcswitch.h"
#include "../lib/ecb_platform.h"

// rc-switch: send/receive 433/315 MHz remotes (radio sockets, gates, sensors...). Native reimplementation of the
// sui77 rc-switch protocol, no external dependency.

const char *rcswitch_help_text =
    "rcswitch   : 433/315 MHz remote control driver (rc-switch compatible)\r\n"
    "rcswitch.enableTransmit(pin)           : Set the TX data pin (OOK transmitter)\r\n"
    "rcswitch.disableTransmit()             : Release the TX pin\r\n"
    "rcswitch.enableReceive(pin)            : Start receiving on pin (interrupt driven)\r\n"
    "rcswitch.disableReceive()              : Stop receiving\r\n"
    "rcswitch.onReceive(callback)           : callback(value, bits, pulse_us, protocol, hex) on each decoded code (nil = remove)\r\n"
    "rcswitch.available()                   : true if a received code is waiting\r\n"
    "rcswitch.get()                         : Return {value,bits,delay,protocol,hex} and clear the pending code (nil if none)\r\n"
    "rcswitch.setProtocol(n)                : TX protocol 1..11 (default 1)\r\n"
    "rcswitch.setPulseLength(us)            : TX pulse length in us (0 = protocol default)\r\n"
    "rcswitch.setRepeat(n)                  : TX repetitions 1..50 (default 10)\r\n"
    "rcswitch.setTolerance(percent)         : RX timing tolerance 0..100 (default 60)\r\n"
    "rcswitch.send(value, bits)             : Send an integer code (bits 1..32)\r\n"
    "rcswitch.send('0101...')               : Send a binary string (max 32 chars)\r\n"
    "rcswitch.sendTristate('0F0F1...')      : Send a tri-state string, chars 0 F 1 (max 16)\r\n"
    "rcswitch.switchA(group, device, state) : Type A DIP switches, group='11111' device='00010'\r\n"
    "rcswitch.switchB(address, channel, st) : Type B, address 1..4, channel 1..4\r\n"
    "rcswitch.switchC(family, group, dev, st): Type C (Intertechno), family 'a'..'p', group 1..4, dev 1..4\r\n"
    "rcswitch.close()                       : Stop TX and RX, release callback\r\n"
    "\r\n"
    "Note: Lua integers are 32 bit, a 32-bit code may appear negative; use the 'hex' field.\r\n"
    "\r\n"
    "Example:\r\n"
    "  rcswitch.enableTransmit(4)\r\n"
    "  rcswitch.switchA('11111', '00010', true)\r\n"
    "  rcswitch.enableReceive(5)\r\n"
    "  rcswitch.onReceive(function(v, bits, us, proto)\r\n"
    "    print(v, bits, us, proto)\r\n"
    "  end)\r\n";

#if defined(ARDUINO_ARCH_ESP32)
#define RCS_ISR  IRAM_ATTR
#define RCS_DATA DRAM_ATTR
#else
#define RCS_ISR
#define RCS_DATA
#endif

#define RCS_MAX_CHANGES   67
#define RCS_SEPARATION    4300
#define RCS_NB_PROTOCOLS  11

struct RcsPulse
{
  uint8_t high;
  uint8_t low;
};

struct RcsProtocol
{
  uint16_t pulseLength;
  RcsPulse syncFactor;
  RcsPulse zero;
  RcsPulse one;
  bool inverted;
};

// clang-format off
static const RcsProtocol RCS_DATA rcsProto[RCS_NB_PROTOCOLS] = {
    {350, {  1, 31}, {  1,  3}, {  3,  1}, false}, // 1 (generic, PT2262 / EV1527)
    {650, {  1, 10}, {  1,  2}, {  2,  1}, false}, // 2
    {100, { 30, 71}, {  4, 11}, {  9,  6}, false}, // 3
    {380, {  1,  6}, {  1,  3}, {  3,  1}, false}, // 4
    {500, {  6, 14}, {  1,  2}, {  2,  1}, false}, // 5
    {450, { 23,  1}, {  1,  2}, {  2,  1}, true }, // 6 (HT6P20B)
    {150, {  2, 62}, {  1,  6}, {  6,  1}, false}, // 7 (HS2303-PT, i.e. used in AUKEY Remote)
    {200, {  3,130}, {  7, 16}, {  3, 16}, false}, // 8 (Conrad RS-200 RX)
    {200, {130,  7}, { 16,  7}, { 16,  3}, true }, // 9 (Conrad RS-200 TX)
    {365, { 18,  1}, {  3,  1}, {  1,  3}, true }, // 10 (1ByOne Doorbell)
    {270, { 36,  1}, {  1,  2}, {  2,  1}, true }  // 11 (HHGD / ELRO)
};
// clang-format on

// ---- TX state ----
static int txPin = -1;
static int txProtocol = 1;
static int txPulse = 0;      // 0 = protocol default
static int txRepeat = 10;

// ---- RX state (ISR) ----
static int rxPin = -1;
static int rxTolerance = 60;
static int rxCbRef = LUA_NOREF;

static volatile bool rxAvailable = false;
static volatile uint32_t rxValue = 0;
static volatile uint16_t rxBits = 0;
static volatile uint16_t rxDelay = 0;
static volatile uint8_t rxProtocol = 0;

static unsigned int rxTimings[RCS_MAX_CHANGES];

static inline bool RCS_ISR rcsDiff(int a, int b, int tol)
{
  int d = a - b;
  if (d < 0)
    d = -d;
  return d <= tol;
}

static bool RCS_ISR rcsReceiveProtocol(int p, unsigned int changeCount)
{
  const RcsProtocol &pro = rcsProto[p - 1];
  uint32_t code = 0;
  const unsigned int firstData = pro.inverted ? 2 : 1;
  const unsigned int delay = rxTimings[0] / pro.syncFactor.low;
  const unsigned int tol = delay * (unsigned int)rxTolerance / 100;

  for (unsigned int i = firstData; i + 1 < changeCount; i += 2)
  {
    code <<= 1;
    if (rcsDiff((int)rxTimings[i], (int)(delay * pro.zero.high), (int)tol) &&
        rcsDiff((int)rxTimings[i + 1], (int)(delay * pro.zero.low), (int)tol))
    {
      // bit 0
    }
    else if (rcsDiff((int)rxTimings[i], (int)(delay * pro.one.high), (int)tol) &&
             rcsDiff((int)rxTimings[i + 1], (int)(delay * pro.one.low), (int)tol))
    {
      code |= 1;
    }
    else
      return false;
  }

  if (changeCount > 7)
  {
    if (!rxAvailable) // do not overwrite an unread code
    {
      rxValue = code;
      rxBits = (uint16_t)((changeCount - 1) / 2);
      rxDelay = (uint16_t)delay;
      rxProtocol = (uint8_t)p;
      rxAvailable = true;
    }
    return true;
  }
  return false;
}

static void RCS_ISR rcsHandleInterrupt()
{
  static unsigned int changeCount = 0;
  static unsigned int repeatCount = 0;
  static unsigned long lastTime = 0;

  const unsigned long now = micros();
  const unsigned int duration = (unsigned int)(now - lastTime);

  if (duration > RCS_SEPARATION)
  {
    // a long pause may be the sync signal: same duration as the previous one
    if (rcsDiff((int)duration, (int)rxTimings[0], 200))
    {
      repeatCount++;
      changeCount--;
      if (repeatCount == 2)
      {
        for (int p = 1; p <= RCS_NB_PROTOCOLS; p++)
          if (rcsReceiveProtocol(p, changeCount))
            break;
        repeatCount = 0;
      }
    }
    changeCount = 0;
  }

  if (changeCount >= RCS_MAX_CHANGES)
  {
    changeCount = 0;
    repeatCount = 0;
  }

  rxTimings[changeCount++] = duration;
  lastTime = now;
}

// ---- TX ----

static inline bool rcsPinOk(int p)
{
#if defined(ECB_RP2)
  return ecb_rp2_pin_ok(p);
#else
  return p >= 0;
#endif
}

static void rcsTransmit(const RcsProtocol &pro, RcsPulse hl, uint32_t pulse)
{
  const uint8_t first = pro.inverted ? LOW : HIGH;
  digitalWrite(txPin, first);
  delayMicroseconds(pulse * hl.high);
  digitalWrite(txPin, first == HIGH ? LOW : HIGH);
  delayMicroseconds(pulse * hl.low);
}

static void rcsSendCode(uint32_t code, unsigned int bits)
{
  const RcsProtocol &pro = rcsProto[txProtocol - 1];
  const uint32_t pulse = txPulse > 0 ? (uint32_t)txPulse : pro.pulseLength;

  // avoid decoding our own transmission
  const bool rxWasOn = (rxPin >= 0);
  if (rxWasOn)
    detachInterrupt(digitalPinToInterrupt(rxPin));

  for (int r = 0; r < txRepeat; r++)
  {
    for (int i = (int)bits - 1; i >= 0; i--)
    {
      if (code & (1UL << i))
        rcsTransmit(pro, pro.one, pulse);
      else
        rcsTransmit(pro, pro.zero, pulse);
    }
    rcsTransmit(pro, pro.syncFactor, pulse);
  }
  digitalWrite(txPin, pro.inverted ? HIGH : LOW);

  if (rxWasOn)
    attachInterrupt(digitalPinToInterrupt(rxPin), rcsHandleInterrupt, CHANGE);
}

// Converts a tri-state string (0 F 1) to a binary code (0->00, F->01, 1->11).
static bool rcsTristateToCode(const char *s, size_t n, uint32_t *code, unsigned int *bits)
{
  if (n == 0 || n > 16)
    return false;
  uint32_t c = 0;
  for (size_t i = 0; i < n; i++)
  {
    c <<= 2;
    switch (s[i])
    {
    case '0': break;
    case 'F':
    case 'f': c |= 1; break;
    case '1': c |= 3; break;
    default: return false;
    }
  }
  *code = c;
  *bits = (unsigned int)(n * 2);
  return true;
}

static int rcsRequireTx(lua_State *L)
{
  if (txPin < 0)
    return push_error_result(L, "Transmit not enabled (call rcswitch.enableTransmit)");
  return 0;
}

static int lua_rcs_enable_transmit(lua_State *L)
{
  int pin = (int)luaL_checkinteger(L, 1);
  if (!rcsPinOk(pin))
    return push_error_result(L, "Invalid pin");
  if (pin == rxPin)
    return push_error_result(L, "Pin already used for receive");
  if (txPin >= 0 && txPin != pin)
    pinMode(txPin, INPUT);
  txPin = pin;
  pinMode(txPin, OUTPUT);
  digitalWrite(txPin, rcsProto[txProtocol - 1].inverted ? HIGH : LOW);
  return push_success_result(L);
}

static int lua_rcs_disable_transmit(lua_State *L)
{
  if (txPin >= 0)
    pinMode(txPin, INPUT);
  txPin = -1;
  return push_success_result(L);
}

static int lua_rcs_set_protocol(lua_State *L)
{
  int p = (int)luaL_checkinteger(L, 1);
  if (p < 1 || p > RCS_NB_PROTOCOLS)
    return push_error_result(L, "Protocol must be 1..11");
  txProtocol = p;
  return push_success_result(L);
}

static int lua_rcs_set_pulse_length(lua_State *L)
{
  int us = (int)luaL_checkinteger(L, 1);
  if (us < 0 || us > 20000)
    return push_error_result(L, "Pulse length must be 0..20000 us");
  txPulse = us;
  return push_success_result(L);
}

static int lua_rcs_set_repeat(lua_State *L)
{
  int n = (int)luaL_checkinteger(L, 1);
  if (n < 1 || n > 50)
    return push_error_result(L, "Repeat must be 1..50");
  txRepeat = n;
  return push_success_result(L);
}

static int lua_rcs_set_tolerance(lua_State *L)
{
  int t = (int)luaL_checkinteger(L, 1);
  if (t < 0 || t > 100)
    return push_error_result(L, "Tolerance must be 0..100");
  rxTolerance = t;
  return push_success_result(L);
}

static int lua_rcs_send(lua_State *L)
{
  if (txPin < 0)
    return rcsRequireTx(L);

  uint32_t code = 0;
  unsigned int bits = 0;

  if (lua_type(L, 1) == LUA_TSTRING)
  {
    size_t n;
    const char *s = lua_tolstring(L, 1, &n);
    if (n == 0 || n > 32)
      return push_error_result(L, "Binary string must be 1..32 chars");
    for (size_t i = 0; i < n; i++)
    {
      if (s[i] != '0' && s[i] != '1')
        return push_error_result(L, "Binary string may only contain 0 and 1");
      code = (code << 1) | (uint32_t)(s[i] - '0');
    }
    bits = (unsigned int)n;
  }
  else
  {
    code = (uint32_t)luaL_checkinteger(L, 1);
    int b = (int)luaL_checkinteger(L, 2);
    if (b < 1 || b > 32)
      return push_error_result(L, "Bit length must be 1..32");
    bits = (unsigned int)b;
  }

  rcsSendCode(code, bits);
  return push_success_result(L);
}

static int lua_rcs_send_tristate(lua_State *L)
{
  if (txPin < 0)
    return rcsRequireTx(L);
  size_t n;
  const char *s = luaL_checklstring(L, 1, &n);
  uint32_t code;
  unsigned int bits;
  if (!rcsTristateToCode(s, n, &code, &bits))
    return push_error_result(L, "Tri-state string must be 1..16 chars of 0, F, 1");
  rcsSendCode(code, bits);
  return push_success_result(L);
}

static int lua_rcs_switch_a(lua_State *L)
{
  if (txPin < 0)
    return rcsRequireTx(L);
  size_t ng, nd;
  const char *group = luaL_checklstring(L, 1, &ng);
  const char *dev = luaL_checklstring(L, 2, &nd);
  luaL_checkany(L, 3);
  bool on = lua_toboolean(L, 3) != 0;
  if (ng != 5 || nd != 5)
    return push_error_result(L, "Group and device must be 5 chars of 0/1");

  char w[13];
  char *p = w;
  for (int i = 0; i < 5; i++)
  {
    if (group[i] != '0' && group[i] != '1')
      return push_error_result(L, "Group must contain only 0 and 1");
    *p++ = (group[i] == '0') ? 'F' : '0';
  }
  for (int i = 0; i < 5; i++)
  {
    if (dev[i] != '0' && dev[i] != '1')
      return push_error_result(L, "Device must contain only 0 and 1");
    *p++ = (dev[i] == '0') ? 'F' : '0';
  }
  *p++ = on ? '0' : 'F';
  *p++ = on ? 'F' : '0';

  uint32_t code;
  unsigned int bits;
  rcsTristateToCode(w, 12, &code, &bits);
  rcsSendCode(code, bits);
  return push_success_result(L);
}

static int lua_rcs_switch_b(lua_State *L)
{
  if (txPin < 0)
    return rcsRequireTx(L);
  int address = (int)luaL_checkinteger(L, 1);
  int channel = (int)luaL_checkinteger(L, 2);
  luaL_checkany(L, 3);
  bool on = lua_toboolean(L, 3) != 0;
  if (address < 1 || address > 4 || channel < 1 || channel > 4)
    return push_error_result(L, "Address and channel must be 1..4");

  char w[13];
  char *p = w;
  for (int i = 1; i <= 4; i++)
    *p++ = (address == i) ? '0' : 'F';
  for (int i = 1; i <= 4; i++)
    *p++ = (channel == i) ? '0' : 'F';
  *p++ = 'F';
  *p++ = 'F';
  *p++ = on ? 'F' : '0';

  uint32_t code;
  unsigned int bits;
  rcsTristateToCode(w, 12, &code, &bits);
  rcsSendCode(code, bits);
  return push_success_result(L);
}

static int lua_rcs_switch_c(lua_State *L)
{
  if (txPin < 0)
    return rcsRequireTx(L);
  size_t nf;
  const char *fam = luaL_checklstring(L, 1, &nf);
  int group = (int)luaL_checkinteger(L, 2);
  int device = (int)luaL_checkinteger(L, 3);
  luaL_checkany(L, 4);
  bool on = lua_toboolean(L, 4) != 0;

  if (nf != 1)
    return push_error_result(L, "Family must be a single letter a..p");
  int f = tolower((unsigned char)fam[0]) - 'a';
  if (f < 0 || f > 15)
    return push_error_result(L, "Family must be a..p");
  if (group < 1 || group > 4 || device < 1 || device > 4)
    return push_error_result(L, "Group and device must be 1..4");

  char w[13];
  char *p = w;
  for (int i = 0; i < 4; i++)
    *p++ = (f & (1 << i)) ? 'F' : '0';
  for (int i = 0; i < 2; i++)
    *p++ = ((group - 1) & (1 << i)) ? 'F' : '0';
  for (int i = 0; i < 2; i++)
    *p++ = ((device - 1) & (1 << i)) ? 'F' : '0';
  *p++ = '0';
  *p++ = 'F';
  *p++ = 'F';
  *p++ = on ? 'F' : '0';

  uint32_t code;
  unsigned int bits;
  rcsTristateToCode(w, 12, &code, &bits);
  rcsSendCode(code, bits);
  return push_success_result(L);
}

// ---- RX ----

static int lua_rcs_enable_receive(lua_State *L)
{
  int pin = (int)luaL_checkinteger(L, 1);
  if (!rcsPinOk(pin))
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
  attachInterrupt(digitalPinToInterrupt(rxPin), rcsHandleInterrupt, CHANGE);
  return push_success_result(L);
}

static int lua_rcs_disable_receive(lua_State *L)
{
  if (rxPin >= 0)
    detachInterrupt(digitalPinToInterrupt(rxPin));
  rxPin = -1;
  rxAvailable = false;
  return push_success_result(L);
}

static int lua_rcs_on_receive(lua_State *L)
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

static int lua_rcs_available(lua_State *L)
{
  lua_pushboolean(L, rxAvailable ? 1 : 0);
  return 1;
}

// Atomically copies the received code then frees the buffer. Returns false if none.
static bool rcsTakeCode(uint32_t *v, uint16_t *bits, uint16_t *delay, uint8_t *proto)
{
  noInterrupts();
  bool ok = rxAvailable;
  if (ok)
  {
    *v = rxValue;
    *bits = rxBits;
    *delay = rxDelay;
    *proto = rxProtocol;
    rxAvailable = false;
  }
  interrupts();
  return ok;
}

static void rcsPushHex(lua_State *L, uint32_t v)
{
  char buf[11];
  snprintf(buf, sizeof(buf), "0x%08lX", (unsigned long)v);
  lua_pushstring(L, buf);
}

static int lua_rcs_get(lua_State *L)
{
  uint32_t v;
  uint16_t bits, delay;
  uint8_t proto;
  if (!rcsTakeCode(&v, &bits, &delay, &proto))
  {
    lua_pushnil(L);
    return 1;
  }
  lua_newtable(L);
  lua_pushinteger(L, (lua_Integer)v);
  lua_setfield(L, -2, "value");
  lua_pushinteger(L, bits);
  lua_setfield(L, -2, "bits");
  lua_pushinteger(L, delay);
  lua_setfield(L, -2, "delay");
  lua_pushinteger(L, proto);
  lua_setfield(L, -2, "protocol");
  rcsPushHex(L, v);
  lua_setfield(L, -2, "hex");
  return 1;
}

bool processRcswitch(void)
{
  if (rxPin < 0 || rxCbRef == LUA_NOREF || !rxAvailable)
    return false;

  uint32_t v;
  uint16_t bits, delay;
  uint8_t proto;
  if (!rcsTakeCode(&v, &bits, &delay, &proto))
    return false;

  lua_State *L = get_global_lua_state();
  if (L == nullptr)
    return false;

  lua_rawgeti(L, LUA_REGISTRYINDEX, rxCbRef);
  lua_pushinteger(L, (lua_Integer)v);
  lua_pushinteger(L, bits);
  lua_pushinteger(L, delay);
  lua_pushinteger(L, proto);
  rcsPushHex(L, v);
  callLuaFunction(L, 5, 0);
  return true;
}

// ---- Stop / module ----

void stopRcswitch(void)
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

static int lua_rcs_close(lua_State *L)
{
  stopRcswitch();
  return push_success_result(L);
}

// clang-format off
static const luaL_Reg rcswitch_lib[] = {
    {"enableTransmit",  lua_rcs_enable_transmit},
    {"disableTransmit", lua_rcs_disable_transmit},
    {"enableReceive",   lua_rcs_enable_receive},
    {"disableReceive",  lua_rcs_disable_receive},
    {"onReceive",       lua_rcs_on_receive},
    {"available",       lua_rcs_available},
    {"get",             lua_rcs_get},
    {"setProtocol",     lua_rcs_set_protocol},
    {"setPulseLength",  lua_rcs_set_pulse_length},
    {"setRepeat",       lua_rcs_set_repeat},
    {"setTolerance",    lua_rcs_set_tolerance},
    {"send",            lua_rcs_send},
    {"sendTristate",    lua_rcs_send_tristate},
    {"switchA",         lua_rcs_switch_a},
    {"switchB",         lua_rcs_switch_b},
    {"switchC",         lua_rcs_switch_c},
    {"close",           lua_rcs_close},
    {NULL, NULL}};
// clang-format on

void luaRegisterRcswitch(lua_State *L)
{
  luaL_newlib(L, rcswitch_lib);
  lua_setglobal(L, "rcswitch");
}
