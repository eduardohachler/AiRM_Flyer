#include "Screen.h"
#include <stdio.h>
#include "Display.h"
#include "Recipes.h"
#include "Sensor.h"
#include <stdlib.h>
#include <string.h>
#include "hardware/timer.h"

static void get_scroll_window(uint8_t row, const char* text, char* out, uint8_t width);
static void scroll_reset_all(void);

void offScreen(System* system) {
    // (void)system;
    //display_update("", "");
}

void mainScreen(System* system) {
    static char line0[17] = {};
    static char line1[17] = {};

    uint32_t minutos = system->remaining_time / 60;
    uint32_t segundos = system->remaining_time % 60;

    snprintf(line0, sizeof(line0), "     %3lu:%02lu", (unsigned long)minutos, (unsigned long)segundos);
    snprintf(line1, sizeof(line1), "      %3u\xDF" "C", (unsigned int)system->target_temp);
    display_update(line0, line1);
}

void recipesScreen(System* system) {
    char line0[17] = {};
    char line1[17] = {};

    const char* name0 = recipes[system->scroll_top_index].name;
    const char* name1 = recipes[(system->scroll_top_index + 1) % N_RECIPES].name;

    line0[0] = (system->cursor_index == system->scroll_top_index) ? '\x7E' : ' ';
    line1[0] = (system->cursor_index == system->scroll_top_index) ? ' ' : '\x7E';

    get_scroll_window(0, name0, &line0[1], 15);
    get_scroll_window(1, name1, &line1[1], 15);

    display_update(line0, line1);
}

void setQuantityScreen(System* system) {
    char line1[17] = {};

    snprintf(line1, sizeof(line1), "%4u", (unsigned int)system->process.mass);

    display_update(
        "Insira peso(g):",
        line1
    );
}

void processScreen(System* system) {
    if (system->process.stage == PRE_AQUECIMENTO) {
        preAquecimentoScreen(system);
    } else if (system->process.stage == VENTILACAO_COZIMENTO) {
        ventilacaoCozimentoScreen(system);
    } else if (system->process.stage == DESCONGELANDO) {
        descongelandoScreen(system);
    }
}

void preAquecimentoScreen(System* system) {
    char line0[17] = {};
    char line1[17] = {};

    if (system->is_door_open) {
        get_scroll_window(0, "  PORTA ABERTA", line0, 16);
        get_scroll_window(1, "Feche a porta para continuar o processo.", line1, 16);
        display_update(line0, line1);
        return;
    }

    int16_t current_temp = (int16_t)Sensor_getTemperature();

    snprintf(line1, sizeof(line1), "%3d\xDF" "C" " / %3u\xDF" "C", (int)current_temp, (unsigned int)system->target_temp);

    display_update(
        " PRE-AQUECENDO ",
        line1
    );
}

void ventilacaoCozimentoScreen(System* system) {
    char line0[17] = {};
    char line1[17] = {};

    uint32_t minutos = system->remaining_time / 60;
    uint32_t segundos = system->remaining_time % 60;

    snprintf(line0, sizeof(line0), "     %3lu:%02lu", (unsigned long)minutos, (unsigned long)segundos);
    snprintf(line1, sizeof(line1), "      %3u\xDF" "C", (unsigned int)system->target_temp);
    display_update(line0, line1);
}

void descongelandoScreen(System* system) {
    char line0[17] = {};
    char line1[17] = {};

    uint32_t minutos = system->remaining_time / 60;
    uint32_t segundos = system->remaining_time % 60;

    snprintf(line0, sizeof(line0), "Descong.  %2lu:%02lu", (unsigned long)minutos, (unsigned long)segundos);
    snprintf(line1, sizeof(line1), "       50\xDF" "C");
    display_update(line0, line1);
}

static char l0[64] = {};
static char l1[64] = {};
static uint64_t show_message_until = 0;

void showMessage(const char* l0_, const char* l1_, uint16_t duration_ms, System* system) {
    snprintf(l0, sizeof(l0), "%s", l0_ ? l0_ : "");
    snprintf(l1, sizeof(l1), "%s", l1_ ? l1_ : "");

    scroll_reset_all();
    show_message_until = (uint64_t)duration_ms * 1000ULL + time_us_64();
    system->show_message = true;
}

void messageScreen(System* system) {
    if (show_message_until <= time_us_64()) {
        system->show_message = false;
        if (system->stateEvents->drawScreen != NULL) {
            system->stateEvents->drawScreen(system); // Redesenha a tela normal
        }
        return;
    }

    char line0[17] = {};
    char line1[17] = {};

    get_scroll_window(0, l0, line0, 16);
    get_scroll_window(1, l1, line1, 16);

    display_update(line0, line1);
}

#define SCROLL_PAUSE_US 1000000ULL // Tempo parado no início e no fim do texto (1 s)
#define SCROLL_TICK_US   200000ULL // Intervalo entre cada deslocamento de 1 caractere (200 ms)
#define SCROLL_RESET_US  500000ULL // Se ficar mais de 500 ms sem ser chamada, assume reentrada na tela e reseta

typedef struct {
    const char* last_text; // Ponteiro do último texto exibido (usado para detectar troca de texto)
    uint8_t index;         // Índice do primeiro caractere visível na janela atual
    uint8_t len;           // Tamanho total do texto original
    uint64_t next_update;  // Timestamp (us) da próxima movimentação do texto
    uint64_t last_call;    // Timestamp (us) da última chamada (detecta troca/reentrada de tela)
} ScrollState;

static ScrollState scroll_states[2] = {0};

static void get_scroll_window(uint8_t row, const char* text, char* out, uint8_t width) {
    if (row > 1 || text == NULL || out == NULL || width == 0) {
        return;
    }

    ScrollState* s = &scroll_states[row];
    uint64_t now = time_us_64();

    if (text != s->last_text || (now - s->last_call > SCROLL_RESET_US)) {
        s->last_text = text;
        s->len = (uint8_t)strlen(text);
        s->index = 0;
        s->next_update = now + SCROLL_PAUSE_US;
    }
    s->last_call = now;

    if (s->len <= width) {
        snprintf(out, width + 1, "%-*s", width, text);
        return;
    }

    if (now >= s->next_update) {
        s->index++;
        if (s->index + width > s->len) {
            s->index = 0;
        }
        bool at_edge = (s->index == 0 || s->index + width == s->len);
        s->next_update = now + (at_edge ? SCROLL_PAUSE_US : SCROLL_TICK_US);
    }

    memcpy(out, text + s->index, width);
    out[width] = '\0';
}

static void scroll_reset_all(void) {
    scroll_states[0].last_text = NULL;
    scroll_states[1].last_text = NULL;
}

void pausedScreen(System* system) {
    char line0[17] = {};
    char line1[17] = {};

    if (system->process.process_type == UNFREEZE && system->process.stage == ESPERANDO) {
        get_scroll_window(0, "Continuar descongelamento?", line0, 16);
        display_update(line0, "< Sim      N\x02" "o >");
        return;
    }

    uint32_t minutos = system->remaining_time / 60;
    uint32_t segundos = system->remaining_time % 60;

    snprintf(line0, sizeof(line0), "     %3lu:%02lu", (unsigned long)minutos, (unsigned long)segundos);
    
    if (system->waiting_flip) {
        get_scroll_window(1, "Vire o alimento.", line1, 16);
    } else {
        get_scroll_window(1, "Esperando. Pressione play para voltar.", line1, 16);
    }
    
    display_update(line0, line1);
}

void unfreezeScreen(System* system) {
    (void)system;
    display_update("Descongelar", "");
}
