// 풍차: DC 모터 속도는 Timer0 PWM(6·11차시), 전원 차단은 릴레이(12차시)
// 배선: 5V 어댑터 ─ 릴레이 COM, 릴레이 NC ─ TB6612 VM → 릴레이가 붙으면(번개) 모터 전원이 끊긴다.
#include "windmill.h"
#include <avr/io.h>
#include "config.h"

void windmill_init() {
  DDRD |= _BV(PD5);                          // D5  PWMA (OC0B)
  DDRB |= _BV(PB0) | _BV(PB2) | _BV(PB4);    // D8 AIN1, D10 AIN2, D12 릴레이
  DDRC |= _BV(PC2);                          // A2  STBY
  PORTC |= _BV(PC2);                         // STBY HIGH: 드라이버 깨우기
  PORTB |= _BV(PB0);                         // AIN1=1, AIN2=0: 한 방향(정회전)
  PORTB &= ~_BV(PB2);
  // Timer0 는 Arduino 가 millis() 용으로 이미 Fast PWM(약 976Hz)으로 돌리고 있다.
  // 주기 설정은 건드리지 않고 OC0B 출력 연결(COM0B1)과 듀티(OCR0B)만 쓴다.
  windmill_set_speed(0);
  windmill_cut_power(false);
}

void windmill_set_speed(uint8_t pwm) {
  if (pwm == 0) {
    // Fast PWM 은 OCR0B=0 이어도 아주 짧은 펄스가 나가므로 핀을 떼고 LOW 로 둔다
    TCCR0A &= ~_BV(COM0B1);
    PORTD &= ~_BV(PD5);
  } else {
    OCR0B = pwm;
    TCCR0A |= _BV(COM0B1);  // 비반전 PWM 출력 연결
  }
}

void windmill_cut_power(bool cut) {
  bool level = RELAY_ACTIVE_HIGH ? cut : !cut;
  if (level) {
    PORTB |= _BV(PB4);
  } else {
    PORTB &= ~_BV(PB4);
  }
}
