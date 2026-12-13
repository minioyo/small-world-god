// 풍차 = DC 기어드모터 + TB6612FNG + 릴레이(전원 차단)
#pragma once
#include <stdint.h>

void windmill_init();
void windmill_set_speed(uint8_t pwm);  // 0~255
void windmill_cut_power(bool cut);     // true 면 릴레이로 모터 전원을 끊는다
