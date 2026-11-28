#pragma once
#include <stdbool.h>
#include <stdint.h>
void buzzer_set_sound(uint32_t freq, uint8_t volume_percent);
void buzzer_timeout(void);
void buzzer_alarm_abort(void);
void buzzer_alarm_abort_clear(void);
bool buzzer_alarm_is_aborted(void);
