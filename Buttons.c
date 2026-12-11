#include "Buttons.h"
#include "hardware/gpio.h"
#include "hardware/timer.h"
#include "Misc.h"
#include "Events.h"
#include "System.h"
#include <stdio.h>
#include "Buzzer.h"

#define N_BUTTONS 6
#define DT_CHECK 5000ULL // 5ms
#define N_CHECK 5

static uint64_t last_check = 0;
static uint64_t on_off_press_time = 0;
static bool on_off_long_handled = false;

enum {
    NOTHING,
    BTN_RELEASED,
    BTN_PRESSED
};

typedef struct {
    uint8_t pin;
    uint8_t counter;
    bool stable;
} Button;

static Button buttons[N_BUTTONS] = {
    { .pin = BUTTON_ON_OFF },
    { .pin = BUTTON_PLUS_TEMP },
    { .pin = BUTTON_MINUS_TEMP },
    { .pin = BUTTON_PLUS_TIME },
    { .pin = BUTTON_MINUS_TIME },
    { .pin = BUTTON_RECIPES }
};

void Buttons_init() {
    for (int i = 0; i < N_BUTTONS; i++) {
        uint8_t pin = buttons[i].pin;
        gpio_init(pin);
        gpio_set_dir(pin, GPIO_IN);
        gpio_pull_up(pin);
    }
}

static int button_update(Button *btn) {
    bool raw_val = !gpio_get(btn->pin);

    if (raw_val == btn->stable) {
        btn->counter = 0;
        return NOTHING;
    }

    if (++btn->counter >= N_CHECK) {
        btn->counter = 0;
        btn->stable = raw_val;
        if (btn->stable) return BTN_PRESSED;
        else return BTN_RELEASED;
    }
    return NOTHING;
}

void Buttons_process(System* system) {
    uint64_t current_time = time_us_64();
    if (current_time - last_check >= DT_CHECK) {
        uint8_t on_off_action = (uint8_t)button_update(&buttons[0]);
        if (on_off_action == BTN_PRESSED) {
            on_off_press_time = current_time;
            on_off_long_handled = false;
            Debug_printf("BTN pressed!\n");
        }
        else if (buttons[0].stable && !on_off_long_handled) {
            // Verifica clique longo enquanto está segurando
            uint64_t hold_limit = system->on ? 3000000ULL : 2000000ULL;
            if (current_time - on_off_press_time >= hold_limit) {
                on_off_long_handled = true;
                Debug_printf("BTN pressed looong!\n");
                if (system->stateEvents->onOnOffBtn) {
                    system->stateEvents->onOnOffBtn(system);
                }
            }
        }
        else if (on_off_action == BTN_RELEASED) {
            // Só dispara Start/Pause se soltou antes de completar o clique longo
            if (system->on && !on_off_long_handled && system->stateEvents->onStartPauseBtn) {
                system->stateEvents->onStartPauseBtn(system);
            }
        }
        last_check = current_time;
        if (button_update(&buttons[1]) == BTN_PRESSED && system->stateEvents->onTempPlusBtn)  system->stateEvents->onTempPlusBtn(system);
        else if (button_update(&buttons[2]) == BTN_PRESSED && system->stateEvents->onTempMinusBtn) system->stateEvents->onTempMinusBtn(system);
        else if (button_update(&buttons[3]) == BTN_PRESSED && system->stateEvents->onTimePlusBtn)  system->stateEvents->onTimePlusBtn(system);
        else if (button_update(&buttons[4]) == BTN_PRESSED && system->stateEvents->onTimeMinusBtn) system->stateEvents->onTimeMinusBtn(system);
        else if (button_update(&buttons[5]) == BTN_PRESSED && system->stateEvents->onRecipeBtn)    system->stateEvents->onRecipeBtn(system);
        else {
            return;
        }

        if (system->on) buzzer_click();
    }
}
