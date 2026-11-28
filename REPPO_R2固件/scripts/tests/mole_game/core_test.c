#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "game_knock.h"
#include "mole_game.h"

#define MID_Y ((MOLE_HOLE_Y(0) + MOLE_HOLE_Y(MOLE_HOLES - 1)) * 0.5f)

static void aim_at(mole_game_t *game, unsigned hole)
{
    /* Two calls: the first may sit inside the hysteresis of the old target. */
    float x = ((float)MOLE_HOLE_X(hole) - 160.0f) / 400.0f;
    float y = ((float)MOLE_HOLE_Y(hole) - MID_Y) / 180.0f;
    mole_game_aim(game, x, y);
    mole_game_aim(game, x, y);
    assert(game->target == hole);
}

static uint32_t run(mole_game_t *game, uint32_t ms)
{
    uint32_t events = 0u;
    for (uint32_t t = 0; t < ms; t += 10u) events |= mole_game_step(game, 10u);
    return events;
}

/* A started round with the intro over and no automatic spawns. */
static void quiet_round(mole_game_t *game, uint32_t seed)
{
    mole_game_init(game, seed, 0u);
    mole_game_start(game);
    assert(run(game, MOLE_INTRO_MS) & MOLE_EVENT_GO);
    assert(game->intro_ms == 0u);
    game->spawn_ms = 10000000u;
}

static void put(mole_game_t *game, unsigned hole, mole_kind_t kind)
{
    memset(&game->holes[hole], 0, sizeof(game->holes[hole]));
    game->holes[hole].state = MOLE_STATE_UP;
    game->holes[hole].kind = (uint8_t)kind;
    game->holes[hole].hp = kind == MOLE_KIND_HELMET ? 2u : 1u;
    game->holes[hole].up_ms = 1200u;
}

static void test_intro_and_aim(void)
{
    mole_game_t game;
    mole_game_init(&game, 1u, 77u);
    assert(game.phase == MOLE_PHASE_READY && game.best == 77u);
    assert(game.time_left_ms == MOLE_ROUND_MS && game.target == 4u);
    assert(mole_game_step(&game, 50u) == 0u && mole_game_whack(&game) == 0u);

    mole_game_start(&game);
    assert(game.phase == MOLE_PHASE_RUNNING && game.intro_ms == MOLE_INTRO_MS);
    put(&game, 4, MOLE_KIND_NORMAL);
    assert(mole_game_whack(&game) == 0u);            /* not during READY? GO! */
    assert((run(&game, MOLE_INTRO_MS - 10u) & MOLE_EVENT_GO) == 0u);
    assert(game.time_left_ms == MOLE_ROUND_MS);      /* the clock waits for GO */
    assert(run(&game, 10u) & MOLE_EVENT_GO);
    assert(mole_game_whack(&game) & MOLE_EVENT_HIT);

    for (unsigned hole = 0; hole < MOLE_HOLES; ++hole) aim_at(&game, hole);
    mole_game_aim(&game, 9.0f, -9.0f);               /* clamped, top right */
    mole_game_aim(&game, 9.0f, -9.0f);
    assert(game.target == 2u && game.aim_x <= 284.0f && game.aim_y >= 76.0f);

    /* Sliding sideways through the middle keeps the row. */
    aim_at(&game, 4);
    mole_game_aim(&game, 0.26f, 0.0f);
    assert(game.target == 5u);
    aim_at(&game, 1);
    mole_game_aim(&game, -0.26f, 0.0f);
    assert(game.target == 0u);

    /* Jitter around a boundary must not flip the target back and forth. */
    aim_at(&game, 4);
    unsigned flips = 0;
    uint8_t last = game.target;
    for (int i = 0; i < 200; ++i) {
        float wobble = (i & 1) ? 0.012f : -0.012f;
        mole_game_aim(&game, 0.125f + wobble, 0.139f + wobble);
        if (game.target != last) { ++flips; last = game.target; }
    }
    assert(flips <= 1u);
    puts("PASS intro gate, tilt mapping, clamping and sticky target");
}

static void test_scoring_combo_fever(void)
{
    mole_game_t game;
    quiet_round(&game, 5u);
    aim_at(&game, 1);

    assert(mole_game_whack(&game) == (MOLE_EVENT_WHACK | MOLE_EVENT_MISS));
    assert(game.whacks == 1u && game.fx[1].kind == MOLE_FX_MISS);
    put(&game, 1, MOLE_KIND_NORMAL);
    assert(mole_game_whack(&game) == 0u);            /* hammer still swinging */
    run(&game, MOLE_WHACK_GAP_MS);
    uint32_t events = mole_game_whack(&game);
    assert(events == (MOLE_EVENT_WHACK | MOLE_EVENT_HIT));
    assert(game.score == 10u && game.combo == 1u && game.hits == 1u);
    assert(game.holes[1].state == MOLE_STATE_HIT && game.fx[1].value == 10);
    run(&game, MOLE_HIT_MS);
    assert(game.holes[1].state == MOLE_STATE_EMPTY);
    run(&game, MOLE_FX_MS);
    assert(game.fx[1].kind == MOLE_FX_NONE);

    /* More hits walk the multiplier up; a full charge of clean hits starts fever. */
    uint32_t expected = 10u;
    for (unsigned hit = 2; hit <= MOLE_FEVER_CHARGE; ++hit) {
        unsigned multiplier = mole_game_multiplier(&game);
        assert(multiplier == 1u + (hit - 1u) / MOLE_COMBO_STEP);
        assert(game.fever_charge == hit - 1u);
        put(&game, 1, MOLE_KIND_NORMAL);
        run(&game, MOLE_WHACK_GAP_MS);
        events = mole_game_whack(&game);
        expected += 10u * multiplier;
        assert((events & MOLE_EVENT_HIT) && game.score == expected);
        assert(!!(events & MOLE_EVENT_COMBO) == (hit % MOLE_COMBO_STEP == 0u));
        assert(!!(events & MOLE_EVENT_FEVER) == (hit == MOLE_FEVER_CHARGE));
        run(&game, MOLE_HIT_MS);
    }
    assert(game.fever_ms > 0u && game.fever_charge == 0u && game.max_combo == 10u);

    put(&game, 1, MOLE_KIND_GOLD);
    events = mole_game_whack(&game);
    assert((events & MOLE_EVENT_GOLD) && !(events & MOLE_EVENT_FEVER));
    expected += 50u * 4u * 2u;                       /* x4 combo, doubled by fever */
    assert(game.score == expected && game.fx[1].value == 400);
    assert(game.fever_charge == 0u);                 /* fever does not recharge itself */
    assert(run(&game, MOLE_FEVER_MS) & MOLE_EVENT_FEVER_END);
    assert(game.fever_ms == 0u);

    /* A miss costs the combo, never the score. */
    run(&game, MOLE_HIT_MS);
    assert(mole_game_whack(&game) & MOLE_EVENT_MISS);
    assert(game.combo == 0u && game.score == expected && mole_game_multiplier(&game) == 1u);
    game.fever_charge = 7u;
    run(&game, MOLE_WHACK_GAP_MS);
    assert((mole_game_whack(&game) & MOLE_EVENT_MISS) && game.fever_charge == 0u);
    game.combo = 500u;
    assert(mole_game_multiplier(&game) == MOLE_MAX_MULTIPLIER);
    puts("PASS miss, hit, whack gap, combo multiplier, gold and fever");
}

static void test_helmet_bomb_escape(void)
{
    mole_game_t game;
    quiet_round(&game, 9u);
    aim_at(&game, 3);

    put(&game, 3, MOLE_KIND_HELMET);
    game.holes[3].timer_ms = 1190u;                  /* about to leave */
    uint32_t events = mole_game_whack(&game);
    assert(events == (MOLE_EVENT_WHACK | MOLE_EVENT_CRACK));
    assert(game.score == 0u && game.holes[3].hp == 1u && game.fx[3].kind == MOLE_FX_CRACK);
    run(&game, MOLE_WHACK_GAP_MS);
    assert(game.holes[3].state == MOLE_STATE_UP);    /* a cracked mole waits */
    events = mole_game_whack(&game);
    assert((events & MOLE_EVENT_HIT) && game.score == 20u && game.combo == 1u);
    run(&game, MOLE_HIT_MS);

    /* Unhit moles leave and report it; a sinking one can still be caught. */
    put(&game, 3, MOLE_KIND_NORMAL);
    game.holes[3].up_ms = 100u;
    events = run(&game, 100u);
    assert(game.holes[3].state == MOLE_STATE_SINKING && !(events & MOLE_EVENT_ESCAPE));
    run(&game, MOLE_LATE_HIT_MS - 10u);
    assert(mole_game_whack(&game) & MOLE_EVENT_HIT);
    run(&game, MOLE_HIT_MS);
    put(&game, 3, MOLE_KIND_NORMAL);
    game.holes[3].up_ms = 100u;
    run(&game, 100u + MOLE_LATE_HIT_MS);
    assert(mole_game_whack(&game) & MOLE_EVENT_MISS);
    assert(run(&game, MOLE_SINK_MS) & MOLE_EVENT_ESCAPE);
    assert(game.holes[3].state == MOLE_STATE_EMPTY);

    /* The bomb costs time, combo and fever; leaving it alone costs nothing. */
    game.combo = 6u;
    game.fever_ms = 3000u;
    put(&game, 3, MOLE_KIND_BOMB);
    uint32_t left = game.time_left_ms;
    uint32_t score = game.score;
    events = mole_game_whack(&game);
    assert((events & MOLE_EVENT_BOMB) && (events & MOLE_EVENT_FEVER_END));
    assert(game.time_left_ms == left - MOLE_BOMB_PENALTY_MS && game.score == score);
    assert(game.combo == 0u && game.fever_ms == 0u && game.since_bomb_ms == 0u);
    assert(game.fever_charge == 0u);
    assert(game.fx[3].kind == MOLE_FX_BOMB && game.fx[3].value == -3);
    run(&game, MOLE_HIT_MS);
    put(&game, 3, MOLE_KIND_BOMB);
    game.holes[3].up_ms = 50u;
    game.combo = 4u;
    assert(!(run(&game, 50u + MOLE_SINK_MS) & MOLE_EVENT_ESCAPE));
    assert(game.combo == 4u);

    game.time_left_ms = 1000u;
    put(&game, 3, MOLE_KIND_BOMB);
    assert(mole_game_whack(&game) & MOLE_EVENT_BOMB);
    assert(game.time_left_ms == 0u);
    assert(mole_game_step(&game, 10u) & MOLE_EVENT_TIME_UP);
    assert(game.phase == MOLE_PHASE_GAME_OVER);
    puts("PASS helmet two-step, late hit, escape, bomb penalty and bomb time-out");
}

static void test_pause_and_time_up(void)
{
    mole_game_t game;
    quiet_round(&game, 3u);
    game.score = 120u;
    run(&game, 1000u);
    uint32_t left = game.time_left_ms;
    assert(left == MOLE_ROUND_MS - 1000u);

    mole_game_pause(&game);
    assert(game.phase == MOLE_PHASE_PAUSED);
    assert(run(&game, 5000u) == 0u && game.time_left_ms == left);
    assert(mole_game_whack(&game) == 0u);
    mole_game_resume(&game);
    assert(game.phase == MOLE_PHASE_RUNNING && game.intro_ms == MOLE_RESUME_INTRO_MS);
    assert(run(&game, MOLE_RESUME_INTRO_MS) & MOLE_EVENT_GO);
    assert(game.time_left_ms == left);

    /* A stalled frame is bounded; it can never fast-forward the round. */
    mole_game_step(&game, 60000u);
    assert(game.time_left_ms == left - MOLE_MAX_ELAPSED_MS);

    unsigned ticks = 0;
    uint32_t events = 0u;
    while (game.phase == MOLE_PHASE_RUNNING) {
        events = mole_game_step(&game, 10u);
        if (events & MOLE_EVENT_TICK) ++ticks;
    }
    assert((events & MOLE_EVENT_TIME_UP) && ticks == 5u);
    assert(game.phase == MOLE_PHASE_GAME_OVER && game.best == 120u && game.new_best);
    assert(mole_game_step(&game, 100u) == 0u && mole_game_whack(&game) == 0u);

    mole_game_start(&game);
    assert(game.phase == MOLE_PHASE_RUNNING && game.score == 0u && game.best == 120u);
    assert(!game.new_best && game.time_left_ms == MOLE_ROUND_MS);
    game.score = 100u;
    game.spawn_ms = 10000000u;
    while (game.phase == MOLE_PHASE_RUNNING) mole_game_step(&game, 10u);
    assert(game.best == 120u && !game.new_best);     /* a lower score keeps the record */
    puts("PASS pause freezes the clock, resume intro, final ticks, record handling");
}

static void test_spawn_rules(void)
{
    unsigned kinds[4] = {0};
    for (uint32_t seed = 1; seed <= 60u; ++seed) {
        mole_game_t game;
        uint8_t previous = MOLE_HOLES;
        uint32_t steps = 0;
        mole_game_init(&game, seed * 2654435761u, 0u);
        mole_game_start(&game);
        while (game.phase == MOLE_PHASE_RUNNING) {
            bool fever_before;
            unsigned active = 0, bombs = 0;
            /* Every fourth seed plays with fever on to cover that spawn table. */
            if (seed % 4u == 0u && game.intro_ms == 0u) game.fever_ms = 500u;
            fever_before = game.fever_ms > 0u;
            uint32_t events = mole_game_step(&game, 10u);
            ++steps;
            for (unsigned hole = 0; hole < MOLE_HOLES; ++hole) {
                const mole_hole_t *item = &game.holes[hole];
                if (item->state == MOLE_STATE_EMPTY) continue;
                ++active;
                if (item->kind == MOLE_KIND_BOMB) ++bombs;
                assert(item->kind <= MOLE_KIND_BOMB && item->up_ms >= 500u);
            }
            assert(active <= 3u && bombs <= 1u);
            if (events & MOLE_EVENT_POP) {
                const mole_hole_t *born = &game.holes[game.last_hole];
                assert(game.last_hole < MOLE_HOLES && game.last_hole != previous);
                assert(born->state == MOLE_STATE_RISING && born->timer_ms == 0u);
                assert(!(fever_before && born->kind == MOLE_KIND_BOMB));
                ++kinds[born->kind];
                previous = game.last_hole;
            }
        }
        assert(steps == (MOLE_INTRO_MS + MOLE_ROUND_MS) / 10u);
        assert(game.score == 0u && game.best == 0u && !game.new_best);
    }
    assert(kinds[MOLE_KIND_NORMAL] > kinds[MOLE_KIND_HELMET]);
    assert(kinds[MOLE_KIND_HELMET] > 0u && kinds[MOLE_KIND_GOLD] > 0u);
    assert(kinds[MOLE_KIND_BOMB] > 0u);
    printf("PASS 60 unattended rounds: normal %u, helmet %u, gold %u, bomb %u\n",
           kinds[0], kinds[1], kinds[2], kinds[3]);
}

/* A player who needs `reaction_ms` to notice a mole, moves the hammer at
 * `speed` px/s, sometimes hits a bomb by mistake and sometimes still swings
 * at a mole that has just left. Returns the score. */
static uint32_t play_round(uint32_t seed, unsigned reaction_ms, float speed,
                           unsigned slip_percent, mole_game_t *out)
{
    mole_game_t game;
    uint32_t dice = seed ^ 0x9e3779b9u;
    float x = 160.0f, y = MID_Y;
    int chosen = -1;
    unsigned seen_ms[MOLE_HOLES] = {0};

    mole_game_init(&game, seed, 0u);
    mole_game_start(&game);
    while (game.phase == MOLE_PHASE_RUNNING) {
        for (unsigned hole = 0; hole < MOLE_HOLES; ++hole) {
            const mole_hole_t *item = &game.holes[hole];
            bool up = item->state == MOLE_STATE_RISING || item->state == MOLE_STATE_UP;
            seen_ms[hole] = up ? seen_ms[hole] + 10u : 0u;
        }
        if (chosen >= 0 && seen_ms[chosen] == 0u) {
            dice = dice * 1664525u + 1013904223u;
            if (game.target == (unsigned)chosen &&
                game.holes[chosen].state != MOLE_STATE_SINKING &&
                (dice >> 16) % 100u < slip_percent * 2u) {
                mole_game_whack(&game);
            }
            chosen = -1;
        }
        if (chosen < 0) {
            for (unsigned hole = 0; hole < MOLE_HOLES; ++hole) {
                if (seen_ms[hole] < reaction_ms) continue;
                if (game.holes[hole].kind == MOLE_KIND_BOMB) {
                    dice = dice * 1664525u + 1013904223u;
                    if (seen_ms[hole] != reaction_ms ||
                        (dice >> 16) % 100u >= slip_percent) continue;
                }
                chosen = (int)hole;
                break;
            }
        }
        if (chosen >= 0) {
            float tx = (float)MOLE_HOLE_X(chosen), ty = (float)MOLE_HOLE_Y(chosen);
            float step = speed * 0.01f;
            x += tx > x + step ? step : tx < x - step ? -step : tx - x;
            y += ty > y + step ? step : ty < y - step ? -step : ty - y;
        }
        mole_game_aim(&game, (x - 160.0f) / 400.0f, (y - MID_Y) / 180.0f);
        if (chosen >= 0 && game.target == (unsigned)chosen &&
            x == (float)MOLE_HOLE_X(chosen) && y == (float)MOLE_HOLE_Y(chosen)) {
            mole_game_whack(&game);
        }
        mole_game_step(&game, 10u);
    }
    if (out != NULL) *out = game;
    return game.score;
}

static void test_playability(void)
{
    static const struct { const char *name; unsigned reaction; float speed; unsigned slip; }
    players[] = {
        {"beginner", 650u, 160.0f, 35u},
        {"regular", 420u, 260.0f, 18u},
        {"expert", 260u, 420.0f, 4u},
    };
    uint32_t mean[3];
    for (unsigned p = 0; p < 3u; ++p) {
        uint32_t low = UINT32_MAX, high = 0u, sum = 0u, hits = 0u, combo = 0u;
        for (uint32_t seed = 1; seed <= 40u; ++seed) {
            mole_game_t result;
            uint32_t score = play_round(seed * 40503u + p, players[p].reaction,
                                        players[p].speed, players[p].slip, &result);
            if (score < low) low = score;
            if (score > high) high = score;
            sum += score;
            hits += result.hits;
            if (result.max_combo > combo) combo = result.max_combo;
            assert(result.phase == MOLE_PHASE_GAME_OVER);
            assert(result.best == score && result.new_best == (score > 0u));
            assert(result.hits <= result.whacks);
        }
        mean[p] = sum / 40u;
        printf("INFO %-8s score %4lu..%4lu mean %4lu stars %u, %lu hits/round, best combo %lu\n",
               players[p].name, (unsigned long)low, (unsigned long)high,
               (unsigned long)mean[p], mole_game_stars(mean[p]),
               (unsigned long)(hits / 40u), (unsigned long)combo);
    }
    /* Skill must pay, and every level must reach something. */
    assert(mean[0] > 0u && mean[0] < mean[1] && mean[1] < mean[2]);
    assert(mole_game_stars(mean[0]) >= 1u && mole_game_stars(mean[2]) == 3u);
    assert(mole_game_stars(0u) == 0u);
    puts("PASS simulated beginner/regular/expert rounds are playable and ranked");
}

static void test_knock_filter(void)
{
    game_knock_t filter;
    float sample[3] = {0.0f, 0.0f, 1.0f};
    uint32_t now = 0xffffff00u;                      /* cross the tick wrap */
    unsigned knocks = 0;

    game_knock_reset(&filter);
    sample[0] = 3.0f;                                /* the first sample only primes */
    assert(!game_knock_feed(&filter, sample, now));
    sample[0] = 0.0f;
    game_knock_reset(&filter);

    /* A quick aim sweep: 35 degrees in 150 ms, sampled every 10 ms. */
    for (int i = 0; i <= 15; ++i, now += 10u) {
        sample[0] = 0.57f * (float)i / 15.0f;
        sample[2] = 1.0f - 0.18f * (float)i / 15.0f;
        assert(!game_knock_feed(&filter, sample, now));
    }
    /* One tap: a spike, then ringing for 60 ms. */
    static const float ring[] = {0.9f, -0.6f, 0.4f, -0.25f, 0.1f, 0.0f};
    for (unsigned i = 0; i < sizeof(ring) / sizeof(ring[0]); ++i, now += 10u) {
        sample[2] = 0.82f + ring[i];
        if (game_knock_feed(&filter, sample, now)) ++knocks;
    }
    assert(knocks == 1u);
    /* A second tap inside the refractory window is the same tap. */
    sample[2] = 2.0f;
    assert(!game_knock_feed(&filter, sample, now));
    now += GAME_KNOCK_REFRACTORY_MS;
    sample[2] = 0.82f;
    assert(game_knock_feed(&filter, sample, now));   /* the fall back is sharp too */
    now += GAME_KNOCK_REFRACTORY_MS;
    for (int i = 0; i < 50; ++i, now += 10u) assert(!game_knock_feed(&filter, sample, now));
    puts("PASS knock filter ignores aiming, counts one tap once, survives tick wrap");
}

int main(void)
{
    test_intro_and_aim();
    test_scoring_combo_fever();
    test_helmet_bomb_escape();
    test_pause_and_time_up();
    test_spawn_rules();
    test_playability();
    test_knock_filter();
    return 0;
}
