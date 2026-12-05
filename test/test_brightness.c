#include <stdio.h>
#include <stdint.h>

#include "brightness.h"

static int failures;

static void expect_scale(uint16_t raw, unsigned want)
{
    unsigned got = brightness_scale_from_adc(raw);

    if (got != want) {
        printf("brightness_scale_from_adc(%u) = %u, want %u\n", (unsigned)raw, got, want);
        failures++;
    }
}

int main(void)
{
    expect_scale(0, 0);
    expect_scale(950, 255);
    expect_scale(1023, 255);
    expect_scale(512, 10);
    expect_scale(700, 53);
    expect_scale(850, 143);

    if (failures) {
        printf("%d checks failed\n", failures);
        return 1;
    }
    printf("brightness scale checks passed\n");
    return 0;
}