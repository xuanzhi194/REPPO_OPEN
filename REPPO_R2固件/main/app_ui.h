/**
 * @file app_ui.h
 * @brief LVGL 屏级刷新、定时器回调（电量 / 时钟 / timing 状态）
 */
#ifndef APP_UI_H
#define APP_UI_H

#include "lvgl.h"
#include <stdbool.h>

/** 更新 timing 屏 WiFi 图标与电量条（调用前建议已持有 lvgl_mutex） */
void app_ui_timing_status_update(bool wifi_connected);

/** 更新 timing 屏日期/时间/星期标签（调用前须已持有 lvgl_mutex） */
void app_ui_timing_labels_update(const char *date_str, int hour, int minute, const char *day_str);

/** 主屏 arc / timing 屏 bar 电量定时刷新（LVGL timer 回调） */
void app_ui_battery_timer_cb(lv_timer_t *timer);

/** 主屏 RTC 时间标签定时刷新（LVGL timer 回调） */
void app_ui_realtime_clock_timer_cb(lv_timer_t *timer);

/** 进入主屏时立即刷新电量与时间（调用前须已持有 lvgl_mutex 或在 LVGL 线程内） */
void app_ui_main_refresh_now(void);

/** BLE 对时后立刻刷新主屏/timing 屏时钟（调用前须已持有 lvgl_mutex） */
void app_ui_rtc_labels_refresh_now(void);

/** 充电插拔 UI 状态变化时立即刷新主屏 arc / timing 图标（须在 lvgl_mutex 内） */
void app_ui_battery_poll_plug_change(void);

void app_ui_init_clock_label_static(void);

/** timing / wificfg 屏是否仍为当前活动屏 */
bool app_ui_timing_screen_is_alive(void);
bool app_ui_wificfg_screen_is_alive(void);

#endif /* APP_UI_H */
