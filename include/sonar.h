// HC-SR04 초음파 (TRIG D7, ECHO D3 = INT1)
#pragma once
#include <stdint.h>

void sonar_init();
uint8_t sonar_read();  // 최근 거리 cm (NO_HAND = 없음)
void sonar_ping();     // 2프레임마다 측정 시작. vblank 맨 끝(인터럽트를 끄는 일들 다음)에 부른다
