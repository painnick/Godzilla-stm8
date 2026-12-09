#include "rest.h"

uint16_t rest_ms_from_adc_avg(uint16_t raw)
{
    uint32_t span = (uint32_t)(REST_MS_MAX - REST_MS_MIN);
    uint16_t ms;

    if (raw >= REST_ADC_FULL) {
        return REST_MS_MAX;
    }

    ms = (uint16_t)(REST_MS_MIN + ((uint32_t)raw * span) / (uint32_t)REST_ADC_FULL);

    if (ms < REST_MS_MIN) {
        return REST_MS_MIN;
    }
    if (ms > REST_MS_MAX) {
        return REST_MS_MAX;
    }
    return ms;
}
