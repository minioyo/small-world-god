// PC 연결: USART0 레지스터 설정 + 수신 ISR + 명령 패킷 해석 (4차시)
// 송신(영상 신호)은 video.cpp 의 UDRE ISR 이 맡는다.
// Serial 객체를 쓰지 않는다: Serial 이 USART 인터럽트를 차지하면 영상 송신 ISR 을 직접 쓸 수 없기 때문.
#include "pc_link.h"
#include <avr/interrupt.h>
#include "config.h"
#include "protocol.h"

// ── 수신 링 버퍼: ISR 이 넣고(head) link_poll 이 꺼낸다(tail) ──
const uint8_t RX_SIZE = 32;  // 2의 거듭제곱이라야 & (RX_SIZE-1) 로 한 바퀴 돌릴 수 있다
static volatile uint8_t rx_buf[RX_SIZE];
static volatile uint8_t rx_head;
static volatile uint8_t rx_tail;
static volatile uint8_t rx_hw_errors;  // 프레이밍 오류·오버런·버퍼 넘침

ISR(USART_RX_vect) {
  uint8_t status = UCSR0A;  // 상태를 먼저 읽고 데이터를 읽어야 한다
  uint8_t c = UDR0;
  if (status & (_BV(FE0) | _BV(DOR0))) {
    rx_hw_errors++;
    return;
  }
  uint8_t next = (rx_head + 1) & (RX_SIZE - 1);
  if (next == rx_tail) {
    rx_hw_errors++;  // 버퍼가 가득 참: 버린다
    return;
  }
  rx_buf[rx_head] = c;
  rx_head = next;
}

void link_init() {
  UBRR0 = F_CPU / 8 / LINK_BAUD - 1;                // 16MHz/8/500k - 1 = 3
  UCSR0A = _BV(U2X0);                               // 2배속 모드
  UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);               // 8비트, 패리티 없음, 스톱 1비트
  UCSR0B = _BV(RXEN0) | _BV(TXEN0) | _BV(RXCIE0);   // 송수신 켜기 + 수신 인터럽트
}

// ── 패킷 해석: '<' CMD ARG SEQ CHK '>' ──
enum ParseState : uint8_t { WAIT_START, READ_BODY, WAIT_END };

static ParseState state = WAIT_START;
static uint8_t body[4];  // CMD ARG SEQ CHK
static uint8_t body_len;
static uint8_t quiet_polls;  // 패킷 도중에 바이트가 안 온 poll 횟수
static LinkStats stats;

static void run_packet(CommandHandler handler) {
  uint8_t cmd = body[0], arg = body[1], seq = body[2], chk = body[3];
  stats.ack_seq = seq;
  if ((uint8_t)(cmd ^ arg ^ seq) != chk) {
    stats.ack_code = ACK_BAD_CHECKSUM;  // 깨진 명령은 실행하지 않는다
    stats.rx_err++;
    return;
  }
  stats.ack_code = handler(cmd, arg);
  stats.rx_ok++;
}

void link_poll(CommandHandler handler) {
  bool got_byte = false;
  while (rx_tail != rx_head) {
    uint8_t c = rx_buf[rx_tail];
    rx_tail = (rx_tail + 1) & (RX_SIZE - 1);
    got_byte = true;

    switch (state) {
      case WAIT_START:
        if (c == PKT_START) {
          body_len = 0;
          state = READ_BODY;
        }
        break;
      case READ_BODY:
        body[body_len++] = c;
        if (body_len == sizeof(body)) state = WAIT_END;
        break;
      case WAIT_END:
        if (c == PKT_END) {
          run_packet(handler);
          state = WAIT_START;
        } else {
          stats.ack_seq = body[2];  // 바이트가 빠졌거나 섞임
          stats.ack_code = ACK_BAD_FRAME;
          stats.rx_err++;
          // 방금 바이트가 새 패킷의 시작일 수 있다
          if (c == PKT_START) {
            body_len = 0;
            state = READ_BODY;
          } else {
            state = WAIT_START;
          }
        }
        break;
    }
  }

  // 패킷 중간에서 바이트가 끊긴 채 두 번 연속 조용하면(유실) 버리고 다시 '<' 를 찾는다
  if (state != WAIT_START && !got_byte) {
    if (++quiet_polls >= 2) {
      state = WAIT_START;
      stats.rx_err++;
      quiet_polls = 0;
    }
  } else {
    quiet_polls = 0;
  }

  cli();  // ISR 이 동시에 바꾸지 못하게 잠깐 막고 옮긴다
  uint8_t hw = rx_hw_errors;
  rx_hw_errors = 0;
  sei();
  stats.rx_err += hw;
}

const LinkStats& link_stats() { return stats; }
