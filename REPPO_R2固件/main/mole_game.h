/** Pure C whack-a-mole rules. All functions are called by the owning UI thread. */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MOLE_COLS                  3
#define MOLE_ROWS                  2
#define MOLE_HOLES                 (MOLE_COLS * MOLE_ROWS)
/* Hole centres on the 320x170 stage. Row 0 is the far row. */
#define MOLE_HOLE_X0               60
#define MOLE_HOLE_Y0               88
#define MOLE_HOLE_DX               100
#define MOLE_HOLE_DY               50
#define MOLE_HOLE_X(hole)          (MOLE_HOLE_X0 + (int)((hole) % MOLE_COLS) * MOLE_HOLE_DX)
#define MOLE_HOLE_Y(hole)          (MOLE_HOLE_Y0 + (int)((hole) / MOLE_COLS) * MOLE_HOLE_DY)

#define MOLE_STEP_MS               10u
#define MOLE_MAX_ELAPSED_MS        100u
#define MOLE_ROUND_MS              45000u
#define MOLE_INTRO_MS              1400u   /* READY? ... GO! before the clock runs */
#define MOLE_RESUME_INTRO_MS       900u
#define MOLE_RISE_MS               150u
#define MOLE_SINK_MS               180u
#define MOLE_LATE_HIT_MS           110u    /* a sinking mole can still be caught */
#define MOLE_HIT_MS                460u    /* squashed, dizzy, then gone */
#define MOLE_FLINCH_MS             260u    /* helmet knocked off */
#define MOLE_SWING_MS              300u    /* hammer animation length */
#define MOLE_WHACK_GAP_MS          150u
#define MOLE_FX_MS                 700u
#define MOLE_FEVER_MS              6000u
#define MOLE_FEVER_CHARGE          10u     /* clean hits in a row that light the fever */
#define MOLE_BOMB_PENALTY_MS       3000u
#define MOLE_SHAKE_MS              420u
#define MOLE_COMBO_STEP            3u      /* hits per extra multiplier */
#define MOLE_MAX_MULTIPLIER        5u

#define MOLE_EVENT_WHACK           (1u << 0)   /* the hammer swung */
#define MOLE_EVENT_HIT             (1u << 1)
#define MOLE_EVENT_GOLD            (1u << 2)
#define MOLE_EVENT_CRACK           (1u << 3)   /* helmet knocked off, mole still up */
#define MOLE_EVENT_BOMB            (1u << 4)
#define MOLE_EVENT_MISS            (1u << 5)
#define MOLE_EVENT_COMBO           (1u << 6)   /* multiplier went up */
#define MOLE_EVENT_FEVER           (1u << 7)
#define MOLE_EVENT_FEVER_END       (1u << 8)
#define MOLE_EVENT_POP             (1u << 9)
#define MOLE_EVENT_ESCAPE          (1u << 10)
#define MOLE_EVENT_GO              (1u << 11)
#define MOLE_EVENT_TICK            (1u << 12)  /* each of the last five seconds */
#define MOLE_EVENT_TIME_UP         (1u << 13)

typedef enum {
    MOLE_PHASE_READY = 0,
    MOLE_PHASE_RUNNING,
    MOLE_PHASE_PAUSED,
    MOLE_PHASE_GAME_OVER,
} mole_phase_t;

typedef enum {
    MOLE_KIND_NORMAL = 0,
    MOLE_KIND_HELMET,      /* two whacks: helmet first */
    MOLE_KIND_GOLD,        /* quick and valuable */
    MOLE_KIND_BOMB,        /* do not whack */
} mole_kind_t;

typedef enum {
    MOLE_STATE_EMPTY = 0,
    MOLE_STATE_RISING,
    MOLE_STATE_UP,
    MOLE_STATE_SINKING,
    MOLE_STATE_HIT,
} mole_state_t;

typedef enum {
    MOLE_FX_NONE = 0,
    MOLE_FX_SCORE,
    MOLE_FX_MISS,
    MOLE_FX_CRACK,
    MOLE_FX_BOMB,
} mole_fx_kind_t;

typedef struct {
    uint8_t state;         /* mole_state_t */
    uint8_t kind;          /* mole_kind_t */
    uint8_t hp;
    uint8_t look;          /* per-spawn variety for the renderer */
    uint16_t timer_ms;     /* time spent in the current state */
    uint16_t up_ms;        /* planned stay while UP */
    uint16_t flinch_ms;    /* counts down after a helmet crack */
} mole_hole_t;

typedef struct {
    uint8_t kind;          /* mole_fx_kind_t */
    uint8_t mole;          /* mole_kind_t that caused it */
    uint16_t age_ms;
    int16_t value;         /* points won, or seconds lost to a bomb */
} mole_fx_t;

typedef struct {
    mole_phase_t phase;
    uint32_t score;
    uint32_t best;
    uint32_t time_left_ms;
    uint32_t elapsed_ms;
    uint16_t intro_ms;
    uint16_t fever_ms;
    uint16_t combo;
    uint16_t max_combo;
    uint16_t hits;
    uint16_t whacks;
    /* Saturating "time since" clocks for animation. */
    uint16_t swing_ms;
    uint16_t since_score_ms;
    uint16_t since_combo_ms;
    uint16_t since_bomb_ms;
    uint8_t swing_hole;
    uint8_t target;
    uint8_t last_hole;
    uint8_t fever_charge;  /* 0..MOLE_FEVER_CHARGE, emptied by a miss or a bomb */
    bool new_best;
    float aim_x;
    float aim_y;
    float hammer_x;        /* eased toward the aimed hole, for drawing */
    float hammer_y;
    mole_hole_t holes[MOLE_HOLES];
    mole_fx_t fx[MOLE_HOLES];
    uint32_t spawn_ms;
    uint32_t rng;
    uint32_t accumulator_ms;
} mole_game_t;

void mole_game_init(mole_game_t *game, uint32_t seed, uint32_t best);
void mole_game_start(mole_game_t *game);
void mole_game_pause(mole_game_t *game);
void mole_game_resume(mole_game_t *game);

/* Desk-rest subtracted tilt in g. +x is right, +y is toward the near row. */
void mole_game_aim(mole_game_t *game, float tilt_x, float tilt_y);

/* Swing at the aimed hole. Returns 0 when the hammer is still busy. */
uint32_t mole_game_whack(mole_game_t *game);
uint32_t mole_game_step(mole_game_t *game, uint32_t elapsed_ms);

/* Multiplier the next hit will earn, fever excluded. */
unsigned mole_game_multiplier(const mole_game_t *game);
/* 0..3 stars for the result card. */
unsigned mole_game_stars(uint32_t score);

#ifdef __cplusplus
}
#endif
