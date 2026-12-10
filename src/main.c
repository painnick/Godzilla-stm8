#include <stdint.h>

#include "brightness.h"
#include "flame.h"
#include "rest.h"

#define CLK_CKDIVR  (*(volatile uint8_t *)0x50C6)
#define CLK_PCKENR1 (*(volatile uint8_t *)0x50C7)
/* STM8S103: PCKENR2 is 0x50CA (0x50C8 is CLK_CSSR — do not use) */
#define CLK_PCKENR2 (*(volatile uint8_t *)0x50CA)

#define PC_ODR (*(volatile uint8_t *)0x500A)
#define PC_IDR (*(volatile uint8_t *)0x500B)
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

/* TIM4 @ 0x5340: CR1,IER,SR,EGR,CNTR,PSCR,ARR (RM0016) */
#define TIM4_CR1  (*(volatile uint8_t *)0x5340)
#define TIM4_IER  (*(volatile uint8_t *)0x5341)
#define TIM4_SR   (*(volatile uint8_t *)0x5342)
#define TIM4_EGR  (*(volatile uint8_t *)0x5343)
#define TIM4_CNTR (*(volatile uint8_t *)0x5344)
#define TIM4_PSCR (*(volatile uint8_t *)0x5345)
#define TIM4_ARR  (*(volatile uint8_t *)0x5346)

#define IWDG_KR (*(volatile uint8_t *)0x50E0)
#define IWDG_PR (*(volatile uint8_t *)0x50E1)
#define IWDG_RLR (*(volatile uint8_t *)0x50E2)
#define IWDG_SR (*(volatile uint8_t *)0x50E3)

#define PIN_TRIGGER  (1u << 3) /* PC3, TSSOP20 핀 13: K1 트리거 */
#define PIN_PWM      (1u << 4)
#define PIN_POT      (1u << 2) /* PD2 / AIN3, TSSOP20 핀 19: 휴식 ADC */
#define PIN_BRIGHT   (1u << 4) /* PC4 / AIN2, TSSOP20 핀 14: 밝기 ADC */

#define REST_ADC_SAMPLES  8u

#define BOOT_DELAY_MS 3000u
#define REST_TUNE_MS  500u /* 쉬는 동안 PD2 재읽기 주기 */
/*
 * busy-wait+ADC 드리프트로 FLAME_*만 밀면 늦게↔빠르게가 반복됨(failures #1,#2).
 * LED: 10.9~17.7에서 OFF −1초 → 10.9~16.7. K1/사운드는 0~22.2 유지.
 */
#define FLAME_ON_MS   10900u
#define FLAME_OFF_MS  16700u
#define HOLD_MS       22200u

/* ARR=255 → 주기 256. 듀티/256 × 5V가 피크; 최대를 4V에 맞춤 → 255×4/5 */
#define PWM_DUTY_MAX  ((uint8_t)((255u * 4u) / 5u))
/* 22.3s + 60s는 65535ms를 넘는다. 16비트로 자르면 한계가 22.2초보다 작아져 K1이 계속 눌린 채라 다음 재생이 없다. */
static uint32_t cycle_ms;
static uint32_t cycle_limit_ms;
static uint8_t rest_latched; /* 이번 사이클 쉼 구간에 들어 PD2를 읽기 시작함 */
static uint16_t rest_tune_bucket;
static uint16_t flame_bucket;
static uint16_t bright_tune_bucket;
static uint8_t flame_level;
static uint8_t bright_scale;
static uint16_t bright_raw_smooth;
static uint8_t bright_ema_seeded;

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
volatile uint8_t dbg_bright_fail;
volatile uint8_t dbg_bright_scale;
volatile uint8_t dbg_bright_ch;
extern volatile uint8_t dbg_adc_drh;
extern volatile uint8_t dbg_adc_drl;
static uint16_t bright_raw_live;

static void clock_init(void)
{
    CLK_CKDIVR = 0x00;
    /* TIM2=bit5 (PWM). TIM4는 쇼 시계에서 제외(failures: UIF/IRQ로 LED 창 소실) */
    CLK_PCKENR1 |= (1u << 5) | (1u << 0);
    CLK_PCKENR2 |= (1u << 3); /* ADC1 */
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

    /* PC3: K1 오픈드레인. 풀업 금지 */
    PC_DDR &= (uint8_t)~PIN_TRIGGER;
    PC_CR1 &= (uint8_t)~PIN_TRIGGER;
    PC_CR2 &= (uint8_t)~PIN_TRIGGER;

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

static void pwm_set_duty(uint8_t duty)
{
    TIM2_CCR1H = 0;
    TIM2_CCR1L = duty;
}

/* PD2/AIN3: 밝기와 동일 ADC + 4V 클램프 → 항상 10~60초 */
static uint16_t rest_ms_from_pot(void)
{
    uint32_t sum = 0u;
    uint16_t minv = 0xFFFFu;
    uint16_t maxv = 0u;
    uint8_t ok_n = 0u;
    uint8_t n;
    uint16_t raw;
    uint16_t rest_ms;

    for (n = 0u; n < REST_ADC_SAMPLES; n++) {
        uint8_t ok = 0u;
        uint16_t sample = brightness_adc_read_channel(BRIGHT_ADC_CH_PD2, &ok);

        if (ok == 0u) {
            continue;
        }
        ok_n++;
        sum += sample;
        if (sample < minv) {
            minv = sample;
        }
        if (sample > maxv) {
            maxv = sample;
        }
    }

    if (ok_n == 0u) {
        raw = 0u;
        minv = 0u;
        maxv = 0u;
    } else {
        raw = (uint16_t)(sum / (uint32_t)ok_n);
    }

    dbg_adc_raw = raw;
    raw = brightness_adc_clamp_4v(raw);
    dbg_adc_avg = raw;
    dbg_adc_min = (ok_n == 0u) ? 0u : brightness_adc_clamp_4v(minv);
    dbg_adc_max = (ok_n == 0u) ? 0u : brightness_adc_clamp_4v(maxv);
    dbg_adc_spread = (uint16_t)(dbg_adc_max - dbg_adc_min);
    dbg_sample_seq++;

    rest_ms = rest_ms_from_adc_avg(raw);
    if (rest_ms < REST_MS_MIN) {
        rest_ms = REST_MS_MIN;
    }
    if (rest_ms > REST_MS_MAX) {
        rest_ms = REST_MS_MAX;
    }
    dbg_rest_ms = rest_ms;
    return rest_ms;
}

static void update_rest_limit(void)
{
    uint16_t rest_ms = rest_ms_from_pot();

    cycle_limit_ms = (uint32_t)ACTION_MS + (uint32_t)rest_ms;
    dbg_cycle_limit_ms = cycle_limit_ms;
}

/* 쉼 구간: 진입 시 1회 + 이후 0.5초마다. 한도가 cycle_ms 이하면 곧 랩 */
static void tune_rest_from_pot(void)
{
    uint16_t bucket;

    if (cycle_ms < (uint32_t)ACTION_MS) {
        return;
    }

    bucket = (uint16_t)(cycle_ms / (uint32_t)REST_TUNE_MS);
    if ((rest_latched != 0u) && (bucket == rest_tune_bucket)) {
        return;
    }
    rest_tune_bucket = bucket;
    rest_latched = 1u;
    update_rest_limit();
}

static void begin_cycle(void)
{
    rest_latched = 0u;
    rest_tune_bucket = 0xFFFFu;
    flame_bucket = 0xFFFFu;
    /* 랩 전까지 상한 자리 표시; 실제 쉼은 ACTION_MS 이후 PD2로 확정 */
    cycle_limit_ms = (uint32_t)ACTION_MS + (uint32_t)REST_MS_MAX;
    dbg_cycle_limit_ms = cycle_limit_ms;
    /* JQ6500: HIGH→LOW 엣지로 재생. 사이클마다 확실히 뗄 엣지를 만든다 */
    trigger_release();
    delay_1ms();
    delay_1ms();
}

/*
 * 밝기 = PC4/AIN2.
 * 노이즈는 ADC 8샘플 평균으로만 잡고, scale는 즉시 반영.
 * (예전 raw+scale 이중 EMA 15:1 @50ms 는 포텐 추종이 초 단위로 늦었음)
 */
static void update_brightness_scale(void)
{
    uint16_t spread = 0u;
    uint8_t valid = 0u;
    uint16_t raw = brightness_adc_read_avg(&spread, &valid);
    uint8_t scale;

    dbg_bright_ch = BRIGHT_ADC_CH;
    dbg_bright_valid = valid;
    dbg_bright_spread = spread;
    dbg_sample_seq++;
    (void)dbg_bright_fail;
    (void)bright_ema_seeded;

    if (valid < BRIGHT_ADC_MIN_VALID) {
        return;
    }

    raw = brightness_adc_clamp_4v(raw);
    bright_raw_smooth = raw;
    bright_raw_live = raw;
    bright_ema_seeded = 1u;
    dbg_bright_adc = raw;

    scale = brightness_scale_from_adc(raw);
    dbg_bright_scale = scale;
    bright_scale = scale;
}

static void tune_brightness_from_adc(void)
{
    uint16_t period = BRIGHT_TUNE_MS;
    uint16_t bucket = (uint16_t)(cycle_ms / period);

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

/* busy-wait 1ms — 부트·K1 엣지용. 쇼 시계는 TIM4만 사용 */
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
        uint16_t scaled;

        if (bucket != flame_bucket) {
            flame_level = flame_duty(flame_ms);
            flame_bucket = bucket;
        }
        /* 떨림(flame) × 포텐 밝기, 그다음 4V 피크(PWM_DUTY_MAX) */
        scaled = (uint16_t)((uint16_t)flame_level * (uint16_t)bright_scale / 255u);
        duty = (uint8_t)((scaled * (uint16_t)PWM_DUTY_MAX) / 255u);
        if (duty > PWM_DUTY_MAX) {
            duty = PWM_DUTY_MAX;
        }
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
    /* 부트 = busy-wait (failures: TIM4에 묶으면 무음) */
    delay_ms(BOOT_DELAY_MS);

    cycle_ms = 0;
    flame_bucket = 0xFFFFu;
    flame_level = 0u;
    bright_scale = 0u;
    bright_raw_smooth = 0u;
    bright_ema_seeded = 0u;
    bright_tune_bucket = 0xFFFFu;
    dbg_bright_ch = BRIGHT_ADC_CH;
    /*
     * failures: K1은 타이머/ADC보다 먼저.
     * 쇼 시계는 delay_1ms만 사용 — TIM4 IRQ/폴링은 UIF 이상 시 cycle이
     * 255ms씩 뛰어 불꽃 창이 안 보여 LED가 “안 켜지는” 것처럼 보였음.
     */
    iwdg_init();

    begin_cycle();
    apply_show();

    update_brightness_scale();

    for (;;) {
        delay_1ms();
        cycle_ms++;
        dbg_sample_seq++;

        /* 쉼 중 한도를 먼저 갱신 → 줄여서 이미 지났으면 아래에서 바로 시작 */
        tune_rest_from_pot();

        if (cycle_ms >= cycle_limit_ms) {
            while (cycle_ms >= cycle_limit_ms) {
                cycle_ms -= cycle_limit_ms;
            }
            begin_cycle();
        }
        apply_show();
        tune_brightness_from_adc();
        IWDG_KR = 0xAA;
    }
}
