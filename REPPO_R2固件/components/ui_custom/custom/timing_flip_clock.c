#include "timing_flip_clock.h"

enum {
    CARD_WIDTH = 71,
    CARD_GAP = 12,
    LEAF_HEIGHT = 25,
    FLIP_MS = 440,
    OPEN_ANGLE = 180,
};

typedef struct {
    lv_obj_t obj;
    int8_t previous[2];
    int8_t current[2];
    int16_t angle;
} flip_clock_t;

static void clock_event(const lv_obj_class_t *class, lv_event_t *event);

static const lv_obj_class_t clock_class = {
    .base_class = &lv_obj_class,
    .instance_size = sizeof(flip_clock_t),
    .event_cb = clock_event,
};

static lv_area_t card_bounds(const lv_obj_t *clock, unsigned index)
{
    const lv_area_t *bounds = &clock->coords;
    lv_coord_t x = bounds->x1 + (lv_area_get_width(bounds) - 2 * CARD_WIDTH - CARD_GAP) / 2
                   + (lv_coord_t)index * (CARD_WIDTH + CARD_GAP);
    lv_coord_t y = bounds->y1 + (lv_area_get_height(bounds) - 2 * LEAF_HEIGHT - 4) / 2;
    return (lv_area_t){x, y, x + CARD_WIDTH - 1, y + 2 * LEAF_HEIGHT + 3};
}

static void fill(lv_draw_ctx_t *ctx, const lv_area_t *area, lv_color_t color,
                 lv_coord_t radius, lv_opa_t opacity)
{
    lv_draw_rect_dsc_t dsc;
    lv_draw_rect_dsc_init(&dsc);
    dsc.bg_color = color;
    dsc.bg_opa = opacity;
    dsc.radius = radius;
    lv_draw_rect(ctx, &dsc, area);
}

/* Both resting and turning leaves use the original clock font. Only a turning
 * leaf projects individual glyph rows around the hinge, with no image buffer. */
static void draw_leaf(lv_draw_ctx_t *ctx, const lv_area_t *card,
                      const lv_draw_label_dsc_t *ink, int value, bool upper,
                      lv_coord_t height)
{
    if (height <= 0) return;
    lv_coord_t hinge = card->y1 + 1 + LEAF_HEIGHT;
    lv_area_t paper = {card->x1 + 1, hinge - height, card->x2 - 1, hinge + height - 1};
    lv_area_t half = paper;
    if (upper) half.y2 = hinge - 1;
    else half.y1 = hinge;

    const lv_area_t *saved_clip = ctx->clip_area;
    lv_area_t clip;
    if (!_lv_area_intersect(&clip, &half, saved_clip)) return;
    ctx->clip_area = &clip;
    lv_color_t face = lv_color_hex(upper ? 0xf8fafc : 0xeaf0f5);
    lv_opa_t shade = (LEAF_HEIGHT - height) * 90 / LEAF_HEIGHT;
    fill(ctx, &paper, lv_color_mix(lv_color_hex(0x8fa6ba), face, shade), 5, ink->opa);

    uint32_t first = value < 0 ? '-' : '0' + value / 10;
    uint32_t second = value < 0 ? '-' : '0' + value % 10;
    lv_coord_t advance = lv_font_get_glyph_width(ink->font, '0', 0);
    lv_coord_t x = card->x1 + (CARD_WIDTH - 2 * advance) / 2;
    lv_coord_t text_y = hinge - ink->font->line_height / 2 + 1;

    /* Fixed digit cells keep narrow glyphs and the initial dashes centered. */
    lv_point_t a = {x + (advance - lv_font_get_glyph_width(ink->font, first, 0)) / 2, text_y};
    lv_point_t b = {x + advance + (advance - lv_font_get_glyph_width(ink->font, second, 0)) / 2, text_y};
    if (height == LEAF_HEIGHT) {
        lv_draw_letter(ctx, ink, &a, first);
        lv_draw_letter(ctx, ink, &b, second);
    } else {
        lv_coord_t flat_top = upper ? hinge - LEAF_HEIGHT : hinge;
        lv_area_t row = clip;
        ctx->clip_area = &row;
        for (lv_coord_t y = clip.y1; y <= clip.y2; ++y) {
            int sample = (2 * (y - half.y1) + 1) * LEAF_HEIGHT / (2 * height);
            row.y1 = row.y2 = y;
            a.y = b.y = text_y + y - (flat_top + sample);
            lv_draw_letter(ctx, ink, &a, first);
            lv_draw_letter(ctx, ink, &b, second);
        }
    }
    ctx->clip_area = saved_clip;
}

static void draw_card(lv_draw_ctx_t *ctx, const lv_area_t *card,
                      const lv_draw_label_dsc_t *ink, int from, int to, int angle)
{
    if (!_lv_area_is_on(card, ctx->clip_area)) return;
    const bool moving = from != to && angle < OPEN_ANGLE;
    lv_area_t edge = *card;
    edge.y1 += 2;
    fill(ctx, &edge, lv_color_hex(0xbdcad5), 6, ink->opa);
    edge.y1 -= 2;
    edge.y2 -= 2;
    fill(ctx, &edge, lv_color_hex(0xd1dbe4), 6, ink->opa);

    draw_leaf(ctx, card, ink, to, true, LEAF_HEIGHT);
    draw_leaf(ctx, card, ink, moving ? from : to, false, LEAF_HEIGHT);
    lv_coord_t hinge = card->y1 + 1 + LEAF_HEIGHT;
    if (moving) {
        bool upper = angle < 90;
        int projected = lv_trigo_sin(upper ? 90 - angle : angle - 90);
        lv_coord_t height = (LEAF_HEIGHT * projected + LV_TRIGO_SIN_MAX / 2) / LV_TRIGO_SIN_MAX;
        draw_leaf(ctx, card, ink, upper ? from : to, upper, height);
        if (height < LEAF_HEIGHT) {
            lv_coord_t lip_y = upper ? hinge - height : hinge + height;
            lv_area_t lip = {card->x1 + 4, lip_y, card->x2 - 4, lip_y};
            lv_opa_t lip_opa = ink->opa * (LEAF_HEIGHT - height) / (3 * LEAF_HEIGHT);
            fill(ctx, &lip, lv_color_hex(0x637d93), 0, lip_opa);
        }
    }

    lv_area_t crease = {card->x1 + 1, hinge, card->x2 - 1, hinge};
    fill(ctx, &crease, lv_color_hex(0x8b9dac), 0, ink->opa * LV_OPA_40 / LV_OPA_COVER);
    lv_area_t pin = {card->x1, hinge - 1, card->x1 + 2, hinge + 1};
    fill(ctx, &pin, lv_color_hex(0x94a9ba), 1, ink->opa);
    pin.x1 = card->x2 - 2;
    pin.x2 = card->x2;
    fill(ctx, &pin, lv_color_hex(0x94a9ba), 1, ink->opa);
}

static void clock_event(const lv_obj_class_t *class, lv_event_t *event)
{
    LV_UNUSED(class);
    if (lv_obj_event_base(&clock_class, event) != LV_RES_OK ||
        lv_event_get_code(event) != LV_EVENT_DRAW_MAIN) return;

    lv_obj_t *obj = lv_event_get_target(event);
    flip_clock_t *clock = (flip_clock_t *)obj;
    lv_draw_ctx_t *ctx = lv_event_get_draw_ctx(event);
    lv_draw_label_dsc_t ink;
    lv_draw_label_dsc_init(&ink);
    lv_obj_init_draw_label_dsc(obj, LV_PART_MAIN, &ink);
    if (ink.opa <= LV_OPA_MIN) return;
    for (unsigned i = 0; i < 2; ++i) {
        lv_area_t card = card_bounds(obj, i);
        draw_card(ctx, &card, &ink, clock->previous[i], clock->current[i], clock->angle);
    }
    lv_coord_t x = obj->coords.x1 + lv_obj_get_width(obj) / 2;
    lv_coord_t y = obj->coords.y1 + lv_obj_get_height(obj) / 2;
    lv_area_t dot = {x - 2, y - 7, x + 1, y - 4};
    fill(ctx, &dot, ink.color, LV_RADIUS_CIRCLE, ink.opa * LV_OPA_80 / LV_OPA_COVER);
    lv_area_move(&dot, 0, 10);
    fill(ctx, &dot, ink.color, LV_RADIUS_CIRCLE, ink.opa * LV_OPA_80 / LV_OPA_COVER);
}

static flip_clock_t *clock_on(lv_obj_t *label)
{
    lv_obj_t *child = label ? lv_obj_get_child(label, 0) : NULL;
    return child && lv_obj_check_type(child, &clock_class) ? (flip_clock_t *)child : NULL;
}

void timing_flip_clock_attach(lv_obj_t *time_label)
{
    if (!time_label || clock_on(time_label)) return;
    lv_obj_t *obj = lv_obj_class_create_obj(&clock_class, time_label);
    if (!obj) return;
    flip_clock_t *clock = (flip_clock_t *)obj;
    clock->previous[0] = clock->previous[1] = -1;
    clock->current[0] = clock->current[1] = -1;
    clock->angle = OPEN_ANGLE;
    lv_obj_class_init_obj(obj);
    lv_obj_remove_style_all(obj);
    lv_obj_set_size(obj, LV_PCT(100), LV_PCT(100));
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_label_set_text_static(time_label, "");
}

static void turn_leaf(void *var, int32_t angle)
{
    flip_clock_t *clock = var;
    clock->angle = angle;
    for (unsigned i = 0; i < 2; ++i) {
        if (clock->previous[i] != clock->current[i]) {
            lv_area_t card = card_bounds(&clock->obj, i);
            lv_obj_invalidate_area(&clock->obj, &card);
        }
    }
}

void timing_flip_clock_set(lv_obj_t *time_label, int hour, int minute)
{
    if (hour < 0 || hour > 23 || minute < 0 || minute > 59) return;
    flip_clock_t *clock = clock_on(time_label);
    if (!clock) return;
    if (clock->current[0] == hour && clock->current[1] == minute) return;

    bool snap = clock->current[0] < 0 || clock->angle < OPEN_ANGLE;
    clock->previous[0] = clock->current[0];
    clock->previous[1] = clock->current[1];
    clock->current[0] = hour;
    clock->current[1] = minute;
    if (snap) {
        lv_anim_del(clock, turn_leaf);
        clock->angle = OPEN_ANGLE;
        lv_obj_invalidate(&clock->obj);
        return;
    }

    lv_anim_t turn;
    lv_anim_init(&turn);
    lv_anim_set_var(&turn, clock);
    lv_anim_set_exec_cb(&turn, turn_leaf);
    lv_anim_set_values(&turn, 0, OPEN_ANGLE);
    lv_anim_set_time(&turn, FLIP_MS);
    if (!lv_anim_start(&turn)) turn_leaf(clock, OPEN_ANGLE);
}
