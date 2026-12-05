#include <stdint.h>

#include "brightness.h"
#include "flame.h"
#include "rest.h"

#define CLK_CKDIVR  (*(volatile uint8_t *)0x50C6)
#define CLK_PCKENR1 (*(volatile uint8_t *)0x50C7)

#define PC_ODR (*(volatile uint8_t *)0x500A)
#define PC_DDR (*(volatile uint8_t *)0x500C)
#define PC_CR1 (*(volatile uint8_t *)0x500D)
#define PC_CR2 (*(volatile uint8_t *)0x500E)

#define PD_ODR (*(volatile uint8_t *)0x500F)
#define PD_IDR (*(volatile uint8_t *)0x5010)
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

#define PIN_TRIGGER  (1u << 3)
#define PIN_PWM      (1u << 4)
#define PIN_POT      (1u << 2) /* PD2, TSSOP20 핀 10: 휴식 시간 (디지털 샘플) */
#define PIN_BRIGHT   (1u << 4) /* PC4 / AIN2, TSSOP20 핀 14: LED 밝기 */

#define POT_SAMPLES       12u
#define POT_SAMPLES_MIN   2u
#define POT_SAMPLES_MAX   10u

#define BOOT_DELAY_MS 3000u
#define FLAME_ON_MS   10200u
#define FLAME_OFF_MS  16400u
#define HOLD_MS       22200u
/* 22.3s + 60s는 65535ms를 넘는다. 16비트로 자르면 한계가 22.2초보다 작아져 K1이 계속 눌린 채라 다음 재생이 없다. */
static uint32_t cycle_ms;
static uint32_t cycle_limit_ms;
static uint16_t rest_tune_bucket;
static uint16_t flame_bucket;
static uint16_t bright_tune_bucket;
static uint8_t flame_level;
static uint8_t bright_scale;

/* ST-Link RAM read: build 후 main.sym 의 _dbg_adc_avg / _dbg_rest_ms 주소 확인 */
volatile uint16_t dbg_adc_raw;
volatile uint16_t dbg_adc_avg;
volatile uint16_t dbg_adc_min;
volatile uint16_t dbg_adc_max;
volatile uint16_t dbg_adc_spread;
volatile uint16_t dbg_sample_seq;
volatile uint16_t dbg_rest_ms;
volatile uint32_t dbg_cycle_limit_ms;
volatile uint16_t dbg_bright_adc;
volatile uint16_t dbg_bright_spread;
volatile uint8_t dbg_bright_valid;
volatile uint8_t dbg_bright_scale;

static void clock_init(void)
{
    CLK_CKDIVR = 0x00;
    CLK_PCKENR1 |= (1u << 5) | (1u << 0);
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

static void delay_1ms(void);

static void gpio_init(void)
{
    trigger_release();

    PC_DDR &= (uint8_t)~PIN_BRIGHT;
    PC_CR1 &= (uint8_t)~PIN_BRIGHT;
    PC_CR2 &= (uint8_t)~PIN_BRIGHT;

    PD_DDR &= (uint8_t)~PIN_POT;
    PD_CR1 &= (uint8_t)~PIN_POT;
    PD_CR2 &= (uint8_t)~PIN_POT;

    PD_ODR &= (uint8_t)~PIN_PWM;
    PD_DDR |= PIN_PWM;
    PD_CR1 |= PIN_PWM;
    PD_CR2 |= PIN_PWM;
}

static uint16_t rest_ms_from_pot(void)
{
    uint8_t highs = 0u;
    uint8_t n;

    for (n = 0u; n < POT_SAMPLES; n++) {
        if ((PD_IDR & PIN_POT) != 0u) {
            highs++;
        }
        delay_1ms();
    }

    {
        uint16_t rest_ms;
        uint16_t lows = (uint16_t)(POT_SAMPLES - highs);

        dbg_adc_raw = highs;
        dbg_adc_min = lows;
        dbg_adc_max = highs;
        dbg_adc_spread = (uint16_t)(highs - lows);
        dbg_adc_avg = highs;
        dbg_sample_seq++;

        if (highs <= POT_SAMPLES_MIN) {
            rest_ms = REST_MS_MIN;
        } else if (highs >= POT_SAMPLES_MAX) {
            rest_ms = REST_MS_MAX;
        } else {
            uint32_t span = (uint32_t)(REST_MS_MAX - REST_MS_MIN);
            uint16_t step = (uint16_t)(highs - POT_SAMPLES_MIN);

            rest_ms = (uint16_t)(REST_MS_MIN + (uint32_t)step * span / 8u);
        }

        dbg_rest_ms = rest_ms;
        return rest_ms;
    }
}

static void update_rest_limit(void)
{
    uint16_t rest_ms = rest_ms_from_pot();

    cycle_limit_ms = (uint32_t)ACTION_MS + (uint32_t)rest_ms;
    dbg_cycle_limit_ms = cycle_limit_ms;
}

static void begin_cycle(void)
{
    rest_tune_bucket = 0xFFFFu;
}

static void tune_rest_from_pot(void)
{
    uint16_t bucket = (uint16_t)(cycle_ms / 1000u);

    if (bucket == rest_tune_bucket) {
        return;
    }
    rest_tune_bucket = bucket;
    update_rest_limit();
}

static void update_brightness_scale(void)
{
    uint16_t spread = 0u;
    uint8_t valid = 0u;
    uint16_t raw = brightness_adc_read_avg(&spread, &valid);
    uint8_t scale = brightness_scale_from_adc(raw);

    dbg_bright_adc = raw;
    dbg_bright_spread = spread;
    dbg_bright_valid = valid;
    dbg_bright_scale = scale;

    if (valid < BRIGHT_ADC_MIN_VALID) {
        return;
    }
    bright_scale = scale;
}

static void tune_brightness_from_adc(void)
{
    uint16_t bucket = (uint16_t)(cycle_ms / 50u);

    if (bucket == bright_tune_bucket) {
        return;
    }
    bright_tune_bucket = bucket;
    update_brightness_scale();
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
        duty = (uint8_t)((uint16_t)flame_level * (uint16_t)bright_scale / 255u);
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
    brightness_adc_init();
    pwm_init();
    delay_ms(BOOT_DELAY_MS);
    cycle_ms = 0;
    bright_scale = 0u;
    bright_tune_bucket = 0xFFFFu;
    update_brightness_scale();
    update_rest_limit();
    begin_cycle();
    apply_show();
    iwdg_init();

    for (;;) {
        delay_1ms();
        cycle_ms++;
        if (cycle_ms >= cycle_limit_ms) {
            while (cycle_ms >= cycle_limit_ms) {
                cycle_ms -= cycle_limit_ms;
            }
            begin_cycle();
        } else {
            tune_rest_from_pot();
        }
        apply_show();
        tune_brightness_from_adc();
        IWDG_KR = 0xAA;
    }
}
