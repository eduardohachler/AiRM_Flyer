#include "Buzzer.h"
#include "hardware/gpio.h"
#include "hardware/pwm.h"
#include "hardware/clocks.h"
#include "hardware/timer.h"
#include <stdbool.h>
#include <math.h>
#include "pico\stdlib.h"

static uint slice_buzzer;
static uint chan_buzzer;

static bool active = false;
static bool tone_on = false;
static uint16_t current_level = 0;
static uint64_t on_us = 0;
static uint64_t off_us = 0;
static uint8_t beeps_left = 0;
static uint64_t next_event_us = 0;

void timer_us_start();

void timer_us_stop();

void init_buffer();

void buzzer_init(void) {
    slice_buzzer = pwm_gpio_to_slice_num(PIN_BUZZER);
    chan_buzzer = pwm_gpio_to_channel(PIN_BUZZER);

    // Clock do PWM em 1 MHz (1 tick = 1 us)
    float clkdiv = (float)clock_get_hz(clk_sys) / 1000000.0f;

    pwm_config cfg = pwm_get_default_config();
    pwm_config_set_clkdiv(&cfg, clkdiv);
    pwm_config_set_wrap(&cfg, 499);

    pwm_init(slice_buzzer, &cfg, false);
    pwm_set_chan_level(slice_buzzer, chan_buzzer, 0);
    pwm_set_counter(slice_buzzer, 0);
    pwm_set_enabled(slice_buzzer, true);
    gpio_set_function(PIN_BUZZER, GPIO_FUNC_PWM);

    init_buffer();
}

void buzzer_stop(void) {
    // pwm_set_chan_level(slice_buzzer, chan_buzzer, 0);
    timer_us_stop();
    active = false;
    tone_on = false;
    beeps_left = 0;
}

void buzzer_pattern(uint16_t freq_hz, uint32_t on_ms, uint32_t off_ms, uint8_t count) {
    if (freq_hz == 0 || on_ms == 0 || count == 0) {
        buzzer_stop();
        return;
    }

    if (freq_hz < 20) freq_hz = 20;
    if (freq_hz > 20000) freq_hz = 20000;

    uint16_t wrap = (uint16_t)((1000000U / freq_hz) - 1U);
    current_level = wrap / 2;

    // teste c:
    // pwm_set_enabled(slice_buzzer, false);
    // pwm_set_wrap(slice_buzzer, wrap);
    // pwm_set_counter(slice_buzzer, 0);
    // pwm_set_chan_level(slice_buzzer, chan_buzzer, current_level);
    // pwm_set_enabled(slice_buzzer, true);

    timer_us_start();

    on_us = (uint64_t)on_ms * 1000ULL;
    off_us = (uint64_t)off_ms * 1000ULL;
    beeps_left = count;
    tone_on = true;
    active = true;
    next_event_us = time_us_64() + on_us;
}

void buzzer_tone(uint16_t freq_hz, uint32_t duration_ms) {
    buzzer_pattern(freq_hz, duration_ms, 0, 1);
}

void buzzer_beep(uint32_t duration_ms) {
    buzzer_pattern(BUZZER_DEFAULT_FREQ, duration_ms, 0, 1);
}

void buzzer_process(void) {
    if (!active) return;

    uint64_t now = time_us_64();
    if (now < next_event_us) return;

    if (tone_on) {
        pwm_set_chan_level(slice_buzzer, chan_buzzer, 0);
        tone_on = false;
        beeps_left--;

        if (beeps_left == 0) {
            active = false;
        } else {
            next_event_us = now + off_us;
        }
    } else {
        pwm_set_counter(slice_buzzer, 0);
        pwm_set_chan_level(slice_buzzer, chan_buzzer, current_level);
        tone_on = true;
        next_event_us = now + on_us;
    }
}

void buzzer_error(void) {
    buzzer_beep(200);
}

void buzzer_click(void) {
    buzzer_beep(40);
}

void buzzer_finish(void) {
    buzzer_pattern(BUZZER_DEFAULT_FREQ, 800, 400, 3);
}

#define f 1318
uint16_t buffer[256] = {0};
static repeating_timer_t timer;
static volatile uint8_t ticks = 0;


static bool on_timer_us(repeating_timer_t *rt){
    (void)rt;
    ticks++;   

    pwm_set_chan_level(slice_buzzer, chan_buzzer, buffer[ticks]);

    return true;
}

void init_buffer() {
    for(unsigned char i = 0; i < 256; i++) {
        buffer[i] = (uint16_t)((sinf(2*M_PI*f*i/256) + 1.0f) * 4000.0f);
    }
}

void timer_us_start() {
    add_repeating_timer_us(3ULL, on_timer_us, NULL, &timer);
}

void timer_us_stop() {
    cancel_repeating_timer(&timer);
}