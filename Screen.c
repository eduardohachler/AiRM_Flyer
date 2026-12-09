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
    display_update("", "");
}

void mainScreen(System* system) {
    static char line0[17] = {};
    static char line1[17] = {};

    uint32_t minutos = system->remaining_time / 60;
    uint32_t segundos = system->remaining_time % 60;

    snprintf(line0, sizeof(line0), "      %2lu:%02lu", minutos, segundos);
    snprintf(line1, sizeof(line1), "      %3lu\xDF" "C", system->target_temp);
    display_update(line0, line1);
};

void recipesScreen(System* system) {
    char line0[17] = {};
    char line1[17] = {};

    snprintf(line0, sizeof(line0), " %s", recipes[system->scroll_top_index].name);
    snprintf(line1, sizeof(line1), " %s", recipes[(system->scroll_top_index+1) % N_RECIPES].name);

    if (system->cursor_index == system->scroll_top_index) {
        line0[0] = '\x7E';
    } else {
        line1[0] = '\x7E';
    }

    display_update(line0, line1);
}

void setQuantityScreen(System* system) {
    char line1[17] = {};

    snprintf(line1, sizeof(line1), "%4d", system->process.mass);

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
    } else {
        // TO-DO: O que fazer aqui?
    }
}

void preAquecimentoScreen(System* system) {
    char line0[17] = {};
    char line1[17] = {};

    if (system->is_door_open) {
        get_scroll_window(0, "  PORTA ABERTA", line0, 16);
        get_scroll_window(1, "Feche a porta para continuar o processo.", line1, 16);
        return;
    }
    int16_t current_temp = (int16_t)Sensor_getTemperature();

    snprintf(line1, sizeof(line1), "%3lu\xDF" "C" " / %3lu\xDF" "C", current_temp, system->target_temp);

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

    snprintf(line0, sizeof(line0), "      %2lu:%02lu", minutos, segundos);
    snprintf(line1, sizeof(line1), "      %3lu\xDF" "C", system->target_temp);
    display_update(line0, line1);
}

static char l0[64] = {};
static char l1[64] = {};
uint64_t show_message_until;

void showMessage(const char* l0_, const char* l1_, uint16_t duration_ms, System* system) {
    strcpy(l0, l0_);
    strcpy(l1, l1_);

    scroll_reset_all();
    show_message_until = (uint64_t)duration_ms*1000ULL + time_us_64();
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
#define SCROLL_TICK_US   200000ULL // Intervalo entre cada deslocamento de 1 caractere (400 ms)
#define SCROLL_RESET_US  500000ULL // Se ficar mais de 500 ms sem ser chamada, assume reentrada na tela e reseta

typedef struct {
    const char* last_text; // Ponteiro do último texto exibido (usado para detectar troca de texto)
    uint8_t index;         // Índice do primeiro caractere visível na janela atual
    uint8_t len;           // Tamanho total do texto original
    uint64_t next_update;  // Timestamp (us) da próxima movimentação do texto
    uint64_t last_call;    // Timestamp (us) da última chamada (detecta troca/reentrada de tela)
} ScrollState;

// Um estado independente para cada linha do LCD 16x2 (0 = linha superior, 1 = linha inferior)
static ScrollState scroll_states[2] = {0};

/**
 * Gera uma "janela" de texto deslizante (marquee) para exibição no LCD.
 * Esta função NÃO escreve no hardware: ela apenas preenche o buffer 'out'
 * para ser passado depois ao display_update().
 *
 * Como usar:
 *   - Chame periodicamente dentro da sua função drawScreen() (ex.: a cada 50 ms).
 *   - Se o texto couber em 'width', ele é apenas copiado e preenchido com espaços à direita.
 *   - Se for maior que 'width', desliza 1 caractere por vez, pausando no início e no fim.
 *   - O scroll reseta sozinho quando o ponteiro 'text' muda ou quando a tela fica >500 ms sem atualizar.
 *
 * Parâmetros:
 *   @param row   Linha do LCD (0 ou 1). Permite rolar as duas linhas de forma independente.
 *   @param text  String completa terminada em '\0'.
 *                ATENÇÃO: deve apontar para endereço fixo/estável (ex.: string literal ou
 *                struct em array global/const), pois a troca de texto é detectada comparando
 *                o endereço do ponteiro, não o conteúdo.
 *   @param out   Buffer de destino que receberá exatamente 'width' caracteres + '\0'.
 *                Deve ter capacidade mínima de (width + 1) bytes.
 *                Dica: para reservar a 1ª coluna para uma seta/ícone, preencha out[0] antes
 *                e passe o deslocamento (&buffer[1]) com width = 15.
 *   @param width Quantidade de colunas visíveis disponíveis para o texto (normalmente 16,
 *                ou 15 se 1 coluna da linha estiver ocupada por indicador/cursor).
 */
static void get_scroll_window(uint8_t row, const char* text, char* out, uint8_t width) {
    if (row > 1 || text == NULL || out == NULL || width == 0) {
        return;
    }

    ScrollState* s = &scroll_states[row];
    uint64_t now = time_us_64();

    // Detecta troca de texto ou retorno para esta tela após uma pausa longa
    if (text != s->last_text || (now - s->last_call > SCROLL_RESET_US)) {
        s->last_text = text;
        s->len = (uint8_t)strlen(text);
        s->index = 0;
        s->next_update = now + SCROLL_PAUSE_US; // Começa pausado para o usuário ler o início
    }
    s->last_call = now;

    // Texto curto: não precisa rolar; copia e completa com espaços até atingir 'width'
    if (s->len <= width) {
        snprintf(out, width + 1, "%-*s", width, text);
        return;
    }

    // Avança a janela quando atingir o tempo programado
    if (now >= s->next_update) {
        s->index++;

        // Passou do final do texto: volta para o começo
        if (s->index + width > s->len) {
            s->index = 0;
        }

        // Pausa mais longa no início (index == 0) e no fim (index + width == len)
        bool at_edge = (s->index == 0 || s->index + width == s->len);
        s->next_update = now + (at_edge ? SCROLL_PAUSE_US : SCROLL_TICK_US);
    }

    // Copia exatamente 'width' caracteres a partir de 'index' e fecha a string com '\0'
    memcpy(out, text + s->index, width);
    out[width] = '\0';
}

static void scroll_reset_all(void) {
    scroll_states[0].last_text = NULL;
    scroll_states[1].last_text = NULL;
}

void pausedScreen(System* system) {
    static char line0[17] = {};
    static char line1[17] = {};

    if (system->process.process_type == UNFREEZE && system->process.stage == ESPERANDO) {
        get_scroll_window(0, "Continuar descongelamento?", line0, 16);
        display_update(line0, "< Sim      N\x02" "o >");
        return;
    }

    uint32_t minutos = system->remaining_time / 60;
    uint32_t segundos = system->remaining_time % 60;

    snprintf(line0, sizeof(line0), "      %2lu:%02lu", minutos, segundos);
    snprintf(line1, sizeof(line1), "Esperando. Pressione play para voltar.");
    display_update(line0, line1);
}

void unfreezeScreen(System* system) {
    display_update("Descongelar", "");
}