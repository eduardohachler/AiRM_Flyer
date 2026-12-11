#pragma once

#define DEBUG

// 1 = UART nos pinos (Wokwi) | 0 = USB Serial (Placa física)
#define DEBUG_USE_WOKWI 0

// Pinos da UART usados no modo Wokwi
#define DEBUG_UART_ID   uart0
#define DEBUG_UART_BAUD 115200
#define DEBUG_UART_TX   0
#define DEBUG_UART_RX   1

#ifdef DEBUG
    void Debug_init(void);
    void Debug_printf(const char *fmt, ...);
#else
    #define Debug_init()      ((void)0)
    #define Debug_printf(...) ((void)0)
#endif