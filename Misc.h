#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "Debug.h"

// Descomente na placa física para usar o Core 1 no display (comente no Wokwi)
#define USE_CORE1

#define s_TO_us   (1000000ULL)
#define min_IN_us (60000000ULL)

#define MAX_TEMP 220            // 220°C
#define MIN_TEMP 20             // 20°C
#define MAX_TIME (2*60*60)      // 2 horas em segundos
#define MIN_TIME 0

// GPIO dos botões
#define BUTTON_ON_OFF 6
#define BUTTON_PLUS_TEMP 7
#define BUTTON_MINUS_TEMP 8
#define BUTTON_PLUS_TIME 9
#define BUTTON_MINUS_TIME 10
#define BUTTON_RECIPES 11

// GPIO dos sensores
#define DOOR_SENSOR 12
#define TEMP_SENSOR 26

#define START_TEMP 120
#define TEMP_DEAD_ZONE 2

typedef void (*Screen) ();
typedef void (*Loop) ();

typedef struct System System;
typedef void (*Event)(System* system);

typedef struct {
    Event onOnOffBtn;
    Event onStartPauseBtn;
    Event onTempPlusBtn;
    Event onTempMinusBtn;
    Event onTimePlusBtn;
    Event onTimeMinusBtn;
    Event onRecipeBtn;
    Event onDoorOpen;
    Event onDoorClose;
    Event drawScreen;
} StateEvents;

typedef enum {
    ESPERANDO,
    PRE_AQUECIMENTO,
    VENTILACAO_COZIMENTO,
    DESCONGELANDO,
} ProcessStage;

typedef enum {
    CUSTOM,
    RECIPE,
    UNFREEZE
} ProcessType;

typedef struct {
    char name[24];
    uint16_t base_mass;
    uint16_t time;          // Em segundos
    bool flip_halfway;
    uint8_t temp;
    uint8_t air_speed;
} Recipe;

typedef struct {
    ProcessType process_type;
    ProcessStage stage;
    const Recipe* recipe;
    uint8_t quantity_modifier;
    uint16_t mass;
    uint8_t fan_speed;
    uint64_t prepare_time;
    uint64_t total_prepare_time;
    uint64_t start_time;
    uint8_t current_temp;
    bool flip_alert_sent;
    void (*processLoop)(System*);
} Process;

struct System {
    uint8_t on : 1;
    uint8_t prep : 1;
    uint8_t paused : 1;
    uint8_t is_door_open : 1;
    uint8_t show_message : 1;
    uint8_t waiting_flip : 1;
    uint32_t remaining_time;   // Em segundos
    uint8_t target_temp;       // Em °C
    int8_t cursor_index;       // Variável para tela com scroll.
    int8_t scroll_top_index;
    Process process;           // Processo de preparação atual.
    const StateEvents* stateEvents;
};

void process_pre_aquecimento(System* system);
void process_ventilacao_cozimento(System* system);
void process_unfreeze(System* system);

int abs_(int);
