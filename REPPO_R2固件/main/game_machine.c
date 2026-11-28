/* screen_game adapter. All UI state belongs to the main/LVGL task; no worker
 * touches LVGL. The Guider screen is only a host for our own draw object. */
#include "game_machine.h"
#include "game_score_storage.h"
#include "dino_game.h"
#include "dino_render.h"
#include "tilt_game.h"
#include "tilt_render.h"
#include "mole_game.h"
#include "mole_render.h"
#include "imu_motion.h"
#include "custom.h"
#include "gui_guider.h"
#include <math.h>
#include <string.h>
#ifdef ESP_PLATFORM
#include "esp_random.h"
#include "ws2812b.h"
#include "buzzer.h"
/* From app_globals.h, which pulls in FreeRTOS; this file also builds on the host. */
extern volatile bool buzzer_timeout_task_running;
#endif

#define GAME_FRAME_MS  33
#define GAME_INPUT_GUARD_MS  220
#define GAME_CATALOG_COUNT  3
#define SELECT_TILT_ENTER  0.20f
#define SELECT_TILT_HOLD_MS  160
#define SELECT_TILT_REPEAT_MS  450
#define GAME_SFX_VOLUME  30
/* The rest pose is re-read during READY?, until this much of the intro is left. */
#define MOLE_CALIBRATE_UNTIL_MS  350
/* A knock shakes the accelerometer: aim from before it, then hold still a moment. */
#define MOLE_AIM_HISTORY  3
#define MOLE_AIM_HOLD_MS  150
/* Pressing the knob also jolts the case; one press must not count twice. */
#define MOLE_SOURCE_GUARD_MS  350
#define MOLE_RESULT_GUARD_MS  900
#define MOLE_CARD_ANIM_MS  6000

typedef enum {
    GAME_ROOM_SELECT = 0,
    GAME_ROOM_DINO,
    GAME_ROOM_TILT,
    GAME_ROOM_MOLE,
} game_room_t;

typedef enum {
    WHACK_CLICK = 0,
    WHACK_KNOCK,
} whack_source_t;

typedef struct {
    uint16_t freq;   /* 0 is a rest */
    uint16_t ms;     /* 0 ends the tune */
} game_note_t;

static const game_note_t SFX_READY[] = {{784, 90}, {0, 0}};
static const game_note_t SFX_GO[] = {{1047, 70}, {1568, 150}, {0, 0}};
static const game_note_t SFX_POP[] = {{660, 16}, {0, 0}};
static const game_note_t SFX_HIT[] = {{1319, 26}, {1976, 26}, {2637, 40}, {0, 0}};
static const game_note_t SFX_COMBO[] = {{1568, 40}, {2093, 40}, {2637, 40}, {3136, 60}, {0, 0}};
static const game_note_t SFX_GOLD[] = {{2093, 45}, {2637, 45}, {3136, 45}, {4186, 90}, {0, 0}};
static const game_note_t SFX_CRACK[] = {{988, 24}, {740, 36}, {0, 0}};
static const game_note_t SFX_MISS[] = {{311, 45}, {0, 0}};
static const game_note_t SFX_BOMB[] = {{233, 70}, {175, 90}, {131, 150}, {0, 0}};
static const game_note_t SFX_FEVER[] = {{1319, 55}, {1568, 55}, {1976, 55}, {2637, 55},
                                        {3136, 130}, {0, 0}};
static const game_note_t SFX_TICK[] = {{1760, 28}, {0, 0}};
static const game_note_t SFX_TIME_UP[] = {{1568, 110}, {1319, 110}, {1047, 110}, {784, 240},
                                          {0, 0}};
static const game_note_t SFX_RECORD[] = {{1047, 90}, {1319, 90}, {1568, 90}, {2093, 90},
                                         {1568, 70}, {2093, 220}, {0, 0}};

static struct {
    lv_obj_t *screen;
    lv_obj_t *stage;
    lv_group_t *group;
    lv_timer_t *timer;
    game_room_t room;
    uint8_t catalog;
    uint8_t selection;
    dino_game_t model;
    tilt_game_t tilt;
    mole_game_t mole;
    imu_sample_t rest;
    float tilt_x;
    float tilt_y;
    int8_t tilt_want;
    uint32_t tilt_hold_tick;
    uint32_t last_frame;
    uint32_t phase_tick;
    uint32_t jump_tick;
    uint32_t milestone_tick;
    uint32_t input_tick;
    float aim_hist_x[MOLE_AIM_HISTORY];
    float aim_hist_y[MOLE_AIM_HISTORY];
    uint32_t knock_seen;
    uint32_t aim_hold_tick;
    uint32_t whack_tick;
    uint32_t mole_fx_tick;
    uint32_t mole_fx_events;
    uint8_t whack_source;
    bool aim_hold;
    bool has_whack;
    bool has_mole_fx;
    bool fresh_rest;
    bool tilt_stepped;
    bool rest_ok;
    bool has_jump;
    bool has_milestone;
    bool active;
    bool leaving;
    bool exit_requested;
} s_game;
static bool s_led_release_pending;
static volatile bool s_game_open;
/* Buzzer tune. Queued under the LVGL lock, played from the main loop outside it. */
static struct {
    const game_note_t *notes;
    uint32_t note_tick;
    uint8_t index;
    uint8_t priority;
    bool fresh;
    bool sounding;
} s_sfx;

static void game_timer_cb(lv_timer_t *timer);
static void game_stage_event(lv_event_t *event);
static void game_screen_event(lv_event_t *event);
static void game_turn(lv_group_t *group, bool forward);

bool game_machine_is_open(void)
{
    return s_game_open;
}

static bool game_visible(void)
{
    return s_game.active && !s_game.leaving && s_game.stage != NULL &&
           s_game.screen != NULL && lv_scr_act() == s_game.screen;
}

static bool game_is_running(void)
{
    return (s_game.room == GAME_ROOM_DINO && s_game.model.phase == DINO_PHASE_RUNNING) ||
           (s_game.room == GAME_ROOM_TILT && s_game.tilt.phase == TILT_PHASE_RUNNING) ||
           (s_game.room == GAME_ROOM_MOLE && s_game.mole.phase == MOLE_PHASE_RUNNING);
}

static bool game_is_over(void)
{
    return (s_game.room == GAME_ROOM_DINO && s_game.model.phase == DINO_PHASE_GAME_OVER) ||
           (s_game.room == GAME_ROOM_TILT && s_game.tilt.phase == TILT_PHASE_GAME_OVER) ||
           (s_game.room == GAME_ROOM_MOLE && s_game.mole.phase == MOLE_PHASE_GAME_OVER);
}

static void game_pause_room(void)
{
    if (s_game.room == GAME_ROOM_DINO) dino_game_pause(&s_game.model);
    else if (s_game.room == GAME_ROOM_TILT) tilt_game_pause(&s_game.tilt);
    else if (s_game.room == GAME_ROOM_MOLE) mole_game_pause(&s_game.mole);
}

static void game_offer_scores(void)
{
    game_score_storage_offer(s_game.model.best);
    game_score_storage_tilt_offer(s_game.tilt.best);
    game_score_storage_mole_offer(s_game.mole.best);
}

/* A higher-priority tune may cut in; a lower one is simply dropped. */
static void sfx_play(const game_note_t *notes, uint8_t priority)
{
    if (s_sfx.notes != NULL && priority < s_sfx.priority) return;
    s_sfx.notes = notes;
    s_sfx.priority = priority;
    s_sfx.index = 0;
    s_sfx.fresh = true;
}

static void game_set_paper(uint32_t color)
{
    if (s_game.screen == NULL) return;
    lv_obj_set_style_bg_color(s_game.screen, lv_color_hex(color), LV_PART_MAIN);
}

static void game_detach_input(void)
{
    if (s_game.group == NULL) return;
    lv_group_set_edge_cb(s_game.group, NULL);
    lv_indev_t *input = NULL;
    while ((input = lv_indev_get_next(input)) != NULL) {
        /* A new page may already own the device: never rebind it in that case. */
        if (input->group == s_game.group) {
            /* Abort any in-progress release/encoder step before freeing its group. */
            lv_indev_reset(input, NULL);
            lv_indev_wait_release(input);
            lv_indev_set_group(input, g);
        }
    }
    lv_group_del(s_game.group);
    s_game.group = NULL;
}

static void game_stop(void)
{
    if (s_game.timer != NULL) {
        lv_timer_del(s_game.timer);
        s_game.timer = NULL;
    }
    game_offer_scores();
    s_game.active = false;
    s_game_open = false;
    s_led_release_pending = true;
    s_sfx.notes = NULL;
    game_detach_input();
}

static void game_phase_changed(void)
{
    if (!game_is_running()) {
        /* Pause/game-over checkpoint: RAM only while LVGL holds its mutex. */
        game_offer_scores();
    }
    s_game.phase_tick = lv_tick_get();
    s_game.last_frame = s_game.phase_tick;
    s_game.selection = 0;
    s_game.has_jump = false;
    s_game.has_milestone = false;
    if (s_game.stage != NULL) lv_obj_invalidate(s_game.stage);
}

static void game_turn(lv_group_t *group, bool forward)
{
    (void)forward;
    if (group != s_game.group || !game_visible() ||
        lv_tick_elaps(s_game.input_tick) < GAME_INPUT_GUARD_MS) return;
    if (game_is_running()) {
        game_pause_room();
        game_phase_changed();
    } else {
        s_game.selection ^= 1U;
        lv_obj_invalidate(s_game.stage);
    }
}

void screen_game_buttion_add(void)
{
    if (!game_visible() || s_game.group != NULL) return;
    s_game.group = lv_group_create();
    lv_group_set_wrap(s_game.group, false);
    lv_group_add_obj(s_game.group, s_game.stage);
    lv_group_focus_obj(s_game.stage);
    lv_group_set_edge_cb(s_game.group, game_turn);
    lv_indev_t *input = NULL;
    while ((input = lv_indev_get_next(input)) != NULL) {
        if (lv_indev_get_type(input) == LV_INDEV_TYPE_KEYPAD ||
            lv_indev_get_type(input) == LV_INDEV_TYPE_ENCODER) {
            lv_indev_wait_release(input);
            lv_indev_set_group(input, s_game.group);
        }
    }
}

static uint32_t game_seed(void)
{
    uint32_t seed = lv_tick_get() ^ 0x52455050U;
#ifdef ESP_PLATFORM
    seed ^= esp_random();
#endif
    return seed;
}

/* Fresh adapter state for a mole round: old knocks and aim must not leak in. */
static void mole_round_reset(void)
{
    s_game.knock_seen = imu_motion_knock_count();
    s_game.aim_hold = false;
    s_game.has_whack = false;
    s_game.has_mole_fx = false;
    s_game.fresh_rest = true;
    s_game.tilt_x = s_game.tilt_y = 0.0f;
    memset(s_game.aim_hist_x, 0, sizeof(s_game.aim_hist_x));
    memset(s_game.aim_hist_y, 0, sizeof(s_game.aim_hist_y));
    sfx_play(SFX_READY, 4);
}

static void enter_catalog(bool start)
{
    uint32_t seed = game_seed();
    if (s_game.catalog == 0) {
        s_game.room = GAME_ROOM_DINO;
        dino_game_init(&s_game.model, seed, game_score_storage_best());
        if (start) dino_game_start(&s_game.model);
        game_set_paper(0xF5F5EB);
    } else if (s_game.catalog == 1) {
        s_game.room = GAME_ROOM_TILT;
        tilt_game_init(&s_game.tilt, seed, game_score_storage_tilt_best());
        if (start) tilt_game_start(&s_game.tilt);
        game_set_paper(0x0B1724);
    } else {
        s_game.room = GAME_ROOM_MOLE;
        mole_game_init(&s_game.mole, seed, game_score_storage_mole_best());
        if (start) {
            mole_game_start(&s_game.mole);
            mole_round_reset();
        }
        game_set_paper(0x8ADB5E);
    }
    game_phase_changed();
}

static void mole_feedback(uint32_t events, uint32_t now)
{
    if (events == 0u) return;
    if (events & (MOLE_EVENT_HIT | MOLE_EVENT_CRACK | MOLE_EVENT_BOMB | MOLE_EVENT_MISS)) {
        s_game.mole_fx_events = events;
        s_game.mole_fx_tick = now;
        s_game.has_mole_fx = true;
    }
    if (events & MOLE_EVENT_TIME_UP) sfx_play(s_game.mole.new_best ? SFX_RECORD : SFX_TIME_UP, 9);
    else if (events & MOLE_EVENT_BOMB) sfx_play(SFX_BOMB, 8);
    else if (events & MOLE_EVENT_FEVER) sfx_play(SFX_FEVER, 7);
    else if (events & MOLE_EVENT_GOLD) sfx_play(SFX_GOLD, 6);
    else if (events & MOLE_EVENT_COMBO) sfx_play(SFX_COMBO, 5);
    else if (events & MOLE_EVENT_HIT) sfx_play(SFX_HIT, 4);
    else if (events & MOLE_EVENT_CRACK) sfx_play(SFX_CRACK, 4);
    else if (events & MOLE_EVENT_GO) sfx_play(SFX_GO, 4);
    else if (events & MOLE_EVENT_MISS) sfx_play(SFX_MISS, 3);
    else if (events & MOLE_EVENT_TICK) sfx_play(SFX_TICK, 2);
    else if (events & MOLE_EVENT_POP) sfx_play(SFX_POP, 1);
}

static void mole_whack(whack_source_t source, uint32_t now)
{
    uint32_t events;
    if (s_game.has_whack && source != (whack_source_t)s_game.whack_source &&
        now - s_game.whack_tick < MOLE_SOURCE_GUARD_MS) {
        return;   /* the same press, felt by the other sensor */
    }
    events = mole_game_whack(&s_game.mole);
    if (!(events & MOLE_EVENT_WHACK)) return;
    s_game.whack_source = (uint8_t)source;
    s_game.whack_tick = now;
    s_game.has_whack = true;
    mole_feedback(events, now);
}

static void game_click(void)
{
    if (!game_visible() || lv_tick_elaps(s_game.input_tick) < GAME_INPUT_GUARD_MS) return;
    if (s_game.room == GAME_ROOM_SELECT) {
        if (s_game.selection == 1) {
            s_game.exit_requested = true;
            s_game.leaving = true;
            game_stop();
            return;
        }
        enter_catalog(true);
        idle_sleep_note_activity();
        lv_obj_invalidate(s_game.stage);
        return;
    }
    if (s_game.room == GAME_ROOM_DINO && s_game.model.phase == DINO_PHASE_RUNNING) {
        if (dino_game_jump(&s_game.model)) {
            s_game.jump_tick = lv_tick_get();
            s_game.has_jump = true;
        }
    } else if (s_game.room == GAME_ROOM_TILT && s_game.tilt.phase == TILT_PHASE_RUNNING) {
        tilt_game_pause(&s_game.tilt);
        game_phase_changed();
    } else if (s_game.room == GAME_ROOM_MOLE && s_game.mole.phase == MOLE_PHASE_RUNNING) {
        /* The knob is the fallback hammer when a knock is not picked up. */
        mole_whack(WHACK_CLICK, lv_tick_get());
    } else {
        /* Frantic whacking at the buzzer must not skip the result card. */
        uint32_t ready_guard = !game_is_over() ? 0 :
                               s_game.room == GAME_ROOM_MOLE ? MOLE_RESULT_GUARD_MS : 300;
        if (ready_guard && lv_tick_elaps(s_game.phase_tick) < ready_guard) return;
        if (s_game.selection == 1) {
            s_game.exit_requested = true;
            s_game.leaving = true;
            game_stop();
            return;
        }
        if (s_game.room == GAME_ROOM_DINO) {
            if (s_game.model.phase == DINO_PHASE_PAUSED) dino_game_resume(&s_game.model);
            else dino_game_start(&s_game.model);
        } else if (s_game.room == GAME_ROOM_TILT) {
            if (s_game.tilt.phase == TILT_PHASE_PAUSED) tilt_game_resume(&s_game.tilt);
            else tilt_game_start(&s_game.tilt);
        } else {
            if (s_game.mole.phase == MOLE_PHASE_PAUSED) mole_game_resume(&s_game.mole);
            else mole_game_start(&s_game.mole);
            mole_round_reset();
        }
        game_phase_changed();
        idle_sleep_note_activity();
    }
    lv_obj_invalidate(s_game.stage);
}

static void sample_tilt(void)
{
    imu_sample_t sample;
    float ax;
    float ay;
    imu_motion_latest(&sample);
    if (!sample.valid) {
        s_game.tilt_x *= 0.85f;
        s_game.tilt_y *= 0.85f;
        return;
    }
    if (!s_game.rest_ok) {
        float mag = sqrtf(sample.accel_g[0] * sample.accel_g[0] +
                          sample.accel_g[1] * sample.accel_g[1] +
                          sample.accel_g[2] * sample.accel_g[2]);
        if (mag > 0.65f && mag < 1.35f) {
            s_game.rest = sample;
            s_game.rest_ok = true;
        }
        return;
    }
    /* Desk-rest subtracted. accel[0] is left/right, accel[1] is toward/away. */
    ax = sample.accel_g[0] - s_game.rest.accel_g[0];
    ay = sample.accel_g[1] - s_game.rest.accel_g[1];
    s_game.tilt_x += (ax - s_game.tilt_x) * 0.28f;
    s_game.tilt_y += (ay - s_game.tilt_y) * 0.28f;
}

/* Tilt and hold to step one card; keep holding to step again. */
static void select_poll_tilt(uint32_t now)
{
    int want;
    int next;

    sample_tilt();
    want = s_game.tilt_x > SELECT_TILT_ENTER ? 1 :
           s_game.tilt_x < -SELECT_TILT_ENTER ? -1 : 0;
    if (want == 0) {
        s_game.tilt_want = 0;
        return;
    }
    if (want != s_game.tilt_want) {
        s_game.tilt_want = (int8_t)want;
        s_game.tilt_hold_tick = now;
        s_game.tilt_stepped = false;
        return;
    }
    if (now - s_game.tilt_hold_tick <
        (s_game.tilt_stepped ? SELECT_TILT_REPEAT_MS : SELECT_TILT_HOLD_MS)) {
        return;
    }
    s_game.tilt_hold_tick = now;
    s_game.tilt_stepped = true;
    next = (int)s_game.catalog + want;
    if (next >= 0 && next < GAME_CATALOG_COUNT) {
        s_game.catalog = (uint8_t)next;
        idle_sleep_note_activity();
    }
}

/* While READY? shows, whatever way the player holds the device becomes level. */
static void mole_calibrate(void)
{
    imu_sample_t sample;
    imu_motion_latest(&sample);
    if (sample.valid) {
        float mag = sqrtf(sample.accel_g[0] * sample.accel_g[0] +
                          sample.accel_g[1] * sample.accel_g[1] +
                          sample.accel_g[2] * sample.accel_g[2]);
        if (mag > 0.65f && mag < 1.35f) {
            if (!s_game.rest_ok || s_game.fresh_rest) {
                s_game.rest = sample;
                s_game.rest_ok = true;
                s_game.fresh_rest = false;
            } else {
                for (int axis = 0; axis < 3; ++axis) {
                    s_game.rest.accel_g[axis] +=
                        (sample.accel_g[axis] - s_game.rest.accel_g[axis]) * 0.35f;
                }
            }
        }
    }
    s_game.tilt_x = s_game.tilt_y = 0.0f;
    memset(s_game.aim_hist_x, 0, sizeof(s_game.aim_hist_x));
    memset(s_game.aim_hist_y, 0, sizeof(s_game.aim_hist_y));
}

static void mole_frame(uint32_t now, uint32_t elapsed)
{
    uint32_t knocks = imu_motion_knock_count();
    bool knocked = knocks != s_game.knock_seen;
    uint32_t events;

    s_game.knock_seen = knocks;
    if (s_game.mole.intro_ms > MOLE_CALIBRATE_UNTIL_MS) {
        mole_calibrate();
        knocked = false;
    } else if (knocked) {
        /* The jolt is already in the newest samples: go back to before it. */
        s_game.tilt_x = s_game.aim_hist_x[MOLE_AIM_HISTORY - 1];
        s_game.tilt_y = s_game.aim_hist_y[MOLE_AIM_HISTORY - 1];
        for (int i = 0; i < MOLE_AIM_HISTORY; ++i) {
            s_game.aim_hist_x[i] = s_game.tilt_x;
            s_game.aim_hist_y[i] = s_game.tilt_y;
        }
        s_game.aim_hold = true;
        s_game.aim_hold_tick = now;
    } else if (s_game.aim_hold && now - s_game.aim_hold_tick < MOLE_AIM_HOLD_MS) {
        /* Still ringing: keep the hammer where it is. */
    } else {
        s_game.aim_hold = false;
        sample_tilt();
        for (int i = MOLE_AIM_HISTORY - 1; i > 0; --i) {
            s_game.aim_hist_x[i] = s_game.aim_hist_x[i - 1];
            s_game.aim_hist_y[i] = s_game.aim_hist_y[i - 1];
        }
        s_game.aim_hist_x[0] = s_game.tilt_x;
        s_game.aim_hist_y[0] = s_game.tilt_y;
    }
    mole_game_aim(&s_game.mole, s_game.tilt_x, -s_game.tilt_y);
    if (knocked) mole_whack(WHACK_KNOCK, now);
    events = mole_game_step(&s_game.mole, elapsed);
    mole_feedback(events, now);
    if (events & MOLE_EVENT_TIME_UP) game_phase_changed();
}

static void game_stage_event(lv_event_t *event)
{
    if (lv_event_get_target(event) != s_game.stage) return;
    switch (lv_event_get_code(event)) {
    case LV_EVENT_DRAW_MAIN: {
        lv_area_t bounds;
        lv_obj_get_coords(s_game.stage, &bounds);
        uint32_t milestone_age = lv_tick_elaps(s_game.milestone_tick);
        uint32_t remaining = s_game.has_milestone && milestone_age < 900 ? 900 - milestone_age : 0;
        if (s_game.room == GAME_ROOM_SELECT) {
            const uint32_t best[GAME_CATALOG_COUNT] = {
                s_game.model.best, s_game.tilt.best, s_game.mole.best,
            };
            game_select_render(lv_event_get_draw_ctx(event), &bounds,
                               s_game.catalog, s_game.selection, s_game.tilt_x, best,
                               lv_tick_elaps(s_game.phase_tick));
        } else if (s_game.room == GAME_ROOM_MOLE) {
            mole_render(lv_event_get_draw_ctx(event), &bounds, &s_game.mole,
                        s_game.selection, lv_tick_elaps(s_game.phase_tick), lv_tick_get());
        } else if (s_game.room == GAME_ROOM_TILT) {
            tilt_render(lv_event_get_draw_ctx(event), &bounds, &s_game.tilt,
                        s_game.selection, lv_tick_elaps(s_game.phase_tick), remaining);
        } else {
            dino_render(lv_event_get_draw_ctx(event), &bounds, &s_game.model,
                        s_game.selection, lv_tick_elaps(s_game.phase_tick), remaining);
        }
        break;
    }
    case LV_EVENT_CLICKED:
        game_click();
        break;
    case LV_EVENT_KEY: {
        uint32_t key = lv_event_get_key(event);
        if (key == LV_KEY_LEFT || key == LV_KEY_RIGHT) game_turn(s_game.group, key == LV_KEY_RIGHT);
        else if (key == LV_KEY_ESC && game_visible()) {
            if (game_is_running()) {
                game_pause_room();
                game_phase_changed();
            } else {
                s_game.selection = 1;
                game_click();
            }
        }
        break;
    }
    case LV_EVENT_DELETE:
        /* Guider cleans children before the screen's delayed UNLOAD/DELETE. */
        game_stop();
        s_game.stage = NULL;
        s_game.leaving = true;
        break;
    default:
        break;
    }
}

static void game_screen_event(lv_event_t *event)
{
    if (lv_event_get_target(event) != s_game.screen) return;
    lv_event_code_t code = lv_event_get_code(event);
    if (code == LV_EVENT_DELETE) {
        lv_obj_t *old = s_game.screen;
        game_stop();
        memset(&s_game, 0, sizeof(s_game));
        s_game_open = false;
        if (guider_ui.screen_game == old) {
            guider_ui.screen_game = NULL;
            guider_ui.screen_game_del = true;
        }
    } else if (code == LV_EVENT_SCREEN_UNLOAD_START) {
        s_game.leaving = true;
        game_stop();
    } else if (code == LV_EVENT_SCREEN_LOAD_START) {
        s_game.leaving = false;
    }
}

void screen_game_custom_init(void)
{
    lv_obj_t *screen = guider_ui.screen_game;
    if (screen == NULL || !lv_obj_is_valid(screen)) return;
    if (s_game.screen != screen) {
        /* Bind even during the incoming fade, before taking over any input. */
        if (s_game.screen != NULL) game_stop();
        s_game.screen = screen;
        s_game.stage = NULL;
        s_game.leaving = false;
        s_game.exit_requested = false;
        lv_obj_add_event_cb(screen, game_screen_event, LV_EVENT_ALL, NULL);
    }
    if (s_game.leaving || s_game.active || lv_scr_act() != screen) return;
    dino_game_init(&s_game.model, game_seed(), game_score_storage_best());
    tilt_game_init(&s_game.tilt, game_seed() ^ 0x7f4a7c15u, game_score_storage_tilt_best());
    mole_game_init(&s_game.mole, game_seed() ^ 0x2545f491u, game_score_storage_mole_best());
    s_game.room = GAME_ROOM_SELECT;
    s_game.catalog = 0;
    s_game.selection = 0;
    s_game.rest_ok = false;
    s_game.tilt_x = s_game.tilt_y = 0.0f;
    s_game.tilt_want = 0;
    s_game.tilt_stepped = false;
    s_game.has_jump = s_game.has_milestone = false;
    s_game.input_tick = s_game.phase_tick = s_game.last_frame = lv_tick_get();
    s_game.active = true;
    s_game_open = true;
    game_set_paper(0x0B1724);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_pad_all(screen, 0, LV_PART_MAIN);
    lv_obj_set_style_border_width(screen, 0, LV_PART_MAIN);
    lv_obj_clear_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    if (s_game.stage == NULL) {
        s_game.stage = lv_obj_create(screen);
        lv_obj_remove_style_all(s_game.stage);
        lv_obj_set_pos(s_game.stage, 0, 0);
        lv_obj_set_size(s_game.stage, 320, 170);
        lv_obj_clear_flag(s_game.stage, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_SCROLL_ON_FOCUS);
        lv_obj_add_flag(s_game.stage, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(s_game.stage, game_stage_event, LV_EVENT_ALL, NULL);
    }
    s_game.timer = lv_timer_create(game_timer_cb, GAME_FRAME_MS, NULL);
    screen_game_buttion_add();
    lv_obj_invalidate(s_game.stage);
}

static void game_timer_cb(lv_timer_t *timer)
{
    (void)timer;
    if (!game_visible()) return;
    uint32_t now = lv_tick_get();
    uint32_t elapsed = now - s_game.last_frame;
    s_game.last_frame = now;
    if (s_game.room == GAME_ROOM_SELECT) {
        select_poll_tilt(now);
        lv_obj_invalidate(s_game.stage);
        return;
    }
    if (s_game.room == GAME_ROOM_TILT && s_game.tilt.phase == TILT_PHASE_RUNNING) {
        uint32_t events;
        idle_sleep_note_activity();
        sample_tilt();
        tilt_game_steer(&s_game.tilt, s_game.tilt_x, -s_game.tilt_y);
        events = tilt_game_step(&s_game.tilt, elapsed);
        if (events & TILT_EVENT_HIT) {
            game_phase_changed();
        } else if (events & (TILT_EVENT_MILESTONE | TILT_EVENT_STAR | TILT_EVENT_CLEAR)) {
            s_game.has_milestone = (events & TILT_EVENT_MILESTONE) != 0;
            if (s_game.has_milestone || (events & TILT_EVENT_STAR)) {
                s_game.milestone_tick = now;
                s_game.has_milestone = true;
            }
        }
        lv_obj_invalidate(s_game.stage);
    } else if (s_game.room == GAME_ROOM_DINO && s_game.model.phase == DINO_PHASE_RUNNING) {
        idle_sleep_note_activity();
        uint32_t events = dino_game_step(&s_game.model, elapsed);
        if (events & DINO_EVENT_HIT) {
            game_phase_changed();
        } else if (events & DINO_EVENT_MILESTONE) {
            s_game.has_milestone = true;
            s_game.milestone_tick = now;
        }
        lv_obj_invalidate(s_game.stage);
    } else if (s_game.room == GAME_ROOM_MOLE && s_game.mole.phase == MOLE_PHASE_RUNNING) {
        idle_sleep_note_activity();
        mole_frame(now, elapsed);
        lv_obj_invalidate(s_game.stage);
    } else if (s_game.room == GAME_ROOM_MOLE) {
        /* Cards animate for a while, then rest so the screen can go to sleep. */
        if (lv_tick_elaps(s_game.phase_tick) < MOLE_CARD_ANIM_MS) lv_obj_invalidate(s_game.stage);
    } else if (game_is_over() && lv_tick_elaps(s_game.phase_tick) < 600) {
        lv_obj_invalidate(s_game.stage);
    }
}

void game_machine_poll(void)
{
    if (s_game.exit_requested) {
        s_game.exit_requested = false;
        if (s_game.screen != NULL && lv_scr_act() == s_game.screen) {
            ui_load_scr_animation(&guider_ui, &guider_ui.screen_main,
                                   guider_ui.screen_main_del, &guider_ui.screen_game_del,
                                  setup_scr_screen_main, LV_SCR_LOAD_ANIM_FADE_ON,
                                  100, 100, true, true);
        }
        return;
    }
    /* Detect screens made by freshly exported Guider code, without events edits. */
    screen_game_custom_init();
    /* A startup NVS read may have recovered on a later storage poll. */
    uint32_t best = game_score_storage_best();
    uint32_t tilt_best = game_score_storage_tilt_best();
    uint32_t mole_best = game_score_storage_mole_best();
    if (s_game.active && best > s_game.model.best) {
        s_game.model.best = best;
        if (s_game.stage != NULL) lv_obj_invalidate(s_game.stage);
    }
    if (s_game.active && tilt_best > s_game.tilt.best) {
        s_game.tilt.best = tilt_best;
        if (s_game.stage != NULL) lv_obj_invalidate(s_game.stage);
    }
    if (s_game.active && mole_best > s_game.mole.best) {
        s_game.mole.best = mole_best;
        if (s_game.stage != NULL) lv_obj_invalidate(s_game.stage);
    }
}

void game_machine_storage_poll(void)
{
    /* Same main task as LVGL, but outside its lock and outside running frames. */
    if (s_game.active && game_is_running()) return;
    game_score_storage_poll(lv_tick_get());
}

#ifdef ESP_PLATFORM
/* Runs in the main loop outside the LVGL lock, so note lengths do not depend on frames. */
static void sfx_poll(uint32_t now)
{
    const game_note_t *note;

    if (buzzer_timeout_task_running) {
        /* The pomodoro alarm owns the buzzer; never talk over it or cut it off. */
        s_sfx.notes = NULL;
        s_sfx.sounding = false;
        return;
    }
    if (s_sfx.notes == NULL) {
        if (s_sfx.sounding) {
            buzzer_set_sound(2000, 0);
            s_sfx.sounding = false;
        }
        return;
    }
    if (!s_sfx.fresh) {
        if (now - s_sfx.note_tick < s_sfx.notes[s_sfx.index].ms) return;
        ++s_sfx.index;
    }
    s_sfx.fresh = false;
    note = &s_sfx.notes[s_sfx.index];
    if (note->ms == 0u) {
        s_sfx.notes = NULL;
        buzzer_set_sound(2000, 0);
        s_sfx.sounding = false;
        return;
    }
    s_sfx.note_tick = now;
    buzzer_set_sound(note->freq != 0u ? note->freq : 2000, note->freq != 0u ? GAME_SFX_VOLUME : 0);
    s_sfx.sounding = note->freq != 0u;
}

static void led_wheel(unsigned hue, unsigned level, uint8_t out[3])
{
    unsigned part = (hue % 360u) / 120u;
    unsigned mix = ((hue % 360u) % 120u) * level / 120u;
    out[part] = (uint8_t)(level - mix);
    out[(part + 1u) % 3u] = (uint8_t)mix;
    out[(part + 2u) % 3u] = 0;
}

static void mole_leds(uint8_t rgb[10][3], uint32_t now, uint32_t phase_age)
{
    const mole_game_t *mole = &s_game.mole;
    uint32_t fx_age = now - s_game.mole_fx_tick;
    uint32_t fx = s_game.has_mole_fx ? s_game.mole_fx_events : 0u;
    /* Ten LEDs across three columns of holes: 1-2, 4-5, 7-8. */
    int lamp = 1 + (int)(mole->swing_hole % MOLE_COLS) * 3;
    int aim = 1 + (int)(mole->target % MOLE_COLS) * 3;

    if (mole->phase == MOLE_PHASE_GAME_OVER) {
        unsigned level = phase_age < 1300u ? (1300u - phase_age) * 40u / 1300u : 0u;
        for (int i = 0; i < 10; ++i) {
            if (mole->new_best) {
                led_wheel((unsigned)i * 36u + now / 3u, level, rgb[i]);
            } else {
                rgb[i][0] = (uint8_t)level;
                rgb[i][1] = (uint8_t)(level / 2u);
            }
        }
    } else if (mole->phase != MOLE_PHASE_RUNNING) {
        unsigned level = phase_age < 1000u ? (1000u - phase_age) * 20u / 1000u : 0u;
        rgb[4][0] = rgb[5][0] = (uint8_t)level;
        rgb[4][1] = rgb[5][1] = (uint8_t)(level / 2u);
    } else if ((fx & MOLE_EVENT_BOMB) && fx_age < 420u) {
        unsigned level = ((fx_age / 70u) & 1u) ? 8u : 56u;
        for (int i = 0; i < 10; ++i) rgb[i][0] = (uint8_t)level;
    } else if ((fx & MOLE_EVENT_GOLD) && fx_age < 380u) {
        unsigned level = (380u - fx_age) * 52u / 380u;
        for (int i = 0; i < 10; ++i) {
            rgb[i][0] = (uint8_t)level;
            rgb[i][1] = (uint8_t)(level * 3u / 5u);
        }
    } else if ((fx & MOLE_EVENT_HIT) && fx_age < 270u) {
        /* A ripple runs outward from the column that was hit. */
        int ring = (int)(fx_age / 45u);
        for (int i = 0; i < 10; ++i) {
            int distance = i < lamp ? lamp - i : i > lamp + 1 ? i - lamp - 1 : 0;
            if (distance == ring) {
                rgb[i][0] = 34;
                rgb[i][1] = 46;
                rgb[i][2] = 6;
            }
        }
    } else if ((fx & MOLE_EVENT_CRACK) && fx_age < 200u) {
        rgb[lamp][2] = rgb[lamp + 1][2] = 44;
        rgb[lamp][1] = rgb[lamp + 1][1] = 14;
    } else if ((fx & MOLE_EVENT_MISS) && fx_age < 180u) {
        rgb[lamp][0] = rgb[lamp + 1][0] = 16;
        rgb[lamp][1] = rgb[lamp + 1][1] = 2;
    } else if (mole->fever_ms > 0u) {
        for (int i = 0; i < 10; ++i) led_wheel((unsigned)i * 36u + now / 2u, 24u, rgb[i]);
    } else {
        rgb[aim][1] = rgb[aim + 1][1] = 18;
        rgb[aim][2] = rgb[aim + 1][2] = 8;
        if (mole->intro_ms == 0u && mole->time_left_ms <= 5000u) {
            unsigned level = (mole->time_left_ms % 1000u) * 44u / 1000u;
            rgb[0][0] = rgb[9][0] = (uint8_t)level;
        }
    }
}
#endif

void game_machine_led_poll(void)
{
#ifdef ESP_PLATFORM
    static uint32_t last_led_tick;
    uint32_t now = lv_tick_get();
    bool enabled = s_game.active && !s_game.leaving;
    uint32_t phase_age = now - s_game.phase_tick;
    /* Fast IMU sampling and knock counting only while a mole round is running. */
    imu_motion_game_mode(enabled && s_game.room == GAME_ROOM_MOLE &&
                         s_game.mole.phase == MOLE_PHASE_RUNNING);
    sfx_poll(now);
    if (enabled && s_game.room != GAME_ROOM_SELECT && !game_is_running() &&
        phase_age > 1400) enabled = false;
    if (!enabled) {
        if (s_led_release_pending && game_led_release()) s_led_release_pending = false;
        return;
    }
    if (now - last_led_tick < 40) return;
    last_led_tick = now;
    uint8_t rgb[10][3] = {{0}};
    if (s_game.room == GAME_ROOM_SELECT) {
        static const uint8_t heads[GAME_CATALOG_COUNT] = {1, 4, 8};
        unsigned brightness = phase_age < 1000 ? (1000 - phase_age) * 22 / 1000 : 14;
        int head = heads[s_game.catalog < GAME_CATALOG_COUNT ? s_game.catalog : 0];
        rgb[head][1] = brightness;
        rgb[head][2] = brightness * 2 / 3;
        if (s_game.catalog == 1) {
            rgb[5][1] = brightness;
            rgb[5][2] = brightness * 2 / 3;
        } else {
            rgb[4][2] = rgb[5][2] = brightness / 3;
        }
    } else if (s_game.room == GAME_ROOM_MOLE) {
        mole_leds(rgb, now, phase_age);
    } else if (game_is_over()) {
        unsigned brightness = phase_age < 600 ? (600 - phase_age) * 48 / 600 : 0;
        for (int i = 0; i < 10; ++i) { rgb[i][0] = brightness; rgb[i][1] = brightness / 10; }
    } else if (s_game.has_milestone && now - s_game.milestone_tick < 700) {
        unsigned brightness = ((now - s_game.milestone_tick) / 120) % 2 ? 14 : 44;
        for (int i = 0; i < 10; ++i) { rgb[i][0] = brightness; rgb[i][1] = brightness * 2 / 3; }
    } else if (s_game.has_jump && now - s_game.jump_tick < 230) {
        unsigned radius = (now - s_game.jump_tick) / 45;
        for (int i = 0; i < 10; ++i) {
            unsigned distance = i < 5 ? 4 - i : i - 5;
            if (distance == radius) { rgb[i][0] = 8; rgb[i][1] = 52; rgb[i][2] = 25; }
        }
    } else if (s_game.room == GAME_ROOM_TILT && s_game.tilt.phase == TILT_PHASE_RUNNING) {
        int head = (int)((s_game.tilt.orb_y - TILT_PLAY_TOP) * 9.0f /
                         (TILT_PLAY_BOTTOM - TILT_PLAY_TOP));
        if (head < 0) head = 0;
        if (head > 9) head = 9;
        rgb[head][1] = 36;
        rgb[head][2] = 28;
        if (head > 0) { rgb[head - 1][1] = 12; rgb[head - 1][2] = 10; }
        if (head < 9) { rgb[head + 1][1] = 12; rgb[head + 1][2] = 10; }
    } else if (s_game.model.phase == DINO_PHASE_RUNNING) {
        int head = (int)(s_game.model.distance_px / 9.0f) % 10;
        for (int i = 0; i < 10; ++i) {
            unsigned age = (head + 10 - i) % 10;
            if (age < 3) { rgb[i][0] = 2; rgb[i][1] = 28 / (age + 1); rgb[i][2] = 19 / (age + 1); }
        }
    } else {
        unsigned brightness = phase_age < 1000 ? (1000 - phase_age) * 18 / 1000 : 0;
        rgb[4][0] = rgb[5][0] = brightness / 3;
        rgb[4][1] = rgb[5][1] = brightness;
        rgb[4][2] = rgb[5][2] = brightness / 2;
    }
    /* A failed driver write may still have partially prepared a game frame. */
    s_led_release_pending = true;
    (void)game_led_try_frame(rgb);
#endif
}
