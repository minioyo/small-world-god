// 수동 부저 = 사운드 칩 (D11, Timer2)
#pragma once
#include <stdint.h>

void buzzer_init();
void buzzer_play(uint8_t sfx);  // 효과음 시작 (Sfx 번호). 연주 중이면 새 것으로 바꾼다
void buzzer_update();           // 프레임마다 부른다: 음표를 한 칸씩 넘긴다
bool buzzer_busy();
