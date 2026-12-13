#pragma once
#include <stdio.h>
#include "pico/stdlib.h"

#ifdef __cplusplus
extern "C"
{
#endif

#define UART_SIMPLE_MAX_CHARS 256
#define UART_SIMPLE_DEFAULT_BAUD_RATE 115200
#define UART_SIMPLE_DEFAULT_UART_ID uart0
#define UART_SIMPLE_DEFAULT_TX_PIN 0
#define UART_SIMPLE_DEFAULT_RX_PIN 1

    typedef struct
    {
        uint32_t baud_rate;
        uint8_t buffer[UART_SIMPLE_MAX_CHARS];
        size_t buffer_read;
        bool initialized;
        int irq_id;
        void (*callback)(void);
        uint8_t rx_pin;
        uint8_t tx_pin;
        uart_inst_t *uart_id;
    } uart_simple_t;

    uart_simple_t *uart_simple_alloc(void);                               // claims the static instance (NULL if already in use) and sets default values
    bool uart_simple_data_available(uart_simple_t *uart);                 // returns true if data is available to read
    void uart_simple_deinit(uart_simple_t *uart);                         // deinitializes the uart and releases the static instance
    bool uart_simple_init(uart_simple_t *uart);                           // initializes the uart
    void uart_simple_print(uart_simple_t *uart, char c);                  // prints a single character
    void uart_simple_println(uart_simple_t *uart, const char *data);      // prints a string followed by a newline
    void uart_simple_reset(uart_simple_t *uart);                          // resets the uart buffer and read position
    void uart_simple_write(uart_simple_t *uart, void *data, size_t size); // writes raw data to the uart

#ifdef __cplusplus
}
#endif

/* Example usage:

#include <stdio.h>
#include "pico/stdlib.h"
#include "uart_simple.h"

uart_simple_t *uart = NULL;

void on_uart_rx()
{
    if (uart)
    {
        uart_simple_write(uart, uart->buffer, uart->buffer_read);
        uart->buffer[0] = '\0';
        uart->buffer_read = 0;
    }
}

int main()
{
    uart = uart_simple_alloc();
    if (!uart)
    {
        return 1;
    }

    uart->callback = on_uart_rx;
    uart_simple_init(uart);
    sleep_ms(100);
    uart_simple_println(uart, "Hello, UART!");
    uint8_t test[] = {0xFF, 0x00, 0x00, 0xFF, 0x00};
    uart_simple_write(uart, test, sizeof(test));
    while (true)
    {
        tight_loop_contents();
    }
    uart_simple_println(uart, "Goodbye, UART!");
    uart_simple_deinit(uart);
    return 0;
}

*/