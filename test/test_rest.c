#include <stdio.h>
#include <stdint.h>

#include "rest.h"

static int failures;

static void expect_ms(uint16_t raw, uint16_t want_ms)
{
    uint16_t got = rest_ms_from_adc_avg(raw);

    if (got != want_ms) {
        printf("raw=%u -> %u ms, want %u ms\n", (unsigned)raw, (unsigned)got, (unsigned)want_ms);
        failures++;
    }
}

int main(void)
{
    expect_ms(0, REST_MS_MIN);
    expect_ms(REST_ADC_FULL, REST_MS_MAX);
    expect_ms(1023, REST_MS_MAX); /* 클램프 전 raw여도 상한 */
    expect_ms(409, (uint16_t)(REST_MS_MIN + ((uint32_t)409u * 50000u) / REST_ADC_FULL));

    {
        uint16_t raw21 = (uint16_t)((uint32_t)2100u * 1023u / ADC_VREF_MV);
        uint16_t ms;

        if (raw21 > REST_ADC_FULL) {
            raw21 = REST_ADC_FULL;
        }
        ms = rest_ms_from_adc_avg(raw21);
        printf("2.1V -> raw=%u rest_ms=%u (in [%u,%u]?)\n",
               (unsigned)raw21, (unsigned)ms,
               (unsigned)REST_MS_MIN, (unsigned)REST_MS_MAX);
        if (ms < REST_MS_MIN || ms > REST_MS_MAX) {
            failures++;
        }
    }

    if (failures) {
        printf("%d checks failed\n", failures);
        return 1;
    }

    printf("rest mapping checks passed\n");
    return 0;
}
