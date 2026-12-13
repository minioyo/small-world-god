// HC-SR04: TRIG 에 10µs 펄스 → ECHO 가 HIGH 인 시간 = 초음파 왕복 시간 (9차시)
// pulseIn() 은 에코가 끝날 때까지 최대 수십 ms 멈춰 서서 화면 송신이 끊긴다.
// 그래서 ECHO 를 INT1 에 물리고, 올라갈 때·내려갈 때 시각을 ISR 에서 기록한다 (3차시 인터럽트).
#include "sonar.h"
#include <Arduino.h>
#include <avr/interrupt.h>
#include <util/delay.h>
#include "io_state.h"

const uint8_t MAX_CM = 200;
const uint8_t FRAMES_PER_PING = 2;  // 약 66ms 마다 한 번: 에코 최대 38ms 보다 길게

static volatile uint32_t rise_us;
static volatile uint32_t echo_us;
static volatile bool echo_ready;

static uint8_t frames_since_ping;
static bool got_echo;
static uint8_t last_cm = NO_HAND;

ISR(INT1_vect) {
  if (PIND & _BV(PD3)) {
    rise_us = micros();  // 올라감: 초음파 출발
  } else {
    echo_us = micros() - rise_us;  // 내려감: 메아리 도착
    echo_ready = true;
  }
}

void sonar_init() {
  DDRD |= _BV(PD7);    // D7 TRIG 출력
  PORTD &= ~_BV(PD7);
  DDRD &= ~_BV(PD3);   // D3 ECHO 입력
  EICRA = (EICRA & ~(_BV(ISC11) | _BV(ISC10))) | _BV(ISC10);  // INT1: 핀이 바뀔 때마다
  EIFR = _BV(INTF1);
  EIMSK |= _BV(INT1);
}

uint8_t sonar_read() {
  if (echo_ready) {
    cli();
    uint32_t us = echo_us;
    echo_ready = false;
    sei();
    uint32_t cm = us / 58;  // 소리 340m/s, 왕복이라 1cm 에 약 58µs
    last_cm = (cm >= 2 && cm <= MAX_CM) ? cm : NO_HAND;
    got_echo = true;
  }
  return last_cm;
}

// 에코는 핑 뒤 약 0.5ms 에 올라가 거리만큼 HIGH 로 있다(40cm ≈ 2.3ms).
// DHT22·NeoPixel 이 인터럽트를 끄는 동안 에지가 오면 시각이 틀어지므로,
// 그 일들이 끝난 vblank 맨 끝에 쏴서 에코가 화면 송신 중(인터럽트 켜짐)에 오게 한다.
void sonar_ping() {
  if (++frames_since_ping < FRAMES_PER_PING) return;
  if (!got_echo) last_cm = NO_HAND;  // 지난 핑의 에코가 안 왔다
  got_echo = false;
  frames_since_ping = 0;
  PORTD |= _BV(PD7);  // TRIG 10µs 펄스
  _delay_us(10);
  PORTD &= ~_BV(PD7);
}
