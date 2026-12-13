// 핀 배정과 공통 상수. 배선을 바꾸면 이 파일과 해당 모듈의 포트 비트를 함께 고친다.
#pragma once
#include <Arduino.h>

// ── 통신 ──
// U2X0=1(2배속)일 때 보율 = 16MHz / (8 × (UBRR0 + 1)) → UBRR0 = 1 이면 정확히 1Mbps
const uint32_t LINK_BAUD = 1000000UL;

// ── 화면 ──
const uint8_t SCREEN_W = 128;
const uint8_t SCREEN_H = 96;
const uint8_t LINE_BYTES = SCREEN_W / 4;  // 픽셀당 2비트(4색) → 한 바이트에 4픽셀

// ── 핀 배정 ──
//  핀   포트  부품                 쓰는 방식                      모듈
//  D2   PD2   택트 스위치           INT0 외부 인터럽트(내부 풀업)   button
//  D3   PD3   HC-SR04 ECHO          INT1 외부 인터럽트(양쪽 에지)   sonar
//  D4   PD4   DHT22 DATA            DHT 라이브러리(10kΩ 풀업)       climate
//  D5   PD5   TB6612 PWMA           Timer0 OC0B PWM                 windmill
//  D6   PD6   NeoPixel DIN          NeoPixel 라이브러리(1kΩ 직렬)   sky_light
//  D7   PD7   HC-SR04 TRIG          포트 출력                       sonar
//  D8   PB0   TB6612 AIN1           포트 출력                       windmill
//  D9   PB1   SG90 신호선           Timer1 OC1A PWM(50Hz)           servo_sun
//  D10  PB2   TB6612 AIN2           포트 출력                       windmill
//  D11  PB3   수동 부저             Timer2 OC2A 토글(220Ω 직렬)     buzzer
//  D12  PB4   릴레이 모듈 IN        포트 출력                       windmill
//  D13  PB5   LED                   포트 출력(220Ω 직렬)            lamp
//  A0   PC0   가변저항 가운데 다리  ADC0                            analog_in
//  A1   PC1   조도센서 분압점       ADC1(GL5528 ↔ 10kΩ)             analog_in
//  A2   PC2   TB6612 STBY           포트 출력                       windmill
const uint8_t PIN_DHT = 4;
const uint8_t PIN_NEOPIXEL = 6;
const uint8_t NEOPIXEL_COUNT = 12;  // 링의 LED 개수 (지급품 개수에 맞춘다)
const uint8_t ADC_POT = 0;
const uint8_t ADC_LIGHT = 1;

// 릴레이 모듈이 IN=HIGH 일 때 붙으면 1, IN=LOW 일 때 붙는(로우 트리거) 모듈이면 0
#define RELAY_ACTIVE_HIGH 1
