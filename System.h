#pragma once
#include "Misc.h"
#include "stdint.h"

void System_init();

void System_loop();

void process_reset();

void process_onPause(System* system);