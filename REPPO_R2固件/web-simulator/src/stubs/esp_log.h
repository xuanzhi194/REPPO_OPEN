#pragma once
#include <stdio.h>
#define ESP_LOGE(tag, ...) do { printf("[%s] ", tag); printf(__VA_ARGS__); puts(""); } while (0)
#define ESP_LOGW ESP_LOGE
#define ESP_LOGI ESP_LOGE
#define ESP_LOGD ESP_LOGE
