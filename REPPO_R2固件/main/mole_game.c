#include "mole_game.h"

#include <math.h>
#include <string.h>

#define MOLE_AIM_GAIN_X          400.0f   /* px per g: about 8 degrees to change column */
#define MOLE_AIM_GAIN_Y          180.0f
#define MOLE_AIM_STICK_PX         14.0f   /* hysteresis so the target does not flicker */
#define MOLE_AIM_MIN_X            36.0f
#define MOLE_AIM_MAX_X           284.0f
#define MOLE_AIM_PAD_Y            12.0f
#define MOLE_HAMMER_LEAN            0.25f
#define MOLE_HAMMER_EASE            0.20f  /* per 10 ms step */
#define MOLE_FIRST_SPAWN_MS      150u
#define MOLE_RETRY_SPAWN_MS      120u

#define MOLE_POINTS_NORMAL        10
#define MOLE_POINTS_HELMET        20
#define MOLE_POINTS_GOLD          50

static float clampf(float value, float lo, float hi)
{
    if (value < lo) return lo;
    if (value > hi) return hi;
    return value;
}

static uint32_t random_next(mole_game_t *game)
{
    uint32_t x = game->rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    game->rng = x;
    return x;
}

static void clock_up(uint16_t *clock, uint16_t dt)
{
    *clock = (uint16_t)(*clock > UINT16_MAX - dt ? UINT16_MAX : *clock + dt);
}

static float aim_mid_y(void)
{
    return (MOLE_HOLE_Y(0) + MOLE_HOLE_Y(MOLE_HOLES - 1)) * 0.5f;
}

/* Nearest slot along one axis, but only once it is clearly nearer than the
 * current one. Column and row are judged separately, so sliding sideways
 * through the middle never flips the row. */
static unsigned sticky_slot(float value, unsigned current, unsigned count,
                            float first, float pitch)
{
    unsigned nearest = 0;
    float nearest_distance = fabsf(value - first);
    unsigned slot;

    for (slot = 1; slot < count; ++slot) {
        float distance = fabsf(value - (first + pitch * (float)slot));
        if (distance < nearest_distance) {
            nearest_distance = distance;
            nearest = slot;
        }
    }
    if (nearest != current &&
        nearest_distance + MOLE_AIM_STICK_PX < fabsf(value - (first + pitch * (float)current))) {
        return nearest;
    }
    return current;
}

/* 0 at the first second, 1000 at the last. */
static uint32_t progress_permille(const mole_game_t *game)
{
    uint32_t value = game->elapsed_ms * 1000u / MOLE_ROUND_MS;
    return value > 1000u ? 1000u : value;
}

static void fx_start(mole_game_t *game, unsigned hole, mole_fx_kind_t kind,
                     uint8_t mole, int value)
{
    game->fx[hole].kind = (uint8_t)kind;
    game->fx[hole].mole = mole;
    game->fx[hole].age_ms = 0;
    game->fx[hole].value = (int16_t)value;
}

void mole_game_init(mole_game_t *game, uint32_t seed, uint32_t best)
{
    memset(game, 0, sizeof(*game));
    game->phase = MOLE_PHASE_READY;
    game->rng = seed != 0u ? seed : 0x6d2b79f5u;
    game->best = best;
    game->time_left_ms = MOLE_ROUND_MS;
    game->swing_ms = UINT16_MAX;
    game->since_score_ms = UINT16_MAX;
    game->since_combo_ms = UINT16_MAX;
    game->since_bomb_ms = UINT16_MAX;
    game->target = MOLE_COLS + MOLE_COLS / 2;   /* near row, middle */
    game->swing_hole = game->target;
    game->last_hole = MOLE_HOLES;
    game->aim_x = (float)MOLE_HOLE_X(game->target);
    game->aim_y = aim_mid_y();
    game->hammer_x = (float)MOLE_HOLE_X(game->target);
    game->hammer_y = (float)MOLE_HOLE_Y(game->target);
}

void mole_game_start(mole_game_t *game)
{
    uint32_t seed = game->rng;
    uint32_t best = game->best;
    mole_game_init(game, seed, best);
    game->phase = MOLE_PHASE_RUNNING;
    game->intro_ms = MOLE_INTRO_MS;
    game->spawn_ms = MOLE_FIRST_SPAWN_MS;
}

void mole_game_pause(mole_game_t *game)
{
    if (game->phase == MOLE_PHASE_RUNNING) {
        game->phase = MOLE_PHASE_PAUSED;
        game->accumulator_ms = 0u;
    }
}

void mole_game_resume(mole_game_t *game)
{
    if (game->phase == MOLE_PHASE_PAUSED) {
        game->phase = MOLE_PHASE_RUNNING;
        game->accumulator_ms = 0u;
        /* Time to find the grip again; the adapter re-reads the rest pose. */
        if (game->intro_ms < MOLE_RESUME_INTRO_MS) game->intro_ms = MOLE_RESUME_INTRO_MS;
    }
}

void mole_game_aim(mole_game_t *game, float tilt_x, float tilt_y)
{
    unsigned column;
    unsigned row;

    game->aim_x = clampf(160.0f + clampf(tilt_x, -1.0f, 1.0f) * MOLE_AIM_GAIN_X,
                         MOLE_AIM_MIN_X, MOLE_AIM_MAX_X);
    game->aim_y = clampf(aim_mid_y() + clampf(tilt_y, -1.0f, 1.0f) * MOLE_AIM_GAIN_Y,
                         (float)MOLE_HOLE_Y(0) - MOLE_AIM_PAD_Y,
                         (float)MOLE_HOLE_Y(MOLE_HOLES - 1) + MOLE_AIM_PAD_Y);
    column = sticky_slot(game->aim_x, game->target % MOLE_COLS, MOLE_COLS,
                         (float)MOLE_HOLE_X0, (float)MOLE_HOLE_DX);
    row = sticky_slot(game->aim_y, game->target / MOLE_COLS, MOLE_ROWS,
                      (float)MOLE_HOLE_Y0, (float)MOLE_HOLE_DY);
    game->target = (uint8_t)(row * MOLE_COLS + column);
}

unsigned mole_game_multiplier(const mole_game_t *game)
{
    unsigned value = 1u + game->combo / MOLE_COMBO_STEP;
    return value > MOLE_MAX_MULTIPLIER ? MOLE_MAX_MULTIPLIER : value;
}

unsigned mole_game_stars(uint32_t score)
{
    return (score >= 500u) + (score >= 2000u) + (score >= 5000u);
}

static bool hole_hittable(const mole_hole_t *hole)
{
    return hole->state == MOLE_STATE_RISING || hole->state == MOLE_STATE_UP ||
           (hole->state == MOLE_STATE_SINKING && hole->timer_ms < MOLE_LATE_HIT_MS);
}

uint32_t mole_game_whack(mole_game_t *game)
{
    uint32_t events = MOLE_EVENT_WHACK;
    mole_hole_t *hole;
    unsigned index;

    if (game->phase != MOLE_PHASE_RUNNING || game->intro_ms > 0u ||
        game->swing_ms < MOLE_WHACK_GAP_MS) {
        return 0u;
    }
    index = game->target;
    hole = &game->holes[index];
    game->swing_ms = 0;
    game->swing_hole = (uint8_t)index;
    game->hammer_x = (float)MOLE_HOLE_X(index);
    game->hammer_y = (float)MOLE_HOLE_Y(index);
    if (game->whacks < UINT16_MAX) ++game->whacks;

    if (!hole_hittable(hole)) {
        game->combo = 0;
        game->fever_charge = 0;
        fx_start(game, index, MOLE_FX_MISS, MOLE_KIND_NORMAL, 0);
        return events | MOLE_EVENT_MISS;
    }
    if (hole->kind == MOLE_KIND_BOMB) {
        hole->state = MOLE_STATE_HIT;
        hole->timer_ms = 0;
        game->combo = 0;
        game->fever_charge = 0;
        if (game->fever_ms > 0u) {
            game->fever_ms = 0;
            events |= MOLE_EVENT_FEVER_END;
        }
        game->time_left_ms = game->time_left_ms > MOLE_BOMB_PENALTY_MS ?
                             game->time_left_ms - MOLE_BOMB_PENALTY_MS : 0u;
        game->since_bomb_ms = 0;
        fx_start(game, index, MOLE_FX_BOMB, MOLE_KIND_BOMB,
                 -(int)(MOLE_BOMB_PENALTY_MS / 1000u));
        return events | MOLE_EVENT_BOMB;
    }
    if (hole->hp > 1u) {
        /* Helmet off: the mole flinches and stays for a second whack. */
        --hole->hp;
        hole->state = MOLE_STATE_UP;
        hole->flinch_ms = MOLE_FLINCH_MS;
        if (hole->up_ms < hole->timer_ms + 420u) hole->up_ms = (uint16_t)(hole->timer_ms + 420u);
        fx_start(game, index, MOLE_FX_CRACK, hole->kind, 0);
        return events | MOLE_EVENT_CRACK;
    }

    {
        unsigned multiplier = mole_game_multiplier(game);
        int points = hole->kind == MOLE_KIND_GOLD ? MOLE_POINTS_GOLD :
                     hole->kind == MOLE_KIND_HELMET ? MOLE_POINTS_HELMET :
                     MOLE_POINTS_NORMAL;
        points *= (int)multiplier;
        if (game->fever_ms > 0u) points *= 2;
        hole->state = MOLE_STATE_HIT;
        hole->timer_ms = 0;
        game->score += (uint32_t)points;
        game->since_score_ms = 0;
        if (game->hits < UINT16_MAX) ++game->hits;
        if (game->combo < UINT16_MAX) ++game->combo;
        if (game->combo > game->max_combo) game->max_combo = game->combo;
        if (mole_game_multiplier(game) > multiplier) {
            game->since_combo_ms = 0;
            events |= MOLE_EVENT_COMBO;
        }
        if (game->fever_ms == 0u && ++game->fever_charge >= MOLE_FEVER_CHARGE) {
            game->fever_charge = 0;
            game->fever_ms = MOLE_FEVER_MS;
            events |= MOLE_EVENT_FEVER;
        }
        fx_start(game, index, MOLE_FX_SCORE, hole->kind, points);
        events |= MOLE_EVENT_HIT;
        if (hole->kind == MOLE_KIND_GOLD) events |= MOLE_EVENT_GOLD;
    }
    return events;
}

static bool spawn_mole(mole_game_t *game)
{
    uint32_t progress = progress_permille(game);
    bool fever = game->fever_ms > 0u;
    unsigned limit = 1u + (progress >= 150u) + (progress >= 550u);
    unsigned active = 0;
    unsigned empty = 0;
    unsigned pick;
    unsigned hole;
    unsigned roll;
    unsigned bomb_chance;
    unsigned gold_chance;
    unsigned helmet_chance;
    bool bomb_out = false;
    uint32_t stay;
    mole_hole_t *slot = NULL;

    if (fever && limit < 3u) ++limit;
    for (hole = 0; hole < MOLE_HOLES; ++hole) {
        const mole_hole_t *item = &game->holes[hole];
        if (item->state == MOLE_STATE_EMPTY) {
            if (hole != game->last_hole) ++empty;
        } else if (item->state != MOLE_STATE_HIT) {
            ++active;
            if (item->kind == MOLE_KIND_BOMB) bomb_out = true;
        }
    }
    if (active >= limit || empty == 0u) return false;

    /* Never the hole that was used last: the eye needs to travel. */
    pick = random_next(game) % empty;
    for (hole = 0; hole < MOLE_HOLES; ++hole) {
        if (game->holes[hole].state != MOLE_STATE_EMPTY || hole == game->last_hole) continue;
        if (pick-- == 0u) {
            slot = &game->holes[hole];
            break;
        }
    }
    if (slot == NULL) return false;

    bomb_chance = (!fever && !bomb_out && game->elapsed_ms > 5000u) ? 13u : 0u;
    gold_chance = game->elapsed_ms > 2500u ? (fever ? 16u : 9u) : 0u;
    helmet_chance = game->elapsed_ms > 9000u ? 16u : 0u;
    roll = random_next(game) % 100u;
    memset(slot, 0, sizeof(*slot));
    slot->kind = roll < bomb_chance ? MOLE_KIND_BOMB :
                 roll < bomb_chance + gold_chance ? MOLE_KIND_GOLD :
                 roll < bomb_chance + gold_chance + helmet_chance ? MOLE_KIND_HELMET :
                 MOLE_KIND_NORMAL;
    slot->hp = slot->kind == MOLE_KIND_HELMET ? 2u : 1u;
    slot->state = MOLE_STATE_RISING;
    slot->look = (uint8_t)(random_next(game) >> 8);

    stay = 1500u - 650u * progress / 1000u;
    if (fever) stay = stay * 85u / 100u;
    if (slot->kind == MOLE_KIND_GOLD) stay = stay * 70u / 100u;
    else if (slot->kind == MOLE_KIND_BOMB) stay = stay * 110u / 100u;
    else if (slot->kind == MOLE_KIND_HELMET) stay = stay * 125u / 100u;
    slot->up_ms = (uint16_t)stay;
    game->last_hole = (uint8_t)hole;
    return true;
}

static uint32_t spawn_gap(mole_game_t *game)
{
    uint32_t gap = 900u - 480u * progress_permille(game) / 1000u;
    if (game->fever_ms > 0u) gap = gap * 60u / 100u;
    return gap * (80u + random_next(game) % 41u) / 100u;
}

static uint32_t step_holes(mole_game_t *game)
{
    uint32_t events = 0u;
    unsigned index;

    for (index = 0; index < MOLE_HOLES; ++index) {
        mole_hole_t *hole = &game->holes[index];
        switch (hole->state) {
        case MOLE_STATE_RISING:
            hole->timer_ms += MOLE_STEP_MS;
            if (hole->timer_ms >= MOLE_RISE_MS) {
                hole->state = MOLE_STATE_UP;
                hole->timer_ms = 0;
            }
            break;
        case MOLE_STATE_UP:
            if (hole->flinch_ms > 0u) {
                hole->flinch_ms = (uint16_t)(hole->flinch_ms > MOLE_STEP_MS ?
                                             hole->flinch_ms - MOLE_STEP_MS : 0u);
            }
            hole->timer_ms += MOLE_STEP_MS;
            if (hole->timer_ms >= hole->up_ms) {
                hole->state = MOLE_STATE_SINKING;
                hole->timer_ms = 0;
            }
            break;
        case MOLE_STATE_SINKING:
            hole->timer_ms += MOLE_STEP_MS;
            if (hole->timer_ms >= MOLE_SINK_MS) {
                hole->state = MOLE_STATE_EMPTY;
                if (hole->kind != MOLE_KIND_BOMB) events |= MOLE_EVENT_ESCAPE;
            }
            break;
        case MOLE_STATE_HIT:
            hole->timer_ms += MOLE_STEP_MS;
            if (hole->timer_ms >= MOLE_HIT_MS) hole->state = MOLE_STATE_EMPTY;
            break;
        default:
            break;
        }
    }
    return events;
}

static uint32_t fixed_step(mole_game_t *game)
{
    uint32_t events = 0u;
    uint32_t before;
    unsigned index;

    /* The hammer leans a little toward the raw aim and glides between holes. */
    {
        float hole_x = (float)MOLE_HOLE_X(game->target);
        float hole_y = (float)MOLE_HOLE_Y(game->target);
        float goal_x = hole_x + (game->aim_x - hole_x) * MOLE_HAMMER_LEAN;
        float goal_y = hole_y + (game->aim_y - hole_y) * MOLE_HAMMER_LEAN;
        if (game->swing_ms >= MOLE_SWING_MS) {
            game->hammer_x += (goal_x - game->hammer_x) * MOLE_HAMMER_EASE;
            game->hammer_y += (goal_y - game->hammer_y) * MOLE_HAMMER_EASE;
        }
    }
    clock_up(&game->swing_ms, MOLE_STEP_MS);
    clock_up(&game->since_score_ms, MOLE_STEP_MS);
    clock_up(&game->since_combo_ms, MOLE_STEP_MS);
    clock_up(&game->since_bomb_ms, MOLE_STEP_MS);
    for (index = 0; index < MOLE_HOLES; ++index) {
        mole_fx_t *fx = &game->fx[index];
        if (fx->kind == MOLE_FX_NONE) continue;
        fx->age_ms += MOLE_STEP_MS;
        if (fx->age_ms >= MOLE_FX_MS) fx->kind = MOLE_FX_NONE;
    }

    if (game->intro_ms > 0u) {
        if (game->intro_ms > MOLE_STEP_MS) {
            game->intro_ms -= MOLE_STEP_MS;
        } else {
            game->intro_ms = 0;
            events |= MOLE_EVENT_GO;
        }
        return events;
    }

    game->elapsed_ms += MOLE_STEP_MS;
    if (game->fever_ms > 0u) {
        if (game->fever_ms > MOLE_STEP_MS) {
            game->fever_ms -= MOLE_STEP_MS;
        } else {
            game->fever_ms = 0;
            events |= MOLE_EVENT_FEVER_END;
        }
    }
    events |= step_holes(game);

    if (game->spawn_ms > MOLE_STEP_MS) {
        game->spawn_ms -= MOLE_STEP_MS;
    } else if (spawn_mole(game)) {
        game->spawn_ms = spawn_gap(game);
        events |= MOLE_EVENT_POP;
    } else {
        game->spawn_ms = MOLE_RETRY_SPAWN_MS;
    }

    before = game->time_left_ms;
    game->time_left_ms = before > MOLE_STEP_MS ? before - MOLE_STEP_MS : 0u;
    if (game->time_left_ms == 0u) {
        game->phase = MOLE_PHASE_GAME_OVER;
        game->fever_ms = 0;
        if (game->score > game->best) {
            game->best = game->score;
            game->new_best = true;
        }
        events |= MOLE_EVENT_TIME_UP;
    } else if (game->time_left_ms <= 5000u &&
               before / 1000u != game->time_left_ms / 1000u) {
        events |= MOLE_EVENT_TICK;
    }
    return events;
}

uint32_t mole_game_step(mole_game_t *game, uint32_t elapsed_ms)
{
    uint32_t events = 0u;

    if (game->phase != MOLE_PHASE_RUNNING) return 0u;
    if (elapsed_ms > MOLE_MAX_ELAPSED_MS) elapsed_ms = MOLE_MAX_ELAPSED_MS;
    game->accumulator_ms += elapsed_ms;
    while (game->accumulator_ms >= MOLE_STEP_MS && game->phase == MOLE_PHASE_RUNNING) {
        game->accumulator_ms -= MOLE_STEP_MS;
        events |= fixed_step(game);
    }
    if (game->phase != MOLE_PHASE_RUNNING) game->accumulator_ms = 0u;
    return events;
}
