#include <stdint.h>

#include "flame.h"

#define CLK_CKDIVR  (*(volatile uint8_t *)0x50C6)
#define CLK_PCKENR1 (*(volatile uint8_t *)0x50C7)

#define PC_ODR (*(volatile uint8_t *)0x500A)
#define PC_DDR (*(volatile uint8_t *)0x500C)
#define PC_CR1 (*(volatile uint8_t *)0x500D)

#define PD_ODR (*(volatile uint8_t *)0x500F)
#define PD_DDR (*(volatile uint8_t *)0x5011)
#define PD_CR1 (*(volatile uint8_t *)0x5012)
#define PD_CR2 (*(volatile uint8_t *)0x5013)

/* STM8S103 TIM2 leaves 0x5301 and 0x5302 reserved, so every register after CR1 sits two bytes above the compact map. */
#define TIM2_CR1   (*(volatile uint8_t *)0x5300)
#define TIM2_EGR   (*(volatile uint8_t *)0x5306)
#define TIM2_CCMR1 (*(volatile uint8_t *)0x5307)
#define TIM2_CCER1 (*(volatile uint8_t *)0x530A)
#define TIM2_PSCR  (*(volatile uint8_t *)0x530E)
#define TIM2_ARRH  (*(volatile uint8_t *)0x530F)
#define TIM2_ARRL  (*(volatile uint8_t *)0x5310)
#define TIM2_CCR1H (*(volatile uint8_t *)0x5311)
#define TIM2_CCR1L (*(volatile uint8_t *)0x5312)

#define IWDG_KR (*(volatile uint8_t *)0x50E0)
#define IWDG_PR (*(volatile uint8_t *)0x50E1)
#define IWDG_RLR (*(volatile uint8_t *)0x50E2)
#define IWDG_SR (*(volatile uint8_t *)0x50E3)

#define PIN_TRIGGER (1u << 3)
#define PIN_PWM     (1u << 4)

#define BOOT_DELAY_MS 3000u
#define FLAME_ON_MS   12000u
#define FLAME_OFF_MS  19000u
#define HOLD_MS       22200u
#define REST_MS       10000u
#define CYCLE_MS      (22300u + REST_MS)

static uint16_t cycle_ms;
static uint16_t flame_bucket;
static uint8_t flame_level;

static void clock_init(void)
{
    CLK_CKDIVR = 0x00;
    CLK_PCKENR1 |= (1u << 5);
}

static void trigger_press(void)
{
    PC_ODR &= (uint8_t)~PIN_TRIGGER;
    PC_CR1 |= PIN_TRIGGER;
    PC_DDR |= PIN_TRIGGER;
}

static void trigger_release(void)
{
    PC_DDR &= (uint8_t)~PIN_TRIGGER;
    PC_CR1 &= (uint8_t)~PIN_TRIGGER;
}

static void gpio_init(void)
{
    trigger_release();

    PD_ODR &= (uint8_t)~PIN_PWM;
    PD_DDR |= PIN_PWM;
    PD_CR1 |= PIN_PWM;
    PD_CR2 |= PIN_PWM;
}

static void pwm_init(void)
{
    TIM2_PSCR = 6;
    TIM2_ARRH = 0;
    TIM2_ARRL = 255;
    TIM2_CCR1H = 0;
    TIM2_CCR1L = 0;
    TIM2_CCMR1 = 0x68;
    TIM2_CCER1 = 0x01;
    TIM2_EGR = 0x01;
    TIM2_CR1 = 0x81;
}

/* decw + taken jrne is 3 cycles. 5333 * 3 / 16 MHz = 1.000 ms. */
static void delay_1ms(void)
{
    __asm
        ldw x, #5333
    0001$:
        decw x
        jrne 0001$
    __endasm;
}

static void delay_ms(uint16_t ms)
{
    while (ms != 0u) {
        delay_1ms();
        ms--;
    }
}

static void iwdg_init(void)
{
    uint16_t spins = 1000;

    IWDG_KR = 0xCC;
    IWDG_KR = 0x55;
    IWDG_PR = 6;
    IWDG_KR = 0x55;
    IWDG_RLR = 250;
    while ((IWDG_SR & 0x03u) != 0u && spins != 0u) {
        spins--;
    }
    IWDG_KR = 0xAA;
}

static void apply_show(void)
{
    uint8_t duty = 0;

    if (cycle_ms < HOLD_MS) {
        trigger_press();
    } else {
        trigger_release();
    }

    if (cycle_ms >= FLAME_ON_MS && cycle_ms < FLAME_OFF_MS) {
        uint16_t flame_ms = (uint16_t)(cycle_ms - FLAME_ON_MS);
        uint16_t bucket = (uint16_t)(flame_ms / 10u);

        if (bucket != flame_bucket) {
            flame_level = flame_duty(flame_ms);
            flame_bucket = bucket;
        }
        duty = flame_level;
    } else {
        flame_bucket = 0xFFFFu;
    }

    TIM2_CCR1H = 0;
    TIM2_CCR1L = duty;
}

void main(void)
{
    clock_init();
    gpio_init();
    pwm_init();
    delay_ms(BOOT_DELAY_MS);
    cycle_ms = 0;
    apply_show();
    iwdg_init();

    for (;;) {
        delay_1ms();
        cycle_ms++;
        if (cycle_ms >= CYCLE_MS) {
            cycle_ms = (uint16_t)(cycle_ms - CYCLE_MS);
        }
        apply_show();
        IWDG_KR = 0xAA;
    }
}
