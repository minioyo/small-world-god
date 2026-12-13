// 택트 스위치: INT0 외부 인터럽트 (2차시 포트 입력 + 3차시 인터럽트)
// 화면 송신 중에도 누름을 놓치지 않도록 폴링 대신 인터럽트로 센다.
#include "button.h"
#include <Arduino.h>
#include <avr/interrupt.h>

// 채터링: 접점이 몇 ms 동안 붙었다 떨어졌다 한다.
// 핀이 바뀔 때마다 시각을 기록하고, 직전 변화 뒤 QUIET_MS 동안 조용했던 "눌림"만 센다.
const uint8_t QUIET_MS = 30;

static volatile uint8_t presses;
static volatile uint32_t last_change_ms;

ISR(INT0_vect) {
  uint32_t now = millis();
  bool pressed = !(PIND & _BV(PD2));  // 풀업이라 누르면 LOW
  if (pressed && now - last_change_ms >= QUIET_MS) presses++;
  last_change_ms = now;
}

void button_init() {
  DDRD &= ~_BV(PD2);   // D2 입력
  PORTD |= _BV(PD2);   // 내부 풀업: 평소 HIGH, 누르면 GND 로 LOW
  EICRA = (EICRA & ~(_BV(ISC01) | _BV(ISC00))) | _BV(ISC00);  // INT0: 핀이 바뀔 때마다
  EIFR = _BV(INTF0);   // 남아 있던 요청 지우기 (1을 써야 지워진다)
  EIMSK |= _BV(INT0);  // INT0 켜기
}

uint8_t button_take() {
  cli();  // 읽고 지우는 사이에 ISR 이 끼어들지 못하게
  uint8_t n = presses;
  presses = 0;
  sei();
  return n;
}
