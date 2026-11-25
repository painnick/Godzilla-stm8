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
    expect_n(0, 150);
    expect_n(1, 173);
    expect_n(4, 179);
    expect_n(10, 243);
    expect_n(20, 119);
    expect_n(28, 60);
    expect_n(40, 151);
    expect_n(80, 143);
    expect_n(150, 81);
    expect_n(299, 120);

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
