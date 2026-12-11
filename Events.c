#include "Events.h"
#include "Screen.h"
#include <stdio.h>

const StateEvents STATE_OFF = {
    .onOnOffBtn = action_turn_on,
    .onDoorOpen = action_door_open,
    .onDoorClose = action_door_close,
    .drawScreen = offScreen,
};

const StateEvents STATE_MAIN_MENU = {
    .onOnOffBtn = action_turn_off,
    .onStartPauseBtn = action_start,
    .onTempPlusBtn = action_plus_temp,
    .onTempMinusBtn = action_minus_temp,
    .onTimePlusBtn = action_plus_time,
    .onTimeMinusBtn = action_minus_time,
    .onRecipeBtn = action_show_recipe_menu,
    .onDoorOpen = action_door_open,
    .onDoorClose = action_door_close,
    .drawScreen = mainScreen,
};

const StateEvents STATE_PREPARING = {
    .onOnOffBtn = action_turn_off,
    .onStartPauseBtn = action_pause,
    .onDoorOpen = action_door_open_while_prep,
    .onDoorClose = action_door_close_while_prep,
    .drawScreen = processScreen,
};

const StateEvents STATE_RECIPE_MENU = {
    .onOnOffBtn = action_turn_off,
    .onStartPauseBtn = action_choose_recipe,
    .onTempPlusBtn = action_prev_recipe,
    .onTempMinusBtn = action_next_recipe,
    .onTimePlusBtn = action_prev_recipe,
    .onTimeMinusBtn = action_next_recipe,
    .onRecipeBtn = action_show_unfreeze_menu,
    .onDoorOpen = action_door_open,
    .onDoorClose = action_door_close,
    .drawScreen = recipesScreen,
};

const StateEvents STATE_SET_QUANTITY = {
    .onOnOffBtn = action_turn_off,
    .onStartPauseBtn = action_set_quantity,
    .onTempPlusBtn = action_plus_quantity,
    .onTempMinusBtn = action_minus_quantity,
    .onTimePlusBtn = action_plus_quantity,
    .onTimeMinusBtn = action_minus_quantity,
    .onRecipeBtn = action_show_recipe_menu,
    .onDoorOpen = action_door_open,
    .onDoorClose = action_door_close,
    .drawScreen = setQuantityScreen,
};

const StateEvents STATE_PAUSED = {
    .onOnOffBtn = action_turn_off,
    .onStartPauseBtn = action_start,
    .onTempPlusBtn = action_paused_warning,
    .onTempMinusBtn = action_paused_warning,
    .onTimePlusBtn = action_paused_warning,
    .onTimeMinusBtn = action_paused_warning,
    .onRecipeBtn = action_stop_process,
    .onDoorOpen = action_door_open,
    .onDoorClose = action_door_close,
    .drawScreen = pausedScreen,
};

const StateEvents STATE_UNFREEZE_MENU = {
    .onOnOffBtn = action_turn_off,
    .onStartPauseBtn = action_start_unfreeze,
    .onTempPlusBtn = NULL,
    .onTempMinusBtn = NULL,
    .onTimePlusBtn = NULL,
    .onTimeMinusBtn = NULL,
    .onRecipeBtn = action_show_main_menu,
    .onDoorOpen = action_door_open,
    .onDoorClose = action_door_close,
    .drawScreen = unfreezeScreen,
};
