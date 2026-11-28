#ifndef TIMING_FLIP_CLOCK_H
#define TIMING_FLIP_CLOCK_H

#include "lvgl.h"

/* The Guider label owns the clock and keeps its existing screen entrance animation. */
void timing_flip_clock_attach(lv_obj_t *time_label);
void timing_flip_clock_set(lv_obj_t *time_label, int hour, int minute);

#endif
