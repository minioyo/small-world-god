// 화면 그리기 (옛 게임기의 그래픽 칩 흉내)
// render_prepare() 가 프레임마다 "무엇을 어디에" 목록을 만들고,
// render_line() 이 송신 직전에 한 줄씩 배경 → 비 → 스프라이트 → 번개 → 글자 순으로 겹쳐 그린다.
// 한 줄을 그리는 데 쓸 수 있는 시간은 그 줄을 보내는 시간(34바이트 × 20µs = 680µs)보다 짧아야 한다.
#include "render.h"
#include <string.h>
#include "art.h"
#include "config.h"
#include "game.h"

// ── 화면 배치 (y) ──
const uint8_t HUD_H = 7;       // 0~6: 상태 글자 띠
const uint8_t HORIZON = 64;    // 여기부터 땅
const uint8_t FIELD_Y = 72;    // 밭
const uint8_t FIELD_H = 16;
const uint8_t CLOUD_Y = 16;
const uint8_t RAIN_TOP = CLOUD_Y + 8;
const uint8_t EFFECT_BOTTOM = FIELD_Y + FIELD_H;  // 비와 번개가 닿는 곳
const uint8_t WATER_Y = FIELD_Y + FIELD_H + 2;    // 밭 아래 물 게이지 (2줄)
const uint8_t BOLT_TOP = 8;

// 색 번호 하나로 한 바이트(4픽셀)를 꽉 채운 값
const uint8_t FILL_SKY = 0x00;
const uint8_t FILL_DARK = 0x55;
const uint8_t FILL_GRASS = 0xAA;
const uint8_t FILL_RAIN = 0xFF;  // 빗줄기와 같은 색 3

// ── 이번 프레임에 그릴 것 ──
struct Sprite {
  const uint8_t* rows;  // 픽셀 시작 (PROGMEM)
  int16_t x;
  uint8_t y;
  uint8_t h;
  uint8_t wb;  // 한 줄의 바이트 수 (가로 / 4)
};
const uint8_t MAX_SPRITES = 24;
static Sprite sprites[MAX_SPRITES];
static uint8_t sprite_count;

struct Text {
  uint8_t y;
  uint8_t col;    // 시작 바이트 (4픽셀 단위)
  uint8_t scale;  // 1 = 3×5, 2 = 6×10
  uint8_t len;
  char s[20];
};
const uint8_t MAX_TEXTS = 4;
static Text texts[MAX_TEXTS];
static uint8_t text_count;

static uint8_t palette[4];
static bool show_hud;
static bool rain_on;
static int16_t rain_x;
static uint8_t rain_phase;
static bool bolt_on;
static uint8_t bolt_x;

// ───────── 목록 만들기 ─────────

static void add_sprite(const uint8_t* img, int16_t x, uint8_t y) {
  if (sprite_count >= MAX_SPRITES) return;
  Sprite& s = sprites[sprite_count++];
  s.wb = pgm_read_byte(img) / 4;
  s.h = pgm_read_byte(img + 1);
  s.rows = img + 2;
  s.x = x;
  s.y = y;
}

static Text* add_text(uint8_t y, uint8_t scale) {
  if (text_count >= MAX_TEXTS) text_count = MAX_TEXTS - 1;  // 넘치면 마지막 줄을 덮어쓴다
  Text* t = &texts[text_count++];
  t->y = y;
  t->scale = scale;
  t->len = 0;
  return t;
}

static void text_put(Text* t, const char* s) {
  while (*s && t->len < sizeof(t->s)) t->s[t->len++] = *s++;
}

static void text_num(Text* t, uint8_t n) {
  char buf[4];
  uint8_t i = 0;
  do {
    buf[i++] = '0' + n % 10;
    n /= 10;
  } while (n);
  while (i && t->len < sizeof(t->s)) t->s[t->len++] = buf[--i];
}

static void text_center(Text* t) {
  uint8_t width = t->len * t->scale;  // 바이트 단위
  t->col = width < LINE_BYTES ? (LINE_BYTES - width) / 2 : 0;
}

static void choose_palette() {
  const uint8_t* p = PAL_DAY;
  if (world.bolt_timer > 5) {
    p = PAL_FLASH;
  } else if (!world.is_day) {
    p = PAL_NIGHT;
  } else if (world.is_twilight) {
    p = PAL_TWILIGHT;
  }
  memcpy_P(palette, p, 4);
  if (p == PAL_DAY) {  // 낮 하늘은 실제 빛(조도)과 비에 따라 바뀐다
    if (world.raining) {
      palette[0] = SKY_RAIN;
    } else if (world.light < 60) {
      palette[0] = SKY_DIM;
    } else if (world.light < 140) {
      palette[0] = SKY_MID;
    }
  }
}

static void prepare_texts() {
  if (world.state == ST_TITLE) {
    Text* t = add_text(27, 2);  // 구름(16~23) 아래
    text_put(t, "TINY WORLD");
    text_center(t);
    t = add_text(39, 2);
    text_put(t, "GOD");
    text_center(t);
    if ((world.frame >> 4) & 1) {
      t = add_text(89, 1);
      text_put(t, "PRESS BUTTON");
      text_center(t);
    }
    return;
  }

  Text* t = add_text(1, 1);
  text_put(t, "DAY ");
  text_num(t, world.day);
  text_put(t, "  FOOD ");
  text_num(t, world.food);
  text_put(t, "  POP ");
  text_num(t, world.people);
  text_center(t);

  if (world.state == ST_OVER) {
    t = add_text(30, 2);
    text_put(t, "GAME OVER");
    text_center(t);
    if (world.timer == 0 && ((world.frame >> 4) & 1)) {
      t = add_text(89, 1);
      text_put(t, "PRESS BUTTON");
      text_center(t);
    }
  }
}

void render_prepare() {
  sprite_count = 0;
  text_count = 0;
  show_hud = world.state != ST_TITLE;
  choose_palette();

  // 해·달: sky_pos 0~255 → x 0~120, 포물선 궤도 (가운데가 가장 높다)
  int16_t sx = (uint16_t)world.sky_pos * 120 / 255;
  int16_t dx = sx - 60;
  add_sprite(world.is_day ? SPR_SUN : SPR_MOON, sx, 12 + dx * dx / 128);

  // 구름과 비
  int16_t cx = cloud_x();
  add_sprite(world.raining ? SPR_RAIN_CLOUD : SPR_CLOUD, cx, CLOUD_Y);
  rain_on = world.raining;
  rain_x = cx;
  rain_phase = world.frame * 3;

  // 풍차: 탑 위에 날개 (바람이 셀수록 두 장면이 빨리 바뀐다)
  add_sprite(SPR_TOWER, 108, 44);
  add_sprite((world.blade & 0x80) ? SPR_BLADES_X : SPR_BLADES_PLUS, 104, 36);

  // 집: 가족 수만큼
  for (uint8_t i = 0; i < world.people; i++) add_sprite(SPR_HOUSE, 4 + i * 24, 52);

  // 밭의 작물: 한 밭에 3포기. x 를 4의 배수에 두면 blit_row 가 비트를 밀지 않아 빠르다
  // (작물 줄은 스프라이트가 가장 많은 줄이라 한 줄 그리기 시간에 여유를 둔다)
  for (uint8_t f = 0; f < FIELD_COUNT; f++) {
    uint8_t stage = world.fields[f].growth >> 6;  // 0 새싹 → 3 다 자람
    const uint8_t* img = stage == 0 ? SPR_CROP0 : stage == 1 ? SPR_CROP1 : stage == 2 ? SPR_CROP2 : SPR_CROP3;
    for (uint8_t k = 0; k < 3; k++) add_sprite(img, FIELD_X[f] + k * 12, FIELD_Y + 4);
  }

  // 메뚜기
  for (const Locust& l : world.locusts) {
    if (l.alive) add_sprite((world.frame >> 2) & 1 ? SPR_LOCUST_A : SPR_LOCUST_B, l.x, l.y);
  }

  // 조준점과 번개
  if (world.state == ST_PLAY) add_sprite(SPR_CURSOR, world.aim_x - 3, HUD_H + 1);
  bolt_on = world.bolt_timer > 0;
  bolt_x = world.bolt_x;

  prepare_texts();
}

void render_palette(uint8_t* out4) { memcpy(out4, palette, 4); }

// ───────── 한 줄 그리기 ─────────

static void set_pixel(uint8_t* out, int16_t x, uint8_t color) {
  if (x < 0 || x >= SCREEN_W) return;
  uint8_t shift = 6 - (x & 3) * 2;  // 왼쪽 픽셀이 상위 비트
  uint8_t* p = out + (x >> 2);
  *p = (*p & ~(3 << shift)) | (color << shift);
}

static void draw_background(uint8_t y, uint8_t* out) {
  if (show_hud && y < HUD_H) {
    memset(out, FILL_DARK, LINE_BYTES);
  } else if (y < HORIZON) {
    memset(out, FILL_SKY, LINE_BYTES);
  } else {
    memset(out, FILL_GRASS, LINE_BYTES);
    if (y >= FIELD_Y && y < FIELD_Y + FIELD_H) {  // 밭은 4픽셀 경계라 바이트로 채운다
      for (uint8_t f = 0; f < FIELD_COUNT; f++) memset(out + FIELD_X[f] / 4, FILL_DARK, FIELD_W / 4);
    } else if (y == WATER_Y || y == WATER_Y + 1) {  // 밭 아래 물 게이지: 빈 칸이면 그 밭에 비가 필요하다
      for (uint8_t f = 0; f < FIELD_COUNT; f++) {
        uint8_t full = (world.fields[f].water + 31) >> 5;  // 물 0~255 → 0~8바이트 (0~32픽셀)
        memset(out + FIELD_X[f] / 4, FILL_DARK, FIELD_W / 4);
        memset(out + FIELD_X[f] / 4, FILL_RAIN, full);
      }
    }
  }
}

// 구름 아래로 빗줄기 6가닥: 3픽셀 그리고 5픽셀 쉬는 무늬가 프레임마다 아래로 흐른다
static void draw_rain(uint8_t y, uint8_t* out) {
  if (!rain_on || y < RAIN_TOP || y >= EFFECT_BOTTOM) return;
  for (uint8_t i = 0; i < 6; i++) {
    if (((uint8_t)(y - rain_phase + i * 5) & 7) < 3) set_pixel(out, rain_x + 2 + i * 4, 3);
  }
}

// 스프라이트 한 줄을 x 위치에 겹쳐 그린다. 0번 색 픽셀은 투명이라 아래가 보인다.
// x 가 4의 배수가 아니면 바이트 경계에 걸치므로 16비트로 밀어서 두 바이트에 나눠 쓴다.
static void blit_row(uint8_t* out, const uint8_t* src, uint8_t wb, int16_t x) {
  int16_t col = x >> 2;            // 시작 바이트 (음수 = 화면 왼쪽 밖)
  uint8_t shift = (x & 3) * 2;     // 바이트 안에서 오른쪽으로 밀 비트 수
  for (uint8_t i = 0; i < wb; i++, col++) {
    uint8_t b = pgm_read_byte(src + i);
    if (!b) continue;                     // 4픽셀 모두 투명
    uint8_t m = (b | (b >> 1)) & 0x55;    // 색이 있는 픽셀 자리의 아래 비트
    m |= m << 1;                          // → 그 픽셀 자리 2비트 모두 1 (마스크)
    uint16_t v = ((uint16_t)b << 8) >> shift;
    uint16_t mm = ((uint16_t)m << 8) >> shift;
    if (col >= 0 && col < LINE_BYTES) out[col] = (out[col] & ~(mm >> 8)) | (v >> 8);
    if (shift && col + 1 >= 0 && col + 1 < LINE_BYTES) {
      out[col + 1] = (out[col + 1] & ~(uint8_t)mm) | (uint8_t)v;
    }
  }
}

static void draw_sprites(uint8_t y, uint8_t* out) {
  for (uint8_t i = 0; i < sprite_count; i++) {
    const Sprite& s = sprites[i];
    uint8_t row = y - s.y;  // y < s.y 이면 큰 수가 되어 아래 조건에서 걸러진다
    if (row >= s.h) continue;
    blit_row(out, s.rows + row * s.wb, s.wb, s.x);
  }
}

// 번개: 위에서 아래로 지그재그
static void draw_bolt(uint8_t y, uint8_t* out) {
  static const int8_t ZIG[8] = {0, 2, 4, 2, 0, -2, -4, -2};
  if (!bolt_on || y < BOLT_TOP || y >= EFFECT_BOTTOM) return;
  int16_t x = bolt_x + ZIG[(y >> 2) & 7];
  set_pixel(out, x, 3);
  set_pixel(out, x + 1, 3);
}

static uint8_t font_bits(char c, uint8_t row) {
  if (c < FONT_FIRST || c > FONT_LAST) return 0;
  return pgm_read_byte(&FONT[c - FONT_FIRST][row]);
}

// 글자: 3×5 글꼴의 한 줄(3비트)을 4픽셀(1바이트)에 맞춘다. 2배 크기면 2바이트
static void draw_texts(uint8_t y, uint8_t* out) {
  for (uint8_t n = 0; n < text_count; n++) {
    const Text& t = texts[n];
    if (y < t.y || y >= t.y + 5 * t.scale) continue;
    uint8_t row = (y - t.y) / t.scale;
    uint8_t col = t.col;
    for (uint8_t i = 0; i < t.len && col + t.scale <= LINE_BYTES; i++) {
      uint8_t bits = font_bits(t.s[i], row);
      if (t.scale == 1) {
        uint8_t m = (bits & 4 ? 0xC0 : 0) | (bits & 2 ? 0x30 : 0) | (bits & 1 ? 0x0C : 0);
        out[col] |= m;  // 3번 색(11)은 OR 만 해도 된다
        col++;
      } else {
        out[col] |= (bits & 4 ? 0xF0 : 0) | (bits & 2 ? 0x0F : 0);
        out[col + 1] |= bits & 1 ? 0xF0 : 0;
        col += 2;
      }
    }
  }
}

void render_line(uint8_t y, uint8_t* out) {
  draw_background(y, out);
  draw_rain(y, out);
  draw_sprites(y, out);
  draw_bolt(y, out);
  draw_texts(y, out);
}
