#include "brightness.h"

#define ADC_CSR  (*(volatile uint8_t *)0x5400)
#define ADC_CR1  (*(volatile uint8_t *)0x5401)
#define ADC_CR2  (*(volatile uint8_t *)0x5402)
#define ADC_DRH  (*(volatile uint8_t *)0x5404)
#define ADC_DRL  (*(volatile uint8_t *)0x5405)
#define ADC_TDRL (*(volatile uint8_t *)0x5407)

#define ADC_AVG_SAMPLES 6u

/* TSSOP20 pin 14 PC4 = AIN2 */
#define ADC_CH_PC4 2u

static void adc_spin_gap(void)
{
    uint8_t n = 20u;

    while (n != 0u) {
        n--;
    }
}

void brightness_adc_init(void)
{
    uint8_t n;

    ADC_TDRL = (uint8_t)(1u << ADC_CH_PC4);
    ADC_CR1 = 0x00u;
    ADC_CR2 = 0x08u;

    for (n = 0u; n < 4u; n++) {
        uint16_t spins = 20000u;
        uint8_t drl;
        uint8_t drh;

        (void)ADC_DRL;
        (void)ADC_DRH;
        ADC_CSR = (uint8_t)ADC_CH_PC4;
        ADC_CR1 |= 0x01u;
        while ((ADC_CSR & 0x80u) == 0u && spins != 0u) {
            spins--;
        }
        drl = ADC_DRL;
        drh = ADC_DRH;
        (void)drl;
        (void)drh;
        ADC_CSR &= (uint8_t)~0x80u;
    }
}

static uint8_t adc_read_raw(uint16_t *out)
{
    uint16_t spins = 40000u;

    (void)ADC_DRL;
    (void)ADC_DRH;

    ADC_CSR = (uint8_t)ADC_CH_PC4;
    ADC_CR1 |= 0x01u;

    while ((ADC_CSR & 0x80u) == 0u && spins != 0u) {
        spins--;
    }

    if (spins == 0u) {
        return 0u;
    }

    {
        uint8_t drl = ADC_DRL;
        uint8_t drh = ADC_DRH;

        ADC_CSR &= (uint8_t)~0x80u;
        *out = (uint16_t)((((uint16_t)(drh & 0x03u)) << 8) | drl);
        adc_spin_gap();
        return 1u;
    }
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

        if (adc_read_raw(&sample) == 0u) {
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
        if (valid == 0u) {
            *spread_out = 0u;
        } else {
            *spread_out = (uint16_t)(maxv - minv);
        }
    }
    if (valid_out != 0) {
        *valid_out = valid;
    }

    if (valid == 0u) {
        return 0u;
    }
    return (uint16_t)(sum / (uint32_t)valid);
}

uint8_t brightness_scale_from_adc(uint16_t raw)
{
    uint32_t t;
    uint32_t t2;
    uint32_t t3;
    uint32_t t4;

    if (raw >= BRIGHT_ADC_FULL) {
        return 255u;
    }

    t = ((uint32_t)raw * 255u) / (uint32_t)BRIGHT_ADC_FULL;
    t2 = (t * t) / 255u;
    t3 = (t2 * t) / 255u;
    t4 = (t3 * t) / 255u;
    return (uint8_t)((t4 * t) / 255u);
}