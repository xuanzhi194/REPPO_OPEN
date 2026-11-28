#pragma once

#include "lvgl.h"
#include "mole_game.h"

/* now_ms only drives ambient motion (clouds, blinking, sparkles). */
void mole_render(lv_draw_ctx_t *ctx, const lv_area_t *bounds,
                 const mole_game_t *game, uint8_t selection,
                 uint32_t phase_age_ms, uint32_t now_ms);

/* A mole peeking out of a mound, for the selector card. base_y is the ground. */
void mole_render_icon(lv_draw_ctx_t *ctx, const lv_area_t *bounds,
                      int centre_x, int base_y, uint32_t now_ms);
