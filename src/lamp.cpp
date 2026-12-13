// LED: 포트 출력 (1차시). 켜져 있으면 번개를 칠 수 있다.
#include "lamp.h"
#include <avr/io.h>

void lamp_init() { DDRB |= _BV(PB5); }  // D13 출력

void lamp_set(bool on) {
  if (on) {
    PORTB |= _BV(PB5);
  } else {
    PORTB &= ~_BV(PB5);
  }
}
