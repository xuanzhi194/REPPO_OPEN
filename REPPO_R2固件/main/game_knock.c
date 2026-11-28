#include "game_knock.h"

#include <string.h>

void game_knock_reset(game_knock_t *filter)
{
    memset(filter, 0, sizeof(*filter));
}

bool game_knock_feed(game_knock_t *filter, const float accel_g[3], uint32_t now_ms)
{
    float dx;
    float dy;
    float dz;
    float jerk_squared;

    if (!filter->primed) {
        memcpy(filter->last, accel_g, sizeof(filter->last));
        filter->primed = true;
        return false;
    }
    dx = accel_g[0] - filter->last[0];
    dy = accel_g[1] - filter->last[1];
    dz = accel_g[2] - filter->last[2];
    memcpy(filter->last, accel_g, sizeof(filter->last));
    jerk_squared = dx * dx + dy * dy + dz * dz;
    if (jerk_squared < GAME_KNOCK_JERK_G * GAME_KNOCK_JERK_G) return false;
    if (filter->has_knock && now_ms - filter->knock_ms < GAME_KNOCK_REFRACTORY_MS) {
        return false;
    }
    filter->has_knock = true;
    filter->knock_ms = now_ms;
    return true;
}
