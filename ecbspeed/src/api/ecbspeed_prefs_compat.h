  #ifndef ECBSPEED_PREFS_COMPAT_H
#define ECBSPEED_PREFS_COMPAT_H

// Preferences usable identically on ESP32 and RP2040:
//  - ESP32: the real Preferences (NVS) of arduino-esp32.
//  - RP2040: a minimal shim on the emulated EEPROM of the earlephilhower core (no Preferences.h there).
//
// The shim is NOT a generic Preferences: it stores ONE integer in the emulated EEPROM and ignores the namespace/key.
// It only fits the use in ecbspeed.ino (bootPrefs / "boot_counter" / "count"). A second use on RP2040 needs the shim
// extended (different offset per instance, or a real key/value store), otherwise both would overwrite the same location.

#if defined(ARDUINO_ARCH_ESP32)

#include <Preferences.h>

#elif defined(ARDUINO_ARCH_RP2040)

#include <EEPROM.h>

class Preferences
{
public:
  void begin(const char *name, bool readOnly = false)
  {
    (void)name;
    (void)readOnly;
    if (!_started)
    {
      EEPROM.begin(kEepromSize);
      _started = true;
    }
  }

  int getInt(const char *key, int defaultValue = 0)
  {
    (void)key;
    uint32_t magic = 0;
    EEPROM.get(0, magic);
    if (magic != kMagic)
      return defaultValue;
    int value = defaultValue;
    EEPROM.get(sizeof(magic), value);
    return value;
  }

  void putInt(const char *key, int value)
  {
    (void)key;
    uint32_t magic = kMagic; // local copy: EEPROM.put() takes its argument by reference
    EEPROM.put(0, magic);
    EEPROM.put(sizeof(magic), value);
    EEPROM.commit();
  }

  void end()
  {
    // Nothing to do: the emulated EEPROM stays "started" for the whole sketch (the real Preferences closes its NVS handle here).
  }

private:
  static const uint32_t kMagic = 0xB007C0DE; // marks "valid data written"
  static const size_t kEepromSize = 16;
  bool _started = false;
};

#else
#error "ecbspeed_prefs_compat: (ESP32 / RP2040) platforms only."
#endif

#endif // ECBSPEED_PREFS_COMPAT_H
