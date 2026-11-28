#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include "esp_err.h"
typedef struct sim_strip *led_strip_handle_t;
typedef struct {
    int strip_gpio_num, max_leds, led_pixel_format, led_model;
    struct { bool invert_out; } flags;
} led_strip_config_t;
typedef struct {
    int clk_src, resolution_hz;
    struct { bool with_dma; } flags;
} led_strip_rmt_config_t;
#define LED_PIXEL_FORMAT_GRB 0
#define LED_MODEL_WS2812 0
#define RMT_CLK_SRC_DEFAULT 0
#define ESP_ERROR_CHECK(expr) do { if ((expr) != ESP_OK) abort(); } while (0)
esp_err_t led_strip_new_rmt_device(const led_strip_config_t *cfg, const led_strip_rmt_config_t *rmt, led_strip_handle_t *out);
esp_err_t led_strip_set_pixel(led_strip_handle_t strip, uint32_t index, uint32_t r, uint32_t g, uint32_t b);
esp_err_t led_strip_refresh(led_strip_handle_t strip);
esp_err_t led_strip_clear(led_strip_handle_t strip);
