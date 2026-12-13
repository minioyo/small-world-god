// 가변저항·조도센서: ADC 레지스터 직접 사용 (5차시)
// 조도센서 배선: 5V ─ GL5528 ─ A1 ─ 10kΩ ─ GND → 밝으면 GL5528 저항이 작아져 A1 전압이 오른다.
#include "analog_in.h"
#include <avr/io.h>
#include "config.h"

// 이동 평균 × 4: 새 값을 1/4 만큼만 반영해서 손떨림·잡음을 줄인다
static uint16_t pot_acc;
static uint16_t light_acc;

void analog_init() {
  ADMUX = _BV(REFS0);                                         // 기준 전압 AVcc(5V)
  ADCSRA = _BV(ADEN) | _BV(ADPS2) | _BV(ADPS1) | _BV(ADPS0);  // ADC 켜기, 16MHz/128 = 125kHz
  DIDR0 = _BV(ADC0D) | _BV(ADC1D);                            // A0·A1 디지털 입력 끄기 (잡음·전류 감소)
}

// 한 채널 변환 (약 104µs). 화면 송신이 쉬는 vblank 에서만 부른다.
static uint16_t adc_read(uint8_t channel) {
  ADMUX = _BV(REFS0) | channel;
  ADCSRA |= _BV(ADSC);  // 변환 시작
  while (ADCSRA & _BV(ADSC)) {
  }
  return ADC;  // 0~1023
}

void analog_update() {
  pot_acc = pot_acc - (pot_acc >> 2) + adc_read(ADC_POT);
  light_acc = light_acc - (light_acc >> 2) + adc_read(ADC_LIGHT);
}

// acc 는 평균의 4배(최대 4092) → 16으로 나누면 0~255
uint8_t analog_pot() { return pot_acc >> 4; }
uint8_t analog_light() { return light_acc >> 4; }
