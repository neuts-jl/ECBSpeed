#ifndef ECBSPEED_SERVO_H
#define ECBSPEED_SERVO_H

#include <Arduino.h>
#include "../../ecbspeed.h"

#define ECBSPEED_SERVO_HANDLE "ECBSpeed.Servo"

extern const char *servo_help_text;

void luaRegisterServo(lua_State *L);

// Call regularly from the main loop (like processGpio()): generates, by software bit-banging, the RC PWM pulses
// (500-2500 us every 20 ms) of all active servos.
bool processServo(void);

// Detaches all servos and releases the pins (= servo.detachAll())
void stopServo(void);

#endif // ECBSPEED_SERVO_H
