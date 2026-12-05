#include <stdio.h>
#include <stdint.h>

#include "flame.h"

static int failures;

static void expect_n(unsigned n, unsigned want)
{
    unsigned got = flame_duty((uint16_t)(n * 10u));
    if (got != want) {
        printf("flame_duty(n=%u) = %u, want %u\n", n, got, want);
        failures++;
    }
}

int main(void)
{
    expect_n(0, 189);
    expect_n(1, 221);
    expect_n(4, 225);
    expect_n(10, 255);
    expect_n(20, 148);
    expect_n(28, 82);
    expect_n(40, 193);
    expect_n(80, 183);
    expect_n(150, 96);
    expect_n(299, 147);

    if (flame_duty(10) != flame_duty(19)) {
        printf("same 10ms bucket changed duty\n");
        failures++;
    }

    if (failures) {
        printf("%d checks failed\n", failures);
        return 1;
    }
    printf("flame duty checks passed\n");
    return 0;
}