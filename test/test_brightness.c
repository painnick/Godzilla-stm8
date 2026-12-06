#include <stdio.h>
#include <stdint.h>

#include "brightness.h"

volatile uint8_t dbg_bright_fail;

static int failures;

static void expect_scale(uint16_t raw, unsigned want)
{
    unsigned got = brightness_scale_from_adc(raw);

    if (got != want) {
        printf("brightness_scale_from_adc(%u) = %u, want %u\n", (unsigned)raw, got, want);
        failures++;
    }
}

static void expect_clamp(uint16_t raw, unsigned want)
{
    unsigned got = brightness_adc_clamp_4v(raw);

    if (got != want) {
        printf("brightness_adc_clamp_4v(%u) = %u, want %u\n", (unsigned)raw, got, want);
        failures++;
    }
}

int main(void)
{
    expect_clamp(0, 0);
    expect_clamp(818, 818);
    expect_clamp(819, 818);
    expect_clamp(1023, 818);

#if BRIGHT_ADC_INVERT
    expect_scale(0, BRIGHT_SCALE_MAX);
#else
    expect_scale(0, 0);
    expect_scale(40, (unsigned)((40u * BRIGHT_SCALE_MAX) / BRIGHT_ADC_FULL));
    expect_scale(818, BRIGHT_SCALE_MAX);
    expect_scale(1023, BRIGHT_SCALE_MAX);
    /* 409*254/818 = 127 */
    expect_scale(409, 127);
#endif

    if (failures) {
        printf("%d checks failed\n", failures);
        return 1;
    }
    printf("brightness rules ok (adc 0..%u, scale 0..%u linear, no floor)\n",
           (unsigned)BRIGHT_ADC_FULL,
           (unsigned)BRIGHT_SCALE_MAX);
    return 0;
}
