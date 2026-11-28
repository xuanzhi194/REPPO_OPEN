/* Browser port for the project's actual LVGL tree, event handlers and portable apps. */
#include <emscripten.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>
#include "lvgl.h"
#include "gui_guider.h"
#include "custom.h"
#include "timing_flip_clock.h"
#include "ui_locale.h"
#include "nvs.h"
#include "game_machine.h"
#include "game_score_storage.h"
#include "gash_machine.h"
#include "keep_machine.h"
#include "book_machine.h"
#include "imu_motion.h"
#include "game_knock.h"
#include "inspiration_ui.h"
#include "inspiration_service.h"
#include "hardware.h"
#include "ws2812b.h"
#include "app_led.h"
#include "buzzer.h"

lv_ui guider_ui;
typedef struct { const char *name; size_t offset; } object_entry;
typedef struct { const char *name; size_t offset, del_offset; ui_setup_scr_t setup; } screen_entry;
#include "registry.h"
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
static uint8_t pixels[320 * 170 * 4];
static lv_color_t draw_pixels[320 * 40];
static lv_indev_t *keypad;
static int pointer_x, pointer_y, pointer_down;
typedef struct { int x, y, down; } pointer_event;
static pointer_event pointer_events[64];
static unsigned pointer_head, pointer_tail;
static int battery = 82;
static bool charging;
static double speed = 1, previous_time, tick_fraction;
static uint32_t scan_due, connect_due;
static int pending_screen = -1;
static char namespaces[16][48];
static unsigned namespace_count;
static game_knock_t knock_filter;
static uint32_t knock_count;
static bool knock_mode;
static imu_sample_t imu = { .accel_g = {0, 0, 1}, .valid = true };
static bool transitioning(void)
{
    lv_disp_t *disp = lv_disp_get_default();
    return disp && (disp->scr_to_load || disp->prev_scr);
}

EM_JS(void, paint, (const uint8_t *data), {
    if (Module.onSimFrame) Module.onSimFrame(HEAPU8.subarray(data, data + 320 * 170 * 4));
});
EM_JS(void, state_out, (const char *json), {
    if (Module.onSimState) Module.onSimState(JSON.parse(UTF8ToString(json)));
});
EM_JS(void, message_out, (const char *message), {
    if (Module.onSimEvent) Module.onSimEvent(UTF8ToString(message));
});
EM_JS(double, store_read, (const char *ns, const char *key), {
    try {
        const raw = localStorage.getItem('reppo-sim:' + UTF8ToString(ns) + ':' + UTF8ToString(key));
        return raw === null || !Number.isFinite(Number(raw)) ? -1 : Number(raw);
    } catch (_) { return -1; }
});
EM_JS(void, store_write, (const char *ns, const char *key, double value), {
    try { localStorage.setItem('reppo-sim:' + UTF8ToString(ns) + ':' + UTF8ToString(key), String(value)); }
    catch (_) {}
});
static void log_line(const char *text) { message_out(text); }
static void browser_lv_log(const char *text) { log_line(text); }

esp_err_t nvs_open(const char *name, nvs_open_mode_t mode, nvs_handle_t *handle)
{
    (void)mode;
    for (unsigned i = 0; i < namespace_count; ++i)
        if (!strcmp(name, namespaces[i])) { *handle = i + 1; return ESP_OK; }
    if (namespace_count >= COUNT(namespaces)) return ESP_FAIL;
    snprintf(namespaces[namespace_count], sizeof(namespaces[0]), "%s", name);
    *handle = ++namespace_count;
    return ESP_OK;
}
esp_err_t nvs_get_u32(nvs_handle_t h, const char *key, uint32_t *value)
{
    if (!h || h > namespace_count) return ESP_FAIL;
    double result = store_read(namespaces[h - 1], key);
    if (result < 0) return ESP_ERR_NVS_NOT_FOUND;
    *value = (uint32_t)result;
    return ESP_OK;
}
esp_err_t nvs_get_u8(nvs_handle_t h, const char *key, uint8_t *value)
{ uint32_t v; esp_err_t e = nvs_get_u32(h, key, &v); if (!e) *value = v; return e; }
esp_err_t nvs_set_u32(nvs_handle_t h, const char *key, uint32_t value)
{ if (!h || h > namespace_count) return ESP_FAIL; store_write(namespaces[h - 1], key, value); return ESP_OK; }
esp_err_t nvs_set_u8(nvs_handle_t h, const char *key, uint8_t v) { return nvs_set_u32(h, key, v); }
esp_err_t nvs_commit(nvs_handle_t h) { (void)h; return ESP_OK; }
void nvs_close(nvs_handle_t h) { (void)h; }
const char *esp_err_to_name(esp_err_t err) { return err == ESP_OK ? "OK" : "Browser storage error"; }
void imu_motion_latest(imu_sample_t *out) { *out = imu; }
void imu_motion_game_mode(bool on)
{
    if (on && !knock_mode) {
        game_knock_reset(&knock_filter);
        game_knock_feed(&knock_filter, imu.accel_g, lv_tick_get());
    }
    knock_mode = on;
}

uint32_t imu_motion_knock_count(void) { return knock_count; }

void voice_todo_start_mode(bool inspiration)
{ (void)inspiration; log_line("语音采集为硬件功能：可在右侧注入待办或灵感测试数据。"); }

static void flush(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *color)
{
    for (int y = area->y1; y <= area->y2; ++y) {
        for (int x = area->x1; x <= area->x2; ++x, ++color) {
            if (x < 0 || x >= 320 || y < 0 || y >= 170) continue;
            uint32_t c = lv_color_to32(*color);
            size_t n = ((size_t)y * 320 + x) * 4;
            pixels[n] = (c >> 16) & 255;
            pixels[n + 1] = (c >> 8) & 255;
            pixels[n + 2] = c & 255;
            pixels[n + 3] = 255;
        }
    }
    if (lv_disp_flush_is_last(drv)) paint(pixels);
    lv_disp_flush_ready(drv);
}
static void pointer_read(lv_indev_drv_t *drv, lv_indev_data_t *data)
{
    (void)drv;
    if (transitioning()) {
        pointer_tail = pointer_head; pointer_down = 0;
        data->point.x = pointer_x; data->point.y = pointer_y; data->state = LV_INDEV_STATE_REL;
        return;
    }
    if (pointer_head != pointer_tail) {
        pointer_event event = pointer_events[pointer_tail++ % COUNT(pointer_events)];
        data->point.x = event.x; data->point.y = event.y;
        data->state = event.down ? LV_INDEV_STATE_PR : LV_INDEV_STATE_REL;
        data->continue_reading = pointer_head != pointer_tail;
    } else {
        data->point.x = pointer_x; data->point.y = pointer_y;
        data->state = pointer_down ? LV_INDEV_STATE_PR : LV_INDEV_STATE_REL;
    }
}
typedef struct { uint32_t key; bool down; } key_event;
static key_event keys[128];
static unsigned key_head, key_tail;
static uint32_t last_key;
static bool key_down;
static void key_read(lv_indev_drv_t *drv, lv_indev_data_t *data)
{
    (void)drv;
    if (transitioning()) {
        key_tail = key_head; key_down = false; last_key = 0;
        data->key = 0; data->state = LV_INDEV_STATE_REL;
        return;
    }
    if (key_tail != key_head) {
        key_event e = keys[key_tail++ % COUNT(keys)];
        if (e.down && idle_sleep_consume_key(e.key)) { key_down = false; last_key = 0; }
        else { last_key = e.key; key_down = e.down; }
        data->continue_reading = key_tail != key_head;
    }
    data->key = last_key;
    data->state = key_down ? LV_INDEV_STATE_PR : LV_INDEV_STATE_REL;
}
EMSCRIPTEN_KEEPALIVE void sim_pointer(int x, int y, int down)
{
    pointer_x = x < 0 ? 0 : (x > 319 ? 319 : x); pointer_y = y < 0 ? 0 : (y > 169 ? 169 : y);
    if (down != pointer_down && pointer_head - pointer_tail < COUNT(pointer_events))
        pointer_events[pointer_head++ % COUNT(pointer_events)] = (pointer_event){pointer_x, pointer_y, down};
    pointer_down = down; if (down) idle_sleep_note_activity();
}
EMSCRIPTEN_KEEPALIVE void sim_key(int key, int down)
{ if (key_head - key_tail < COUNT(keys)) keys[key_head++ % COUNT(keys)] = (key_event){key, down}; }
EMSCRIPTEN_KEEPALIVE void sim_encoder(int direction)
{
    int key = direction < 0 ? LV_KEY_PREV : LV_KEY_NEXT;
    sim_key(key, 1); sim_key(key, 0);
}
EMSCRIPTEN_KEEPALIVE void sim_charging(int enabled)
{ charging = !!enabled; sim_hardware_battery(battery, charging); }
EMSCRIPTEN_KEEPALIVE void sim_speed(double value)
{ speed = value < 0 ? 0 : (value > 10 ? 10 : value); previous_time = emscripten_get_now(); }
EMSCRIPTEN_KEEPALIVE void sim_imu(float x, float y)
{
    imu.accel_g[0] = x;
    imu.accel_g[1] = y;
    if (knock_mode && game_knock_feed(&knock_filter, imu.accel_g, lv_tick_get())) {
        ++knock_count;
    }
}

static lv_obj_t *object_at(size_t offset) { return *(lv_obj_t **)((char *)&guider_ui + offset); }
static int active_screen(void)
{
    lv_obj_t *active = lv_scr_act();
    for (unsigned i = 0; i < COUNT(screens); ++i)
        if (object_at(screens[i].offset) == active) return i;
    return -1;
}
static void screen_deleted(lv_event_t *event)
{
    if (lv_event_get_target(event) != lv_event_get_current_target(event)) return;
    unsigned index = (unsigned)(uintptr_t)lv_event_get_user_data(event) - 1;
    if (index >= COUNT(screens)) return;
    const char *name = screens[index].name;
    size_t n = strlen(name);
    lv_obj_t *root = lv_event_get_target(event);
    /* Removing a focused child during destruction otherwise auto-focuses its sibling,
     * whose generated callback still needs the fields we are about to clear. */
    for (unsigned i = 0; i < COUNT(objects); ++i) {
        lv_obj_t *obj = object_at(objects[i].offset);
        if (obj && lv_obj_is_valid(obj) && lv_obj_get_screen(obj) == root) {
            lv_group_t *group = lv_obj_get_group(obj);
            if (group) lv_group_remove_all_objs(group);
        }
    }
    /* Guider leaves freed child pointers in lv_ui. Clear them before malloc can reuse them. */
    for (unsigned i = 0; i < COUNT(objects); ++i) {
        if (!strncmp(objects[i].name, name, n) &&
            (objects[i].name[n] == 0 || objects[i].name[n] == '_'))
            *(lv_obj_t **)((char *)&guider_ui + objects[i].offset) = NULL;
    }
    *(bool *)((char *)&guider_ui + screens[index].del_offset) = true;
}
static void track_screens(void)
{
    for (unsigned i = 0; i < COUNT(screens); ++i) {
        lv_obj_t *obj = object_at(screens[i].offset);
        if (obj && lv_obj_is_valid(obj)) {
            *(bool *)((char *)&guider_ui + screens[i].del_offset) = false;
            if (!lv_obj_get_event_user_data(obj, screen_deleted))
                lv_obj_add_event_cb(obj, screen_deleted, LV_EVENT_DELETE, (void *)(uintptr_t)(i + 1));
        }
    }
}
static lv_obj_t *find_widget(const char *name)
{
    for (unsigned i = 0; i < COUNT(objects); ++i) {
        if (strcmp(objects[i].name, name)) continue;
        lv_obj_t *obj = object_at(objects[i].offset);
        if (obj && lv_obj_is_valid(obj) && lv_obj_get_screen(obj) == lv_scr_act()) return obj;
    }
    return NULL;
}
EMSCRIPTEN_KEEPALIVE int sim_focus_widget(const char *name)
{
    lv_obj_t *obj = find_widget(name);
    if (!obj || !lv_obj_is_visible(obj) || !lv_obj_get_group(obj)) return 0;
    lv_group_focus_obj(obj);
    return 1;
}
EMSCRIPTEN_KEEPALIVE int sim_set_text(const char *name, const char *text)
{
    lv_obj_t *obj = find_widget(name);
    if (!obj) return 0;
    if (lv_obj_check_type(obj, &lv_label_class)) lv_label_set_text(obj, text);
    else if (lv_obj_check_type(obj, &lv_textarea_class)) lv_textarea_set_text(obj, text);
    else return 0;
    log_line("修改当前运行实例的文本；重新创建页面或重启模拟器会恢复源码内容。");
    return 1;
}
EMSCRIPTEN_KEEPALIVE int sim_load_screen(int index)
{ if (index < 0 || index >= (int)COUNT(screens)) return 0; pending_screen = index; return 1; }
static void load_pending(void)
{
    if (pending_screen < 0 || transitioning()) return;
    int index = pending_screen;
    pending_screen = -1;
    if (index == active_screen()) return;
    /* End in-flight transitions before replacing a screen: Guider also owns delete flags. */
    lv_obj_t *old = lv_scr_act();
    int old_index = active_screen();
    if (old_index == 0) {
        /* Splash has a private delayed callback; let it finish before a manual jump. */
        pending_screen = index;
        return;
    }
    if (old_index >= 0) *(bool *)((char *)&guider_ui + screens[old_index].del_offset) = true;
    if (guider_ui.g_kb_top_layer && lv_obj_is_valid(guider_ui.g_kb_top_layer))
        lv_obj_add_flag(guider_ui.g_kb_top_layer, LV_OBJ_FLAG_HIDDEN);
    if (!strcmp(screens[index].name, "screen_loading")) answer_book_rand_req = true;
    bool needs_todo_context = !strcmp(screens[index].name, "screen_todosel") ||
                              !strcmp(screens[index].name, "screen_todoback");
    if (needs_todo_context) {
        unsigned selected = 0;
        for (unsigned i = 0; i < ui_todo_list.count; ++i)
            if (ui_todo_list.items[i].done == !strcmp(screens[index].name, "screen_todoback")) { selected = i; break; }
        page_cur = selected / 4 + 1; todo_index = selected % 4;
        /* These original detail handlers read the previous list's labels. Supply that context
         * even when a user opens a detail directly from the simulator sidebar. */
        if (!guider_ui.screen_todolist || !lv_obj_is_valid(guider_ui.screen_todolist))
            setup_scr_screen_todolist(&guider_ui);
        lv_obj_t *labels[] = {guider_ui.screen_todolist_btn_todo1_label, guider_ui.screen_todolist_btn_todo2_label,
                              guider_ui.screen_todolist_btn_todo3_label, guider_ui.screen_todolist_btn_todo4_label};
        for (unsigned i = 0; i < 4; ++i) {
            unsigned item = (page_cur - 1) * 4 + i;
            lv_label_set_text(labels[i], item < ui_todo_list.count ? ui_todo_list.items[item].name : "");
        }
        snprintf(current_task_name, sizeof(current_task_name), "%s", ui_todo_list.items[selected].name);
    }
    lv_obj_t *existing = object_at(screens[index].offset);
    if (!existing || !lv_obj_is_valid(existing)) screens[index].setup(&guider_ui);
    lv_obj_t *next = object_at(screens[index].offset);
    track_screens();
    *(bool *)((char *)&guider_ui + screens[index].del_offset) = false;
    lv_scr_load(next);
    if (old && old != next && lv_obj_is_valid(old) && !(needs_todo_context && old == guider_ui.screen_todolist))
        lv_obj_del(old);
    idle_sleep_note_activity();
    log_line(screens[index].name);
}

static void set_hidden(lv_obj_t *obj, bool hidden)
{ if (!obj || !lv_obj_is_valid(obj)) return; if (hidden) lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN); else lv_obj_clear_flag(obj, LV_OBJ_FLAG_HIDDEN); }
static bool on_screen(lv_obj_t *obj) { return obj && obj == lv_scr_act() && !transitioning(); }
void main_screen_status_refresh(void)
{
    if (!on_screen(guider_ui.screen_main)) return;
    lv_arc_set_value(guider_ui.screen_main_arc_battery, battery);
    lv_label_set_text_fmt(guider_ui.screen_main_label_todonum, "%d", todo_sum);
    lv_label_set_text_fmt(guider_ui.screen_main_label_donenum, "%d", done_sum);
}
EMSCRIPTEN_KEEPALIVE void sim_hardware(int pct, int wifi, int ble)
{
    battery = pct < 0 ? 0 : (pct > 100 ? 100 : pct);
    sim_hardware_battery(battery, charging);
    wifi_success = !!wifi; ble_success = !!ble; ble_enabled = !!ble;
    if (ble_success) stop_ble_flow_light();
    if (on_screen(guider_ui.screen_wificfg)) { if (wifi_success) wifi_connect_show(); else wifi_disconnect_show(); }
    if (on_screen(guider_ui.screen_setting)) screen_setting_ble_refresh_icons();
    main_screen_status_refresh();
}
static void recount(void)
{
    done_sum = 0;
    for (unsigned i = 0; i < ui_todo_list.count; ++i) done_sum += !!ui_todo_list.items[i].done;
    todo_sum = ui_todo_list.count - done_sum;
    main_screen_status_refresh();
}
EMSCRIPTEN_KEEPALIVE int sim_add_todo(const char *name, int minutes)
{
    if (!name || !*name || ui_todo_list.count >= TODO_MAX_ITEMS) return 0;
    todo_item_t *item = &ui_todo_list.items[ui_todo_list.count++];
    memset(item, 0, sizeof(*item));
    inspiration_text_copy(item->name, sizeof(item->name), name);
    item->duration_min = minutes < 1 ? 1 : (minutes > 999 ? 999 : minutes);
    recount(); todo_ble_sync_ui_refresh();
    log_line("已注入模拟待办。");
    return 1;
}
EMSCRIPTEN_KEEPALIVE int sim_add_inspiration(const char *title, const char *text)
{
    inspiration_record_t record = {0};
    if (!text || !*text) return 0;
    inspiration_text_copy(record.title, sizeof(record.title), title);
    inspiration_text_copy(record.original, sizeof(record.original), text);
    inspiration_text_copy(record.text, sizeof(record.text), text);
    time_t now = time(NULL); struct tm *tm = localtime(&now);
    strftime(record.time, sizeof(record.time), "%Y-%m-%d %H:%M", tm);
    if (inspiration_storage_add(&record) != INSPIRATION_OK) return 0;
    inspiration_ui_open_hub();
    log_line("已保存模拟灵感，可在灵感库阅读和删除。");
    return 1;
}
static void mock_services(void)
{
    uint32_t tick = lv_tick_get();
    if (answer_book_rand_req) {
        answer_book_rand_req = false; answer_book_rand = rand();
        app_led_answer_loading_start(); log_line("答案之书：生成随机答案，启动原流水灯任务。");
    }
    if (answer_loading_led_stop_req) { answer_loading_led_stop_req = false; app_led_answer_loading_stop(); }
    if (led_green_en) { led_green_en = false; start_flow_light_fast_async(34, 80, 32); }
    if (led_red_en) { led_red_en = false; start_flow_light_fast_async(80, 32, 33); }
    if (ble_toggle_on_req || ble_toggle_off_req || ble_disconnect_req) {
        if (ble_disconnect_req) ble_success = false;
        if (ble_toggle_on_req) { ble_enabled = true; start_ble_flow_light(); }
        if (ble_toggle_off_req || ble_disconnect_req) stop_ble_flow_light();
        if (ble_toggle_off_req) ble_enabled = ble_success = false;
        ble_toggle_on_req = ble_toggle_off_req = ble_disconnect_req = false;
        if (on_screen(guider_ui.screen_setting)) screen_setting_ble_refresh_icons();
        log_line("已更新模拟 BLE 状态。");
    }
    if (wifi_scan_en) { wifi_scan_en = false; scan_due = tick + 700; log_line("模拟 Wi-Fi 扫描开始。"); }
    if (scan_due && tick >= scan_due) {
        scan_due = 0;
        if (on_screen(guider_ui.screen_wificfg)) {
            const char *names[] = {"REPPO Studio", "Home Lab", "Maker Space", "Demo Network"};
            lv_obj_t *buttons[] = {guider_ui.screen_wificfg_list_1_item0, guider_ui.screen_wificfg_list_1_item1,
                                   guider_ui.screen_wificfg_list_1_item2, guider_ui.screen_wificfg_list_1_item3};
            for (unsigned i = 0; i < 4; ++i) {
                for (unsigned j = 0; j < lv_obj_get_child_cnt(buttons[i]); ++j) {
                    lv_obj_t *child = lv_obj_get_child(buttons[i], j);
                    if (lv_obj_check_type(child, &lv_label_class)) lv_label_set_text(child, names[i]);
                }
            }
        }
        log_line("模拟 Wi-Fi 扫描完成，共 4 个网络。");
    }
    if (wifi_connect_en) { wifi_connect_en = false; connect_due = tick + 1200; log_line("正在模拟连接；不访问真实网络。"); }
    if (connect_due && tick >= connect_due) {
        connect_due = 0; wifi_success = true;
        if (on_screen(guider_ui.screen_wificfg)) wifi_connect_show();
        log_line("模拟 Wi-Fi 已连接。");
    }
    if (wifi_disconnect_en) {
        wifi_disconnect_en = false; wifi_success = false;
        if (on_screen(guider_ui.screen_wificfg)) wifi_disconnect_show();
        log_line("模拟 Wi-Fi 已断开。");
    }
    if (keyboard_start_en && on_screen(guider_ui.screen_wificfg)) {
        keyboard_start_en = false;
        lv_keyboard_set_textarea(guider_ui.g_kb_top_layer, guider_ui.screen_wificfg_ta_password);
        lv_obj_clear_flag(guider_ui.g_kb_top_layer, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(guider_ui.g_kb_top_layer);
    }
    if (todo_back_label) { todo_back_label = false; recount(); }
    if (todo_archive_label) {
        todo_archive_label = false;
        FILE *file = fopen("/spiffs/task_done.csv", "a");
        unsigned keep = 0;
        for (unsigned i = 0; i < ui_todo_list.count; ++i) {
            todo_item_t *item = &ui_todo_list.items[i];
            if (item->done) {
                char date[20]; time_t now = time(NULL); struct tm *tm = localtime(&now);
                strftime(date, sizeof(date), "%Y-%m-%d", tm);
                if (file) fprintf(file, "%s,%s,%u\n", item->name, date, item->duration_min);
            }
            else ui_todo_list.items[keep++] = *item;
        }
        if (file) fclose(file);
        ui_todo_list.count = keep; recount();
        if (on_screen(guider_ui.screen_donelist)) {
            donelist_load_from_csv(); done_total_tasks = ui_done_list.count;
            donelist_page_num = (done_total_tasks + 3) / 4; if (!donelist_page_num) donelist_page_num = 1;
            donelist_page_cur = 1; donelist_render_page(1);
            lv_label_set_text_fmt(guider_ui.screen_donelist_label_donenum, "%d", done_total_tasks);
            lv_label_set_text(guider_ui.screen_donelist_label_nosavenum, "0");
            lv_label_set_text_fmt(guider_ui.screen_donelist_label_page, "1/%d", donelist_page_num);
        }
        log_line("已归档模拟待办（当前浏览器运行实例）。");
    }
    if (countdown_timeout_pending) {
        countdown_timeout_pending = false; app_led_start_buzzer_timeout_task();
        log_line("番茄钟到时：已启动原报警流水灯任务。");
    }
    if (focus_complete_pending) {
        focus_complete_pending = false; all_focus_time += focus_session_minutes;
        if (focus_session_active && current_task_index >= 0 && current_task_index < ui_todo_list.count)
            ui_todo_list.items[current_task_index].done = true;
        focus_session_active = false; recount(); keep_note_activity();
    }
    if (on_screen(guider_ui.screen_main)) {
        static time_t last_clock;
        time_t now = time(NULL);
        if (now != last_clock) {
            char text[16]; struct tm *tm = localtime(&now);
            last_clock = now; strftime(text, sizeof(text), "%H:%M", tm);
            lv_label_set_text(guider_ui.screen_main_btn_realtime_label, text);
            main_screen_status_refresh();
        }
    }
    if (on_screen(guider_ui.screen_timing)) {
        time_t now = time(NULL); struct tm *tm = localtime(&now); char text[32];
        timing_flip_clock_set(guider_ui.screen_timing_label_realtime, tm->tm_hour, tm->tm_min);
        strftime(text, sizeof(text), "%Y-%m-%d", tm); lv_label_set_text(guider_ui.screen_timing_label_date, text);
        lv_label_set_text(guider_ui.screen_timing_label_day, ui_weekday(tm->tm_wday));
        lv_bar_set_value(guider_ui.screen_timing_bar_battery, battery, LV_ANIM_OFF);
        set_hidden(guider_ui.screen_timing_img_wificonnect, !wifi_success);
        set_hidden(guider_ui.screen_timing_img_wifidis, wifi_success);
    }
}

/* JSON introspection of the live tree; page and widget names come from the C header. */
static char json[100000];
static size_t json_n;
static void json_text(const char *text)
{
    json[json_n++] = '"';
    for (const unsigned char *p = (const unsigned char *)(text ? text : ""); *p && json_n < sizeof(json) - 12; ++p) {
        if (*p == '"' || *p == '\\') { json[json_n++] = '\\'; json[json_n++] = *p; }
        else if (*p < 32) json_n += snprintf(json + json_n, sizeof(json) - json_n, "\\u%04x", *p);
        else json[json_n++] = *p;
    }
    json[json_n++] = '"'; json[json_n] = 0;
}
#define J(...) do { json_n += snprintf(json + json_n, sizeof(json) - json_n, __VA_ARGS__); } while (0)
static void report(void)
{
    json_n = 0; int screen = active_screen();
    J("{\"screen\":"); json_text(screen >= 0 ? screens[screen].name : "inspiration");
    J(",\"tick\":%u,\"todo\":%d,\"done\":%d,\"timerSeconds\":%u,\"battery\":%d,\"wifi\":%s,\"ble\":%s,\"widgets\":[",
      lv_tick_get(), todo_sum, done_sum, timer_all_seconds, battery, wifi_success ? "true" : "false", ble_success ? "true" : "false");
    unsigned count = 0;
    lv_obj_t *focused = keypad->group ? lv_group_get_focused(keypad->group) : NULL;
    for (unsigned i = 0; i < COUNT(objects); ++i) {
        lv_obj_t *obj = object_at(objects[i].offset);
        if (!obj || !lv_obj_is_valid(obj) || lv_obj_get_screen(obj) != lv_scr_act()) continue;
        if (json_n > sizeof(json) - 4096) break;
        lv_area_t a; lv_obj_get_coords(obj, &a);
        const char *text = NULL;
        if (lv_obj_check_type(obj, &lv_label_class)) text = lv_label_get_text(obj);
        else if (lv_obj_check_type(obj, &lv_textarea_class)) text = lv_textarea_get_text(obj);
        const char *type = text ? "text" : (lv_obj_has_flag(obj, LV_OBJ_FLAG_CLICKABLE) ? "control" : "visual");
        J("%s{\"name\":", count++ ? "," : ""); json_text(objects[i].name);
        J(",\"type\":"); json_text(type); J(",\"text\":"); json_text(text);
        J(",\"x\":%d,\"y\":%d,\"w\":%d,\"h\":%d,\"visible\":%s,\"focused\":%s,\"clickable\":%s}",
          a.x1, a.y1, a.x2 - a.x1 + 1, a.y2 - a.y1 + 1,
          lv_obj_is_visible(obj) ? "true" : "false", obj == focused ? "true" : "false",
          lv_obj_has_flag(obj, LV_OBJ_FLAG_CLICKABLE) ? "true" : "false");
    }
    J("]}"); state_out(json);
}
static void step(unsigned ms)
{
    track_screens();
    lv_tick_inc(ms); idle_sleep_poll(); lv_timer_handler();
    track_screens();
    gash_machine_poll(); keep_machine_poll(); book_machine_poll(); game_machine_poll();
    inspiration_ui_poll(); mock_services(); game_machine_storage_poll();
    game_machine_led_poll(); sim_hardware_poll();
}
EMSCRIPTEN_KEEPALIVE void sim_advance(int ms)
{
    if (ms < 0 || ms > 60000) return;
    while (ms > 0) { unsigned n = ms > 16 ? 16 : ms; step(n); ms -= n; }
    report(); previous_time = emscripten_get_now();
}
static void frame(void)
{
    double now = emscripten_get_now();
    double delta = now - previous_time; previous_time = now;
    /* Hidden tabs are throttled. Freeze gaps instead of rushing app state on return. */
    if (delta > 250) delta = 16;
    tick_fraction += delta * speed;
    unsigned ms = tick_fraction; tick_fraction -= ms;
    load_pending(); step(ms);
    static double last_report;
    if (now - last_report > 150) { last_report = now; report(); }
}
int main(void)
{
    srand((unsigned)time(NULL)); mkdir("/spiffs", 0777);
    FILE *file = fopen("/spiffs/task_done.csv", "w");
    if (file) { fputs("Product review,2026-10-12,25\nPrototype sketch,2026-10-12,30\n", file); fclose(file); }
    lv_init(); lv_log_register_print_cb(browser_lv_log); sim_hardware_init();
    static lv_disp_draw_buf_t buffer; lv_disp_draw_buf_init(&buffer, draw_pixels, NULL, COUNT(draw_pixels));
    static lv_disp_drv_t display; lv_disp_drv_init(&display);
    display.hor_res = 320; display.ver_res = 170; display.flush_cb = flush; display.draw_buf = &buffer;
    lv_disp_drv_register(&display);
    static lv_indev_drv_t pointer_drv; lv_indev_drv_init(&pointer_drv);
    pointer_drv.type = LV_INDEV_TYPE_POINTER; pointer_drv.read_cb = pointer_read; lv_indev_drv_register(&pointer_drv);
    static lv_indev_drv_t key_drv; lv_indev_drv_init(&key_drv);
    key_drv.type = LV_INDEV_TYPE_KEYPAD; key_drv.read_cb = key_read; keypad = lv_indev_drv_register(&key_drv);
    ui_locale_init(); game_score_storage_init(); keep_machine_init(); book_machine_init(); inspiration_service_init();
    setup_ui(&guider_ui); custom_init(&guider_ui); lv_refr_now(NULL);
    previous_time = emscripten_get_now();
    log_line("LVGL 8.3.11 已启动：原始 C 页面、事件与动画正在浏览器中运行。");
    emscripten_set_main_loop(frame, 0, 1);
    return 0;
}
