// NeoPixel 링: 게임 속 하늘색을 실물로 비춘다 (7차시, NeoPixel 라이브러리)
// 키트 링은 RGBW(LED 하나에 G·R·B·W 4바이트) 라서 NEO_GRBW. W(흰색 LED)는 쓰지 않고 0 으로 둔다.
// show() 동안 LED 16개 × 32비트 기준 약 0.65ms 인터럽트가 꺼지므로 3프레임(약 0.1초)에 한 번만 갱신한다.
// 링의 SKY_ARC_FIRST 번부터 SKY_ARC_LEDS 개를 하늘 궤도로 보고 해·달 위치에 밝은 점을 찍는다.
#include "sky_light.h"
#include <Adafruit_NeoPixel.h>
#include "config.h"

static Adafruit_NeoPixel ring(NEOPIXEL_COUNT, PIN_NEOPIXEL, NEO_GRBW + NEO_KHZ800);
static uint8_t tick;
static uint8_t rain_step;

void sky_init() {
  ring.begin();
  ring.setBrightness(60);  // 어댑터 전류와 눈부심을 줄인다
  ring.show();
}

static uint32_t sky_color(const Outputs& o) {
  if (o.flash) return ring.Color(255, 255, 255);
  if (o.night) return ring.Color(2, 4, 30);
  if (o.twilight) return ring.Color(150, 45, 5);
  if (o.rain) return ring.Color(25, 35, 70);
  uint8_t l = o.daylight;  // 밝을수록 맑은 하늘색
  return ring.Color(l / 4, 40 + l / 2, 90 + l / 2);
}

void sky_update(const Outputs& o) {
  if (++tick < 3 && !o.flash) return;  // 번개는 바로 보여 준다
  tick = 0;

  uint32_t base = sky_color(o);
  for (uint8_t i = 0; i < NEOPIXEL_COUNT; i++) ring.setPixelColor(i, base);

  if (!o.flash) {
    uint8_t sun = (uint16_t)o.sun_pos * SKY_ARC_LEDS / 256;
#if NEOPIXEL_REVERSED
    sun = SKY_ARC_LEDS - 1 - sun;  // 링을 반대 방향으로 달았을 때: SKY_ARC_LEDS-1번 → 0번 순서로 지나간다
#endif
    ring.setPixelColor((SKY_ARC_FIRST + sun) % NEOPIXEL_COUNT, o.night ? ring.Color(90, 90, 70) : ring.Color(255, 170, 0));
    if (o.rain) {  // 하늘 궤도 밖(뒤쪽)에 빗방울이 돈다
      rain_step = (rain_step + 1) % (NEOPIXEL_COUNT - SKY_ARC_LEDS);
      ring.setPixelColor((SKY_ARC_FIRST + SKY_ARC_LEDS + rain_step) % NEOPIXEL_COUNT, ring.Color(0, 60, 255));
    }
  }
  ring.show();
}
