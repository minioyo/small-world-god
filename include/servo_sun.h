// SG90 서보 = 해·달 바늘 (D9, Timer1 하드웨어 PWM)
#pragma once
#include <stdint.h>

void servo_init();
void servo_write(uint8_t deg);  // 0~180
