// 게임과 하드웨어 사이의 약속.
// 센서 모듈이 Inputs 를 채우고, 게임이 Outputs 를 채우면, 출력 모듈이 그대로 부품을 움직인다.
// 그래서 game.cpp 는 레지스터를 전혀 모른다.
#pragma once
#include <stdint.h>

const uint8_t NO_HAND = 255;  // 초음파에 손이 안 잡힘

// 센서 → 게임: 이번 프레임의 입력
struct Inputs {
  uint8_t aim;         // 가변저항 0~255 (번개 조준)
  uint8_t light;       // 조도 0~255, 밝을수록 큼 (햇빛)
  uint8_t hand_cm;     // 손까지 거리 cm, NO_HAND = 없음 (바람)
  uint8_t humidity;    // 습도 % (입김 → 비)
  int8_t temperature;  // 온도 °C
  uint8_t presses;     // 지난 프레임 이후 버튼을 누른 횟수 (번개)
};

// 효과음 번호 (buzzer.cpp 의 표 순서와 같다)
enum Sfx : uint8_t { SFX_NONE, SFX_START, SFX_THUNDER, SFX_HARVEST, SFX_DAWN, SFX_HUNGRY, SFX_OVER, SFX_COUNT };

// 게임 → 부품: 이번 프레임에 부품이 할 일
struct Outputs {
  uint8_t servo_deg;  // 해·달 바늘 0~180
  uint8_t motor_pwm;  // 풍차 모터 0~255
  bool relay_cut;     // 풍차 전원 차단 (번개)
  bool lamp;          // LED (번개 충전됨)
  uint8_t sfx;        // 새로 낼 효과음 (SFX_NONE = 없음)
  // NeoPixel 하늘
  uint8_t sun_pos;    // 해·달 위치 0~255
  uint8_t daylight;   // 낮의 밝기 (조도)
  bool night;
  bool twilight;      // 새벽·노을
  bool rain;
  bool flash;         // 번개 번쩍
};
