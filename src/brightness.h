#ifndef BRIGHTNESS_H
#define BRIGHTNESS_H

#include <stdint.h>

#define BRIGHT_ADC_MAX        1023u
/* 휴식 포텐용: 4V @ Vref 5V → 1023×4/5 */
#define BRIGHT_ADC_CLAMP_4V   818u
/*
 * 밝기 풀스케일: raw ≥ 1000 → scale 최대.
 * (예전 818=4V 클램프는 휴식용으로만 유지)
 */
#define BRIGHT_ADC_FULL       1000u
/* 예전 노이즈 플로어(40) 제거 — ADC 0부터 선형 */
#define BRIGHT_ADC_FLOOR      0u
/*
 * 밝기 scale 룰 (선형):
 *   ADC 0 → scale 0
 *   ADC ∈ [0, FULL) → 선형
 *   ADC > FULL(1000) → 255 (PWM 풀 듀티와 맞춤; 예전 254는 CCR이 241에서 멈춤)
 */
#define BRIGHT_SCALE_MAX      255u
#define BRIGHT_SCALE_MIN_ON   0u
#define BRIGHT_SCALE_MAX_ON   BRIGHT_SCALE_MAX
#define BRIGHT_SCALE_SPAN     BRIGHT_SCALE_MAX
#define BRIGHT_ADC_MIN_VALID  1u
/* 포텐 추종 주기. 예전 50ms+이중 EMA는 초 단위로 늦었음 */
#define BRIGHT_TUNE_MS        20u
/*
 * 1: ADC 높음 → 어두움 (와이퍼가 5V 쪽으로 돌아간 ‘최소’ 눈금인 보드)
 * 0: ADC 높음 → 밝음 (GND=꺼짐, 5V=최대 — 일반적인 분압)
 */
#ifndef BRIGHT_ADC_INVERT
#define BRIGHT_ADC_INVERT     0u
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
