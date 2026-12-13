// DHT22 온습도 (D4)
#pragma once
#include <stdint.h>

void climate_init();
void climate_update();  // 프레임마다 부른다. 실제 읽기는 2.5초에 한 번
int8_t climate_temperature();
uint8_t climate_humidity();
bool climate_ok();      // 마지막 읽기가 성공했나
