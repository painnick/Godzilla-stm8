#include <stdio.h>
#include <stdint.h>

#include "rest.h"

static int failures;

static void expect_ms(uint16_t adc, uint16_t want_ms)
{
    uint16_t got = rest_ms_from_adc_avg(adc);

    if (got != want_ms) {
        printf("adc=%u -> %u ms, want %u ms\n", (unsigned)adc, (unsigned)got, (unsigned)want_ms);
        failures++;
    }
}

int main(void)
{
    expect_ms(0, 10000);
    expect_ms(1023, 60000);
    expect_ms(512, 35024);
    expect_ms(430, 31016);

    {
        unsigned v_mv = 2100u;
        uint16_t raw = (uint16_t)((uint32_t)v_mv * REST_ADC_MAX / ADC_VREF_MV);
        uint16_t ms = rest_ms_from_adc_avg(rest_adc_scaled(raw));

        printf("2.1V -> raw=%u rest_ms=%u\n", (unsigned)raw, (unsigned)ms);

        {
            uint16_t r08 = (uint16_t)((uint32_t)800u * REST_ADC_MAX / ADC_VREF_MV);
            uint16_t ms08 = rest_ms_from_adc_avg(r08);

            printf("0.8V -> raw=%u rest_ms=%u (K1 up ~%u ms to replay)\n",
                   (unsigned)r08,
                   (unsigned)ms08,
                   (unsigned)(ms08 + 100u));
        }
    }

    if (failures) {
        printf("%d checks failed\n", failures);
        return 1;
    }

    printf("rest mapping checks passed\n");
    return 0;
}