#pragma once
#include <stdbool.h>

void led_flash_init(void);
void led_flash_set_intensity(int duty);  // 0..255, applied immediately if lit
int led_flash_get_intensity(void);
void led_flash_enable(bool on);
