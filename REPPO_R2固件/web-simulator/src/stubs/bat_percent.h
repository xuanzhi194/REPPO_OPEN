#pragma once
#include <stdbool.h>
typedef struct { int display_percent; bool plugged_ui; } battery_info_t;
void battery_monitor_get(battery_info_t *out);
