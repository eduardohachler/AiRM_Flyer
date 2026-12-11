#include <stdio.h>
#include "Misc.h"
#include "System.h"
#include "Core1.h"
#include "Display.h"
#include "pico/stdlib.h"
#include "Buttons.h"
#include "Sensor.h"
#include "hardware/timer.h"
#include "Events.h"
#include "PWM.h"
#include "Screen.h"
#include "Buzzer.h"

System system = {
    .target_temp = START_TEMP,
    .stateEvents = &STATE_OFF,
};
static uint64_t last_screen_update = 0;

void System_init() {
    // Cria o mutex para não dar problema de sincronização entre os cores
    display_init_sync();

    // Inicia o core1 com as tarefas do display, buzzers, etc.
    core1_start();

    // Configura os pinos dos botões
    Buttons_init();

    Sensor_init(&system);

    pwm_ctrl_init();

    buzzer_init();
}

void System_loop() {
    static uint64_t t_prev = 0;
    uint64_t t_now = time_us_64();
    if (t_prev != 0 && (t_now - t_prev > 10000ULL)) { // avisa se alguma volta passar de 10 ms
        Debug_printf("Loop travou por %llu us\n", (unsigned long long)(t_now - t_prev));
    }
    t_prev = t_now;

    Buttons_process(&system);

    Sensor_process(&system);

    buzzer_process();

    if (system.process.processLoop != NULL) {
        system.process.processLoop(&system);
    }

    uint64_t current_time = time_us_64();
    if (current_time - last_screen_update >= 50000ULL) {
        if (system.show_message == true) {
            messageScreen(&system);
        }
        else if (system.stateEvents->drawScreen != NULL) {
            system.stateEvents->drawScreen(&system);
        }
        last_screen_update = current_time;
#ifndef USE_CORE1
        display_process(); // No Wokwi
#endif
    }

    sleep_ms(1);
}

static bool is_first_loop = true;
static uint64_t start_time;

void process_reset() {
    is_first_loop = true;
}

void process_onPause(System* system) {
    pwm_stop_all();

    if (!is_first_loop && system->process.stage != PRE_AQUECIMENTO) {
        uint64_t elapsed = time_us_64() - start_time;
        if (elapsed >= system->process.prepare_time) {
            system->process.prepare_time = 0;
        } else {
            system->process.prepare_time -= elapsed;
        }
        system->remaining_time = (uint32_t)(system->process.prepare_time / s_TO_us);
    }

    process_reset();
    system->paused = true;
    system->stateEvents = &STATE_PAUSED;
    system->process.processLoop = NULL;
}

void process_pre_aquecimento(System* system) {
    if (system->is_door_open) {
        if (!is_first_loop) {
            pwm_stop_all();
            is_first_loop = true;
        }
        return;
    }

    if (is_first_loop) {
        is_first_loop = false;
        start_time = time_us_64();
        pwm_set_fan(0); // Apenas o aquecedor é acionado no pré-aquecimento
        pwm_set_heater((uint8_t)(((uint32_t)system->target_temp - 20) * 100 / 200));
    }

    uint64_t current_time = time_us_64();
    float current_temp = Sensor_getTemperature();
    if (
        (current_time - start_time >= 20 * s_TO_us) &&
        (abs_(system->target_temp - (uint8_t)current_temp) <= TEMP_DEAD_ZONE)
    ) {
        system->process.stage = VENTILACAO_COZIMENTO;
        system->process.processLoop = process_ventilacao_cozimento;
        is_first_loop = true;
    }
}

void process_ventilacao_cozimento(System* system) {
    if (is_first_loop) {
        is_first_loop = false;
        start_time = time_us_64();
        pwm_set_fan(system->process.fan_speed);
    }

    uint64_t current_time = time_us_64();
    uint64_t elapsed = current_time - start_time;

    if (elapsed >= system->process.prepare_time) {
        pwm_stop_all();
        is_first_loop = true;

        system->remaining_time = 0;
        system->prep = false;
        system->paused = false;
        system->process.stage = ESPERANDO;
        system->process.process_type = CUSTOM;
        system->process.processLoop = NULL;
        system->process.flip_alert_sent = false;
        system->stateEvents = &STATE_MAIN_MENU;

        showMessage(" Fim do preparo", "Aproveite sua refei\x01\x02o", 4000, system);
        Debug_printf("Fim do preparo.\n");
        buzzer_finish();
        return;
    }

    uint64_t remaining_us = system->process.prepare_time - elapsed;
    system->remaining_time = (uint32_t)(remaining_us / s_TO_us);

    // Alerta para virar o alimento na metade do tempo (Opção A)
    if (system->process.process_type == RECIPE &&
        system->process.recipe != NULL &&
        system->process.recipe->flip_halfway &&
        !system->process.flip_alert_sent &&
        remaining_us <= (system->process.total_prepare_time / 2)) {
        system->process.flip_alert_sent = true;
        buzzer_finish();
        system->waiting_flip = true;
        process_onPause(system);
        // showMessage(" METADE DO TEMPO", "Vire o alimento!", 5000, system);
        // Debug_printf("Virar alimento na metade do tempo.\n");
    }

    float current_temp = Sensor_getTemperature();
    if (abs_(system->target_temp - (uint8_t)current_temp) > TEMP_DEAD_ZONE || system->is_door_open) {
        // Preserva o tempo restante antes de voltar ao pré-aquecimento
        system->process.prepare_time = remaining_us;
        if (system->is_door_open) {
            pwm_stop_all();
        } else {
            pwm_set_fan(0);
        }
        is_first_loop = true;
        system->process.stage = PRE_AQUECIMENTO;
        system->process.processLoop = process_pre_aquecimento;
    }
}

void process_unfreeze(System* system) {
    if (is_first_loop) {
        is_first_loop = false;
        start_time = time_us_64();
        pwm_set_fan(system->process.fan_speed);
        pwm_set_heater((50 - 20) * 100 / 200); // Setar para 50°C
    }

    uint64_t current_time = time_us_64();
    uint64_t elapsed = current_time - start_time;

    if (elapsed >= system->process.prepare_time) {
        system->remaining_time = 0;

        buzzer_finish();
        process_onPause(system);
        system->process.stage = ESPERANDO;
        return;
    }

    system->remaining_time = (uint32_t)((system->process.prepare_time - elapsed) / s_TO_us);

    if (system->is_door_open) {
        process_onPause(system);
    }
}
