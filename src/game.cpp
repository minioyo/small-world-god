// 게임 규칙: 작은 세계의 신
// 화면 속 마을을 현실의 손(초음파 → 바람), 빛(조도 → 햇빛), 입김(습도 → 비)으로 돌보고
// 버튼 번개(가변저항으로 조준)로 메뚜기를 쫓는다. 새벽마다 가족이 식량을 먹고, 모두 떠나면 끝.
//
// 이 파일은 하드웨어를 모른다: Inputs 를 받아 world 를 바꾸고 Outputs 를 채울 뿐이다.
#include "game.h"
#include <string.h>

World world;

// ── 조정 값 (초당 약 30틱 기준. 화면 한 장에 2틱) ──
const uint16_t DAY_FRAMES = 900;    // 낮 30초
const uint16_t NIGHT_FRAMES = 450;  // 밤 15초
const uint16_t TWILIGHT_FRAMES = 60;
const uint8_t HAND_NEAR_CM = 3;     // 이보다 가까우면 최대 바람
const uint8_t HAND_FAR_CM = 40;     // 이보다 멀면 바람 없음
const uint8_t RAIN_RISE = 5;        // 평소 습도보다 5% 이상 높으면 비
const uint16_t CALIB_TICKS = 300;   // 습도·햇빛 기준을 재는 시간 10초
const uint8_t BOLT_FRAMES = 8;
const uint8_t BOLT_COOLDOWN = 45;   // 1.5초
const uint8_t BOLT_RANGE = 6;       // 번개 x 에서 이만큼 안의 메뚜기가 맞는다
const uint8_t RELAY_FRAMES = 30;    // 번개 맞은 풍차는 1초 정전
const uint8_t MOTOR_MIN_PWM = 90;   // 기어드 모터는 이보다 약하면 잘 안 돈다
const uint8_t START_FOOD = 3;
const uint8_t START_PEOPLE = 2;

static uint8_t pending_sfx;
static uint16_t rng = 1;

// xorshift 난수 (0 이 아닌 값에서 시작해야 한다)
static uint8_t rand8() {
  rng ^= rng << 7;
  rng ^= rng >> 9;
  rng ^= rng << 8;
  return rng;
}

static void reset_village() {
  world.clock = 0;
  world.day = 1;
  world.food = START_FOOD;
  world.people = START_PEOPLE;
  world.bolt_timer = 0;
  world.cooldown = 0;
  world.relay_timer = 0;
  world.spawn_timer = 300;
  memset(world.fields, 0, sizeof(world.fields));
  for (Field& f : world.fields) f.water = 128;  // 물이 반쯤 있어서 시작하자마자 자란다
  memset(world.locusts, 0, sizeof(world.locusts));
}

void game_calibrate() {
  world.calib_ticks = CALIB_TICKS;
  world.calib_sum = 0;
  world.calib_n = 0;
  world.calib_light_sum = 0;
}

void game_init() {
  memset(&world, 0, sizeof(world));
  world.humid_base = 255;  // 기준을 다 잴 때까지는 비가 오지 않는다
  world.light_base = 128;  // 첫 기준을 잴 때까지 쓰는 보통 밝기
  world.cloud_x8 = 40 * 8;
  reset_village();
  world.state = ST_TITLE;
  game_calibrate();  // 켤 때 한 번 잰다
}

void game_start() {
  rng = world.frame * 2 + 1;  // 버튼을 누른 순간마다 다른 난수 (홀수라 0 이 아님)
  reset_village();
  world.state = ST_PLAY;
  pending_sfx = SFX_START;
  game_calibrate();  // 게임을 시작할 때마다 그 자리의 습도·밝기로 다시 잰다
}

void game_to_title() { world.state = ST_TITLE; }

// 햇빛 단계: 시작할 때 잰 평소 밝기를 2단계로 본다.
// 평소의 절반보다 어두우면(손으로 가림) 0, 평소보다 조금 어두우면 1, 평소 + 24 이상(손전등)이면 3
static uint8_t sun_level(uint8_t light, uint8_t base) {
  if ((uint16_t)light * 2 < base) return 0;
  if ((uint16_t)light * 8 < (uint16_t)base * 7) return 1;
  uint8_t bright = base > 226 ? 250 : base + 24;
  return light >= bright ? 3 : 2;
}

// ── 날씨: 조준, 바람, 구름, 비 ──
static void update_weather(const Inputs& in) {
  world.light = in.light;
  world.sun = sun_level(in.light, world.light_base);
  world.aim_x = in.aim >> 1;  // 0~255 → 화면 x 0~127

  // 손이 가까울수록 센 바람
  uint8_t target = 0;
  if (in.hand_cm < HAND_NEAR_CM) {
    target = 100;
  } else if (in.hand_cm <= HAND_FAR_CM) {
    target = (uint16_t)(HAND_FAR_CM - in.hand_cm) * 100 / (HAND_FAR_CM - HAND_NEAR_CM);
  }
  // 바람은 1/8 씩 천천히 따라간다 (나머지 올림으로 끝까지 도달)
  if (world.wind < target) {
    world.wind += (target - world.wind + 7) / 8;
  } else {
    world.wind -= (world.wind - target + 7) / 8;
  }

  // 바람이 구름을 오른쪽으로 민다. 화면을 벗어나면 왼쪽에서 다시 들어온다
  world.cloud_x8 += world.wind / 8;
  if (world.cloud_x8 > SCREEN_W * 8) world.cloud_x8 = -CLOUD_W * 8;
  world.blade += world.wind / 4;

  // 습도·햇빛 기준 재기: 10초 동안의 평균. 그동안은 비가 오지 않는다.
  // DHT22 가 아직 한 번도 못 읽었으면 습도가 0 이라 그 값은 빼고 평균을 낸다.
  if (world.calib_ticks) {
    if (in.humidity) {
      world.calib_sum += in.humidity;
      world.calib_n++;
    }
    world.calib_light_sum += in.light;
    if (--world.calib_ticks == 0) {
      if (world.calib_n) world.humid_base = world.calib_sum / world.calib_n;
      world.light_base = world.calib_light_sum / CALIB_TICKS;
    }
    world.raining = false;
    return;
  }

  // 입김: 습도가 기준보다 RAIN_RISE 이상 오르면 비. 기준은 내려갈 땐 바로, 올라갈 땐 천천히 따라간다
  if (in.humidity && in.humidity < world.humid_base) {
    world.humid_base = in.humidity;
  } else if ((world.frame & 255) == 0 && world.humid_base < in.humidity) {
    world.humid_base++;  // 약 8.5초에 1%
  }
  world.raining = in.humidity >= world.humid_base + RAIN_RISE;
}

static void new_day() {
  world.day++;
  if (world.food >= world.people) {
    world.food -= world.people;  // 한 사람이 하루 1개씩 먹는다
    if (world.food >= 2 && world.people < MAX_PEOPLE) world.people++;  // 남으면 새 가족
    pending_sfx = SFX_DAWN;
  } else {
    world.food = 0;
    world.people--;  // 굶은 가족이 떠난다
    if (world.people == 0) {
      world.state = ST_OVER;
      world.timer = 60;  // 2초 동안은 버튼을 받지 않는다
      pending_sfx = SFX_OVER;
    } else {
      pending_sfx = SFX_HUNGRY;
    }
  }
}

// ── 하루: 낮 → 밤 → (새벽에 new_day) ──
static void update_clock() {
  if (++world.clock >= DAY_FRAMES + NIGHT_FRAMES) {
    world.clock = 0;
    if (world.state == ST_PLAY) new_day();
  }
  world.is_day = world.clock < DAY_FRAMES;
  world.is_twilight =
      world.is_day && (world.clock < TWILIGHT_FRAMES || world.clock >= DAY_FRAMES - TWILIGHT_FRAMES);
  if (world.is_day) {
    world.sky_pos = (uint32_t)world.clock * 255 / DAY_FRAMES;
  } else {
    world.sky_pos = (uint32_t)(world.clock - DAY_FRAMES) * 255 / NIGHT_FRAMES;
  }
}

static bool cloud_over(uint8_t f) {
  int16_t cx = cloud_x();
  return cx < FIELD_X[f] + FIELD_W && cx + CLOUD_W > FIELD_X[f];
}

// ── 밭: 비가 물을 주고, 햇빛이 키운다 ──
static void update_fields() {
  uint8_t sun = world.is_day ? world.sun : 0;  // 햇빛 단계 0~3 (밤에는 0)
  for (uint8_t i = 0; i < FIELD_COUNT; i++) {
    Field& f = world.fields[i];
    if (world.raining && cloud_over(i)) {
      f.water = f.water > 251 ? 255 : f.water + 4;
    } else if (world.is_day && f.water && world.frame % 6 == 0) {
      f.water--;  // 햇볕에 마른다
    }
    if (f.water && sun && world.frame % 2 == 0) {  // 2틱마다 단계만큼 (평소 2단계면 약 8.5초에 수확)
      uint16_t g = f.growth + sun;
      if (g >= 255) {  // 다 자람 → 수확
        f.growth = 0;
        if (world.food < 99) world.food++;
        pending_sfx = SFX_HARVEST;
      } else {
        f.growth = g;
      }
    }
  }
}

// ── 메뚜기: 화면 끝에서 날아와 밭을 갉아먹는다. 밤에 더 자주 온다 ──
static void spawn_locust() {
  for (Locust& l : world.locusts) {
    if (l.alive) continue;
    l.alive = true;
    l.target = rand8() % FIELD_COUNT;
    l.x = (rand8() & 1) ? SCREEN_W : -8;
    l.y = 64 + (rand8() & 3) * 2;
    return;
  }
}

static void update_locusts() {
  if (--world.spawn_timer == 0) {
    spawn_locust();
    world.spawn_timer = world.is_day ? 360 + rand8() : 60 + rand8() / 2;  // 낮 12~20초, 밤 2~6초
  }
  for (Locust& l : world.locusts) {
    if (!l.alive) continue;
    int16_t goal = FIELD_X[l.target] + FIELD_W / 2 - 4;
    if (world.frame & 1) {  // 2프레임에 1픽셀
      if (l.x < goal) {
        l.x++;
      } else if (l.x > goal) {
        l.x--;
      }
    }
    if (l.x == goal && world.frame % 3 == 0) {
      Field& f = world.fields[l.target];
      if (f.growth) {
        f.growth--;  // 3틱에 1 (초당 10): 성장보다 느려서 쫓지 않으면 천천히만 자란다
      } else {
        l.target = rand8() % FIELD_COUNT;  // 다 먹었으면 다른 밭으로
      }
    }
  }
}

// ── 번개: 버튼을 누르면 조준점에 떨어진다 ──
static void strike(uint8_t presses) {
  if (!presses || world.cooldown) return;
  world.bolt_x = world.aim_x;
  world.bolt_timer = BOLT_FRAMES;
  world.cooldown = BOLT_COOLDOWN;
  world.relay_timer = RELAY_FRAMES;
  pending_sfx = SFX_THUNDER;
  for (Locust& l : world.locusts) {
    int16_t d = l.x + 4 - world.bolt_x;  // 메뚜기 가운데와의 거리
    if (d < 0) d = -d;
    if (l.alive && d <= BOLT_RANGE) l.alive = false;
  }
}

static void tick_timers() {
  if (world.bolt_timer) world.bolt_timer--;
  if (world.cooldown) world.cooldown--;
  if (world.relay_timer) world.relay_timer--;
  if (world.timer) world.timer--;
}

static void make_outputs(Outputs& out) {
  out.servo_deg = (uint16_t)world.sky_pos * 180 / 255;  // 화면의 해·달과 같은 위치
  out.motor_pwm = world.wind < 5 ? 0 : MOTOR_MIN_PWM + (uint16_t)world.wind * (255 - MOTOR_MIN_PWM) / 100;
  out.relay_cut = world.relay_timer > 0;
  out.lamp = world.state == ST_PLAY ? world.cooldown == 0 : (world.frame >> 4) & 1;  // 게임 밖에선 깜빡임
  out.sfx = pending_sfx;
  pending_sfx = SFX_NONE;
  out.sun_pos = world.sky_pos;
  out.daylight = world.light;
  out.night = !world.is_day;
  out.twilight = world.is_twilight;
  out.rain = world.raining;
  out.flash = world.bolt_timer > BOLT_FRAMES - 3;  // 번개 첫 3프레임
}

void game_update(const Inputs& in, Outputs& out) {
  world.frame++;
  tick_timers();
  update_weather(in);
  update_clock();

  switch (world.state) {
    case ST_TITLE:
      if (in.presses) game_start();
      break;
    case ST_PLAY:
      update_fields();
      update_locusts();
      strike(in.presses);
      break;
    case ST_OVER:
      if (in.presses && world.timer == 0) game_to_title();
      break;
  }
  make_outputs(out);
}
