#pragma once
#include <stdbool.h>
void sim_hardware_init(void);
void sim_hardware_poll(void);
void sim_hardware_battery(int percent, bool plugged);
void sim_hardware_report(void);
