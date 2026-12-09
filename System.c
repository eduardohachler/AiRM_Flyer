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

#define s_TO_us (1000000ULL)
#define min_IN_us 60000000ULL

// O loop que roda continuamente.
Loop loop = NULL;

System system = {
    .target_temp = START_TEMP,
    .stateEvents = &STATE_OFF,
};
static uint64_t last_screen_update = 0;


void System_init() {
    stdio_init_all();

    // Cria o mutex para não dar problema de sincronização entre os cores
    display_init_sync();

    // Inicia o core1 com as tarefas do display, buzzers, etc.
    core1_start();

    // Configura os pinos dos botões
    Buttons_init();

    Sensor_init(&system);

    pwm_ctrl_init();
}

void System_loop() {
    static uint64_t t_prev = 0;
uint64_t t_now = time_us_64();
if (t_now - t_prev > 10000ULL) { // avisa se alguma volta passar de 10 ms
    Debug_printf("Loop travou por %llu us\n", t_now - t_prev);
}
t_prev = t_now;
    Buttons_process(&system);

    Sensor_process(&system);

    if (system.process.processLoop != NULL) {
        system.process.processLoop(&system);
    }

    uint64_t current_time = time_us_64();
    if (current_time - last_screen_update >= 50000UL) {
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

void process_pre_aquecimento(System* system) {
    if (system->is_door_open) {
        pwm_stop_all();
        is_first_loop = true;
        return;
    }

    if (is_first_loop) {
        is_first_loop = false;
        start_time = time_us_64();
        pwm_set_heater((uint8_t)(((uint32_t)system->target_temp-20)*100/200));
    }
    
    uint64_t current_time = time_us_64();
    float current_temp = Sensor_getTemperature();
    if (
        (current_time - start_time >= 20*s_TO_us) &&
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
        system->remaining_time = (uint32_t)0;

        // TO-DO: Processo terminou. Emitir aviso sonoro.
        showMessage(" Fim do preparo", "Aproveite sua refei\x01\x02o", 4000, system);
        Debug_printf("Fim do preparo.");

        system->stateEvents = &STATE_MAIN_MENU;
        system->process.processLoop = NULL;
        pwm_stop_all();
        is_first_loop = true;
        return;
    }

    system->remaining_time = (uint32_t)((system->process.prepare_time - elapsed)/s_TO_us);

    float current_temp = Sensor_getTemperature();
    if (abs_(system->target_temp - (uint8_t)current_temp) > TEMP_DEAD_ZONE || system->is_door_open) {
        system->process.stage = PRE_AQUECIMENTO;
        system->process.processLoop = process_pre_aquecimento;
    }
}

void process_reset() {
    is_first_loop = true;
}

void process_onPause(System* system) {
    process_reset();
    system->paused = true;
    if (system->process.stage != PRE_AQUECIMENTO)
        system->process.prepare_time -= time_us_64() - start_time;
    system->stateEvents = &STATE_PAUSED;
    system->process.processLoop = NULL;
    if (system->process.process_type == UNFREEZE) {
        system->process.stage = ESPERANDO;
    }
}

void process_unfreeze(System* system) {
    if (is_first_loop) {
        is_first_loop = false;
        start_time = time_us_64();
        pwm_set_fan(system->process.fan_speed);
        pwm_set_heater((50-20)*100/200); // Setar para 50°C
    }

    uint64_t current_time = time_us_64();
    uint64_t elapsed = current_time - start_time;
    
    if (elapsed >= system->process.prepare_time) {
        system->remaining_time = (uint32_t)0;

        // TO-DO: Avaliar estado do alimento. Emitir aviso sonoro.
        process_onPause(system);
        pwm_stop_all();
        is_first_loop = true;
        system->process.stage = ESPERANDO;
        return;
    }

    system->remaining_time = (uint32_t)((system->process.prepare_time - elapsed)/s_TO_us);

    if (system->is_door_open) {
        process_onPause(system);
    }
}
