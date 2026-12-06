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
    expect_scale(0, 255);
#else
    expect_scale(0, 0);
    expect_scale(40, 0);
    /* clamp 후 FULL=1023 선형: 818 → 818*255/983 ≈ 212 (FLOOR=40) */
    expect_scale(818, (unsigned)((818u - 40u) * 255u / (1023u - 40u)));
    expect_scale(1023, (unsigned)((818u - 40u) * 255u / (1023u - 40u)));
#endif

    if (failures) {
        printf("%d checks failed\n", failures);
        return 1;
    }
    printf("brightness clamp/scale checks passed (clamp@%u)\n", (unsigned)BRIGHT_ADC_CLAMP_4V);
    return 0;
}
