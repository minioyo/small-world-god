// UART 프로토콜: UNO ↔ PC 가 주고받는 바이트 형식.
// PC 쪽 pc/protocol.js 와 숫자가 같아야 한다. 통신 설정은 500kbps, 8비트, 패리티 없음, 스톱 1비트(8N1).
#pragma once
#include <stdint.h>

// ───────── UNO → PC: 영상 프레임 ─────────
// 프레임 = 헤더 HEADER_LEN 바이트 + 줄 96개
// 줄     = LINE_SYNC, 줄 번호(0~95), 픽셀 32바이트 (픽셀당 2비트, 왼쪽 픽셀이 상위 비트)
const uint8_t FRAME_SYNC0 = 0xA5;
const uint8_t FRAME_SYNC1 = 0x5A;
const uint8_t FRAME_SYNC2 = 0xC3;
const uint8_t LINE_SYNC = 0x96;
const uint8_t PROTOCOL_VERSION = 4;

// 헤더 안의 위치. 센서 값과 상태를 함께 싣는다.
enum HeaderField : uint8_t {
  H_SYNC0 = 0,       // A5
  H_SYNC1 = 1,       // 5A
  H_SYNC2 = 2,       // C3
  H_VERSION = 3,     // PROTOCOL_VERSION
  H_FRAME_LO = 4,    // 프레임 번호 (16비트, 하위 먼저)
  H_FRAME_HI = 5,
  H_PAL0 = 6,        // 팔레트 4색, RGB332 (색 번호 0~3)
  H_PAL1 = 7,
  H_PAL2 = 8,
  H_PAL3 = 9,
  H_PERIOD_LO = 10,  // 프레임 주기, 10µs 단위 (16비트)
  H_PERIOD_HI = 11,
  H_IDLE = 12,       // CPU 여유 % (송신을 기다리며 논 시간)
  H_LATE = 13,       // 지난 프레임에서 줄을 제때 못 그린 횟수
  H_STATE = 14,      // 게임 상태 0 타이틀, 1 게임 중, 2 게임 끝
  H_DAY = 15,        // 날짜
  H_FOOD = 16,       // 식량
  H_PEOPLE = 17,     // 가족 수
  H_SKY = 18,        // 해(낮)·달(밤) 진행 0~255
  H_WIND = 19,       // 바람 0~100
  H_POT = 20,        // 가변저항 0~255
  H_LIGHT = 21,      // 조도 0~255
  H_DIST = 22,       // 손 거리 cm (255 = 손 없음)
  H_TEMP = 23,       // 온도 °C (부호 있는 8비트)
  H_HUMID = 24,      // 습도 %
  H_BUTTONS = 25,    // 실제 버튼을 누른 총 횟수 (255 다음 0)
  H_SERVO = 26,      // 서보 각도 0~180
  H_MOTOR = 27,      // 모터 PWM 0~255
  H_FLAGS = 28,      // FLAG_* 비트
  H_OVERRIDE = 29,   // PC 가 덮어쓴 항목 OVR_* 비트
  H_ACK_SEQ = 30,    // 마지막으로 처리한 명령의 번호
  H_ACK_CODE = 31,   // 그 결과 (AckCode)
  H_RX_OK = 32,      // 정상 패킷 수 (255 다음 0)
  H_RX_ERR = 33,     // 오류 수: 체크섬·형식·유실·하드웨어
  H_HUMID_BASE = 34, // 습도 기준 % (기준 + 5% 이상이면 비, 255 = 아직 없음)
  H_LIGHT_BASE = 35, // 평소 밝기 (조도 0~255, 10초 평균) = 햇빛 2단계
  H_SUN = 36,        // 지금 햇빛 단계 0~3
  H_CHECKSUM = 37,   // 3~36번 바이트 XOR
  HEADER_LEN = 38
};

// H_FLAGS 비트
const uint8_t FLAG_RELAY_CUT = 0x01;  // 릴레이가 풍차 전원을 끊음
const uint8_t FLAG_LAMP = 0x02;       // LED 켜짐
const uint8_t FLAG_RAIN = 0x04;       // 비가 옴
const uint8_t FLAG_NIGHT = 0x08;      // 밤
const uint8_t FLAG_DHT_OK = 0x10;     // DHT22 마지막 읽기 성공
const uint8_t FLAG_SOUND = 0x20;      // 부저 소리 나는 중
const uint8_t FLAG_CALIB = 0x40;      // 습도·햇빛 기준을 재는 중 (10초)

// H_OVERRIDE 비트
const uint8_t OVR_AIM = 0x01;
const uint8_t OVR_LIGHT = 0x02;
const uint8_t OVR_HAND = 0x04;
const uint8_t OVR_HUMID = 0x08;
const uint8_t OVR_SERVO = 0x10;
const uint8_t OVR_MOTOR = 0x20;
const uint8_t OVR_RELAY = 0x40;

// ───────── PC → UNO: 명령 패킷 6바이트 ─────────
// '<'  CMD  ARG  SEQ  CHK  '>'      CHK = CMD ^ ARG ^ SEQ
// UNO 는 따로 답장을 보내지 않고, 다음 헤더의 H_ACK_SEQ / H_ACK_CODE 로 응답한다.
const uint8_t PKT_START = '<';
const uint8_t PKT_END = '>';
const uint8_t AUTO = 255;  // 덮어쓰기 해제 (원래 센서·게임 값 사용)

enum Command : uint8_t {
  CMD_PING = 'P',    // 응답만 한다
  CMD_BUTTON = 'B',  // 가상 버튼 한 번 누르기
  CMD_AIM = 'A',     // 조준(가변저항) 0~254
  CMD_LIGHT = 'L',   // 조도 0~254
  CMD_HAND = 'D',    // 손 거리 0~200 cm
  CMD_HUMID = 'H',   // 습도 0~100 %
  CMD_SERVO = 'S',   // 서보 각도 0~180
  CMD_MOTOR = 'M',   // 모터 세기 0~100 %
  CMD_RELAY = 'R',   // 릴레이 0 연결, 1 차단
  CMD_SOUND = 'T',   // 효과음 재생 1~6
  CMD_GAME = 'G',    // 0 타이틀로, 1 게임 시작
  CMD_CLEAR = 'C',   // 덮어쓰기 모두 해제
  CMD_HUMID_BASE = 'K',  // 기준: 0 습도·햇빛 다시 재기(10초), 1~100 습도 기준을 그 값으로
};

enum AckCode : uint8_t {
  ACK_OK = 0,
  ACK_UNKNOWN_CMD = 1,   // 모르는 명령
  ACK_BAD_ARG = 2,       // 값 범위 밖
  ACK_BAD_CHECKSUM = 3,  // CHK 가 맞지 않음 (실행 안 함)
  ACK_BAD_FRAME = 4,     // '>' 자리에 다른 바이트 (실행 안 함)
};
