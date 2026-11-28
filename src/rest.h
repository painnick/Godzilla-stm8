#ifndef REST_H
#define REST_H

#include <stdint.h>

#define REST_ADC_MAX   1023u
#define REST_MS_MIN    10000u
#define REST_MS_MAX    60000u
#define ACTION_MS      22300u
#define POT_TOP_MV     5000u
#define ADC_VREF_MV    5000u

uint16_t rest_adc_scaled(uint16_t raw);
uint16_t rest_ms_from_adc_avg(uint16_t avg);

#endif