// 수동 부저: Timer2 CTC 모드에서 OC2A(D11) 핀을 타이머가 직접 토글한다 (6차시 Timer)
// tone() 과 달리 ISR 없이 하드웨어가 파형을 만들므로 UART ISR 이 바빠도 음이 흔들리지 않는다.
// 효과음은 {주파수, 프레임 수} 표이고 buzzer_update() 가 게임 틱마다 한 칸씩 넘긴다(약 33ms).
#include "buzzer.h"
#include <avr/io.h>
#include <avr/pgmspace.h>
#include "io_state.h"

struct Note {
  uint16_t hz;     // 0 = 쉼표
  uint8_t frames;  // 0 = 끝
};

static const Note START[] PROGMEM = {{523, 3}, {659, 3}, {784, 3}, {1047, 8}, {0, 0}};
static const Note THUNDER[] PROGMEM = {{90, 1}, {60, 1}, {130, 1}, {70, 2}, {110, 1},
                                       {55, 3}, {80, 2},  {45, 4}, {0, 0}};
static const Note HARVEST[] PROGMEM = {{784, 2}, {1047, 4}, {0, 0}};
static const Note DAWN[] PROGMEM = {{659, 3}, {0, 1}, {784, 3}, {0, 1}, {988, 5}, {0, 0}};
static const Note HUNGRY[] PROGMEM = {{330, 5}, {262, 8}, {0, 0}};
static const Note OVER[] PROGMEM = {{392, 6}, {330, 6}, {262, 6}, {196, 14}, {0, 0}};

// Sfx 번호 순서와 같다 (io_state.h)
static const Note* const TABLE[SFX_COUNT] PROGMEM = {nullptr, START, THUNDER, HARVEST, DAWN, HUNGRY, OVER};

static const Note* cur;  // 연주 중인 음표 (PROGMEM 주소), 없으면 nullptr
static uint8_t left;     // 지금 음표의 남은 프레임

void buzzer_init() {
  DDRB |= _BV(PB3);    // D11 = OC2A 출력
  TCCR2A = _BV(WGM21); // CTC 모드 (TOP = OCR2A), 아직 핀 연결 안 함
  TCCR2B = 0;          // 타이머 정지
}

static void tone_off() {
  TCCR2A &= ~_BV(COM2A0);  // 핀 떼기
  TCCR2B = 0;
  PORTB &= ~_BV(PB3);
}

// 주파수 f = 16MHz / (2 × 분주 × (OCR2A + 1)). OCR2A 가 255 안에 들어오는 가장 작은 분주를 고른다
static void tone_on(uint16_t hz) {
  static const uint16_t PRESCALE[] = {1, 8, 32, 64, 128, 256, 1024};  // CS22:0 = 1~7
  for (uint8_t i = 0; i < 7; i++) {
    uint32_t top = F_CPU / (2UL * PRESCALE[i] * hz) - 1;
    if (top <= 255) {
      OCR2A = top;
      TCCR2A = _BV(WGM21) | _BV(COM2A0);  // 비교 일치마다 핀 토글
      TCCR2B = i + 1;
      return;
    }
  }
}

void buzzer_play(uint8_t sfx) {
  if (sfx == SFX_NONE || sfx >= SFX_COUNT) return;
  cur = (const Note*)pgm_read_word(&TABLE[sfx]);
  left = 0;
}

void buzzer_update() {
  if (!cur) return;
  if (left) {
    left--;
    return;
  }
  uint16_t hz = pgm_read_word(&cur->hz);
  uint8_t frames = pgm_read_byte(&cur->frames);
  if (frames == 0) {  // 표 끝
    tone_off();
    cur = nullptr;
    return;
  }
  if (hz) {
    tone_on(hz);
  } else {
    tone_off();
  }
  left = frames - 1;
  cur++;
}

bool buzzer_busy() { return cur != nullptr; }
