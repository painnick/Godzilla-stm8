#include "rest.h"

uint16_t rest_adc_scaled(uint16_t raw)
{
    uint32_t pot_full = (uint32_t)POT_TOP_MV * (uint32_t)REST_ADC_MAX / (uint32_t)ADC_VREF_MV;

    if (pot_full == 0u) {
        return raw;
    }
    if (raw >= (uint16_t)pot_full) {
        return REST_ADC_MAX;
    }

    return (uint16_t)(((uint32_t)raw * (uint32_t)REST_ADC_MAX) / pot_full);
}

uint16_t rest_ms_from_adc_avg(uint16_t avg)
{
    uint32_t span = (uint32_t)(REST_MS_MAX - REST_MS_MIN);

    if (avg > REST_ADC_MAX) {
        avg = REST_ADC_MAX;
    }

    return (uint16_t)(REST_MS_MIN + ((uint32_t)avg * span) / REST_ADC_MAX);
}