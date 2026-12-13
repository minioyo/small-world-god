// 화면 그리기: 프레임마다 그릴 것 목록을 만들고, 줄마다 픽셀을 합성한다
#pragma once
#include <stdint.h>

void render_prepare();                      // vblank 에서 한 번: world 를 보고 그릴 것·팔레트를 정한다
void render_palette(uint8_t* out4);         // 이번 프레임 팔레트 4색 (RGB332)
void render_line(uint8_t y, uint8_t* out);  // y 번 줄의 픽셀 32바이트를 만든다 (video.cpp 가 부름)
