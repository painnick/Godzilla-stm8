#ifndef BRIGHTNESS_H
#define BRIGHTNESS_H

#include <stdint.h>

#define BRIGHT_ADC_MAX   1023u
/* 실측 풀스케일이 ~950 전후면 그 이상을 최대 밝기로 본다 */
#define BRIGHT_ADC_FULL      950u
#define BRIGHT_ADC_MIN_VALID 3u

void brightness_adc_init(void);
uint16_t brightness_adc_read_avg(uint16_t *spread_out, uint8_t *valid_out);
uint8_t brightness_scale_from_adc(uint16_t raw);

#endif