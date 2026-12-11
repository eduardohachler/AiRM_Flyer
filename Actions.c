#include "Actions.h"
#include "Events.h"
#include <stdbool.h>
#include "hardware/timer.h"
#include <stdio.h>
#include "Recipes.h"
#include "Sensor.h"
#include "stdlib.h"
#include "PWM.h"
#include "Screen.h"
#include "Display.h"
#include "Buzzer.h"

int abs_(int a) {
    return abs(a);
}

// ------------------------------------------------
// STATE OFF
// ------------------------------------------------

// Inicia do zero o sistema na tela de configuração.
void action_turn_on(System* system) {
    display_turn_on();
    system->stateEvents = &STATE_MAIN_MENU;
    system->on = true;
    Debug_printf("Turned on!\n");
}

// ------------------------------------------------
// STATE MAIN_MENU
// ------------------------------------------------

// Desliga a máquina.
void action_turn_off(System* system) {
    pwm_stop_all();
    process_reset();

    system->stateEvents = &STATE_OFF;
    system->on = false;
    system->prep = false;
    system->paused = false;
    system->show_message = false;
    system->process.processLoop = NULL;
    system->process.stage = ESPERANDO;
    system->process.process_type = CUSTOM;
    system->process.flip_alert_sent = false;
    system->remaining_time = 0;
    system->target_temp = START_TEMP;
    system->cursor_index = 0;
    system->scroll_top_index = 0;
    system->process.prepare_time = 0;
    system->process.total_prepare_time = 0;
    system->process.recipe = NULL;
    display_turn_off();
}

// Quando a porta é aberta ou fechada sem estar em preparo.
void action_door_open(System* system) {
    system->is_door_open = true;
}

void action_door_close(System* system) {
    system->is_door_open = false;
}

void action_start(System* system) {
    if (system->paused && system->process.process_type == UNFREEZE) {
        action_start_unfreeze(system);
        return;
    }
    if (!system->paused && system->remaining_time == 0) {
        buzzer_error();
        showMessage("      ERRO", "Configure tempo ou receita para iniciar.", 6500, system);
        return;
    }
    if (system->is_door_open) {
        showMessage("  PORTA ABERTA", "Feche a porta para iniciar.", 3500, system);
        return;
    }
    if (!system->paused) {
        system->process.start_time = time_us_64();
        system->process.prepare_time = (uint64_t)system->remaining_time * s_TO_us;
        system->process.total_prepare_time = system->process.prepare_time;
        system->process.fan_speed = 80;
        system->process.process_type = CUSTOM;
        system->process.recipe = NULL;
        system->process.flip_alert_sent = false;
        system->prep = true;
    }

    process_reset();
    system->process.current_temp = (uint8_t)Sensor_getTemperature();
    system->stateEvents = &STATE_PREPARING;
    system->process.stage = PRE_AQUECIMENTO;
    system->process.processLoop = process_pre_aquecimento;
    system->paused = false;
    system->waiting_flip = false;
}

void action_plus_temp(System* system) {
    Debug_printf("BTN TEMP+ em %llu us\n", (unsigned long long)time_us_64());
    if (system->target_temp + 5 > MAX_TEMP) {
        system->target_temp = MAX_TEMP;
        buzzer_error();
    } else {
        system->target_temp += 5;
    }
}

void action_minus_temp(System* system) {
    if (system->target_temp < MIN_TEMP + 5) {
        system->target_temp = MIN_TEMP;
        buzzer_error();
    } else {
        system->target_temp -= 5;
    }
}

void action_plus_time(System* system) {
    if (system->remaining_time + 30 > MAX_TIME) {
        system->remaining_time = MAX_TIME;
        buzzer_error();
    } else {
        system->remaining_time += 30;
    }
}

void action_minus_time(System* system) {
    if (system->remaining_time < MIN_TIME + 30) {
        system->remaining_time = MIN_TIME;
        buzzer_error();
    } else {
        system->remaining_time -= 30;
    }
}

void action_show_recipe_menu(System* system) {
    system->stateEvents = &STATE_RECIPE_MENU;
}

// ------------------------------------------------
// STATE PREPARING
// ------------------------------------------------
void action_pause(System* system) {
    process_onPause(system);
}

void action_door_open_while_prep(System* system) {
    system->is_door_open = true;
}

void action_door_close_while_prep(System* system) {
    system->is_door_open = false;
}

// ------------------------------------------------
// STATE RECIPE MENU
// ------------------------------------------------
void action_next_recipe(System* system) {
    if (system->cursor_index != system->scroll_top_index) {
        system->scroll_top_index++;
    }
    system->cursor_index++;

    system->cursor_index %= N_RECIPES;
    system->scroll_top_index %= N_RECIPES;
}

void action_prev_recipe(System* system) {
    if (system->cursor_index == system->scroll_top_index) {
        system->scroll_top_index--;
    }
    system->cursor_index--;

    if (system->cursor_index < 0) system->cursor_index += N_RECIPES;
    if (system->scroll_top_index < 0) system->scroll_top_index += N_RECIPES;
}

void action_choose_recipe(System* system) {
    system->process.recipe = &recipes[system->cursor_index];
    system->process.quantity_modifier = 0;
    system->process.mass = system->process.recipe->base_mass;
    system->process.fan_speed = system->process.recipe->air_speed;
    system->process.prepare_time = (uint64_t)system->process.recipe->time * s_TO_us;
    system->process.total_prepare_time = system->process.prepare_time;
    system->target_temp = system->process.recipe->temp;
    system->stateEvents = &STATE_SET_QUANTITY;
}

void action_show_main_menu(System* system) {
    system->stateEvents = &STATE_MAIN_MENU;
}

// ------------------------------------------------
// STATE SET QUANTITY
// ------------------------------------------------

void action_set_quantity(System* system) {
    if (system->is_door_open) {
        buzzer_error();
        showMessage("  PORTA ABERTA", "Feche a porta para iniciar.", 3500, system);
        return;
    }

    process_reset();
    system->remaining_time = (uint32_t)(system->process.prepare_time / s_TO_us);
    system->stateEvents = &STATE_PREPARING;
    system->process.stage = PRE_AQUECIMENTO;
    system->process.start_time = time_us_64();
    system->process.processLoop = process_pre_aquecimento;
    system->process.process_type = RECIPE;  
    system->process.flip_alert_sent = false;
    system->prep = true;
    system->paused = false;
}

void action_plus_quantity(System* system) {
    if (system->process.quantity_modifier < 10) {
        system->process.quantity_modifier++;
        system->process.mass = (uint16_t)(system->process.recipe->base_mass + 100 * system->process.quantity_modifier);
        system->process.prepare_time = (uint64_t)system->process.recipe->time * s_TO_us + min_IN_us * system->process.quantity_modifier;
        system->process.total_prepare_time = system->process.prepare_time;

        float speed = (float)system->process.recipe->air_speed * (1.0f + 0.05f * system->process.quantity_modifier);
        if (speed > 100.0f) speed = 100.0f;
        system->process.fan_speed = (uint8_t)(speed + 0.5f);
    }
}

void action_minus_quantity(System* system) {
    if (system->process.quantity_modifier > 0) {
        system->process.quantity_modifier--;
        system->process.mass = (uint16_t)(system->process.recipe->base_mass + 100 * system->process.quantity_modifier);
        system->process.prepare_time = (uint64_t)system->process.recipe->time * s_TO_us + min_IN_us * system->process.quantity_modifier;
        system->process.total_prepare_time = system->process.prepare_time;

        float speed = (float)system->process.recipe->air_speed * (1.0f + 0.05f * system->process.quantity_modifier);
        if (speed > 100.0f) speed = 100.0f;
        system->process.fan_speed = (uint8_t)(speed + 0.5f);
    }
}

// ------------------------------------------------
// STATE PAUSED
// ------------------------------------------------

void action_stop_process(System* system) {
    pwm_stop_all();
    process_reset();

    system->prep = false;
    system->paused = false;
    system->remaining_time = 0;
    system->process.processLoop = NULL;
    system->process.stage = ESPERANDO;
    system->process.process_type = CUSTOM;
    system->process.recipe = NULL;
    system->process.flip_alert_sent = false;
    system->stateEvents = &STATE_MAIN_MENU;
}

void action_paused_warning(System* system) {
    showMessage("Incapaz de rea-", "lizar a\x01\x02o.", 3000, system);
}

// ------------------------------------------------
// STATE UNFREEZE MENU
// ------------------------------------------------

void action_show_unfreeze_menu(System* system) {
    system->stateEvents = &STATE_UNFREEZE_MENU;
}

void action_start_unfreeze(System* system) {
    if (system->is_door_open) {
        showMessage("  PORTA ABERTA", "Feche a porta para iniciar.", 3500, system);
        return;
    }
    if (!system->paused) {
        system->process.start_time = time_us_64();
        system->process.prepare_time = 2 * 60 * s_TO_us;
        system->process.total_prepare_time = 2 * 60 * s_TO_us;
        system->remaining_time = 120;
        system->process.fan_speed = 40;
        system->process.process_type = UNFREEZE;
        system->process.recipe = NULL;
        system->process.flip_alert_sent = false;
        system->target_temp = 50;
        system->prep = true;
    }
    // Estava esperando decisão de parar ou continuar. Escolheu continuar.
    if (system->process.stage == ESPERANDO) {
        system->process.prepare_time = 2 * 60 * s_TO_us;
        system->remaining_time = 120;
    }

    process_reset();
    system->process.current_temp = (uint8_t)Sensor_getTemperature();
    system->stateEvents = &STATE_PREPARING;
    system->process.stage = DESCONGELANDO;
    system->process.processLoop = process_unfreeze;
    system->paused = false;
}
