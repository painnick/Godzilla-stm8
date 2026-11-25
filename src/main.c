#include <stdint.h>

#include "flame.h"

#define CLK_CKDIVR (*(volatile uint8_t *)0x50C6)

#define PC_ODR (*(volatile uint8_t *)0x500A)
#define PC_DDR (*(volatile uint8_t *)0x500C)
#define PC_CR1 (*(volatile uint8_t *)0x500D)

#define PD_ODR (*(volatile uint8_t *)0x500F)
#define PD_DDR (*(volatile uint8_t *)0x5011)
#define PD_CR1 (*(volatile uint8_t *)0x5012)

#define TIM2_CR1   (*(volatile uint8_t *)0x5300)
#define TIM2_CCMR1 (*(volatile uint8_t *)0x5305)
#define TIM2_CCER1 (*(volatile uint8_t *)0x5308)
#define TIM2_PSCR  (*(volatile uint8_t *)0x530C)
#define TIM2_ARRH  (*(volatile uint8_t *)0x530D)
#define TIM2_ARRL  (*(volatile uint8_t *)0x530E)
#define TIM2_CCR1H (*(volatile uint8_t *)0x530F)
#define TIM2_CCR1L (*(volatile uint8_t *)0x5310)

#define TIM4_CR1  (*(volatile uint8_t *)0x5340)
#define TIM4_IER  (*(volatile uint8_t *)0x5341)
#define TIM4_SR   (*(volatile uint8_t *)0x5342)
#define TIM4_PSCR (*(volatile uint8_t *)0x5345)
#define TIM4_ARR  (*(volatile uint8_t *)0x5346)

#define IWDG_KR (*(volatile uint8_t *)0x50E0)
#define IWDG_PR (*(volatile uint8_t *)0x50E1)
#define IWDG_RLR (*(volatile uint8_t *)0x50E2)
#define IWDG_SR (*(volatile uint8_t *)0x50E3)

#define PIN_TRIGGER (1u << 3)
#define PIN_PWM     (1u << 4)

#define PULSE_MS    100u
#define FLAME_ON_MS 12180u
#define FLAME_OFF_MS 15180u
#define CYCLE_MS    22300u

/* STM8S103 TIM4 overflow is IRQ 23. */
#define TIM4_IRQ 23

static volatile uint8_t ticks_pending;
static uint16_t cycle_ms;

static void clock_init(void)
{
    CLK_CKDIVR = 0x00;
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
    TIM2_CR1 = 0x81;
}

static void tick_init(void)
{
    TIM4_PSCR = 7;
    TIM4_ARR = 124;
    TIM4_SR = 0x00;
    TIM4_IER = 0x01;
    TIM4_CR1 = 0x01;
}

static void iwdg_init(void)
{
    IWDG_KR = 0xCC;
    IWDG_KR = 0x55;
    IWDG_PR = 6;
    IWDG_RLR = 250;
    while (IWDG_SR & 0x03u) {
        IWDG_KR = 0xAA;
    }
    IWDG_KR = 0xAA;
}

static void apply_show(void)
{
    uint8_t duty = 0;

    if (cycle_ms < PULSE_MS) {
        trigger_press();
    } else {
        trigger_release();
    }

    if (cycle_ms >= FLAME_ON_MS && cycle_ms < FLAME_OFF_MS) {
        duty = flame_duty((uint16_t)(cycle_ms - FLAME_ON_MS));
    }

    TIM2_CCR1H = 0;
    TIM2_CCR1L = duty;
}

void tim4_isr(void) __interrupt(TIM4_IRQ)
{
    TIM4_SR &= (uint8_t)~0x01u;
    if (ticks_pending != 255u) {
        ticks_pending++;
    }
}

void main(void)
{
    clock_init();
    gpio_init();
    pwm_init();
    tick_init();
    iwdg_init();
    __asm__("rim");

    apply_show();

    for (;;) {
        uint8_t ticks;

        __asm__("sim");
        ticks = ticks_pending;
        ticks_pending = 0;
        __asm__("rim");

        if (ticks != 0u) {
            cycle_ms = (uint16_t)(cycle_ms + ticks);
            if (cycle_ms >= CYCLE_MS) {
                cycle_ms = (uint16_t)(cycle_ms - CYCLE_MS);
            }
            apply_show();
        }

        IWDG_KR = 0xAA;
    }
}
