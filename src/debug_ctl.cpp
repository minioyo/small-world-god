// PC → UNO 명령의 뜻. PC 는 게임 판단을 하지 않고 "부품 신호"만 바꾼다:
// 센서가 이런 값을 냈다고 치기(덮어쓰기), 출력 부품 직접 움직이기, 게임 시작/타이틀.
// 값이 AUTO(255) 면 덮어쓰기를 풀고 원래 센서·게임 값으로 돌아간다.
#include "debug_ctl.h"
#include "buzzer.h"
#include "game.h"
#include "protocol.h"

static uint8_t ov_aim = AUTO;
static uint8_t ov_light = AUTO;
static uint8_t ov_hand = AUTO;
static uint8_t ov_humid = AUTO;
static uint8_t ov_servo = AUTO;
static uint8_t ov_motor = AUTO;  // %
static uint8_t ov_relay = AUTO;
static uint8_t virtual_presses;

// 값이 0~max 이거나 AUTO 면 dst 에 넣고 OK, 아니면 BAD_ARG
static uint8_t set_override(uint8_t& dst, uint8_t arg, uint8_t max) {
  if (arg > max && arg != AUTO) return ACK_BAD_ARG;
  dst = arg;
  return ACK_OK;
}

uint8_t debug_command(uint8_t cmd, uint8_t arg) {
  switch (cmd) {
    case CMD_PING:
      return ACK_OK;
    case CMD_BUTTON:
      virtual_presses++;
      return ACK_OK;
    case CMD_AIM:
      return set_override(ov_aim, arg, 254);
    case CMD_LIGHT:
      return set_override(ov_light, arg, 254);
    case CMD_HAND:
      return set_override(ov_hand, arg, 200);
    case CMD_HUMID:
      return set_override(ov_humid, arg, 100);
    case CMD_SERVO:
      return set_override(ov_servo, arg, 180);
    case CMD_MOTOR:
      return set_override(ov_motor, arg, 100);
    case CMD_RELAY:
      return set_override(ov_relay, arg, 1);
    case CMD_SOUND:
      if (arg == SFX_NONE || arg >= SFX_COUNT) return ACK_BAD_ARG;
      buzzer_play(arg);
      return ACK_OK;
    case CMD_GAME:
      if (arg == 0) {
        game_to_title();
      } else if (arg == 1) {
        game_start();
      } else {
        return ACK_BAD_ARG;
      }
      return ACK_OK;
    case CMD_HUMID_BASE:
      if (arg == 0) {
        game_calibrate_humidity();
      } else if (arg <= 100) {
        world.calib_ticks = 0;
        world.humid_base = arg;
      } else {
        return ACK_BAD_ARG;
      }
      return ACK_OK;
    case CMD_CLEAR:
      ov_aim = ov_light = ov_hand = ov_humid = AUTO;
      ov_servo = ov_motor = ov_relay = AUTO;
      return ACK_OK;
    default:
      return ACK_UNKNOWN_CMD;
  }
}

void debug_apply_inputs(Inputs& in) {
  if (ov_aim != AUTO) in.aim = ov_aim;
  if (ov_light != AUTO) in.light = ov_light;
  if (ov_hand != AUTO) in.hand_cm = ov_hand;
  if (ov_humid != AUTO) in.humidity = ov_humid;
  in.presses += virtual_presses;
  virtual_presses = 0;
}

void debug_apply_outputs(Outputs& out) {
  if (ov_servo != AUTO) out.servo_deg = ov_servo;
  if (ov_motor != AUTO) out.motor_pwm = (uint16_t)ov_motor * 255 / 100;
  if (ov_relay != AUTO) out.relay_cut = ov_relay;
}

uint8_t debug_override_bits() {
  uint8_t b = 0;
  if (ov_aim != AUTO) b |= OVR_AIM;
  if (ov_light != AUTO) b |= OVR_LIGHT;
  if (ov_hand != AUTO) b |= OVR_HAND;
  if (ov_humid != AUTO) b |= OVR_HUMID;
  if (ov_servo != AUTO) b |= OVR_SERVO;
  if (ov_motor != AUTO) b |= OVR_MOTOR;
  if (ov_relay != AUTO) b |= OVR_RELAY;
  return b;
}
