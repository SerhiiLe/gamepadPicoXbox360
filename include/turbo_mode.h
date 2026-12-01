#ifndef TURBO_MODE_H
#define TURBO_MODE_H

#include "xinput_device.h"
#include <stdbool.h>

// Функція обробки автокліків та перехоплення керування єдиним RGB-діодом
void gamepad_turbo_process(XInputReport* report, bool* override_led, uint32_t* led_out);

bool turbo_is_stick_left_raw(void);
bool turbo_is_stick_right_raw(void);
bool turbo_is_trigger_left_instant(void);
bool turbo_is_trigger_right_instant(void);

#endif // TURBO_MODE_H
