// 가변저항(A0)·조도센서(A1): ADC
#pragma once
#include <stdint.h>

void analog_init();
void analog_update();   // 프레임마다 두 채널을 한 번씩 변환
uint8_t analog_pot();   // 0~255
uint8_t analog_light(); // 0~255, 밝을수록 큼
