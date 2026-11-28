/* Code-drawn whack-a-mole scene. No Guider assets, timers or heap. */
#include "mole_render.h"
#include <stdio.h>
#include <string.h>

#define SKY_TOP      0x4FB3F2
#define SKY_LOW      0xC4ECFC
#define FEVER_TOP    0xFF7F50
#define FEVER_LOW    0xFFDB9E
#define HILL_FAR     0x7CCB74
#define HILL_NEAR    0x58B560
#define HEDGE        0x3E9A4B
#define LAWN         0x8ADB5E
#define LAWN_DARK    0x7CCF53
#define DIRT         0xB07A45
#define DIRT_LITE    0xC9955C
#define DIRT_DARK    0x7A4E29
#define HOLE         0x3B2415
#define HOLE_DEEP    0x1E1009
#define FUR          0x9C6B46
#define FUR_DARK     0x573620
#define BELLY        0xF4D7AC
#define NOSE         0xF2606F
#define BLUSH        0xFF9DA6
#define GOLD_FUR     0xFFC928
#define GOLD_DARK    0xA9720E
#define GOLD_BELLY   0xFFF2B8
#define HELMET       0x3E7FE2
#define HELMET_DARK  0x2853A6
#define HELMET_LITE  0xA6CBFF
#define BOMB         0x2B2B35
#define BOMB_DARK    0x101016
#define BOMB_LITE    0x6A6A7A
#define INK          0x2A1A10
#define WHITE        0xFFFFFF
#define CREAM        0xFFF4D6
#define TAN          0xE9D5A7
#define WOOD         0xD9A05B
#define WOOD_DARK    0x87562A
#define MALLET       0xEA4A50
#define MALLET_DARK  0x8C1D25
#define MALLET_LITE  0xFF9C9C
#define MALLET_CAP   0xFFE2A0
#define YELLOW       0xFFD93B
#define ORANGE       0xFF962E
#define RED          0xE63946
#define LEAF         0x4CB944
#define LEAF_DARK    0x2F8A32
#define PANEL_EDGE   0x6B4226
#define CHIP         0x173526
#define CHIP_DEEP    0x0C2116
#define DUST         0xE2CFA6
#define SMOKE        0x6B6B74

#define MOLE_FULL    46     /* visible height of a mole standing in its hole */
#define MOLE_WIDE    36
#define MOLE_SQUASH  30
#define HOLE_BASE(y) ((y) + 7)
#define HAMMER_REACH 38
#define HAMMER_REST  95     /* degrees: upright, parked in the gap beside the hole */

typedef enum {
    MOOD_IDLE = 0,
    MOOD_HIT,
    MOOD_CHEEKY,
    MOOD_SHOCK,
} mood_t;

typedef struct {
    int cx;
    int base;       /* everything below this line is inside the hole */
    int height;
    int width;
    int face;       /* MOLE_FULL, or less while squashed */
    uint8_t kind;
    uint8_t mood;
    bool helmet;
    bool blink;
    int look_x;
    int look_y;
    uint32_t now;
} mole_pose_t;

/* ---- primitives -------------------------------------------------------- */

static bool on_screen(const lv_draw_ctx_t *ctx, const lv_area_t *area)
{
    const lv_area_t *clip = ctx->clip_area;
    return area->x1 <= clip->x2 && area->x2 >= clip->x1 &&
           area->y1 <= clip->y2 && area->y2 >= clip->y1;
}

static void rect(lv_draw_ctx_t *ctx, const lv_area_t *o, int x, int y, int w, int h,
                 lv_color_t color, int radius, lv_opa_t opa)
{
    lv_area_t area;
    lv_draw_rect_dsc_t dsc;
    if (w <= 0 || h <= 0 || opa == LV_OPA_TRANSP) return;
    area.x1 = (lv_coord_t)(o->x1 + x);
    area.y1 = (lv_coord_t)(o->y1 + y);
    area.x2 = (lv_coord_t)(area.x1 + w - 1);
    area.y2 = (lv_coord_t)(area.y1 + h - 1);
    if (!on_screen(ctx, &area)) return;
    lv_draw_rect_dsc_init(&dsc);
    dsc.bg_color = color;
    dsc.bg_opa = opa;
    dsc.radius = (lv_coord_t)radius;
    lv_draw_rect(ctx, &dsc, &area);
}

static void box(lv_draw_ctx_t *ctx, const lv_area_t *o, int x, int y, int w, int h,
                uint32_t color, int radius, lv_opa_t opa)
{
    rect(ctx, o, x, y, w, h, lv_color_hex(color), radius, opa);
}

static void disc(lv_draw_ctx_t *ctx, const lv_area_t *o, int cx, int cy, int r,
                 uint32_t color, lv_opa_t opa)
{
    box(ctx, o, cx - r, cy - r, r * 2 + 1, r * 2 + 1, color, LV_RADIUS_CIRCLE, opa);
}

static void frame(lv_draw_ctx_t *ctx, const lv_area_t *o, int x, int y, int w, int h,
                  int radius, int width, uint32_t color, lv_opa_t opa)
{
    lv_area_t area;
    lv_draw_rect_dsc_t dsc;
    if (w <= 0 || h <= 0 || opa == LV_OPA_TRANSP) return;
    area.x1 = (lv_coord_t)(o->x1 + x);
    area.y1 = (lv_coord_t)(o->y1 + y);
    area.x2 = (lv_coord_t)(area.x1 + w - 1);
    area.y2 = (lv_coord_t)(area.y1 + h - 1);
    if (!on_screen(ctx, &area)) return;
    lv_draw_rect_dsc_init(&dsc);
    dsc.bg_opa = LV_OPA_TRANSP;
    dsc.border_color = lv_color_hex(color);
    dsc.border_opa = opa;
    dsc.border_width = (lv_coord_t)width;
    dsc.radius = (lv_coord_t)radius;
    lv_draw_rect(ctx, &dsc, &area);
}

static void line(lv_draw_ctx_t *ctx, const lv_area_t *o, int x1, int y1, int x2, int y2,
                 int width, uint32_t color, lv_opa_t opa, bool round)
{
    lv_draw_line_dsc_t dsc;
    lv_point_t from = {(lv_coord_t)(o->x1 + x1), (lv_coord_t)(o->y1 + y1)};
    lv_point_t to = {(lv_coord_t)(o->x1 + x2), (lv_coord_t)(o->y1 + y2)};
    lv_draw_line_dsc_init(&dsc);
    dsc.color = lv_color_hex(color);
    dsc.width = (lv_coord_t)width;
    dsc.opa = opa;
    dsc.round_start = round;
    dsc.round_end = round;
    lv_draw_line(ctx, &dsc, &from, &to);
}

static void polygon(lv_draw_ctx_t *ctx, const lv_area_t *o, const lv_point_t *points,
                    unsigned count, uint32_t color, lv_opa_t opa)
{
    lv_point_t moved[6];
    lv_draw_rect_dsc_t dsc;
    if (count > 6u) return;
    for (unsigned i = 0; i < count; ++i) {
        moved[i].x = (lv_coord_t)(o->x1 + points[i].x);
        moved[i].y = (lv_coord_t)(o->y1 + points[i].y);
    }
    lv_draw_rect_dsc_init(&dsc);
    dsc.bg_color = lv_color_hex(color);
    dsc.bg_opa = opa;
    lv_draw_polygon(ctx, &dsc, moved, (uint16_t)count);
}

static void label(lv_draw_ctx_t *ctx, const lv_area_t *o, int x, int y, int w,
                  const char *value, uint32_t color, lv_text_align_t align)
{
    lv_draw_label_dsc_t dsc;
    lv_area_t area = {(lv_coord_t)(o->x1 + x), (lv_coord_t)(o->y1 + y),
                      (lv_coord_t)(o->x1 + x + w - 1), (lv_coord_t)(o->y1 + y + 18)};
    lv_draw_label_dsc_init(&dsc);
    dsc.font = LV_FONT_DEFAULT;
    dsc.color = lv_color_hex(color);
    dsc.align = align;
    lv_draw_label(ctx, &dsc, &area, value, NULL);
}

static bool clip_begin(lv_draw_ctx_t *ctx, const lv_area_t *o, int x, int y, int w, int h,
                       lv_area_t *clip, const lv_area_t **saved)
{
    lv_area_t want = {(lv_coord_t)(o->x1 + x), (lv_coord_t)(o->y1 + y),
                      (lv_coord_t)(o->x1 + x + w - 1), (lv_coord_t)(o->y1 + y + h - 1)};
    *saved = ctx->clip_area;
    if (!_lv_area_intersect(clip, ctx->clip_area, &want)) return false;
    ctx->clip_area = clip;
    return true;
}

static void clip_end(lv_draw_ctx_t *ctx, const lv_area_t *saved)
{
    ctx->clip_area = saved;
}

/* length * sin or cos, rounded. value comes from lv_trigo_sin/cos. */
static int polar(int value, int length)
{
    int32_t scaled = (int32_t)value * length;
    return (int)((scaled + (scaled >= 0 ? 16384 : -16384)) / 32768);
}

static int clampi(int value, int lo, int hi)
{
    if (value < lo) return lo;
    if (value > hi) return hi;
    return value;
}

static lv_opa_t fade(int remaining, int span)
{
    if (remaining <= 0 || span <= 0) return LV_OPA_TRANSP;
    if (remaining >= span) return LV_OPA_COVER;
    return (lv_opa_t)(remaining * 255 / span);
}

/* ---- 5x7 pixel font ---------------------------------------------------- */

static const uint8_t *glyph(char ch)
{
    /* X.Org font-misc-misc 1.1.3, 6x10.bdf (public domain).
     * Omit cell padding and fold the tail of Q into the last HUD row. */
    static const uint8_t letters[26][7] = {
        {4, 10, 17, 17, 31, 17, 17}, /* A */
        {30, 9, 9, 14, 9, 9, 30}, /* B */
        {14, 17, 16, 16, 16, 17, 14}, /* C */
        {30, 9, 9, 9, 9, 9, 30}, /* D */
        {31, 16, 16, 30, 16, 16, 31}, /* E */
        {31, 16, 16, 30, 16, 16, 16}, /* F */
        {14, 17, 16, 16, 19, 17, 14}, /* G */
        {17, 17, 17, 31, 17, 17, 17}, /* H */
        {14, 4, 4, 4, 4, 4, 14}, /* I */
        {7, 2, 2, 2, 2, 18, 12}, /* J */
        {17, 18, 20, 24, 20, 18, 17}, /* K */
        {16, 16, 16, 16, 16, 16, 31}, /* L */
        {17, 17, 27, 21, 17, 17, 17}, /* M */
        {17, 17, 25, 21, 19, 17, 17}, /* N */
        {14, 17, 17, 17, 17, 17, 14}, /* O */
        {30, 17, 17, 30, 16, 16, 16}, /* P */
        {14, 17, 17, 17, 17, 21, 15}, /* Q */
        {30, 17, 17, 30, 20, 18, 17}, /* R */
        {14, 17, 16, 14, 1, 17, 14}, /* S */
        {31, 4, 4, 4, 4, 4, 4}, /* T */
        {17, 17, 17, 17, 17, 17, 14}, /* U */
        {17, 17, 17, 10, 10, 10, 4}, /* V */
        {17, 17, 17, 21, 21, 27, 17}, /* W */
        {17, 17, 10, 4, 10, 17, 17}, /* X */
        {17, 17, 10, 4, 4, 4, 4}, /* Y */
        {31, 1, 2, 4, 8, 16, 31}, /* Z */
    };
    static const uint8_t digits[10][7] = {
        {4, 10, 17, 17, 17, 10, 4}, /* 0 */
        {4, 12, 20, 4, 4, 4, 31}, /* 1 */
        {14, 17, 1, 6, 8, 16, 31}, /* 2 */
        {31, 1, 2, 6, 1, 17, 14}, /* 3 */
        {2, 6, 10, 18, 31, 2, 2}, /* 4 */
        {31, 16, 22, 25, 1, 17, 14}, /* 5 */
        {6, 8, 16, 22, 25, 17, 14}, /* 6 */
        {31, 1, 2, 2, 4, 8, 8}, /* 7 */
        {14, 17, 17, 14, 17, 17, 14}, /* 8 */
        {14, 17, 19, 13, 1, 2, 12}, /* 9 */
    };
    static const uint8_t plus[7] = {0, 4, 4, 31, 4, 4, 0};
    static const uint8_t minus[7] = {0, 0, 0, 31, 0, 0, 0};
    static const uint8_t bang[7] = {4, 4, 4, 4, 4, 0, 4};
    static const uint8_t query[7] = {14, 17, 2, 4, 4, 0, 4};
    static const uint8_t times[7] = {0, 0, 17, 10, 4, 10, 17};
    static const uint8_t percent[7] = {9, 21, 10, 4, 10, 21, 18};
    if (ch >= 'A' && ch <= 'Z') return letters[ch - 'A'];
    if (ch >= '0' && ch <= '9') return digits[ch - '0'];
    switch (ch) {
    case '+': return plus;
    case '-': return minus;
    case '!': return bang;
    case '?': return query;
    case 'x': return times;
    case '%': return percent;
    default: return NULL;
    }
}

static int pix_advance(char ch, int scale)
{
    return (ch == ' ' ? 4 : 6) * scale;
}

static int pix_width(const char *value, int scale)
{
    int width = 0;
    for (; *value; ++value) width += pix_advance(*value, scale);
    return width > 0 ? width - scale : 0;
}

static void pix(lv_draw_ctx_t *ctx, const lv_area_t *o, int x, int y,
                const char *value, int scale, uint32_t color, lv_opa_t opa)
{
    lv_area_t bounds = {(lv_coord_t)(o->x1 + x), (lv_coord_t)(o->y1 + y),
                        (lv_coord_t)(o->x1 + x + pix_width(value, scale)),
                        (lv_coord_t)(o->y1 + y + 7 * scale)};
    if (opa == LV_OPA_TRANSP || !on_screen(ctx, &bounds)) return;
    for (; *value; x += pix_advance(*value, scale), ++value) {
        const uint8_t *rows = glyph(*value);
        if (rows == NULL) continue;
        for (int row = 0; row < 7; ++row) {
            int col = 0;
            while (col < 5) {
                int start;
                if (!(rows[row] & (16 >> col))) {
                    ++col;
                    continue;
                }
                start = col;
                while (col < 5 && (rows[row] & (16 >> col))) ++col;
                box(ctx, o, x + start * scale, y + row * scale,
                    (col - start) * scale, scale, color, 0, opa);
            }
        }
    }
}

static void pix_shadow(lv_draw_ctx_t *ctx, const lv_area_t *o, int x, int y,
                       const char *value, int scale, uint32_t color, uint32_t shadow,
                       lv_opa_t opa)
{
    int drop = scale > 1 ? 2 : 1;
    pix(ctx, o, x + drop, y + drop, value, scale, shadow, opa);
    pix(ctx, o, x, y, value, scale, color, opa);
}

static void pix_centre(lv_draw_ctx_t *ctx, const lv_area_t *o, int cx, int y,
                       const char *value, int scale, uint32_t color, uint32_t shadow,
                       lv_opa_t opa)
{
    pix_shadow(ctx, o, cx - pix_width(value, scale) / 2, y, value, scale, color, shadow, opa);
}

/* Popups cross sky, lawn and fur, so they carry a full outline. */
static void pix_pop(lv_draw_ctx_t *ctx, const lv_area_t *o, int cx, int y,
                    const char *value, int scale, uint32_t color, uint32_t edge,
                    lv_opa_t opa)
{
    int x = cx - pix_width(value, scale) / 2;
    if (opa > LV_OPA_50) {
        pix(ctx, o, x - 1, y, value, scale, edge, opa);
        pix(ctx, o, x + 1, y, value, scale, edge, opa);
        pix(ctx, o, x, y - 1, value, scale, edge, opa);
    }
    pix(ctx, o, x, y + 1, value, scale, edge, opa);
    pix(ctx, o, x + 1, y + 2, value, scale, edge, opa);
    pix(ctx, o, x, y, value, scale, color, opa);
}

static void sparkle(lv_draw_ctx_t *ctx, const lv_area_t *o, int x, int y, int size,
                    uint32_t color, lv_opa_t opa)
{
    if (size <= 0) {
        box(ctx, o, x, y, 1, 1, color, 0, opa);
        return;
    }
    box(ctx, o, x - size, y, size * 2 + 1, 1, color, 0, opa);
    box(ctx, o, x, y - size, 1, size * 2 + 1, color, 0, opa);
    if (size >= 3) box(ctx, o, x - 1, y - 1, 3, 3, color, 0, opa);
}

static void star(lv_draw_ctx_t *ctx, const lv_area_t *o, int cx, int cy, int radius,
                 uint32_t color, lv_opa_t opa)
{
    lv_point_t outer[5];
    lv_point_t inner[5];
    for (int k = 0; k < 5; ++k) {
        int tip = -90 + 72 * k;
        outer[k].x = (lv_coord_t)(cx + polar(lv_trigo_cos((int16_t)tip), radius));
        outer[k].y = (lv_coord_t)(cy + polar(lv_trigo_sin((int16_t)tip), radius));
        inner[k].x = (lv_coord_t)(cx + polar(lv_trigo_cos((int16_t)(tip + 36)), radius * 45 / 100));
        inner[k].y = (lv_coord_t)(cy + polar(lv_trigo_sin((int16_t)(tip + 36)), radius * 45 / 100));
    }
    polygon(ctx, o, inner, 5, color, opa);
    for (int k = 0; k < 5; ++k) {
        lv_point_t tip[3] = {outer[k], inner[k], inner[(k + 4) % 5]};
        polygon(ctx, o, tip, 3, color, opa);
    }
}

/* ---- scenery ----------------------------------------------------------- */

static void cloud(lv_draw_ctx_t *ctx, const lv_area_t *o, int x, int y, uint32_t color)
{
    box(ctx, o, x, y + 6, 40, 9, color, 4, LV_OPA_COVER);
    disc(ctx, o, x + 13, y + 6, 6, color, LV_OPA_COVER);
    disc(ctx, o, x + 25, y + 5, 8, color, LV_OPA_COVER);
}

static void scenery(lv_draw_ctx_t *ctx, const lv_area_t *o, const mole_game_t *game,
                    uint32_t now)
{
    static const int16_t flowers[][2] = {
        {15, 70}, {112, 66}, {210, 73}, {305, 66}, {111, 113}, {211, 118},
        {13, 121}, {307, 112}, {113, 161}, {207, 158}, {24, 161}, {298, 160},
    };
    static const int16_t tufts[][2] = {
        {30, 96}, {130, 90}, {192, 98}, {288, 90}, {96, 138}, {226, 142},
        {8, 148}, {312, 138}, {150, 62}, {64, 160}, {256, 163}, {160, 114},
    };
    bool fever = game->fever_ms > 0u;
    lv_color_t top = lv_color_hex(fever ? FEVER_TOP : SKY_TOP);
    lv_color_t low = lv_color_hex(fever ? FEVER_LOW : SKY_LOW);
    uint32_t cloud_color = fever ? 0xFFEBD2 : WHITE;
    lv_area_t clip;
    const lv_area_t *saved;

    for (int band = 0; band < 15; ++band) {
        rect(ctx, o, -8, -8 + band * 4, 336, 4,
             lv_color_mix(low, top, (uint8_t)(band * 255 / 14)), 0, LV_OPA_COVER);
    }
    disc(ctx, o, 222, 38, 15, fever ? 0xFFF0A0 : 0xFFF6C2, LV_OPA_40);
    disc(ctx, o, 222, 38, 10, fever ? 0xFFE066 : 0xFFF09A, LV_OPA_COVER);
    cloud(ctx, o, (int)((now / 90u + 40u) % 420u) - 60, 26, cloud_color);
    cloud(ctx, o, (int)((now / 140u + 230u) % 420u) - 60, 31, cloud_color);
    cloud(ctx, o, (int)((now / 200u + 350u) % 420u) - 60, 24, cloud_color);

    if (clip_begin(ctx, o, -8, 20, 336, 33, &clip, &saved)) {
        box(ctx, o, 15, 40, 301, 301, HILL_FAR, LV_RADIUS_CIRCLE, LV_OPA_COVER);
        box(ctx, o, -40, 33, 201, 201, HILL_NEAR, LV_RADIUS_CIRCLE, LV_OPA_COVER);
        box(ctx, o, 170, 41, 221, 221, HILL_NEAR, LV_RADIUS_CIRCLE, LV_OPA_COVER);
        clip_end(ctx, saved);
    }
    box(ctx, o, -8, 50, 336, 4, HEDGE, 0, LV_OPA_COVER);
    box(ctx, o, -8, 54, 336, 126, LAWN, 0, LV_OPA_COVER);
    box(ctx, o, -8, 63, 336, 13, LAWN_DARK, 0, LV_OPA_COVER);
    box(ctx, o, -8, 94, 336, 21, LAWN_DARK, 0, LV_OPA_COVER);
    box(ctx, o, -8, 143, 336, 37, LAWN_DARK, 0, LV_OPA_COVER);

    for (unsigned i = 0; i < sizeof(tufts) / sizeof(tufts[0]); ++i) {
        int x = tufts[i][0];
        int y = tufts[i][1];
        box(ctx, o, x, y, 1, 3, HEDGE, 0, LV_OPA_COVER);
        box(ctx, o, x + 2, y - 2, 1, 5, HEDGE, 0, LV_OPA_COVER);
        box(ctx, o, x + 4, y, 1, 3, HEDGE, 0, LV_OPA_COVER);
    }
    for (unsigned i = 0; i < sizeof(flowers) / sizeof(flowers[0]); ++i) {
        int x = flowers[i][0];
        int y = flowers[i][1];
        uint32_t petal = (i % 3u) == 0u ? 0xFFB5CC : (i % 3u) == 1u ? WHITE : 0xFFF3A6;
        box(ctx, o, x - 2, y - 1, 5, 3, petal, 1, LV_OPA_COVER);
        box(ctx, o, x - 1, y - 2, 3, 5, petal, 1, LV_OPA_COVER);
        box(ctx, o, x, y, 1, 1, ORANGE, 0, LV_OPA_COVER);
    }
    if (fever) {
        /* Slow confetti in the sky while everything is worth double. */
        for (unsigned i = 0; i < 9u; ++i) {
            int x = (int)((i * 37u + 11u) % 320u);
            int y = (int)((now / (22u + i * 3u) + i * 19u) % 52u) + 22;
            uint32_t tint = (i % 3u) == 0u ? YELLOW : (i % 3u) == 1u ? WHITE : 0xFF8FB0;
            sparkle(ctx, o, x, y, (int)((now / 120u + i) % 3u), tint, LV_OPA_COVER);
        }
    }
}

static void hole_draw(lv_draw_ctx_t *ctx, const lv_area_t *o, int cx, int cy,
                      bool aimed, bool fever, uint32_t now)
{
    box(ctx, o, cx - 31, cy - 9, 62, 23, DIRT_DARK, 11, LV_OPA_COVER);
    box(ctx, o, cx - 31, cy - 12, 62, 23, DIRT, 11, LV_OPA_COVER);
    box(ctx, o, cx - 22, cy - 11, 30, 2, DIRT_LITE, 1, LV_OPA_COVER);
    box(ctx, o, cx - 25, cy - 7, 50, 14, HOLE, 7, LV_OPA_COVER);
    box(ctx, o, cx - 21, cy - 3, 42, 10, HOLE_DEEP, 5, LV_OPA_COVER);
    box(ctx, o, cx + 22, cy + 6, 3, 2, DIRT_LITE, 1, LV_OPA_COVER);
    box(ctx, o, cx - 28, cy + 3, 2, 2, DIRT_LITE, 1, LV_OPA_COVER);
    if (aimed) {
        int pulse = (int)((now / 110u) % 4u);
        int grow = pulse == 3 ? 1 : pulse;
        frame(ctx, o, cx - 35 - grow, cy - 16 - grow, 70 + grow * 2, 31 + grow * 2,
              16 + grow, 2, fever ? YELLOW : WHITE, grow == 0 ? LV_OPA_COVER : LV_OPA_70);
    }
}

/* ---- moles ------------------------------------------------------------- */

static void bomb_draw(lv_draw_ctx_t *ctx, const lv_area_t *o, const mole_pose_t *p)
{
    int top = p->base - p->height;
    int cx = p->cx;
    bool spark = ((p->now / 70u) & 1u) != 0u;

    line(ctx, o, cx, top + 1, cx + 5, top - 7, 2, WOOD, LV_OPA_COVER, true);
    disc(ctx, o, cx + 6, top - 9, spark ? 4 : 3, spark ? YELLOW : ORANGE, LV_OPA_COVER);
    disc(ctx, o, cx + 6, top - 9, 1, WHITE, LV_OPA_COVER);
    box(ctx, o, cx - 5, top - 1, 10, 6, BOMB_LITE, 2, LV_OPA_COVER);
    disc(ctx, o, cx, top + 20, 19, BOMB_DARK, LV_OPA_COVER);
    disc(ctx, o, cx, top + 20, 18, BOMB, LV_OPA_COVER);
    box(ctx, o, cx - 12, top + 7, 9, 5, BOMB_LITE, 2, LV_OPA_COVER);
    box(ctx, o, cx - 14, top + 14, 3, 3, BOMB_LITE, 1, LV_OPA_COVER);
    /* Angry eyes: whites cut by a slanted lid. */
    disc(ctx, o, cx - 7, top + 20, 4, WHITE, LV_OPA_COVER);
    disc(ctx, o, cx + 7, top + 20, 4, WHITE, LV_OPA_COVER);
    box(ctx, o, cx - 8 + p->look_x / 2, top + 20, 3, 3, RED, 1, LV_OPA_COVER);
    box(ctx, o, cx + 6 + p->look_x / 2, top + 20, 3, 3, RED, 1, LV_OPA_COVER);
    line(ctx, o, cx - 13, top + 13, cx - 2, top + 18, 4, BOMB, LV_OPA_COVER, false);
    line(ctx, o, cx + 13, top + 13, cx + 2, top + 18, 4, BOMB, LV_OPA_COVER, false);
    box(ctx, o, cx - 7, top + 28, 14, 4, WHITE, 1, LV_OPA_COVER);
    for (int tooth = -4; tooth <= 4; tooth += 4) {
        box(ctx, o, cx + tooth - 1, top + 28, 1, 4, BOMB, 0, LV_OPA_COVER);
    }
}

static void mole_draw(lv_draw_ctx_t *ctx, const lv_area_t *o, const mole_pose_t *p)
{
    bool gold = p->kind == MOLE_KIND_GOLD;
    uint32_t fur = gold ? GOLD_FUR : FUR;
    uint32_t dark = gold ? GOLD_DARK : FUR_DARK;
    uint32_t belly = gold ? GOLD_BELLY : BELLY;
    int w = p->width;
    int l = p->cx - w / 2;
    int mid = l + w / 2;
    int top = p->base - p->height;
    int eye_y;
    int eye_l;
    int eye_r;
    lv_area_t clip;
    const lv_area_t *saved;

    if (p->height <= 0) return;
    if (!clip_begin(ctx, o, p->cx - 28, p->base - 80, 56, 80, &clip, &saved)) return;
    if (p->kind == MOLE_KIND_BOMB) {
        bomb_draw(ctx, o, p);
        clip_end(ctx, saved);
        return;
    }
#define FY(d) (top + (d) * p->face / MOLE_FULL)
    eye_y = FY(14);
    eye_l = l + 10;
    eye_r = l + w - 11;

    disc(ctx, o, l + 5, FY(5), 5, dark, LV_OPA_COVER);
    disc(ctx, o, l + w - 6, FY(5), 5, dark, LV_OPA_COVER);
    disc(ctx, o, l + 5, FY(5), 4, fur, LV_OPA_COVER);
    disc(ctx, o, l + w - 6, FY(5), 4, fur, LV_OPA_COVER);
    disc(ctx, o, l + 5, FY(5), 2, BLUSH, LV_OPA_COVER);
    disc(ctx, o, l + w - 6, FY(5), 2, BLUSH, LV_OPA_COVER);

    box(ctx, o, l - 1, top - 1, w + 2, MOLE_FULL + 40, dark, (w + 2) / 2, LV_OPA_COVER);
    box(ctx, o, l, top, w, MOLE_FULL + 40, fur, w / 2, LV_OPA_COVER);
    box(ctx, o, l + 8, top + 3, 9, 3, WHITE, 2, LV_OPA_30);
    box(ctx, o, mid - 11, FY(31), 22, 60, belly, 11, LV_OPA_COVER);

    if (p->helmet) {
        lv_area_t dome_clip;
        const lv_area_t *dome_saved;
        if (clip_begin(ctx, o, l - 6, top - 6, w + 12, FY(9) - top + 6, &dome_clip, &dome_saved)) {
            disc(ctx, o, mid, top + 18, 22, HELMET_DARK, LV_OPA_COVER);
            disc(ctx, o, mid, top + 18, 21, HELMET, LV_OPA_COVER);
            box(ctx, o, mid - 3, top - 4, 6, 20, HELMET_LITE, 0, LV_OPA_COVER);
            box(ctx, o, l + 3, top + 2, 6, 3, HELMET_LITE, 1, LV_OPA_70);
            clip_end(ctx, dome_saved);
        }
        box(ctx, o, l - 5, FY(9) - 1, w + 10, 5, HELMET_DARK, 2, LV_OPA_COVER);
        box(ctx, o, l - 4, FY(9) - 1, w + 8, 2, HELMET_LITE, 1, LV_OPA_COVER);
    }

    disc(ctx, o, l + 4, FY(23), 3, BLUSH, LV_OPA_70);
    disc(ctx, o, l + w - 5, FY(23), 3, BLUSH, LV_OPA_70);

    if (p->mood == MOOD_HIT) {
        for (int side = 0; side < 2; ++side) {
            int ex = side ? eye_r : eye_l;
            line(ctx, o, ex - 3, eye_y - 3, ex + 3, eye_y + 3, 2, INK, LV_OPA_COVER, true);
            line(ctx, o, ex - 3, eye_y + 3, ex + 3, eye_y - 3, 2, INK, LV_OPA_COVER, true);
        }
    } else if (p->mood == MOOD_CHEEKY) {
        for (int side = 0; side < 2; ++side) {
            int ex = side ? eye_r : eye_l;
            line(ctx, o, ex - 4, eye_y + 2, ex, eye_y - 2, 2, INK, LV_OPA_COVER, true);
            line(ctx, o, ex, eye_y - 2, ex + 4, eye_y + 2, 2, INK, LV_OPA_COVER, true);
        }
    } else if (p->blink) {
        box(ctx, o, eye_l - 4, eye_y, 9, 2, INK, 1, LV_OPA_COVER);
        box(ctx, o, eye_r - 4, eye_y, 9, 2, INK, 1, LV_OPA_COVER);
    } else {
        int big = p->mood == MOOD_SHOCK ? 6 : 5;
        int pupil = p->mood == MOOD_SHOCK ? 1 : 2;
        int lx = p->mood == MOOD_SHOCK ? 0 : p->look_x;
        int ly = p->mood == MOOD_SHOCK ? 0 : p->look_y;
        disc(ctx, o, eye_l, eye_y, big, WHITE, LV_OPA_COVER);
        disc(ctx, o, eye_r, eye_y, big, WHITE, LV_OPA_COVER);
        disc(ctx, o, eye_l + lx, eye_y + ly, pupil, INK, LV_OPA_COVER);
        disc(ctx, o, eye_r + lx, eye_y + ly, pupil, INK, LV_OPA_COVER);
        if (pupil > 1) {
            box(ctx, o, eye_l + lx - 2, eye_y + ly - 2, 2, 2, WHITE, 0, LV_OPA_COVER);
            box(ctx, o, eye_r + lx - 2, eye_y + ly - 2, 2, 2, WHITE, 0, LV_OPA_COVER);
        }
    }

    box(ctx, o, mid - 9, FY(20), 18, 12, belly, 6, LV_OPA_COVER);
    box(ctx, o, mid - 4, FY(19), 8, 6, NOSE, 3, LV_OPA_COVER);
    box(ctx, o, mid - 2, FY(19) + 1, 2, 1, WHITE, 0, LV_OPA_80);
    if (p->mood == MOOD_HIT || p->mood == MOOD_SHOCK) {
        box(ctx, o, mid - 4, FY(27), 8, 6, INK, 3, LV_OPA_COVER);
        box(ctx, o, mid - 2, FY(27) + 3, 4, 3, NOSE, 1, LV_OPA_COVER);
    } else {
        box(ctx, o, mid - 6, FY(26), 12, 1, dark, 0, LV_OPA_COVER);
        box(ctx, o, mid - 3, FY(26) + 1, 6, 4, WHITE, 1, LV_OPA_COVER);
        box(ctx, o, mid, FY(26) + 1, 1, 4, TAN, 0, LV_OPA_COVER);
        if (p->mood == MOOD_CHEEKY) {
            box(ctx, o, mid + 3, FY(26) + 1, 5, 6, NOSE, 2, LV_OPA_COVER);
        }
    }
    /* The part that is still inside the hole sits in shadow. */
    box(ctx, o, l - 1, p->base - 4, w + 2, 4, HOLE_DEEP, 0, LV_OPA_20);
#undef FY
    clip_end(ctx, saved);
}

static float ease_out_back(float t)
{
    float u = t - 1.0f;
    return 1.0f + 2.70158f * u * u * u + 1.70158f * u * u;
}

/* Works out how the mole in a hole should be drawn. False when nothing shows. */
static bool pose_for(const mole_game_t *game, unsigned index, uint32_t now, mole_pose_t *p)
{
    const mole_hole_t *hole = &game->holes[index];
    int cx = MOLE_HOLE_X(index);
    int cy = MOLE_HOLE_Y(index);
    float t;

    memset(p, 0, sizeof(*p));
    p->cx = cx;
    p->base = HOLE_BASE(cy);
    p->width = MOLE_WIDE;
    p->face = MOLE_FULL;
    p->kind = hole->kind;
    p->helmet = hole->kind == MOLE_KIND_HELMET && hole->hp > 1u;
    p->now = now;
    switch (hole->state) {
    case MOLE_STATE_RISING:
        t = (float)hole->timer_ms / (float)MOLE_RISE_MS;
        p->height = (int)((float)MOLE_FULL * ease_out_back(t > 1.0f ? 1.0f : t));
        break;
    case MOLE_STATE_UP:
        p->height = MOLE_FULL +
                    polar(lv_trigo_sin((int16_t)((now / 3u + index * 70u) % 360u)), 1);
        if (hole->flinch_ms > 0u) {
            p->mood = MOOD_SHOCK;
            p->cx += ((hole->flinch_ms / 40u) & 1u) ? 2 : -2;
            p->height -= 4;
        }
        break;
    case MOLE_STATE_SINKING:
        t = (float)hole->timer_ms / (float)MOLE_SINK_MS;
        p->height = (int)((float)MOLE_FULL * (1.0f - t * t));
        p->mood = MOOD_CHEEKY;
        break;
    case MOLE_STATE_HIT:
        if (hole->kind == MOLE_KIND_BOMB) return false;
        p->mood = MOOD_HIT;
        if (hole->timer_ms < 80u) {
            int k = (int)hole->timer_ms;
            p->height = MOLE_FULL - (MOLE_FULL - MOLE_SQUASH) * k / 80;
            p->width = MOLE_WIDE + 6 * k / 80;
            p->face = p->height;
        } else if (hole->timer_ms < 300u) {
            p->height = MOLE_SQUASH + (int)((hole->timer_ms / 55u) & 1u);
            p->width = MOLE_WIDE + 6;
            p->face = MOLE_SQUASH;
        } else {
            int left = (int)MOLE_HIT_MS - (int)hole->timer_ms;
            p->height = MOLE_SQUASH * (left > 0 ? left : 0) / (int)(MOLE_HIT_MS - 300u);
            p->width = MOLE_WIDE + 4;
            p->face = MOLE_SQUASH;
        }
        break;
    default:
        return false;
    }
    p->look_x = clampi(((int)game->hammer_x - cx) / 28, -2, 2);
    p->look_y = clampi(((int)game->hammer_y - cy) / 20, -1, 2);
    p->blink = p->mood == MOOD_IDLE &&
               ((now + (uint32_t)hole->look * 41u) % 2700u) < 130u;
    return p->height > 0;
}

static void mole_extras(lv_draw_ctx_t *ctx, const lv_area_t *o, const mole_game_t *game,
                        unsigned index, const mole_pose_t *p, uint32_t now)
{
    const mole_hole_t *hole = &game->holes[index];
    int top = p->base - p->height;

    if (p->kind != MOLE_KIND_BOMB && p->height >= 36 &&
        (hole->state == MOLE_STATE_UP || hole->state == MOLE_STATE_RISING)) {
        uint32_t fur = p->kind == MOLE_KIND_GOLD ? GOLD_FUR : FUR;
        uint32_t dark = p->kind == MOLE_KIND_GOLD ? GOLD_DARK : FUR_DARK;
        box(ctx, o, p->cx - 23, p->base - 4, 10, 7, dark, 3, LV_OPA_COVER);
        box(ctx, o, p->cx - 22, p->base - 3, 8, 5, fur, 2, LV_OPA_COVER);
        box(ctx, o, p->cx + 13, p->base - 4, 10, 7, dark, 3, LV_OPA_COVER);
        box(ctx, o, p->cx + 14, p->base - 3, 8, 5, fur, 2, LV_OPA_COVER);
    }
    if (p->kind == MOLE_KIND_GOLD && hole->state != MOLE_STATE_HIT) {
        for (unsigned i = 0; i < 3u; ++i) {
            int size = (int)((now / 90u + i * 2u) % 5u);
            int x = p->cx + (i == 0u ? -24 : i == 1u ? 23 : 6);
            int y = top + (i == 0u ? 10 : i == 1u ? 18 : -7);
            sparkle(ctx, o, x, y, size > 3 ? 1 : size, WHITE, LV_OPA_COVER);
        }
    }
    if (hole->state == MOLE_STATE_HIT && hole->timer_ms >= 60u && p->height > 8) {
        /* Three stars circling a dizzy head. */
        for (unsigned i = 0; i < 3u; ++i) {
            int angle = (int)((now * 3u / 5u + i * 120u) % 360u);
            int x = p->cx + polar(lv_trigo_cos((int16_t)angle), 17);
            int y = top - 6 + polar(lv_trigo_sin((int16_t)angle), 4);
            sparkle(ctx, o, x, y, 2, i == 0u ? WHITE : YELLOW, LV_OPA_COVER);
        }
    }
}

/* ---- effects ----------------------------------------------------------- */

/* Rising text stops under the HUD instead of sliding behind it. */
static int popup_y(int y)
{
    return y < 35 ? 35 : y;
}

static void fx_draw(lv_draw_ctx_t *ctx, const lv_area_t *o, const mole_fx_t *fx, unsigned index)
{
    int cx = MOLE_HOLE_X(index);
    int cy = MOLE_HOLE_Y(index);
    int age = fx->age_ms;
    char value[12];

    switch (fx->kind) {
    case MOLE_FX_SCORE: {
        bool gold = fx->mole == MOLE_KIND_GOLD;
        uint32_t tint = gold ? YELLOW : WHITE;
        int rise = age / 20;
        int scale = age < 70 ? 3 : 2;
        if (age < 220) {
            int r = 9 + age / 7;
            frame(ctx, o, cx - r, cy - 26 - r, r * 2 + 1, r * 2 + 1, LV_RADIUS_CIRCLE,
                  age < 110 ? 3 : 2, tint, fade(220 - age, 220));
        }
        if (age < 320) {
            int reach = 13 + age / 6;
            for (int ray = 0; ray < 8; ++ray) {
                int angle = ray * 45 + 22;
                int x = cx + polar(lv_trigo_cos((int16_t)angle), reach);
                int y = cy - 26 + polar(lv_trigo_sin((int16_t)angle), reach * 3 / 4);
                sparkle(ctx, o, x, y, age < 160 ? 2 : 1,
                        (ray & 1) ? YELLOW : tint, fade(320 - age, 200));
            }
        }
        snprintf(value, sizeof(value), "+%d", (int)fx->value);
        pix_pop(ctx, o, cx, popup_y(cy - 44 - rise), value, scale,
                fx->value >= 150 ? ORANGE : fx->value >= 40 ? YELLOW : WHITE,
                INK, fade((int)MOLE_FX_MS - age, 180));
        break;
    }
    case MOLE_FX_MISS: {
        if (age < 360) {
            int puff = 3 + age / 45;
            lv_opa_t opa = fade(360 - age, 360);
            disc(ctx, o, cx - 17 - age / 30, cy + 1 - age / 60, puff, DUST, opa);
            disc(ctx, o, cx + 17 + age / 30, cy + 1 - age / 60, puff, DUST, opa);
            disc(ctx, o, cx, cy - 9 - age / 25, puff - 1, DUST, opa);
        }
        if (age < 520) {
            pix_pop(ctx, o, cx, popup_y(cy - 30 - age / 30), "MISS", 1, WHITE, INK,
                    fade(520 - age, 200));
        }
        break;
    }
    case MOLE_FX_CRACK: {
        /* The helmet spins off in an arc. */
        int x = cx + 8 + age / 5;
        int y = cy - 40 - age / 9 + age * age / 2000;
        lv_opa_t opa = fade(560 - age, 160);
        box(ctx, o, x - 10, y - 6, 20, 11, HELMET, 6, opa);
        box(ctx, o, x - 2, y - 6, 4, 9, HELMET_LITE, 0, opa);
        box(ctx, o, x - 13, y + 3, 26, 4, HELMET_DARK, 2, opa);
        if (age < 200) {
            for (int ray = 0; ray < 4; ++ray) {
                int angle = ray * 90 + 45;
                int reach = 10 + age / 8;
                sparkle(ctx, o, cx + polar(lv_trigo_cos((int16_t)angle), reach),
                        cy - 40 + polar(lv_trigo_sin((int16_t)angle), reach), 2,
                        HELMET_LITE, fade(200 - age, 200));
            }
        }
        if (age < 480) {
            pix_pop(ctx, o, cx - 8, popup_y(cy - 54 - age / 40), "CLANG!", 1, WHITE,
                    HELMET_DARK, fade(480 - age, 160));
        }
        break;
    }
    case MOLE_FX_BOMB: {
        int y = cy - 16;
        if (age < 420) {
            lv_opa_t opa = fade(420 - age, 300);
            disc(ctx, o, cx, y, 10 + age / 9, ORANGE, opa);
            disc(ctx, o, cx, y, 7 + age / 13, YELLOW, opa);
            if (age < 220) disc(ctx, o, cx, y, 4 + age / 18, WHITE, fade(220 - age, 160));
            for (int ray = 0; ray < 6; ++ray) {
                int angle = ray * 60 + 15;
                int reach = 16 + age / 5;
                disc(ctx, o, cx + polar(lv_trigo_cos((int16_t)angle), reach),
                     y + polar(lv_trigo_sin((int16_t)angle), reach * 2 / 3), 2,
                     (ray & 1) ? YELLOW : RED, opa);
            }
        }
        if (age > 120) {
            lv_opa_t opa = fade((int)MOLE_FX_MS - age, 400);
            int drift = (age - 120) / 14;
            disc(ctx, o, cx - 9, y - 6 - drift, 6 + drift / 5, SMOKE, opa / 2);
            disc(ctx, o, cx + 8, y - 12 - drift, 5 + drift / 5, SMOKE, opa / 2);
        }
        snprintf(value, sizeof(value), "%dS", (int)fx->value);
        pix_pop(ctx, o, cx, popup_y(cy - 52 - age / 28), value, age < 80 ? 4 : 3, 0xFF5964,
                0x40060C, fade((int)MOLE_FX_MS - age, 180));
        break;
    }
    default:
        break;
    }
}

/* ---- hammer ------------------------------------------------------------ */

static void hammer_draw(lv_draw_ctx_t *ctx, const lv_area_t *o, const mole_game_t *game,
                        uint32_t now)
{
    int t = game->swing_ms;
    int anchor_x = (int)game->hammer_x;
    int anchor_y = (int)game->hammer_y;
    int hover_y = anchor_y - 6 + polar(lv_trigo_sin((int16_t)((now / 4u) % 360u)), 2);
    int grip_x = anchor_x + 40;
    int grip_y = hover_y;
    int angle = HAMMER_REST;
    int cos_a;
    int sin_a;
    int head_x;
    int head_y;
    int nx;
    int ny;
    int ux;
    int uy;

    if (t < (int)MOLE_SWING_MS) {
        mole_pose_t pose;
        int cy = MOLE_HOLE_Y(game->swing_hole);
        int contact = cy - 3;
        int strike_y;
        if (pose_for(game, game->swing_hole, now, &pose) && pose.height > 8) {
            contact = pose.base - pose.height;
        }
        strike_y = contact - 8;
        if (t < 50) {
            int k = t * t * 100 / 2500;
            angle = HAMMER_REST - (HAMMER_REST - 8) * k / 100;
            grip_y = hover_y + (strike_y - hover_y) * k / 100;
        } else if (t < 150) {
            angle = 8 + 8 * (t - 50) / 100;
            grip_y = strike_y;
        } else {
            int left = (int)MOLE_SWING_MS - t;
            int k = 100 - left * left * 100 / 22500;
            angle = 16 + (HAMMER_REST - 16) * k / 100;
            grip_y = strike_y + (hover_y - strike_y) * k / 100;
        }
        if (t < 110) {
            lv_draw_arc_dsc_t arc;
            lv_point_t centre = {(lv_coord_t)(o->x1 + grip_x), (lv_coord_t)(o->y1 + grip_y)};
            lv_draw_arc_dsc_init(&arc);
            arc.color = lv_color_white();
            arc.width = 16;
            arc.opa = fade(110 - t, 260);
            lv_draw_arc(ctx, &arc, &centre, HAMMER_REACH + 8,
                        (uint16_t)(180 + angle), 180 + HAMMER_REST);
        }
    }

    cos_a = lv_trigo_cos((int16_t)angle);
    sin_a = lv_trigo_sin((int16_t)angle);
    head_x = grip_x - polar(cos_a, HAMMER_REACH);
    head_y = grip_y - polar(sin_a, HAMMER_REACH);
    nx = -polar(sin_a, 14);
    ny = polar(cos_a, 14);
    ux = polar(cos_a, 6);
    uy = polar(sin_a, 6);

    line(ctx, o, head_x, head_y, grip_x + ux, grip_y + uy, 7, WOOD_DARK, LV_OPA_COVER, true);
    line(ctx, o, head_x, head_y, grip_x + ux, grip_y + uy, 4, WOOD, LV_OPA_COVER, true);
    line(ctx, o, grip_x - ux / 2, grip_y - uy / 2, grip_x + ux, grip_y + uy, 4, WOOD_DARK,
         LV_OPA_50, true);
    line(ctx, o, head_x - nx * 15 / 14, head_y - ny * 15 / 14,
         head_x + nx * 15 / 14, head_y + ny * 15 / 14, 20, MALLET_DARK, LV_OPA_COVER, false);
    line(ctx, o, head_x - nx, head_y - ny, head_x + nx, head_y + ny, 18, MALLET,
         LV_OPA_COVER, false);
    line(ctx, o, head_x - nx, head_y - ny, head_x - nx * 9 / 14, head_y - ny * 9 / 14, 18,
         MALLET_CAP, LV_OPA_COVER, false);
    line(ctx, o, head_x + nx * 9 / 14, head_y + ny * 9 / 14, head_x + nx, head_y + ny, 18,
         MALLET_CAP, LV_OPA_COVER, false);
    line(ctx, o, head_x - nx * 7 / 14 - ux, head_y - ny * 7 / 14 - uy,
         head_x + nx * 7 / 14 - ux, head_y + ny * 7 / 14 - uy, 3, MALLET_LITE,
         LV_OPA_COVER, true);
}

/* ---- HUD --------------------------------------------------------------- */

static void hud(lv_draw_ctx_t *ctx, const lv_area_t *o, const mole_game_t *game, uint32_t now)
{
    char value[16];
    bool bump = game->since_score_ms < 130u;
    uint32_t seconds = (game->time_left_ms + 999u) / 1000u;
    bool hurry = game->phase == MOLE_PHASE_RUNNING && game->time_left_ms <= 5000u &&
                 game->intro_ms == 0u;
    int fill = (int)(game->time_left_ms * 70u / MOLE_ROUND_MS);
    uint32_t bar = game->time_left_ms > MOLE_ROUND_MS / 2u ? 0x7BE55A :
                   game->time_left_ms > MOLE_ROUND_MS / 5u ? YELLOW : RED;
    unsigned multiplier = mole_game_multiplier(game);

    box(ctx, o, 5, 4, 86, 20, CHIP, 10, LV_OPA_70);
    star(ctx, o, 16, 14, 7, YELLOW, LV_OPA_COVER);
    snprintf(value, sizeof(value), "%05lu",
             (unsigned long)(game->score > 99999u ? 99999u : game->score));
    pix_shadow(ctx, o, 27, bump ? 6 : 7, value, 2, bump ? YELLOW : WHITE, CHIP_DEEP,
               LV_OPA_COVER);

    box(ctx, o, 101, 4, 118, 20, CHIP, 10, LV_OPA_70);
    disc(ctx, o, 112, 14, 6, hurry && ((now / 160u) & 1u) ? RED : WHITE, LV_OPA_COVER);
    box(ctx, o, 112, 10, 1, 5, INK, 0, LV_OPA_COVER);
    box(ctx, o, 112, 14, 4, 1, INK, 0, LV_OPA_COVER);
    box(ctx, o, 122, 9, 72, 10, CHIP_DEEP, 5, LV_OPA_COVER);
    if (hurry && ((now / 160u) & 1u)) bar = WHITE;
    if (fill > 0) box(ctx, o, 123, 10, fill < 4 ? 4 : fill, 8, bar, 4, LV_OPA_COVER);
    snprintf(value, sizeof(value), "%02lu", (unsigned long)(seconds > 99u ? 99u : seconds));
    pix(ctx, o, 200, 11, value, 1, hurry ? 0xFF8C8C : WHITE, LV_OPA_COVER);

    box(ctx, o, 229, 4, 86, 20, CHIP, 10, LV_OPA_70);
    pix(ctx, o, 237, 11, "HI", 1, YELLOW, LV_OPA_COVER);
    snprintf(value, sizeof(value), "%05lu",
             (unsigned long)(game->best > 99999u ? 99999u : game->best));
    pix_shadow(ctx, o, 252, 7, value, 2, 0xFFE9A8, CHIP_DEEP, LV_OPA_COVER);

    if (game->fever_ms > 0u) {
        lv_color_t glow = lv_color_hsv_to_rgb((uint16_t)((now / 3u) % 360u), 70, 100);
        int left = (int)(game->fever_ms * 78u / MOLE_FEVER_MS);
        rect(ctx, o, 121, 27, 78, 4, lv_color_hex(CHIP_DEEP), 2, LV_OPA_60);
        rect(ctx, o, 121, 27, left < 3 ? 3 : left, 4, glow, 2, LV_OPA_COVER);
        if (game->phase == MOLE_PHASE_RUNNING) {
            bool pop = game->fever_ms + 220u > MOLE_FEVER_MS;
            pix_pop(ctx, o, 160, pop ? 145 : 152, "FEVER x2", pop ? 3 : 2,
                    lv_color_to32(glow) & 0xFFFFFFu, INK, LV_OPA_COVER);
        }
    } else if (game->phase != MOLE_PHASE_READY) {
        /* Ten clean hits in a row light the fever. */
        for (unsigned pip = 0; pip < MOLE_FEVER_CHARGE; ++pip) {
            bool lit = pip < game->fever_charge;
            box(ctx, o, 121 + (int)pip * 8, 27, 6, 4, lit ? ORANGE : CHIP_DEEP, 1,
                lit ? LV_OPA_COVER : LV_OPA_50);
        }
    }
    if (multiplier > 1u && game->phase == MOLE_PHASE_RUNNING) {
        bool pop = game->since_combo_ms < 150u;
        int width;
        snprintf(value, sizeof(value), "x%u", multiplier);
        width = pix_width(value, pop ? 3 : 2);
        pix_pop(ctx, o, 9 + width / 2, pop ? 145 : 152, value, pop ? 3 : 2, YELLOW, INK,
                LV_OPA_COVER);
        pix_pop(ctx, o, 9 + width + 5 + pix_width("COMBO", 1) / 2, 159, "COMBO", 1, WHITE, INK,
                LV_OPA_COVER);
    }
}

/* ---- cards ------------------------------------------------------------- */

static void panel(lv_draw_ctx_t *ctx, const lv_area_t *o)
{
    box(ctx, o, 0, 0, 320, 170, 0x10200F, 0, LV_OPA_40);
    box(ctx, o, 41, 30, 244, 120, 0x10200F, 14, LV_OPA_40);
    box(ctx, o, 38, 26, 244, 120, PANEL_EDGE, 14, LV_OPA_COVER);
    box(ctx, o, 41, 29, 238, 114, CREAM, 11, LV_OPA_COVER);
    box(ctx, o, 49, 32, 222, 2, WHITE, 1, LV_OPA_70);
}

static void buttons(lv_draw_ctx_t *ctx, const lv_area_t *o, uint8_t selection,
                    const char *action, uint32_t now)
{
    for (int i = 0; i < 2; ++i) {
        bool on = selection == (uint8_t)i;
        int x = i == 0 ? 58 : 166;
        int y = 113 - (on && ((now / 260u) & 1u) ? 1 : 0);
        const char *text = i == 0 ? action : "HOME";
        box(ctx, o, x, y + 3, 96, 24, on ? LEAF_DARK : 0xC9B487, 8, LV_OPA_COVER);
        box(ctx, o, x, y, 96, 24, on ? LEAF : TAN, 8, LV_OPA_COVER);
        if (on) box(ctx, o, x + 6, y + 2, 84, 2, WHITE, 1, LV_OPA_50);
        if (on) {
            pix_centre(ctx, o, x + 48, y + 6, text, 2, WHITE, LEAF_DARK, LV_OPA_COVER);
        } else {
            pix(ctx, o, x + 48 - pix_width(text, 2) / 2, y + 6, text, 2, PANEL_EDGE,
                LV_OPA_COVER);
        }
    }
}

static void legend(lv_draw_ctx_t *ctx, const lv_area_t *o, int x, mole_kind_t kind,
                   const char *value, uint32_t color, uint32_t now)
{
    mole_pose_t pose;
    memset(&pose, 0, sizeof(pose));
    pose.cx = x + 21;
    pose.base = 90;
    pose.height = 30;
    pose.width = MOLE_WIDE;
    pose.face = MOLE_FULL;
    pose.kind = (uint8_t)kind;
    pose.helmet = kind == MOLE_KIND_HELMET;
    pose.now = now;
    pose.blink = ((now + (uint32_t)x * 13u) % 2400u) < 130u;
    mole_draw(ctx, o, &pose);
    box(ctx, o, x, 89, 43, 4, DIRT, 2, LV_OPA_COVER);
    box(ctx, o, x + 29, 75, 29, 15, CREAM, 7, LV_OPA_COVER);
    box(ctx, o, x + 31, 77, 25, 11, color, 5, LV_OPA_COVER);
    pix(ctx, o, x + 44 - pix_width(value, 1) / 2, 79, value, 1, WHITE, LV_OPA_COVER);
}

static void ready_card(lv_draw_ctx_t *ctx, const lv_area_t *o, uint8_t selection,
                       uint32_t now)
{
    panel(ctx, o);
    pix_centre(ctx, o, 160, 33, "MOLE SMASH", 3, PANEL_EDGE, 0xF2B24C, LV_OPA_COVER);
    legend(ctx, o, 45, MOLE_KIND_NORMAL, "+10", PANEL_EDGE, now);
    legend(ctx, o, 103, MOLE_KIND_HELMET, "+20", HELMET_DARK, now);
    legend(ctx, o, 161, MOLE_KIND_GOLD, "+50", 0xC98A00, now);
    legend(ctx, o, 219, MOLE_KIND_BOMB, "-3S", RED, now);
    label(ctx, o, 41, 94, 238, "Tilt to aim, knock or click!", PANEL_EDGE,
          LV_TEXT_ALIGN_CENTER);
    buttons(ctx, o, selection, "START", now);
}

static void paused_card(lv_draw_ctx_t *ctx, const lv_area_t *o, const mole_game_t *game,
                        uint8_t selection, uint32_t now)
{
    char info[48];
    panel(ctx, o);
    pix_centre(ctx, o, 160, 38, "PAUSED", 3, PANEL_EDGE, 0xF2B24C, LV_OPA_COVER);
    snprintf(info, sizeof(info), "Score %lu   -   %lu s left",
             (unsigned long)game->score,
             (unsigned long)((game->time_left_ms + 999u) / 1000u));
    label(ctx, o, 41, 68, 238, info, PANEL_EDGE, LV_TEXT_ALIGN_CENTER);
    label(ctx, o, 41, 88, 238, "Tilt to aim, knock or click!", 0xA07850,
          LV_TEXT_ALIGN_CENTER);
    buttons(ctx, o, selection, "RESUME", now);
}

static void result_card(lv_draw_ctx_t *ctx, const lv_area_t *o, const mole_game_t *game,
                        uint8_t selection, uint32_t age, uint32_t now)
{
    char value[16];
    unsigned stars = mole_game_stars(game->score);
    uint32_t shown = age >= 900u ? game->score :
                     (uint32_t)((uint64_t)game->score * age / 900u);

    bool record = game->new_best && age >= 900u;

    panel(ctx, o);
    if (record) {
        pix_centre(ctx, o, 160, 34 - (int)((now / 220u) & 1u), "NEW BEST!", 2, RED, 0xFFC08A,
                   LV_OPA_COVER);
    } else {
        pix_centre(ctx, o, 160, 34, "TIME UP!", 2, PANEL_EDGE, 0xF2B24C, LV_OPA_COVER);
    }

    pix(ctx, o, 76 - pix_width("HITS", 1) / 2, 54, "HITS", 1, 0xA07850, LV_OPA_COVER);
    snprintf(value, sizeof(value), "%u", (unsigned)game->hits);
    pix(ctx, o, 76 - pix_width(value, 2) / 2, 64, value, 2, PANEL_EDGE, LV_OPA_COVER);
    pix(ctx, o, 244 - pix_width("COMBO", 1) / 2, 54, "COMBO", 1, 0xA07850, LV_OPA_COVER);
    snprintf(value, sizeof(value), "%u", (unsigned)game->max_combo);
    pix(ctx, o, 244 - pix_width(value, 2) / 2, 64, value, 2, PANEL_EDGE, LV_OPA_COVER);

    for (unsigned i = 0; i < 3u; ++i) {
        uint32_t appear = 350u + i * 260u;
        bool earned = i < stars && age >= appear;
        int radius = earned && age < appear + 120u ? 14 : 11;
        int cx = 130 + (int)i * 30;
        int cy = i == 1u ? 61 : 65;
        star(ctx, o, cx, cy + 1, radius + 2, earned ? 0xC98A00 : 0xD8C59A, LV_OPA_COVER);
        star(ctx, o, cx, cy, radius, earned ? YELLOW : TAN, LV_OPA_COVER);
    }

    snprintf(value, sizeof(value), "%lu", (unsigned long)shown);
    pix_centre(ctx, o, 160, 81, value, 3, record ? RED : PANEL_EDGE,
               record ? 0xFFD0A0 : 0xE0CDA0, LV_OPA_COVER);
    if (game->new_best) {
        if (age > 700u) {
            /* Confetti falls over the card for a moment, then settles. */
            for (unsigned i = 0; i < 12u; ++i) {
                int x = 48 + (int)((i * 53u + 7u) % 224u);
                int y = 32 + (int)((age / (9u + i % 4u) + i * 23u) % 76u);
                uint32_t tint = (i % 3u) == 0u ? RED : (i % 3u) == 1u ? LEAF : 0x3E7FE2;
                box(ctx, o, x, y, 3, 3, tint, (int)(i & 1u), LV_OPA_COVER);
            }
        }
    }
    buttons(ctx, o, selection, "RETRY", now);
}

/* ---- public ------------------------------------------------------------ */

void mole_render(lv_draw_ctx_t *ctx, const lv_area_t *a, const mole_game_t *game,
                 uint8_t selection, uint32_t phase_age_ms, uint32_t now_ms)
{
    lv_area_t scene = *a;
    bool fever = game->fever_ms > 0u;
    bool playing = game->phase == MOLE_PHASE_RUNNING;

    if (game->since_bomb_ms < MOLE_SHAKE_MS) {
        int t = game->since_bomb_ms;
        int amp = 1 + 5 * ((int)MOLE_SHAKE_MS - t) / (int)MOLE_SHAKE_MS;
        lv_area_move(&scene, (lv_coord_t)(((t / 35) & 1) ? amp : -amp),
                     (lv_coord_t)(((t / 50) & 1) ? -amp / 2 : amp / 2));
    }

    scenery(ctx, &scene, game, now_ms);
    for (unsigned index = 0; index < MOLE_HOLES; ++index) {
        mole_pose_t pose;
        hole_draw(ctx, &scene, MOLE_HOLE_X(index), MOLE_HOLE_Y(index),
                  playing && game->target == index, fever, now_ms);
        if (!pose_for(game, index, now_ms, &pose)) continue;
        mole_draw(ctx, &scene, &pose);
        mole_extras(ctx, &scene, game, index, &pose, now_ms);
    }
    /* The hammer waits behind the "READY?" banner and drops in on "GO!". */
    if ((playing && game->intro_ms <= 450u) || game->phase == MOLE_PHASE_PAUSED) {
        hammer_draw(ctx, &scene, game, now_ms);
    }
    for (unsigned index = 0; index < MOLE_HOLES; ++index) {
        if (game->fx[index].kind != MOLE_FX_NONE) {
            fx_draw(ctx, &scene, &game->fx[index], index);
        }
    }

    if (game->since_bomb_ms < 260u) {
        box(ctx, a, 0, 0, 320, 170, RED, 0,
            (lv_opa_t)(100 * (260 - (int)game->since_bomb_ms) / 260));
    }
    if (playing && game->intro_ms == 0u && game->time_left_ms <= 5000u) {
        /* A red frame beats once a second for the last five. */
        uint32_t beat = game->time_left_ms % 1000u;
        frame(ctx, a, 0, 0, 320, 170, 0, 4, RED, (lv_opa_t)(40u + beat * 180u / 1000u));
    }
    hud(ctx, a, game, now_ms);

    if (playing && game->intro_ms > 0u) {
        bool go = game->intro_ms <= 450u;
        const char *word = go ? "GO!" : "READY?";
        int scale = go ? (game->intro_ms > 330u ? 6 : 5) : 4;
        box(ctx, a, go ? 96 : 58, 60, go ? 128 : 204, 50, 0x10200F, 14, LV_OPA_50);
        pix_centre(ctx, a, 160, 85 - scale * 7 / 2, word, scale, go ? YELLOW : WHITE,
                   go ? MALLET_DARK : LEAF_DARK, LV_OPA_COVER);
    }

    if (game->phase == MOLE_PHASE_READY) {
        ready_card(ctx, a, selection, now_ms);
    } else if (game->phase == MOLE_PHASE_PAUSED) {
        paused_card(ctx, a, game, selection, now_ms);
    } else if (game->phase == MOLE_PHASE_GAME_OVER) {
        result_card(ctx, a, game, selection, phase_age_ms, now_ms);
    }
}

void mole_render_icon(lv_draw_ctx_t *ctx, const lv_area_t *a, int centre_x, int base_y,
                      uint32_t now_ms)
{
    mole_pose_t pose;
    memset(&pose, 0, sizeof(pose));
    pose.cx = centre_x;
    pose.base = base_y;
    pose.height = 26;
    pose.width = MOLE_WIDE;
    pose.face = MOLE_FULL;
    pose.kind = MOLE_KIND_NORMAL;
    pose.now = now_ms;
    pose.blink = (now_ms % 2600u) < 130u;
    box(ctx, a, centre_x - 25, base_y - 4, 50, 8, HOLE, 4, LV_OPA_COVER);
    mole_draw(ctx, a, &pose);
    box(ctx, a, centre_x - 29, base_y - 1, 58, 7, DIRT, 3, LV_OPA_COVER);
    box(ctx, a, centre_x - 21, base_y, 28, 2, DIRT_LITE, 1, LV_OPA_COVER);
}
