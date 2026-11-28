#include "gui_guider.h"
#include "timing_flip_clock.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { WIDTH = 320, HEIGHT = 170 };
static lv_color_t pixels[HEIGHT][WIDTH], prior[HEIGHT][WIDTH];
static lv_color_t strip[WIDTH * 24];
static const char *snapshots;

/* The screen and all of its assets are the generated firmware originals.
 * The button's navigation and hardware time source are outside this widget. */
void events_init_screen_timing(lv_ui *ui) { (void)ui; }

static void flush(lv_disp_drv_t *disp, const lv_area_t *area, lv_color_t *data)
{
    unsigned width = lv_area_get_width(area);
    for (int y = area->y1; y <= area->y2; ++y) {
        memcpy(&pixels[y][area->x1], data, width * sizeof(*data));
        data += width;
    }
    lv_disp_flush_ready(disp);
}

static void advance(unsigned ms)
{
    for (unsigned i = 0; i < ms; i += 10) {
        lv_tick_inc(10);
        lv_timer_handler();
    }
    lv_refr_now(NULL);
}

static void snapshot(const char *name)
{
    if (!snapshots) return;
    char path[1024];
    snprintf(path, sizeof(path), "%s/%s.ppm", snapshots, name);
    FILE *file = fopen(path, "wb");
    assert(file != NULL);
    fprintf(file, "P6\n%d %d\n255\n", WIDTH, HEIGHT);
    for (int y = 0; y < HEIGHT; ++y) {
        for (int x = 0; x < WIDTH; ++x) {
            uint32_t rgb = lv_color_to32(pixels[y][x]);
            uint8_t channels[] = {rgb >> 16, rgb >> 8, rgb};
            fwrite(channels, sizeof(channels), 1, file);
        }
    }
    fclose(file);
}

static void open_screen(lv_ui *ui)
{
    setup_scr_screen_timing(ui);
    lv_label_set_text_static(ui->screen_timing_label_day, "Wednesday");
    lv_label_set_text_static(ui->screen_timing_label_date, "2026-11-25");
    lv_obj_add_flag(ui->screen_timing_img_wifidis, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(ui->screen_timing_img_baticon, LV_OBJ_FLAG_HIDDEN);
    lv_scr_load(ui->screen_timing);
    advance(100);
}

static void remember(void) { memcpy(prior, pixels, sizeof(prior)); }

static void assert_only_clock_changed(lv_obj_t *host)
{
    lv_area_t clock;
    lv_obj_get_coords(host, &clock);
    unsigned changes = 0;
    for (int y = 0; y < HEIGHT; ++y) {
        for (int x = 0; x < WIDTH; ++x) {
            if (pixels[y][x].full == prior[y][x].full) continue;
            assert(x >= clock.x1 && x <= clock.x2 && y >= clock.y1 && y <= clock.y2);
            ++changes;
        }
    }
    assert(changes > 0);
}

static uint32_t clock_hash(lv_obj_t *host, bool hours_only)
{
    lv_area_t clock;
    lv_obj_get_coords(host, &clock);
    if (hours_only) clock.x2 = clock.x1 + lv_area_get_width(&clock) / 2 - 1;
    uint32_t hash = 2166136261u;
    for (int y = clock.y1; y <= clock.y2; ++y)
        for (int x = clock.x1; x <= clock.x2; ++x)
            hash = (hash ^ pixels[y][x].full) * 16777619u;
    return hash;
}

int main(void)
{
    snapshots = getenv("REPPO_FLIP_CLOCK_SNAPSHOTS");
    lv_init();
    lv_disp_draw_buf_t buffer;
    lv_disp_draw_buf_init(&buffer, strip, NULL, sizeof(strip) / sizeof(strip[0]));
    lv_disp_drv_t driver;
    lv_disp_drv_init(&driver);
    driver.hor_res = WIDTH;
    driver.ver_res = HEIGHT;
    driver.flush_cb = flush;
    driver.draw_buf = &buffer;
    lv_disp_drv_register(&driver);
    lv_obj_t *home = lv_scr_act();
    lv_ui ui = {0};
    open_screen(&ui);
    lv_obj_t *host = ui.screen_timing_label_realtime;
    remember();
    timing_flip_clock_attach(host);
    advance(100);
    assert_only_clock_changed(host);
    uint32_t placeholder = clock_hash(host, false);
    timing_flip_clock_set(host, 10, 58);
    advance(0);
    uint32_t first = clock_hash(host, false);
    assert(first != placeholder);
    advance(900);
    assert(first == clock_hash(host, false));
    uint16_t idle_animations = lv_anim_count_running();

    /* The existing entrance moves the host and fades it from transparent to opaque. */
    lv_obj_add_flag(host, LV_OBJ_FLAG_HIDDEN);
    advance(0);
    uint32_t empty = clock_hash(host, false);
    lv_obj_clear_flag(host, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_opa(host, LV_OPA_TRANSP, 0);
    advance(0);
    assert(clock_hash(host, false) == empty);
    lv_obj_set_style_opa(host, LV_OPA_50, 0);
    advance(0);
    assert(clock_hash(host, false) != empty && clock_hash(host, false) != first);
    lv_obj_set_style_opa(host, LV_OPA_COVER, 0);
    advance(0);
    assert(clock_hash(host, false) == first);

    /* A repeat request during a minute turn must not restart it. */
    uint32_t original_hours = clock_hash(host, true);
    timing_flip_clock_set(host, 10, 59);
    uint32_t last = first;
    unsigned distinct_steps = 0;
    for (int i = 0; i < 30; ++i) {
        advance(30);
        assert(clock_hash(host, true) == original_hours);
        uint32_t current = clock_hash(host, false);
        distinct_steps += current != last;
        last = current;
        timing_flip_clock_set(host, 10, 59);
    }
    assert(distinct_steps >= 3 && last != first && lv_anim_count_running() == idle_animations);
    snapshot("before");
    uint32_t before_rollover = clock_hash(host, false);
    timing_flip_clock_set(host, 11, 0);
    for (int i = 0; i < 25; ++i) {
        char name[24];
        snprintf(name, sizeof(name), "turn-%02d", i);
        advance(30);
        snapshot(name);
    }
    assert(clock_hash(host, true) != original_hours);
    assert(clock_hash(host, false) != before_rollover);
    snapshot("after");

    /* Capture reference midnight from a fresh, unanimated first reading. */
    lv_scr_load(home);
    lv_obj_del(ui.screen_timing);
    open_screen(&ui);
    host = ui.screen_timing_label_realtime;
    timing_flip_clock_attach(host);
    timing_flip_clock_set(host, 0, 0);
    advance(100);
    uint32_t midnight = clock_hash(host, false);
    timing_flip_clock_set(host, 23, 59);
    advance(900);
    assert(clock_hash(host, false) != midnight);
    timing_flip_clock_set(host, 0, 0);
    advance(900);
    assert(clock_hash(host, false) == midnight);

    /* Synchronizing the RTC again during a turn must leave the latest reading. */
    timing_flip_clock_set(host, 0, 1);
    advance(90);
    timing_flip_clock_set(host, 0, 0);
    advance(0);
    assert(clock_hash(host, false) == midnight);
    advance(900);
    assert(clock_hash(host, false) == midnight);
    lv_point_t point = {.x = 90, .y = 64};
    assert(lv_indev_search_obj(ui.screen_timing, &point) == ui.screen_timing_btn_main);
    timing_flip_clock_set(host, 0, 1);
    advance(90);
    lv_scr_load(home);
    lv_obj_del(ui.screen_timing);
    advance(900);
    assert(lv_anim_count_running() == idle_animations);
    return 0;
}
