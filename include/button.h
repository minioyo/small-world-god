// 택트 스위치 (D2, INT0 외부 인터럽트)
#pragma once
#include <stdint.h>

void button_init();
uint8_t button_take();  // 지난번 호출 이후 누른 횟수를 돌려주고 0으로 만든다
