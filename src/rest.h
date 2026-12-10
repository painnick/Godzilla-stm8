#ifndef REST_H
#define REST_H

#include <stdint.h>

/* 밝기 ADC와 동일: Vref 5V 기준 4V ≈ 818 → 풀스케일 */
#define REST_ADC_FULL  818u
#define REST_MS_MIN    10000u
#define REST_MS_MAX    60000u
/* K1 해제(HOLD_MS)와 같아야 쉼 = cycle_limit - 액션이 포텐 값과 일치 */
#define ACTION_MS      22200u
#define POT_TOP_MV     4000u
#define ADC_VREF_MV    5000u

/* raw는 4V 클램프된 ADC(0~REST_ADC_FULL). 반환은 항상 REST_MS_MIN~MAX */
uint16_t rest_ms_from_adc_avg(uint16_t raw);

#endif
