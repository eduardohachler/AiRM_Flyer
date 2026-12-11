#pragma once
#include "Misc.h"

void offScreen(System* system);
void mainScreen(System* system);
void recipesScreen(System* system);
void setQuantityScreen(System* system);

void preAquecimentoScreen(System* system);
void ventilacaoCozimentoScreen(System* system);
void descongelandoScreen(System* system);
void processScreen(System* system);

void pausedScreen(System* system);
void unfreezeScreen(System* system);

void showMessage(const char* l0_, const char* l1_, uint16_t duration_ms, System* system);
void messageScreen(System* system);
