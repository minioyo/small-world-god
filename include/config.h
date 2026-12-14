// 핀 배정과 공통 상수. 배선을 바꾸면 이 파일과 해당 모듈의 포트 비트를 함께 고친다.
#pragma once
#include <Arduino.h>

// ── 통신 ──
// U2X0=1(2배속)일 때 보율 = 16MHz / (8 × (UBRR0 + 1)) → UBRR0 = 3 이면 정확히 500kbps
// 1Mbps 는 UNO 의 USB 변환 칩(ATmega16U2)이 PC 로 넘길 수 있는 양(1ms 에 64바이트, 초당 약 64kB)을 넘어
// 실측에서 데이터의 약 40% 가 사라졌다. 500kbps(초당 50kB)는 그 안에 들어간다.
const uint32_t LINK_BAUD = 500000UL;

// 화면 한 장(헤더 + 96줄 = 3,299바이트)을 500kbps 로 보내면 약 66ms (약 15fps).
// 게임은 화면 한 장마다 2틱 진행해서 초당 약 30틱 → 낮 30초 같은 게임 시간은 그대로다.
const uint8_t TICKS_PER_FRAME = 2;

// ── 화면 ──
const uint8_t SCREEN_W = 128;
const uint8_t SCREEN_H = 96;
const uint8_t LINE_BYTES = SCREEN_W / 4;  // 픽셀당 2비트(4색) → 한 바이트에 4픽셀

// ── 핀 배정 ──
//  핀   포트  부품                 쓰는 방식                      모듈
//  D2   PD2   택트 스위치           INT0 외부 인터럽트(내부 풀업)   button
//  D3   PD3   HC-SR04 ECHO          INT1 외부 인터럽트(양쪽 에지)   sonar
//  D4   PD4   DHT22 모듈 S(DATA)    DHT 라이브러리(모듈에 풀업 내장) climate
//  D5   PD5   TB6612 PWMA           Timer0 OC0B PWM                 windmill
//  D6   PD6   NeoPixel DIN          NeoPixel 라이브러리(직결)        sky_light
//  D7   PD7   HC-SR04 TRIG          포트 출력                       sonar
//  D8   PB0   TB6612 AIN1           포트 출력                       windmill
//  D9   PB1   SG90 신호선           Timer1 OC1A PWM(50Hz)           servo_sun
//  D10  PB2   TB6612 AIN2           포트 출력                       windmill
//  D11  PB3   수동 부저             Timer2 OC2A 토글(330Ω 직렬)     buzzer
//  D12  PB4   릴레이 모듈 IN        포트 출력                       windmill
//  D13  PB5   LED                   포트 출력(1kΩ 직렬)            lamp
//  A0   PC0   가변저항 가운데 다리  ADC0                            analog_in
//  A1   PC1   조도센서 분압점       ADC1(GL5528 ↔ 10kΩ)             analog_in
//  A2   PC2   TB6612 STBY           포트 출력                       windmill
const uint8_t PIN_DHT = 4;
const uint8_t PIN_NEOPIXEL = 6;
const uint8_t NEOPIXEL_COUNT = 16;  // 링의 LED 개수 (지급품 16개)
// 링의 번호가 감긴 방향에 따라 해·달 점이 화면과 반대로 돌 수 있다. 반대로 돌면 1 (0~7번을 거꾸로 쓴다)
#define NEOPIXEL_REVERSED 1
// 해·달이 지나가는 LED: SKY_ARC_FIRST 번부터 SKY_ARC_LEDS 개 (실물 링을 단 위치에 맞춤, 지금 2~9번)
// NEOPIXEL_REVERSED 면 큰 번호(9)에서 뜨고 작은 번호(2)에서 진다. 나머지 LED(10~15, 0~1번)는 빗방울
const uint8_t SKY_ARC_FIRST = 2;
const uint8_t SKY_ARC_LEDS = 8;

// 서보를 반대 방향으로 달아서 해·달 바늘이 화면과 반대로 돌면 1 (0° ↔ 180°). PC 수동 각도도 같이 뒤집힌다
#define SERVO_REVERSED 1
const uint8_t ADC_POT = 0;
const uint8_t ADC_LIGHT = 1;

// 릴레이 모듈이 IN=HIGH 일 때 붙으면 1, IN=LOW 일 때 붙는(로우 트리거) 모듈이면 0
#define RELAY_ACTIVE_HIGH 1
