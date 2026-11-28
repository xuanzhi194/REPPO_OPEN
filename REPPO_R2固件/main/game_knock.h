/** Tap detector for games: a sharp change between two accelerometer samples.
 *  Pure C, fed by the IMU task at about 100 Hz. No I2C, LVGL or RTOS calls. */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Sample-to-sample change, in g, that counts as a knock. Tilting the device
 * to aim changes far less than this between two 10 ms samples. */
#define GAME_KNOCK_JERK_G        0.35f
/* One tap rings for a while: ignore everything this soon after a knock. */
#define GAME_KNOCK_REFRACTORY_MS 140u

typedef struct {
    float last[3];
    uint32_t knock_ms;
    bool primed;
    bool has_knock;
} game_knock_t;

void game_knock_reset(game_knock_t *filter);

/* Returns true once per knock. now_ms may wrap. */
bool game_knock_feed(game_knock_t *filter, const float accel_g[3], uint32_t now_ms);

#ifdef __cplusplus
}
#endif
