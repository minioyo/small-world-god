// 게임 규칙과 상태 머신: 작은 세계의 신
#pragma once
#include <stdint.h>
#include "config.h"
#include "io_state.h"

// ── 화면 속 세계의 배치 (게임 규칙과 그리기가 함께 쓴다) ──
const uint8_t FIELD_COUNT = 3;
const uint8_t FIELD_X[FIELD_COUNT] = {8, 48, 88};  // 밭 왼쪽 x (4의 배수)
const uint8_t FIELD_W = 32;
const uint8_t CLOUD_W = 24;
const uint8_t LOCUST_MAX = 4;
const uint8_t MAX_PEOPLE = 4;

// 상태 머신: TITLE ─버튼→ PLAY ─가족 0명→ OVER ─2초 뒤 버튼→ TITLE
enum GameState : uint8_t { ST_TITLE, ST_PLAY, ST_OVER };

struct Field {
  uint8_t growth;  // 0~255, 64 마다 한 단계. 끝까지 자라면 수확
  uint8_t water;   // 0 이면 자라지 않는다
};

struct Locust {
  bool alive;
  int16_t x;       // 화면 밖(-8, 128)에서 들어온다
  uint8_t y;
  uint8_t target;  // 노리는 밭 번호
};

struct World {
  GameState state;
  uint16_t frame;     // 틱 번호 (초당 약 30)
  uint8_t timer;      // OVER 화면 대기

  // 하늘과 날씨: 어느 상태에서나 돈다
  uint16_t clock;     // 하루 안의 시각 (프레임)
  bool is_day;
  bool is_twilight;   // 새벽·노을
  uint8_t sky_pos;    // 해(낮)·달(밤)의 진행 0~255
  uint8_t light;      // 햇빛 (조도센서)
  uint8_t light_base; // 평소 밝기 (시작 후 10초 평균) = 햇빛 2단계
  uint8_t sun;        // 햇빛 단계 0 가림, 1 조금 어두움, 2 평소, 3 더 밝음
  uint8_t aim_x;      // 번개 조준 x (가변저항)
  uint8_t wind;       // 바람 0~100 (손 거리)
  int16_t cloud_x8;   // 구름 x × 8 (1/8 픽셀 단위로 천천히 움직이려고)
  uint8_t humid_base; // 평소 습도. 이보다 많이 높으면 입김 → 비
  uint16_t calib_ticks;  // 습도·햇빛 기준을 재는 남은 틱 (0 = 다 잼)
  uint16_t calib_sum;
  uint16_t calib_n;
  uint32_t calib_light_sum;
  bool raining;
  uint8_t blade;      // 화면 속 풍차 날개 각

  // 마을: 게임을 시작할 때마다 초기화
  uint8_t day;
  uint8_t food;
  uint8_t people;
  uint8_t bolt_x;
  uint8_t bolt_timer;   // 번개를 그릴 남은 프레임
  uint8_t cooldown;     // 다음 번개까지 남은 프레임
  uint8_t relay_timer;  // 풍차 전원을 끊어 둘 남은 프레임
  uint16_t spawn_timer; // 다음 메뚜기까지 남은 프레임
  Field fields[FIELD_COUNT];
  Locust locusts[LOCUST_MAX];
};

extern World world;

void game_init();
void game_start();     // 새 게임 → PLAY
void game_to_title();  // → TITLE
void game_calibrate();  // 습도·햇빛 기준을 10초 동안 다시 잰다 (교실마다 습도와 밝기가 다르다)
void game_update(const Inputs& in, Outputs& out);  // 한 프레임 진행

inline int16_t cloud_x() { return world.cloud_x8 >> 3; }
