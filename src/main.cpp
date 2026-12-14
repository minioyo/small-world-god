// 작은 세계의 신 — 프레임 루프
// 아두이노가 게임 로직과 화면 신호(픽셀)를 모두 만들고, PC 는 받은 픽셀을 찍는 모니터일 뿐이다.
//
// loop() 한 번 = 화면 한 장 (500kbps 에서 약 15fps, 게임은 그동안 2틱):
//   ① 수직 귀선(vblank): 송신이 쉬는 동안 PC 명령 → 센서 → 게임 → 부품 → 헤더 준비
//   ② 화면 송신: 헤더 + 96줄. UART 송신 ISR 이 한 줄을 보내는 동안 다음 줄을 그린다
#include <Arduino.h>
#include "analog_in.h"
#include "button.h"
#include "buzzer.h"
#include "climate.h"
#include "debug_ctl.h"
#include "game.h"
#include "io_state.h"
#include "lamp.h"
#include "pc_link.h"
#include "protocol.h"
#include "render.h"
#include "servo_sun.h"
#include "sky_light.h"
#include "sonar.h"
#include "video.h"
#include "windmill.h"

static Inputs in;
static Outputs out;
static uint8_t button_total;  // 실제 버튼을 누른 총 횟수 (PC 에 보여 주기용)

static void read_inputs() {
  analog_update();
  climate_update();
  in.aim = analog_pot();
  in.light = analog_light();
  in.hand_cm = sonar_read();
  in.humidity = climate_humidity();
  in.temperature = climate_temperature();
  in.presses = button_take();
  button_total += in.presses;
}

static void write_outputs() {
  servo_write(out.servo_deg);
  windmill_set_speed(out.motor_pwm);
  windmill_cut_power(out.relay_cut);
  lamp_set(out.lamp);
  if (out.sfx != SFX_NONE) buzzer_play(out.sfx);
  buzzer_update();
  sky_update(out);
}

// 헤더에 센서 값·게임 상태·명령 응답을 싣는다 (UNO → PC 상태 전송)
static void fill_header(uint8_t* h) {
  render_palette(h + H_PAL0);
  h[H_STATE] = world.state;
  h[H_DAY] = world.day;
  h[H_FOOD] = world.food;
  h[H_PEOPLE] = world.people;
  h[H_SKY] = world.sky_pos;
  h[H_WIND] = world.wind;
  h[H_POT] = in.aim;
  h[H_LIGHT] = in.light;
  h[H_DIST] = in.hand_cm;
  h[H_TEMP] = (uint8_t)in.temperature;
  h[H_HUMID] = in.humidity;
  h[H_BUTTONS] = button_total;
  h[H_SERVO] = out.servo_deg;
  h[H_MOTOR] = out.motor_pwm;
  h[H_HUMID_BASE] = world.humid_base;
  h[H_LIGHT_BASE] = world.light_base;
  h[H_SUN] = world.sun;

  uint8_t flags = 0;
  if (out.relay_cut) flags |= FLAG_RELAY_CUT;
  if (out.lamp) flags |= FLAG_LAMP;
  if (out.rain) flags |= FLAG_RAIN;
  if (out.night) flags |= FLAG_NIGHT;
  if (climate_ok()) flags |= FLAG_DHT_OK;
  if (buzzer_busy()) flags |= FLAG_SOUND;
  if (world.calib_ticks) flags |= FLAG_CALIB;
  h[H_FLAGS] = flags;
  h[H_OVERRIDE] = debug_override_bits();

  const LinkStats& s = link_stats();
  h[H_ACK_SEQ] = s.ack_seq;
  h[H_ACK_CODE] = s.ack_code;
  h[H_RX_OK] = s.rx_ok;
  h[H_RX_ERR] = s.rx_err;
}

void setup() {
  cli();
  link_init();
  button_init();
  analog_init();
  sonar_init();
  servo_init();
  windmill_init();
  buzzer_init();
  lamp_init();
  sei();
  climate_init();  // 라이브러리 초기화는 인터럽트를 켠 뒤에
  sky_init();
  game_init();
}

void loop() {
  // ① vblank
  link_poll(debug_command);  // PC 명령
  read_inputs();             // 센서 → in
  debug_apply_inputs(in);    // PC 가 덮어쓴 센서 값
  for (uint8_t t = 0; t < TICKS_PER_FRAME; t++) {
    game_update(in, out);      // 게임 한 틱 (약 33ms) → out
    debug_apply_outputs(out);  // PC 가 직접 조작하는 출력
    write_outputs();           // out → 부품 (효과음도 틱마다 한 칸)
    in.presses = 0;            // 버튼 누름은 첫 틱에만 센다
  }
  render_prepare();          // 이번 프레임에 그릴 것
  fill_header(video_header());
  sonar_ping();              // 에코가 화면 송신 중에 돌아오도록 맨 끝에

  // ② 화면 송신
  video_send_frame();
}
