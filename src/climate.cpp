// DHT22 온습도: DHT 라이브러리 사용 (8차시)
// 한 번 읽는 동안 약 5ms 인터럽트가 꺼진다. 그래서 화면 송신이 쉬는 vblank 에서만,
// 센서 최소 간격(2초)보다 넉넉한 2.5초마다 읽는다.
#include "climate.h"
#include <Arduino.h>
#include <DHT.h>
#include "config.h"

const uint16_t READ_INTERVAL_MS = 2500;

static DHT dht(PIN_DHT, DHT22);
static uint32_t last_read_ms;
static int8_t temperature;
static uint8_t humidity;
static bool ok;

void climate_init() {
  dht.begin();
  last_read_ms = millis();  // 전원 직후 센서가 안정될 시간을 준다
}

void climate_update() {
  if (millis() - last_read_ms < READ_INTERVAL_MS) return;
  last_read_ms = millis();

  ok = dht.read();  // 40비트 읽기, 체크섬이 틀리면 false
  if (!ok) return;  // 실패하면 이전 값을 그대로 쓴다
  float t = dht.readTemperature();  // 방금 읽은 값을 꺼낼 뿐 다시 읽지 않는다 (2초 안이라서)
  float h = dht.readHumidity();
  temperature = (int8_t)(t + (t >= 0 ? 0.5f : -0.5f));  // 반올림
  humidity = (uint8_t)(h + 0.5f);
}

int8_t climate_temperature() { return temperature; }
uint8_t climate_humidity() { return humidity; }
bool climate_ok() { return ok; }
