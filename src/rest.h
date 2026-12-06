#ifndef REST_H
#define REST_H

#include <stdint.h>

#define REST_ADC_MAX   1023u
#define REST_MS_MIN    10000u
#define REST_MS_MAX    60000u
#define ACTION_MS      22300u
/* 포텐 유효 상한 4V — 밝기 ADC와 동일 클램프(≈818 @ Vref 5V)를 풀스케일로 취급 */
#define POT_TOP_MV     4000u
#define ADC_VREF_MV    5000u

uint16_t rest_adc_scaled(uint16_t raw);
uint16_t rest_ms_from_adc_avg(uint16_t avg);

#endif