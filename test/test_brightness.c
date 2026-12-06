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
    {
        unsigned span = (unsigned)(BRIGHT_ADC_FULL - BRIGHT_ADC_FLOOR);
        unsigned n818 = (unsigned)(BRIGHT_ADC_CLAMP_4V - BRIGHT_ADC_FLOOR);
#if BRIGHT_ADC_TAPER_A
        /* √(n*65025/span): 818 → ≈226 */
        unsigned want818 = 0;
        unsigned sq = (n818 * 65025u) / span;
        while ((want818 + 1u) * (want818 + 1u) <= sq) {
            want818++;
        }
        expect_scale(818, want818);
        expect_scale(1023, want818);
#else
        expect_scale(818, (n818 * 255u) / span);
        expect_scale(1023, (n818 * 255u) / span);
#endif
    }
#endif

    if (failures) {
        printf("%d checks failed\n", failures);
        return 1;
    }
    printf("brightness clamp/scale checks passed (clamp@%u taperA=%u)\n",
           (unsigned)BRIGHT_ADC_CLAMP_4V,
           (unsigned)BRIGHT_ADC_TAPER_A);
    return 0;
}
