#include "flame.h"

static const int8_t sine_table[64] = {
    0, 12, 25, 37, 49, 60, 71, 81, 90, 98, 106, 112, 117, 122, 125, 126,
    127, 126, 125, 122, 117, 112, 106, 98, 90, 81, 71, 60, 49, 37, 25, 12,
    0, -12, -25, -37, -49, -60, -71, -81, -90, -98, -106, -112, -117, -122, -125, -126,
    -127, -126, -125, -122, -117, -112, -106, -98, -90, -81, -71, -60, -49, -37, -25, -12
};

uint8_t flame_duty(uint16_t flame_ms)
{
    uint16_t n = (uint16_t)(flame_ms / 10u);
    uint16_t phase_slow = (uint16_t)(n * 1638u);
    uint16_t phase_fast = (uint16_t)(n * 8520u);
    int16_t slow = (int16_t)((int16_t)sine_table[phase_slow >> 10] * 82 / 127);
    int16_t fast = (int16_t)((int16_t)sine_table[phase_fast >> 10] * 32 / 127);
    int8_t wander = 0;
    uint16_t lfsr = 0xACE1u;
    uint16_t steps = (uint16_t)(n / 4u);
    uint16_t i;
    int16_t duty;

    for (i = 0; i < steps; i++) {
        uint8_t bit = (uint8_t)((lfsr ^ (lfsr >> 2) ^ (lfsr >> 3) ^ (lfsr >> 5)) & 1u);
        lfsr = (uint16_t)((lfsr >> 1) | ((uint16_t)bit << 15));
        wander = (int8_t)(wander + (bit ? 9 : -9));
        if (wander > 48) {
            wander = 48;
        }
        if (wander < -48) {
            wander = -48;
        }
    }

    duty = (int16_t)(172 + slow + fast + wander);
    if (duty < 75) {
        duty = 75;
    }
    duty = (int16_t)(duty * 11 / 10);
    if (duty > 255) {
        duty = 255;
    }
    return (uint8_t)duty;
}
