#ifndef BRIGHTNESS_H
#define BRIGHTNESS_H

#include <stdint.h>

#define BRIGHT_ADC_MAX        1023u
/* 선형 스케일 분모: 풀스케일(5V). 4V 이상은 아래 CLAMP로 raw만 고정 */
#define BRIGHT_ADC_FULL       1023u
/* 4V @ Vref 5V → 1023×4/5. 이보다 큰 ADC raw는 이 값으로 고정 */
#define BRIGHT_ADC_CLAMP_4V   818u
/* 포텐 최소(GND 쪽) 노이즈·오프셋 — 이하면 밝기 0으로 취급 */
#define BRIGHT_ADC_FLOOR      40u
#define BRIGHT_ADC_MIN_VALID  1u
#define BRIGHT_TUNE_MS        50u
/*
 * 1: ADC 높음 → 어두움 (와이퍼가 5V 쪽으로 돌아간 ‘최소’ 눈금인 보드)
 * 0: ADC 높음 → 밝음 (GND=꺼짐, 5V=최대 — 일반적인 분압)
 */
/* PC4 실측 2.3V인데 1023이 나오던 동안 반전은 오진. 정상 분압이면 0 */
#ifndef BRIGHT_ADC_INVERT
#define BRIGHT_ADC_INVERT     0u
#endif
/*
 * 1: A커브 포텐용 — 선형 스케일을 제곱해 저구간을 압축(고구간이 더 민감)
 * 0: 선형 (B커브용)
 */
#ifndef BRIGHT_ADC_TAPER_A
#define BRIGHT_ADC_TAPER_A    1u
#endif

/* TSSOP20: 밝기 포텐 = PC4 = AIN2 = ch2 (핀 14). PD2=AIN3=ch3는 휴식용 */
#define BRIGHT_ADC_CH_PC4  2u
#define BRIGHT_ADC_CH_PD2  3u

#ifndef BRIGHT_ADC_CH
#define BRIGHT_ADC_CH  BRIGHT_ADC_CH_PC4
#endif

/* SPSEL=111 → fMASTER/18 (16 MHz → ~0.89 MHz) + ADON */
#define BRIGHT_ADC_CR1_SPSEL  0x70u
#define BRIGHT_ADC_CR1_ON     (BRIGHT_ADC_CR1_SPSEL | 0x01u)
/* 1: CR2 ALIGN=0 + left 해석. 0: 우측 정렬 (기본) */
/* 실측: ALIGN=1+right해석이 미터와 안 맞음 → left(CR2=0) 시도 */
#ifndef BRIGHT_ADC_LEFT_ALIGN
#define BRIGHT_ADC_LEFT_ALIGN 1u
#endif

void brightness_adc_init(void);
uint16_t brightness_adc_read_once(uint8_t *ok_out);
uint16_t brightness_adc_read_channel(uint8_t ch, uint8_t *ok_out);
uint16_t brightness_adc_read_avg(uint16_t *spread_out, uint8_t *valid_out);
uint16_t brightness_adc_clamp_4v(uint16_t raw);
uint8_t brightness_scale_from_adc(uint16_t raw);

#endif
