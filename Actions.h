#pragma once
#include "Misc.h"
#include "System.h"

// ------------------------------------------------
// STATE OFF
// ------------------------------------------------

// Inicia do zero o sistema na tela de configuração.
void action_turn_on(System* system);

// ------------------------------------------------
// STATE MAIN_MENU
// ------------------------------------------------

// Desliga a máquina.
void action_turn_off(System* system);

// Quando a porta é aberta ou fechada sem estar em preparo.
void action_door_open(System* system);
void action_door_close(System* system);

void action_start(System* system);
void action_plus_temp(System* system);
void action_minus_temp(System* system);
void action_plus_time(System* system);
void action_minus_time(System* system);
void action_show_recipe_menu(System* system);

// ------------------------------------------------
// STATE PREPARING
// ------------------------------------------------
void action_pause(System* system);
void action_door_open_while_prep(System* system);
void action_door_close_while_prep(System* system);

// ------------------------------------------------
// STATE RECIPE MENU
// -> Enquanto nesse estado, pressionar tanto os botões de ajuste de temperatura
//    quanto os de ajuste de tempo vão ir para a próxima ou a prévia receita. O
//    botão das receitas volta para o menu inicial e o botão inicia/pausa sele-
//    ciona a receita para o ajuste da massa.
// ------------------------------------------------
void action_next_recipe(System* system);
void action_prev_recipe(System* system);
void action_choose_recipe(System* system);
void action_show_main_menu(System* system);


// ------------------------------------------------
// STATE SET QUANTITY
// ------------------------------------------------

void action_set_quantity(System* system);
void action_plus_quantity(System* system);
void action_minus_quantity(System* system);


// ------------------------------------------------
// STATE PAUSED
// ------------------------------------------------

// void action_unpause(System* system);
void action_stop_process(System* system);
void action_paused_warning(System* system);

// ------------------------------------------------
// STATE UNFREEZE MENU
// ------------------------------------------------

void action_show_unfreeze_menu(System* system);
void action_start_unfreeze(System* system);