// 영상 신호 발생기: 헤더(VSYNC 역할) + 줄(HSYNC + 픽셀) 96개를 UART 로 보낸다.
// 화면 전체(128×96×2비트 = 3KB)는 SRAM 2KB 에 안 들어가므로 줄 버퍼 2개만 둔다:
// UDRE ISR 이 한 줄을 보내는 동안, 메인은 다른 버퍼에 다음 줄을 그린다(더블 버퍼링).
#include "video.h"
#include <Arduino.h>
#include <avr/interrupt.h>
#include "config.h"
#include "protocol.h"
#include "render.h"

const uint8_t LINE_LEN = LINE_BYTES + 2;  // LINE_SYNC, 줄 번호, 픽셀 32바이트

static uint8_t header[HEADER_LEN];
static uint8_t line_buf[2][LINE_LEN];  // 짝수 줄은 0번, 홀수 줄은 1번 버퍼

// ── ISR 과 메인이 함께 쓰는 값 ──
static const uint8_t* volatile tx_ptr;  // 다음에 보낼 바이트
static const uint8_t* volatile tx_end;  // 지금 덩어리(헤더 또는 한 줄)의 끝
static volatile uint8_t tx_line;        // 다음에 보낼 줄 번호
static volatile uint8_t lines_ready;    // 다 그린 줄 수
static volatile bool frame_done;        // 96줄을 다 보냄
static volatile bool stalled;           // 다음 줄이 아직 안 그려져서 송신을 멈춤
static volatile uint8_t late_count;     // 멈춘 횟수

// ── 측정 값 (다음 프레임 헤더에 실린다) ──
static uint16_t frame_no;
static uint32_t last_start_us;
static uint32_t last_wait_us;  // 지난 프레임에서 송신을 기다린 시간 = CPU 여유
static uint8_t last_late;

// UDR0(송신 버퍼)가 빌 때마다 불린다: 500kbps 면 20µs 마다
ISR(USART_UDRE_vect) {
  const uint8_t* p = tx_ptr;
  if (p != tx_end) {  // 덩어리 안의 다음 바이트
    UDR0 = *p;
    tx_ptr = p + 1;
    return;
  }

  uint8_t n = tx_line;
  if (n >= SCREEN_H) {  // 마지막 줄까지 보냄
    UCSR0B &= ~_BV(UDRIE0);
    frame_done = true;
    return;
  }
  if (n >= lines_ready) {  // 메인이 아직 n 번 줄을 못 그림: 기다린다
    UCSR0B &= ~_BV(UDRIE0);
    stalled = true;
    late_count++;
    return;
  }

  p = line_buf[n & 1];  // n 번 줄 보내기 시작
  tx_end = p + LINE_LEN;
  UDR0 = *p;
  tx_ptr = p + 1;
  tx_line = n + 1;
}

uint8_t* video_header() { return header; }

static void finish_header(uint32_t period_us) {
  header[H_SYNC0] = FRAME_SYNC0;
  header[H_SYNC1] = FRAME_SYNC1;
  header[H_SYNC2] = FRAME_SYNC2;
  header[H_VERSION] = PROTOCOL_VERSION;
  header[H_FRAME_LO] = frame_no;
  header[H_FRAME_HI] = frame_no >> 8;

  uint32_t p10 = period_us / 10;
  if (p10 > 0xFFFF) p10 = 0xFFFF;
  header[H_PERIOD_LO] = p10;
  header[H_PERIOD_HI] = p10 >> 8;
  header[H_IDLE] = period_us ? last_wait_us * 100 / period_us : 0;
  header[H_LATE] = last_late;

  uint8_t sum = 0;
  for (uint8_t i = H_VERSION; i < H_CHECKSUM; i++) sum ^= header[i];
  header[H_CHECKSUM] = sum;
}

void video_send_frame() {
  uint32_t start = micros();
  finish_header(start - last_start_us);
  last_start_us = start;

  // 0번 줄은 미리 그려 두고 송신을 시작한다
  line_buf[0][0] = LINE_SYNC;
  line_buf[0][1] = 0;
  render_line(0, line_buf[0] + 2);
  lines_ready = 1;
  tx_ptr = header;
  tx_end = header + HEADER_LEN;
  tx_line = 0;
  frame_done = false;
  stalled = false;
  late_count = 0;
  UCSR0B |= _BV(UDRIE0);  // 이제부터 ISR 이 혼자 보낸다

  uint32_t waited = 0;
  for (uint8_t y = 1; y < SCREEN_H; y++) {
    // y 줄은 y-2 줄과 같은 버퍼를 쓴다. y-1 줄 송신이 시작돼야(tx_line >= y) 그 버퍼가 빈다.
    if (y >= 2) {
      uint32_t t = micros();
      while (tx_line < y) {
      }
      waited += micros() - t;
    }

    uint8_t* buf = line_buf[y & 1];
    buf[0] = LINE_SYNC;
    buf[1] = y;
    render_line(y, buf + 2);

    cli();  // lines_ready 와 stalled 를 ISR 과 엇갈리지 않게 한 번에 처리
    lines_ready = y + 1;
    if (stalled) {  // 늦어서 멈춰 있던 송신을 다시 켠다
      stalled = false;
      UCSR0B |= _BV(UDRIE0);
    }
    sei();
  }

  uint32_t t = micros();
  while (!frame_done) {
  }
  waited += micros() - t;

  last_wait_us = waited;
  last_late = late_count;
  frame_no++;
}
