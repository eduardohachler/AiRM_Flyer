#pragma once
#include <stdint.h>

#define PIN_BUZZER          13
#define BUZZER_DEFAULT_FREQ 2700

//#define BUZZER_DEFAULT_FREQ 1318

void buzzer_init(void);
void buzzer_beep(uint32_t duration_ms);
void buzzer_tone(uint16_t freq_hz, uint32_t duration_ms);
void buzzer_pattern(uint16_t freq_hz, uint32_t on_ms, uint32_t off_ms, uint8_t count);
void buzzer_stop(void);
void buzzer_process(void);

void buzzer_error(void);
void buzzer_click(void);
void buzzer_finish(void);
