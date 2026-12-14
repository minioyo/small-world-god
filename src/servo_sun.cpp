// SG90 서보: Timer1 하드웨어 PWM 으로 50Hz 펄스를 만든다 (6차시 Timer/PWM + 10차시 서보)
// Servo 라이브러리는 인터럽트로 펄스를 끊는데, 이 작품은 UART ISR 이 20µs 마다 돌고
// DHT22·NeoPixel 이 인터럽트를 끄기 때문에 펄스가 흔들린다(서보 떨림).
// 하드웨어 PWM 은 타이머가 핀을 직접 바꾸므로 인터럽트와 상관없이 펄스 폭이 정확하다.
#include "servo_sun.h"
#include <avr/io.h>
#include "config.h"

// 분주 8 → 16MHz/8 = 2MHz, 한 칸 0.5µs
const uint16_t PERIOD_TICKS = 40000;  // 20ms (50Hz)
const uint16_t MIN_TICKS = 1088;      // 0°   = 0.544ms
const uint16_t MAX_TICKS = 4800;      // 180° = 2.4ms

void servo_init() {
  DDRB |= _BV(PB1);  // D9 = OC1A 출력
  // 모드 14: Fast PWM, TOP = ICR1. 비반전: BOTTOM 에서 HIGH, OCR1A 와 같아지면 LOW
  TCCR1A = _BV(COM1A1) | _BV(WGM11);
  TCCR1B = _BV(WGM13) | _BV(WGM12) | _BV(CS11);  // 분주 8
  ICR1 = PERIOD_TICKS - 1;
  servo_write(0);
}

void servo_write(uint8_t deg) {
  if (deg > 180) deg = 180;
#if SERVO_REVERSED
  deg = 180 - deg;  // 반대로 단 서보: 해 뜸(0°)이 실제로는 180° 쪽
#endif
  // OCR1A 는 PWM 모드에서 주기 끝에 반영되므로(이중 버퍼) 아무 때나 써도 펄스가 깨지지 않는다
  OCR1A = MIN_TICKS + (uint32_t)deg * (MAX_TICKS - MIN_TICKS) / 180;
}
