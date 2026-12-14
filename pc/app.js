// PC 프로그램: UNO 가 보낸 픽셀을 찍는 모니터 + 센서·상태 표시 + 디버그 명령 송신.
// 게임 판단은 하지 않는다 (게임 로직은 전부 UNO 에 있다).
'use strict';

const BAUD = 500000;  // UNO 의 USB 칩(16U2)이 초당 약 64kB 까지만 넘겨서 1Mbps 는 데이터가 빠진다
const ACK_TIMEOUT_MS = 400;  // 프레임이 약 66ms 라 보통 150ms 안에 응답이 온다
const MAX_TRIES = 3;

const $ = id => document.getElementById(id);

// ───────── 화면 ─────────
const ctx = $('screen').getContext('2d');
const image = ctx.createImageData(SCREEN_W, SCREEN_H);

// 2비트 색 번호 → 팔레트 색. 한 바이트에 4픽셀, 왼쪽 픽셀이 상위 비트
function drawFrame(pixels, palette) {
  const d = image.data;
  let o = 0;
  for (let i = 0; i < pixels.length; i++) {
    const v = pixels[i];
    for (let s = 6; s >= 0; s -= 2) {
      const c = palette[(v >> s) & 3];
      d[o] = c[0];
      d[o + 1] = c[1];
      d[o + 2] = c[2];
      d[o + 3] = 255;
      o += 4;
    }
  }
  ctx.putImageData(image, 0, 0);
}

let latest = null;  // 마지막으로 받은 헤더
const parser = new FrameParser(onHeader, drawFrame);

// ───────── 시리얼 연결 (Web Serial) ─────────
let port = null;
let reader = null;
let writer = null;
let readLoopDone = null;

async function connect() {
  if (!('serial' in navigator)) {
    alert('Chrome 또는 Edge 에서 열어 주세요 (Web Serial 필요)');
    return;
  }
  try {
    port = await navigator.serial.requestPort();
    await port.open({ baudRate: BAUD, dataBits: 8, parity: 'none', stopBits: 1, bufferSize: 1 << 16 });
  } catch (e) {
    log('연결 실패: ' + e.message, 'err');
    port = null;
    return;
  }
  writer = port.writable.getWriter();
  latest = null;
  resetOverrideControls();  // 포트를 열면 UNO 가 리셋되어 덮어쓰기가 모두 풀린다
  setConnected(true);
  log('연결됨. UNO 가 리셋되므로 1~2초 뒤 화면이 나옵니다');
  readLoopDone = readLoop();
}

async function readLoop() {
  while (port && port.readable) {
    reader = port.readable.getReader();
    try {
      for (;;) {
        const { value, done } = await reader.read();
        if (done) break;
        parser.feed(value);
      }
    } catch (e) {
      log('읽기 오류: ' + e.message, 'err');  // 버퍼 넘침 같은 오류는 다시 읽으면 된다
    } finally {
      reader.releaseLock();
      reader = null;
    }
  }
}

async function disconnect() {
  const p = port;
  port = null;  // readLoop 를 멈추게 한다
  if (reader) await reader.cancel().catch(() => {});
  if (readLoopDone) await readLoopDone;
  if (writer) {
    writer.releaseLock();
    writer = null;
  }
  if (p) await p.close().catch(() => {});
  queue.length = 0;
  inflight = null;
  setConnected(false);
  log('연결 끊음');
}

function setConnected(on) {
  $('connState').textContent = on ? '연결됨' : '연결 안 됨';
  $('connState').className = 'pill ' + (on ? 'on' : 'off');
  $('connectBtn').textContent = on ? '연결 끊기' : '연결 (500 kbps)';
}

$('connectBtn').addEventListener('click', () => (port ? disconnect() : connect()));
if ('serial' in navigator) {
  navigator.serial.addEventListener('disconnect', e => {
    if (e.target === port) disconnect();
  });
}

// ───────── 명령 보내기: 정지-대기(stop-and-wait) ─────────
// 한 번에 하나만 보내고, 헤더의 ACK_SEQ 가 내 번호가 되면 끝난 것으로 본다.
// 400ms 안에 응답이 없거나 체크섬·형식 오류 응답이면 같은 번호로 다시 보낸다 (최대 3번).
const queue = [];
let inflight = null;
let seq = 1 + Math.floor(Math.random() * 254);

// coalesce: 슬라이더처럼 연달아 바뀌는 값은 대기 중인 같은 명령을 새 값으로 바꾼다
function command(cmd, arg, label, coalesce = false) {
  if (!writer) return log(label + ': 연결 안 됨', 'err');
  if (coalesce) {
    const waiting = queue.find(q => q.cmd === cmd && q.coalesce);
    if (waiting) {
      waiting.arg = arg;
      waiting.label = label;
      return;
    }
  }
  queue.push({ cmd, arg, label, coalesce });
  pump();
}

function pump() {
  if (inflight || !queue.length || !writer || !latest) return;  // 첫 헤더를 받아야 응답을 비교할 수 있다
  inflight = queue.shift();
  seq = (seq + 1) & 255;
  inflight.seq = seq;
  inflight.tries = 0;
  transmit();
}

function transmit() {
  const c = inflight;
  c.tries++;
  c.sentAt = performance.now();
  c.okAtSend = latest.rxOk;
  c.errAtSend = latest.rxErr;
  const bytes = c.raw ? c.raw(c.seq) : makePacket(c.cmd, c.arg, c.seq);
  writer.write(bytes).catch(e => log('보내기 실패: ' + e.message, 'err'));
}

// 헤더가 올 때마다, 그리고 0.1초마다 확인한다
function checkInflight() {
  const c = inflight;
  if (!c || !latest) return;
  const h = latest;
  const counted = h.rxOk !== c.okAtSend || h.rxErr !== c.errAtSend;  // UNO 가 무언가 처리했다

  if (h.ackSeq === c.seq && counted) {
    const retry = h.ackCode === ACK.BAD_CHECKSUM || h.ackCode === ACK.BAD_FRAME;
    if (retry && !c.test && c.tries < MAX_TRIES) {
      log(`${c.label}: ${ACK_TEXT[h.ackCode]} → 다시 보냄`, 'err');
      return transmit();
    }
    return finish(c, h.ackCode);
  }
  if (c.silent && h.rxErr !== c.errAtSend) return finish(c, 'dropped');  // 잘린 패킷: 응답 없이 오류 수만 는다
  if (performance.now() - c.sentAt > ACK_TIMEOUT_MS) {
    if (!c.test && c.tries < MAX_TRIES) {
      log(`${c.label}: 응답 없음 → 다시 보냄`, 'err');
      return transmit();
    }
    finish(c, null);
  }
}

function finish(c, code) {
  inflight = null;
  let text;
  if (code === null) text = '응답 없음';
  else if (code === 'dropped') text = 'UNO 가 버림 (오류 수 +1)';
  else text = ACK_TEXT[code] ?? '코드 ' + code;
  const good = c.test ? code === c.expect : code === ACK.OK;
  log(`${c.label} → ${text}`, good ? 'ok' : 'err');
  pump();
}

setInterval(checkInflight, 100);

// ───────── 잘못된 입력 시험 ─────────
const TESTS = {
  checksum: { label: '체크섬 틀림', expect: ACK.BAD_CHECKSUM, raw: s => { const p = makePacket('P', 0, s); p[4] ^= 0xFF; return p; } },
  frame: { label: "끝 바이트 'X'", expect: ACK.BAD_FRAME, raw: s => { const p = makePacket('P', 0, s); p[5] = 0x58; return p; } },
  unknown: { label: "모르는 명령 'Z'", expect: ACK.UNKNOWN_CMD, cmd: 'Z', arg: 0 },
  range: { label: '서보 200°', expect: ACK.BAD_ARG, cmd: 'S', arg: 200 },
  cut: { label: "잘린 패킷 '<P'", expect: 'dropped', silent: true, raw: () => new Uint8Array([0x3C, 0x50]) },
};

document.querySelectorAll('[data-test]').forEach(btn => {
  btn.addEventListener('click', () => {
    if (!writer) return log('연결 안 됨', 'err');
    queue.push({ ...TESTS[btn.dataset.test], test: true });
    pump();
  });
});

// ───────── 버튼·슬라이더 ─────────
document.querySelectorAll('[data-send]').forEach(btn => {
  btn.addEventListener('click', () => {
    if (btn.id === 'clearBtn') resetOverrideControls();
    command(btn.dataset.send, +btn.dataset.arg, btn.dataset.label);
  });
});

$('sfxBtn').addEventListener('click', () => {
  const sel = $('sfx');
  command('T', +sel.value, '효과음 ' + sel.selectedOptions[0].text);
});

function formatOverride(row, v) {
  if (row.dataset.labels) return row.dataset.labels.split(',')[v];
  return v + (row.dataset.unit || '');
}

const overrideRows = [...document.querySelectorAll('tr[data-cmd]')];
overrideRows.forEach(row => {
  const box = row.querySelector('input[type=checkbox]');
  const range = row.querySelector('input[type=range]');
  const out = row.querySelector('output');
  const show = () => (out.textContent = formatOverride(row, +range.value));
  const push = () => {
    const name = row.dataset.name;
    if (box.checked) command(row.dataset.cmd, +range.value, `${name} = ${out.textContent}`, true);
    else command(row.dataset.cmd, AUTO, `${name} 자동`, true);
  };
  range.addEventListener('input', () => {
    show();
    if (box.checked) push();
  });
  box.addEventListener('change', push);
  show();
});

function resetOverrideControls() {
  overrideRows.forEach(row => (row.querySelector('input[type=checkbox]').checked = false));
}

// ───────── 표시 ─────────
function onHeader(h) {
  latest = h;
  checkInflight();
  pump();
}

function setText(id, text) {
  const el = $(id);
  if (el.textContent !== text) el.textContent = text;
}

// 값 옆에 "PC" 표시: PC 가 덮어쓴 값이면 실제 센서 값이 아니다
function setValue(id, text, overridden) {
  const el = $(id);
  const html = overridden ? `${text}<span class="badge">PC</span>` : text;
  if (el.innerHTML !== html) el.innerHTML = html;
}

function log(msg, kind = '') {
  const li = document.createElement('li');
  li.className = kind;
  li.innerHTML = `<time>${new Date().toLocaleTimeString()}</time>`;
  li.append(msg);
  const ol = $('log');
  ol.prepend(li);
  while (ol.children.length > 40) ol.lastChild.remove();
}

let lastFrames = 0;
let lastBytes = 0;
let lastTick = performance.now();
let pcFps = 0;
let byteRate = 0;

function refresh() {
  const s = parser.stats;
  const now = performance.now();
  if (now - lastTick >= 1000) {
    pcFps = ((s.frames - lastFrames) * 1000) / (now - lastTick);
    byteRate = ((s.bytes - lastBytes) * 1000) / (now - lastTick);
    lastFrames = s.frames;
    lastBytes = s.bytes;
    lastTick = now;
  }
  setText('sPcFps', `${pcFps.toFixed(1)} fps (총 ${s.frames})`);
  setText('sBytes', `${(byteRate / 1000).toFixed(1)} kB/s, 버린 바이트 ${s.skipped}`);
  setText('sResync', `${s.resyncs} / ${s.badHeaders}`);
  if (!latest) return;

  const h = latest;
  const o = h.override;
  setText('sPeriod', h.periodMs ? `${h.periodMs.toFixed(1)} ms (${(1000 / h.periodMs).toFixed(1)} fps)` : '-');
  setText('sIdle', `${h.idle} %`);
  setText('sLate', `${h.late}`);
  setText('sRx', `${h.rxOk} / ${h.rxErr}`);
  setText('sAck', `#${h.ackSeq} ${ACK_TEXT[h.ackCode] ?? h.ackCode}`);

  setText('gState', STATE_TEXT[h.state] ?? String(h.state));
  setText('gVillage', `${h.day}일째 · 식량 ${h.food} · 가족 ${h.people}`);
  setText('gSky', `${h.flags & FLAG.NIGHT ? '밤 (달)' : '낮 (해)'} ${Math.round((h.sky * 100) / 255)}%${h.flags & FLAG.RAIN ? ' · 비' : ''}`);
  setText('gWind', `${h.wind} / 100`);

  setValue('vPot', `${h.pot}`, o & OVR.AIM);
  setValue('vLight', `${h.light}`, o & OVR.LIGHT);
  setValue('vDist', h.dist === 255 ? '손 없음' : `${h.dist} cm`, o & OVR.HAND);
  setValue('vHumid', `${h.humid} %`, o & OVR.HUMID);
  setText('vHumidBase', h.flags & FLAG.CALIB ? '재는 중 (10초 평균)'
    : h.humidBase === 255 ? '없음 (DHT22 확인)' : `${h.humidBase} % → ${h.humidBase + 5} % 이상이면 비`);
  const SUN_TEXT = ['0 (가림, 안 자람)', '1 (조금 어두움)', '2 (평소)', '3 (더 밝음, 빨리 자람)'];
  setText('vLightBase', h.flags & FLAG.CALIB ? '재는 중 (10초 평균)' : `평소 ${h.lightBase} → 지금 햇빛 ${SUN_TEXT[h.sun] ?? h.sun}`);
  setText('vTemp', h.flags & FLAG.DHT_OK ? `${h.temp} °C` : `${h.temp} °C (읽기 실패)`);
  setText('vButtons', `${h.buttons}번 누름`);
  setValue('vServo', `${h.servo}°`, o & OVR.SERVO);
  setValue('vMotor', `PWM ${h.motor}`, o & OVR.MOTOR);
  setValue('vRelay', h.flags & FLAG.RELAY_CUT ? '차단 (정전)' : '연결', o & OVR.RELAY);
  setText('vLamp', h.flags & FLAG.LAMP ? '켜짐' : '꺼짐');
  setText('vSound', h.flags & FLAG.SOUND ? '소리 남' : '조용');
}

setInterval(refresh, 100);
