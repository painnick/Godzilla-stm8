#ifndef FLAME_H
#define FLAME_H

#include <stdint.h>

/* 불꽃 시작 후 이 시간(ms) 동안 duty=255(표현 상한) 유지 */
#define FLAME_PEAK_HOLD_MS  300u

uint8_t flame_duty(uint16_t flame_ms);

#endif
