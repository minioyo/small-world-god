// PC 디버그 명령: 센서 값 덮어쓰기, 출력 수동 조작, 게임 조작
#pragma once
#include <stdint.h>
#include "io_state.h"

uint8_t debug_command(uint8_t cmd, uint8_t arg);  // 명령 하나 실행 → AckCode
void debug_apply_inputs(Inputs& in);              // 덮어쓴 센서 값을 입력에 반영
void debug_apply_outputs(Outputs& out);           // 수동 조작을 출력에 반영
uint8_t debug_override_bits();                    // 지금 덮어쓰는 항목 (OVR_* 비트)
