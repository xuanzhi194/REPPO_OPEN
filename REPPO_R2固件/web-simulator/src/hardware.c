/* Cooperative fibers run the ORIGINAL ws2812b.c / app_led.c task functions.
 * Only FreeRTOS scheduling and physical LED/LCD/buzzer services are replaced. */
#include <stdlib.h>
#include <string.h>
#include <emscripten.h>
#include <emscripten/fiber.h>
#include "lvgl.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "ws2812b.h"
#include "lcd.h"
#include "bat_percent.h"
#include "buzzer.h"
#include "hardware.h"

#define TASK_LIMIT 16
#define C_STACK_BYTES (32 * 1024)
#define ASYNC_STACK_BYTES (16 * 1024)
struct sim_task {
    emscripten_fiber_t fiber;
    TaskFunction_t fn;
    void *arg, *c_stack, *async_stack;
    TickType_t wake;
    bool finished;
};
static TaskHandle_t tasks[TASK_LIMIT], current;
static emscripten_fiber_t scheduler;
static uint8_t scheduler_stack[ASYNC_STACK_BYTES];
static bool scheduler_ready;
struct sim_strip { uint8_t prepared[10][3], displayed[10][3]; };
static struct sim_strip strip;
static bool led_dirty, display_on = true, alarm_aborted;
static unsigned led_updates;
static uint8_t backlight_level = 2;
static battery_info_t battery = { .display_percent = 82 };
volatile bool buzzer_timeout_task_running;

static void task_entry(void *arg)
{
    TaskHandle_t task = arg;
    task->fn(task->arg);
    vTaskDelete(NULL);
    abort();
}
BaseType_t xTaskCreatePinnedToCore(TaskFunction_t fn, const char *name, uint32_t stack,
    void *arg, UBaseType_t priority, TaskHandle_t *handle, BaseType_t core)
{
    (void)name; (void)stack; (void)priority; (void)core;
    unsigned slot;
    for (slot = 0; slot < TASK_LIMIT && tasks[slot]; ++slot) {}
    if (slot == TASK_LIMIT) return pdFALSE;
    TaskHandle_t task = calloc(1, sizeof(*task));
    if (!task) return pdFALSE;
    task->c_stack = malloc(C_STACK_BYTES); task->async_stack = malloc(ASYNC_STACK_BYTES);
    if (!task->c_stack || !task->async_stack) {
        free(task->c_stack); free(task->async_stack); free(task); return pdFALSE;
    }
    task->fn = fn; task->arg = arg; task->wake = lv_tick_get();
    emscripten_fiber_init(&task->fiber, task_entry, task, task->c_stack, C_STACK_BYTES,
                         task->async_stack, ASYNC_STACK_BYTES);
    tasks[slot] = task;
    if (handle) *handle = task;
    return pdPASS;
}
TickType_t xTaskGetTickCount(void) { return lv_tick_get(); }
void vTaskDelay(TickType_t ticks)
{
    if (!current) abort();
    current->wake = lv_tick_get() + (ticks ? ticks : 1);
    emscripten_fiber_swap(&current->fiber, &scheduler);
}
void vTaskDelete(TaskHandle_t handle)
{
    if (!handle) handle = current;
    if (!handle) return;
    handle->finished = true;
    if (handle == current) emscripten_fiber_swap(&current->fiber, &scheduler);
}
SemaphoreHandle_t xSemaphoreCreateMutex(void) { return calloc(1, sizeof(sim_mutex)); }
BaseType_t xSemaphoreTake(SemaphoreHandle_t mutex, TickType_t wait)
{
    (void)wait;
    if (!mutex || mutex->locked) return pdFALSE;
    mutex->locked = 1; return pdTRUE;
}
BaseType_t xSemaphoreGive(SemaphoreHandle_t mutex)
{ if (!mutex) return pdFALSE; mutex->locked = 0; return pdTRUE; }

esp_err_t led_strip_new_rmt_device(const led_strip_config_t *cfg, const led_strip_rmt_config_t *rmt, led_strip_handle_t *out)
{
    (void)rmt;
    if (cfg->max_leds != 10 || cfg->strip_gpio_num != 17) return ESP_FAIL;
    memset(&strip, 0, sizeof(strip)); *out = &strip; return ESP_OK;
}
esp_err_t led_strip_set_pixel(led_strip_handle_t target, uint32_t index, uint32_t r, uint32_t g, uint32_t b)
{
    if (target != &strip || index >= 10) return ESP_FAIL;
    target->prepared[index][0] = r > 255 ? 255 : r;
    target->prepared[index][1] = g > 255 ? 255 : g;
    target->prepared[index][2] = b > 255 ? 255 : b;
    return ESP_OK;
}
esp_err_t led_strip_refresh(led_strip_handle_t target)
{
    if (target != &strip) return ESP_FAIL;
    memcpy(target->displayed, target->prepared, sizeof(target->displayed));
    led_dirty = true; ++led_updates; return ESP_OK;
}
esp_err_t led_strip_clear(led_strip_handle_t target)
{ if (target != &strip) return ESP_FAIL; memset(target->prepared, 0, sizeof(target->prepared)); return led_strip_refresh(target); }

EM_JS(void, led_out, (const uint8_t *rgb, unsigned updates, int on, int level), {
    if (Module.onSimLED) Module.onSimLED(Array.from(HEAPU8.subarray(rgb, rgb + 30)), updates, !!on, level);
});
void sim_hardware_report(void)
{ led_out(&strip.displayed[0][0], led_updates, display_on, backlight_level); }
void sim_hardware_poll(void)
{
    if (!scheduler_ready) {
        emscripten_fiber_init_from_current_context(&scheduler, scheduler_stack, sizeof(scheduler_stack));
        scheduler_ready = true;
    }
    for (unsigned i = 0; i < TASK_LIMIT; ++i) {
        TaskHandle_t task = tasks[i];
        if (!task) continue;
        if (!task->finished && (int32_t)(lv_tick_get() - task->wake) >= 0) {
            current = task; emscripten_fiber_swap(&scheduler, &task->fiber); current = NULL;
        }
        if (task->finished) {
            tasks[i] = NULL; free(task->c_stack); free(task->async_stack); free(task);
        }
    }
    if (led_dirty) { led_dirty = false; sim_hardware_report(); }
}
void sim_hardware_init(void) { init_led_strip(); start_boot_led_blink(); }
void sim_hardware_battery(int percent, bool plugged)
{ battery.display_percent = percent; battery.plugged_ui = plugged; }
void battery_monitor_get(battery_info_t *out) { *out = battery; }
void lcd_off(void) { display_on = false; sim_hardware_report(); }
void lcd_backlight_set_level(uint8_t level)
{ display_on = true; backlight_level = level; sim_hardware_report(); }
void brightness_apply_impl(uint8_t level) { lcd_backlight_set_level(level); }
void buzzer_alarm_abort(void) { alarm_aborted = true; }
void buzzer_alarm_abort_clear(void) { alarm_aborted = false; }
bool buzzer_alarm_is_aborted(void) { return alarm_aborted; }
/* This simulator keeps the buzzer muted, including game effects. */
void buzzer_set_sound(uint32_t freq, uint8_t volume_percent)
{
    (void)freq;
    (void)volume_percent;
}
void buzzer_timeout(void)
{
    /* Browser sound is muted. app_led.c itself keeps the light active until its
     * original 3s deadline, even when a muted buzzer returns immediately. */
}
