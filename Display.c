#include "Display.h"
#include "pico/stdlib.h"
#include "pico/mutex.h"
#include <string.h>
#include <stdio.h>

static const uint8_t CHAR_CEDILHA[8] = {
    0b00000,
    0b00000,
    0b01110,
    0b10000,
    0b10000,
    0b01110,
    0b00100,
    0b01000
};

static const uint8_t CHAR_A_TIL[8] = {
    0b01101,
    0b10010,
    0b01110,
    0b00001,
    0b01111,
    0b10001,
    0b01111,
    0b00000
};

void lcd_create_char(uint8_t slot, const uint8_t bitmap[8]);

static uint8_t lcd_backlight = 0x00;
static bool power_dirty = false;
static bool power_target = false;

// Pinos do LCD
// Bit  7  6  5  4  3  2  1  0
// LCD  D7 D6 D5 D4 BL EN RW RS
#define LCD_BACKLIGHT 0b1000

#ifdef LCD_USE_I2C
    #include "hardware/i2c.h"

   
    #define LCD_ENABLE 0b100

    static void lcd_hw_init(void) {
        // Liga o periférico de hardware I2C e configura o clock do 
        // barramento para 100kHz.
        i2c_init(LCD_I2C_PORT, 100*1000); 

        // No RP2350, cada pino tem um multiplexador interno.
        // gpio_set_function() desconecta o pino do modo GPIO comum (SIO)
        // e entrega o controle físico dele ao periférico de hardware I2C.
        gpio_set_function(LCD_PIN_SDA, GPIO_FUNC_I2C);
        gpio_set_function(LCD_PIN_SCL, GPIO_FUNC_I2C);

        // Ativa resistores de pull-up internos no SDA e  SCL
        gpio_pull_up(LCD_PIN_SDA);
        gpio_pull_up(LCD_PIN_SCL);
    }

    static void lcd_write_nibble(uint8_t nibble, bool is_data) {
        uint8_t data = ((nibble & 0x0f) << 4) | (is_data ? 0b1 : 0b0) | lcd_backlight;
        uint8_t buf[2] = {
            data | LCD_ENABLE,
            data & ~LCD_ENABLE
        };

        i2c_write_blocking(LCD_I2C_PORT, LCD_I2C_ADDR, buf, 2, false);
    }

#else
    static void lcd_hw_init(void) {
        // 'uint' é um typedef do Pico SDK para 'unsigned int' (padrão em todas as funções de pino)
        const uint pins[] = {
            LCD_PIN_RS, LCD_PIN_E,
            LCD_PIN_D4, LCD_PIN_D5, LCD_PIN_D6, LCD_PIN_D7,
            LCD_PIN_BL
        };

        for (int i = 0; i < 7; i++) {
            // Inicializa o pino no modo GPIO controlado por software (SIO),
            // zera o valor de saída e o configura inicialmente como entrada.
            gpio_init(pins[i]);

            // Define a direção do pino: GPIO_OUT (saída) ou GPIO_IN (entrada).
            gpio_set_dir(pins[i], GPIO_OUT);

            // Escreve nível lógico no pino: 0 = LOW (0 V), diferente de 0 = HIGH (3,3 V).
            gpio_put(pins[i], 0);
        }
    }

    static void lcd_write_nibble(uint8_t nibble, bool is_data) {
        // Escreve o nível lógico em cada pino individualmente (0 ou 1)
        gpio_put(LCD_PIN_RS, is_data);
        gpio_put(LCD_PIN_D4, (nibble >> 0) & 1);
        gpio_put(LCD_PIN_D5, (nibble >> 1) & 1);
        gpio_put(LCD_PIN_D6, (nibble >> 2) & 1);
        gpio_put(LCD_PIN_D7, (nibble >> 3) & 1);

        // Gera o pulso no pino Enable (E) para o HD44780 amostrar D4..D7
        gpio_put(LCD_PIN_E, 1);
        sleep_us(5);    // Pausa de 5 µs (tempo mínimo de pulso do HD44780 é ~450 ns)
        gpio_put(LCD_PIN_E, 0);
        sleep_us(50);   // Pausa de 50 µs (tempo para o LCD processar o comando interno)
    }
#endif

// ==========================================
// PROTOCOLO HD44780 (independente do Pico SDK, só usa sleep_ms)
// ==========================================

static void lcd_send_byte(uint8_t val, bool is_data) {
    lcd_write_nibble(val >> 4, is_data);   // Envia os 4 bits mais significativos
    lcd_write_nibble(val & 0x0F, is_data); // Envia os 4 bits menos significativos
}

void lcd_clear(void) {
    lcd_send_byte(0x01, false);
    // Pausa de 2 milissegundos (o comando Clear Display do HD44780 leva ~1,52 ms)
    sleep_ms(2);
}

void lcd_set_cursor(uint8_t row, uint8_t col) {
    uint8_t addr = (row == 0) ? (0x80 + col) : (0xC0 + col);
    lcd_send_byte(addr, false);
}

void lcd_print(const char *str) {
    while (*str) {
        lcd_send_byte((uint8_t)*str++, true);
    }
}

void display_init(void) {
    lcd_hw_init();
    sleep_ms(50); // Aguarda a estabilização da alimentação do LCD após ligar (> 40 ms)

    // Sequência obrigatória do datasheet do HD44780 para forçar entrada em 4 bits
    lcd_write_nibble(0x03, false);
    sleep_ms(5);
    lcd_write_nibble(0x03, false);
    sleep_us(150);
    lcd_write_nibble(0x03, false);
    lcd_write_nibble(0x02, false);

    // Comandos finais de configuração
    lcd_send_byte(0x28, false); // 4 bits, 2 linhas, fonte 5x8
    lcd_send_byte(0x08, false); // Display desligado, cursor desligado
    lcd_send_byte(0x06, false); // Incrementa o cursor automaticamente para a direita
    lcd_clear();

    // No final de display_init():
    lcd_create_char(1, CHAR_CEDILHA); // Acessado com "\x01"
    lcd_create_char(2, CHAR_A_TIL);   // Acessado com "\x02"

    // Isso aqui é pra evitar aparecer coisa aleatória ao ligar o backlight
    lcd_send_byte(0x01, false); 
    sleep_ms(2);                
    lcd_send_byte(0x08, false);
}

static mutex_t lcd_mutex;
static char linha0[17] = "AiRM Flyer      ";
static char linha1[17] = "Iniciando...    ";
static volatile bool tela_dirty = true;

void display_init_sync(void) {
    mutex_init(&lcd_mutex);
}

void display_update(const char *l0, const char *l1) {
    char tmp0[17];
    char tmp1[17];
    snprintf(tmp0, sizeof(tmp0), "%-16.16s", l0);
    snprintf(tmp1, sizeof(tmp1), "%-16.16s", l1);

    mutex_enter_blocking(&lcd_mutex);
    if (strcmp(linha0, tmp0) != 0 || strcmp(linha1, tmp1) != 0) {
        memcpy(linha0, tmp0, sizeof(linha0));
        memcpy(linha1, tmp1, sizeof(linha1));
        tela_dirty = true;
    }
    mutex_exit(&lcd_mutex);
}


void display_process(void) {
    static char copia0[17];
    static char copia1[17];

    bool do_power = false;
    bool target_on = false;
    bool do_text = false;

    // Leitura rápida das flags e buffers dentro do mutex
    mutex_enter_blocking(&lcd_mutex);
    if (power_dirty) {
        do_power = true;
        target_on = power_target;
        power_dirty = false;
    }
    if (tela_dirty) {
        memcpy(copia0, linha0, sizeof(copia0));
        memcpy(copia1, linha1, sizeof(copia1));
        do_text = true;
        tela_dirty = false;
    }
    mutex_exit(&lcd_mutex);

    if (!do_power && !do_text) {
        return;
    }
    
    // Se vai DESLIGAR, apaga antes de qualquer escrita
    if (do_power && !target_on) {
        lcd_backlight = 0x00;
        #ifndef LCD_USE_I2C
        gpio_put(LCD_PIN_BL, 0);
        #endif
        lcd_send_byte(0x08, false);
    }

    // Escreve na DDRAM (ao ligar, atualiza a memória ainda apagado)
    if (do_text) {
        lcd_set_cursor(0, 0);
        lcd_print(copia0);
        lcd_set_cursor(1, 0);
        lcd_print(copia1);
    }

    // Se vai LIGAR, acende só depois de a tela home já estar pronta na DDRAM
    if (do_power && target_on) {
        lcd_backlight = LCD_BACKLIGHT;
        #ifndef LCD_USE_I2C
        gpio_put(LCD_PIN_BL, 1);
        #endif
        lcd_send_byte(0x0C, false);
    }
}

void lcd_create_char(uint8_t slot, const uint8_t bitmap[8]) {
    slot &= 0x07; // Slots válidos: 0 a 7
    lcd_send_byte(0x40 | (slot << 3), false); // Aponta para a CGRAM
    for (int i = 0; i < 8; i++) {
        lcd_send_byte(bitmap[i], true);
    }
    lcd_set_cursor(0, 0); // Volta a apontar para a DDRAM (tela)
}

void display_turn_off(void) {
    mutex_enter_blocking(&lcd_mutex);
    power_target = false;
    power_dirty = true;
    mutex_exit(&lcd_mutex);
}

void display_turn_on(void) {
    mutex_enter_blocking(&lcd_mutex);
    power_target = true;
    power_dirty = true;
    mutex_exit(&lcd_mutex);
}