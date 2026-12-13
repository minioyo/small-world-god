// 영상 신호 송신: 헤더 + 96줄을 UART 로 흘려보낸다
#pragma once
#include <stdint.h>

uint8_t* video_header();  // 헤더 버퍼. 송신 전에 상태 필드(H_STATE 등)를 채운다
void video_send_frame();  // 한 프레임 송신. 줄 픽셀은 render_line() 이 만든다
