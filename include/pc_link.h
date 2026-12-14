// PC 연결: USART0 설정과 PC → UNO 명령 수신 (4차시 시리얼 통신)
#pragma once
#include <stdint.h>

// 명령 하나를 실행하고 AckCode 를 돌려주는 함수 (debug_ctl.cpp 의 debug_command)
typedef uint8_t (*CommandHandler)(uint8_t cmd, uint8_t arg);

struct LinkStats {
  uint8_t ack_seq;   // 마지막으로 처리한 패킷 번호
  uint8_t ack_code;  // 그 결과 (AckCode)
  uint8_t rx_ok;     // 정상 패킷 수
  uint8_t rx_err;    // 오류 수
};

void link_init();                       // 500kbps 8N1, 수신 인터럽트 켜기
void link_poll(CommandHandler handler);  // 받은 바이트를 패킷으로 맞춰 명령 실행
const LinkStats& link_stats();
