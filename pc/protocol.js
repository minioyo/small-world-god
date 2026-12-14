// UNO ↔ PC 프로토콜. 펌웨어 include/protocol.h 와 숫자가 같아야 한다.
// 통신 설정: 500,000 bps, 8비트, 패리티 없음, 스톱 1비트 (8N1)
'use strict';

const SCREEN_W = 128;
const SCREEN_H = 96;
const LINE_BYTES = 32;                  // 픽셀당 2비트 → 한 줄 128픽셀 = 32바이트
const FRAME_SYNC = [0xA5, 0x5A, 0xC3];  // 프레임 시작 (헤더 0~2번)
const LINE_SYNC = 0x96;                 // 줄 시작
const PROTOCOL_VERSION = 4;
const HEADER_LEN = 38;
const AUTO = 255;                       // 덮어쓰기 해제

// 헤더 안의 위치
const H = {
  VERSION: 3, FRAME_LO: 4, FRAME_HI: 5, PAL0: 6, PERIOD_LO: 10, PERIOD_HI: 11, IDLE: 12, LATE: 13,
  STATE: 14, DAY: 15, FOOD: 16, PEOPLE: 17, SKY: 18, WIND: 19,
  POT: 20, LIGHT: 21, DIST: 22, TEMP: 23, HUMID: 24, BUTTONS: 25,
  SERVO: 26, MOTOR: 27, FLAGS: 28, OVERRIDE: 29,
  ACK_SEQ: 30, ACK_CODE: 31, RX_OK: 32, RX_ERR: 33, HUMID_BASE: 34, LIGHT_BASE: 35, SUN: 36, CHECKSUM: 37,
};

const FLAG = { RELAY_CUT: 0x01, LAMP: 0x02, RAIN: 0x04, NIGHT: 0x08, DHT_OK: 0x10, SOUND: 0x20, CALIB: 0x40 };
const OVR = { AIM: 0x01, LIGHT: 0x02, HAND: 0x04, HUMID: 0x08, SERVO: 0x10, MOTOR: 0x20, RELAY: 0x40 };
const ACK = { OK: 0, UNKNOWN_CMD: 1, BAD_ARG: 2, BAD_CHECKSUM: 3, BAD_FRAME: 4 };
const ACK_TEXT = ['OK', '모르는 명령', '값 범위 밖', '체크섬 오류', '형식 오류'];
const STATE_TEXT = ['타이틀', '게임 중', '게임 끝'];

// PC → UNO 명령 패킷: '<' CMD ARG SEQ CHK '>'  (CHK = CMD ^ ARG ^ SEQ)
function makePacket(cmd, arg, seq) {
  const c = cmd.charCodeAt(0);
  return new Uint8Array([0x3C, c, arg, seq, c ^ arg ^ seq, 0x3E]);
}

// RGB332 한 바이트 → [r, g, b]
function rgb332(v) {
  return [((v >> 5) & 7) * 255 / 7 | 0, ((v >> 2) & 7) * 255 / 7 | 0, (v & 3) * 85];
}

// 헤더 바이트 → 읽기 쉬운 객체
function parseHeader(h) {
  return {
    frame: h[H.FRAME_LO] | (h[H.FRAME_HI] << 8),
    palette: [0, 1, 2, 3].map(i => rgb332(h[H.PAL0 + i])),
    periodMs: (h[H.PERIOD_LO] | (h[H.PERIOD_HI] << 8)) / 100,
    idle: h[H.IDLE],
    late: h[H.LATE],
    state: h[H.STATE],
    day: h[H.DAY],
    food: h[H.FOOD],
    people: h[H.PEOPLE],
    sky: h[H.SKY],
    wind: h[H.WIND],
    pot: h[H.POT],
    light: h[H.LIGHT],
    dist: h[H.DIST],
    temp: (h[H.TEMP] << 24) >> 24,  // 부호 있는 8비트
    humid: h[H.HUMID],
    buttons: h[H.BUTTONS],
    servo: h[H.SERVO],
    motor: h[H.MOTOR],
    flags: h[H.FLAGS],
    override: h[H.OVERRIDE],
    ackSeq: h[H.ACK_SEQ],
    ackCode: h[H.ACK_CODE],
    rxOk: h[H.RX_OK],
    rxErr: h[H.RX_ERR],
    humidBase: h[H.HUMID_BASE],
    lightBase: h[H.LIGHT_BASE],
    sun: h[H.SUN],
  };
}

// 바이트 흐름 → 프레임. 동기 바이트를 찾고, 헤더 체크섬과 줄 번호로 어긋남을 잡는다.
class FrameParser {
  constructor(onHeader, onFrame) {
    this.onHeader = onHeader;  // (header 객체) 헤더가 맞으면 바로
    this.onFrame = onFrame;    // (pixels, palette) 96줄을 다 받으면
    this.header = new Uint8Array(HEADER_LEN);
    this.pixels = new Uint8Array(SCREEN_H * LINE_BYTES);
    this.palette = null;
    this.stats = { bytes: 0, frames: 0, skipped: 0, resyncs: 0, badHeaders: 0 };
    this.restart();
  }

  restart() {
    this.state = 'sync';
    this.pos = 0;
  }

  resync() {
    this.stats.resyncs++;
    this.restart();
  }

  feed(chunk) {
    this.stats.bytes += chunk.length;
    for (let i = 0; i < chunk.length; i++) this.step(chunk[i]);
  }

  step(b) {
    if (this.state === 'sync') {
      if (b === FRAME_SYNC[this.pos]) {
        this.header[this.pos++] = b;
        if (this.pos === FRAME_SYNC.length) this.state = 'header';
      } else {
        this.stats.skipped++;
        this.pos = 0;
        if (b === FRAME_SYNC[0]) this.header[this.pos++] = b;
      }
    } else if (this.state === 'header') {
      this.header[this.pos++] = b;
      if (this.pos === HEADER_LEN) this.checkHeader();
    } else {
      // 줄: pos 0 = LINE_SYNC, 1 = 줄 번호, 2~ = 픽셀
      if (this.pos === 0 && b !== LINE_SYNC) return this.resync();
      if (this.pos === 1 && b !== this.y) return this.resync();
      if (this.pos >= 2) this.pixels[this.y * LINE_BYTES + this.pos - 2] = b;
      if (++this.pos === LINE_BYTES + 2) {
        this.pos = 0;
        if (++this.y === SCREEN_H) {
          this.stats.frames++;
          this.onFrame(this.pixels, this.palette);
          this.restart();
        }
      }
    }
  }

  checkHeader() {
    let sum = 0;
    for (let i = H.VERSION; i < H.CHECKSUM; i++) sum ^= this.header[i];
    if (this.header[H.VERSION] !== PROTOCOL_VERSION || sum !== this.header[H.CHECKSUM]) {
      this.stats.badHeaders++;
      return this.resync();
    }
    const info = parseHeader(this.header);
    this.palette = info.palette;
    this.onHeader(info);
    this.state = 'line';
    this.pos = 0;
    this.y = 0;
  }
}
