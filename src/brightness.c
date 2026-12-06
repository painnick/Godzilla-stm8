#include "brightness.h"

#define ADC_CSR  (*(volatile uint8_t *)0x5400)
#define ADC_CR1  (*(volatile uint8_t *)0x5401)
#define ADC_CR2  (*(volatile uint8_t *)0x5402)
#define ADC_CR3  (*(volatile uint8_t *)0x5403)
#define ADC_DRH  (*(volatile uint8_t *)0x5404)
#define ADC_DRL  (*(volatile uint8_t *)0x5405)
#define ADC_TDRH (*(volatile uint8_t *)0x5406)
#define ADC_TDRL (*(volatile uint8_t *)0x5407)

#define CLK_PCKENR1 (*(volatile uint8_t *)0x50C7)
#define CLK_PCKENR2 (*(volatile uint8_t *)0x50CA)

#define ADC_CSR_EOC  0x80u
#define ADC_AVG_SAMPLES 8u
#define ADC_WARMUP_DISCARD 8u

/* SPSEL=111 → /18, single conversion (CONT=0) */
#define ADC_CR1_POWER (BRIGHT_ADC_CR1_SPSEL | 0x01u)

extern volatile uint8_t dbg_bright_fail;
volatile uint8_t dbg_adc_drh;
volatile uint8_t dbg_adc_drl;

static void adc_spin_gap(void)
{
    volatile uint16_t n = 200u;

    while (n != 0u) {
        n--;
    }
}

static void adc_adon_settle(void)
{
    volatile uint16_t spins = 12000u;

    while (spins != 0u) {
        spins--;
    }
}

static uint16_t adc_convert_channel(uint8_t ch, uint8_t *ok_out)
{
    volatile uint16_t spins = 50000u;
    uint8_t drl;
    uint8_t drh;
    uint8_t ok = 0u;

    /* 이전 EOC 클리어 */
    if ((ADC_CSR & ADC_CSR_EOC) != 0u) {
        (void)ADC_DRL;
        (void)ADC_DRH;
    }

    ADC_CSR = (uint8_t)(ch & 0x0Fu);
    adc_spin_gap();
    ADC_CR1 |= 0x01u; /* 이미 ADON이면 변환 시작 */

    while (spins != 0u) {
        if ((ADC_CSR & ADC_CSR_EOC) != 0u) {
            ok = 1u;
            break;
        }
        spins--;
    }

    drl = ADC_DRL;
    drh = ADC_DRH;
    dbg_adc_drl = drl;
    dbg_adc_drh = drh;

    if (ok == 0u) {
        dbg_bright_fail++;
    }
    if (ok_out != 0) {
        *ok_out = ok;
    }

    adc_spin_gap();

#if BRIGHT_ADC_LEFT_ALIGN
    /* left: 10비트는 DRH:DRL의 상위 — (DRH<<2)|(DRL>>6) */
    return (uint16_t)((((uint16_t)drh) << 2) | ((uint16_t)drl >> 6));
#else
    /* right: (DRH[1:0]<<8)|DRL */
    return (uint16_t)((((uint16_t)(drh & 0x03u)) << 8) | (uint16_t)drl);
#endif
}

void brightness_adc_init(void)
{
    uint8_t n;
    uint8_t ok;

    CLK_PCKENR1 |= (1u << 5);
    CLK_PCKENR2 |= (1u << 3);

    ADC_CR1 = 0x00u;
#if BRIGHT_ADC_LEFT_ALIGN
    ADC_CR2 = 0x00u;
#else
    ADC_CR2 = 0x08u;
#endif
    ADC_CR3 = 0x00u;
    ADC_TDRL = (uint8_t)((1u << 2) | (1u << 3));
    ADC_TDRH = 0x00u;

    ADC_CSR = BRIGHT_ADC_CH;
    ADC_CR1 = ADC_CR1_POWER;
    adc_adon_settle();

    for (n = 0u; n < ADC_WARMUP_DISCARD; n++) {
        (void)adc_convert_channel(BRIGHT_ADC_CH, &ok);
    }
}

uint16_t brightness_adc_read_once(uint8_t *ok_out)
{
    return adc_convert_channel(BRIGHT_ADC_CH, ok_out);
}

uint16_t brightness_adc_read_channel(uint8_t ch, uint8_t *ok_out)
{
    return adc_convert_channel(ch, ok_out);
}

uint16_t brightness_adc_read_avg(uint16_t *spread_out, uint8_t *valid_out)
{
    uint32_t sum = 0u;
    uint16_t minv = BRIGHT_ADC_MAX;
    uint16_t maxv = 0u;
    uint8_t valid = 0u;
    uint8_t n;

    for (n = 0u; n < ADC_AVG_SAMPLES; n++) {
        uint16_t sample;
        uint8_t ok = 0u;

        sample = adc_convert_channel(BRIGHT_ADC_CH, &ok);
        if (ok == 0u) {
            continue;
        }

        valid++;
        sum += sample;
        if (sample < minv) {
            minv = sample;
        }
        if (sample > maxv) {
            maxv = sample;
        }
    }

    if (spread_out != 0) {
        *spread_out = (valid == 0u) ? 0u : (uint16_t)(maxv - minv);
    }
    if (valid_out != 0) {
        *valid_out = valid;
    }
    if (valid == 0u) {
        return 0u;
    }
    return (uint16_t)(sum / (uint32_t)valid);
}

uint16_t brightness_adc_clamp_4v(uint16_t raw)
{
    if (raw > BRIGHT_ADC_CLAMP_4V) {
        return BRIGHT_ADC_CLAMP_4V;
    }
    return raw;
}

/* floor(sqrt(x)), x ≤ 65025 → 결과 ≤ 255 */
static uint8_t bright_isqrt_u32(uint32_t x)
{
    uint32_t op = x;
    uint32_t res = 0u;
    uint32_t one = 1uL << 14;

    while (one > op) {
        one >>= 2;
    }
    while (one != 0u) {
        if (op >= res + one) {
            op -= res + one;
            res = (res >> 1) + one;
        } else {
            res >>= 1;
        }
        one >>= 2;
    }
    if (res > 255u) {
        return 255u;
    }
    return (uint8_t)res;
}

uint8_t brightness_scale_from_adc(uint16_t raw)
{
    uint16_t level = brightness_adc_clamp_4v(raw);

#if BRIGHT_ADC_INVERT
    if (level >= BRIGHT_ADC_FULL) {
        level = 0u;
    } else {
        level = (uint16_t)(BRIGHT_ADC_FULL - level);
    }
#endif

    if (level <= BRIGHT_ADC_FLOOR) {
        return 0u;
    }
    if (level >= BRIGHT_ADC_FULL) {
        return 255u;
    }
    {
        uint32_t span = (uint32_t)(BRIGHT_ADC_FULL - BRIGHT_ADC_FLOOR);
        uint32_t n = (uint32_t)(level - BRIGHT_ADC_FLOOR);

#if BRIGHT_ADC_TAPER_A
        /* A커브 포텐: 저전압 구간에 회전이 몰림 → √로 펼쳐 체감 선형에 가깝게 */
        return bright_isqrt_u32((n * 65025u) / span);
#else
        return (uint8_t)((n * 255u) / span);
#endif
    }
}
