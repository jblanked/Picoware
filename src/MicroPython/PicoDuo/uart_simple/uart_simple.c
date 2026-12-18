#include "uart_simple.h"
#include "hardware/uart.h"
#include "hardware/dma.h"
#include "hardware/regs/uart.h"
#include <stdlib.h>
#include <string.h>
#include "py/runtime.h"

static uart_simple_t *uart_instance;
static uart_inst_t *uart_simple_irq_uart = uart0;

static void uart_simple_on_uart_rx()
{
    uart_simple_t *uart = uart_instance;
    if (uart == NULL || !uart->initialized)
    {
        // Nothing to drain, so drop the latched status instead: leaving it set
        // keeps the interrupt asserted and re-enters this handler forever.
        uart_get_hw(uart_simple_irq_uart)->icr = UART_UARTICR_BITS;
        return;
    }

    uart_get_hw(uart->uart_id)->icr = UART_UARTICR_BITS;

    while (uart_is_readable(uart->uart_id))
    {
        uint8_t ch = uart_getc(uart->uart_id);
        if (uart->buffer_read < UART_SIMPLE_MAX_CHARS - 1)
        {
            uart->buffer[uart->buffer_read] = ch;
            uart->buffer[uart->buffer_read + 1] = '\0';
        }
        uart->buffer_read++;
    }
    if (uart->callback)
    {
        uart->callback();
    }
}

// The handler runs in interrupt context and the only references live in C
// statics, which the MicroPython GC does not scan. A GC-heap allocation would
// be freed and reused underneath the ISR, so the instance is static instead.
static uart_simple_t uart_simple_storage;
static bool uart_simple_storage_used = false;

uart_simple_t *uart_simple_alloc(void)
{
    if (uart_simple_storage_used)
    {
        return NULL;
    }
    uart_simple_storage_used = true;
    uart_simple_t *uart = &uart_simple_storage;
    uart->baud_rate = UART_SIMPLE_DEFAULT_BAUD_RATE;
    uart->buffer[0] = '\0';
    uart->buffer_read = 0;
    uart->callback = NULL;
    uart->initialized = true;
    uart->irq_id = UART0_IRQ;
    uart->rx_pin = UART_SIMPLE_DEFAULT_RX_PIN;
    uart->tx_pin = UART_SIMPLE_DEFAULT_TX_PIN;
    uart->uart_id = UART_SIMPLE_DEFAULT_UART_ID;
    return uart;
}

bool uart_simple_data_available(uart_simple_t *uart)
{
    if (!uart || !uart->initialized)
    {
        return false;
    }
    return uart->buffer_read > 0;
}

void uart_simple_deinit(uart_simple_t *uart)
{
    if (uart)
    {
        // Take the interrupt down before touching the FIFO: disabling the
        // FIFO flushes it while the interrupt output is still enabled.
        uart_set_irq_enables(uart->uart_id, false, false);
        irq_set_enabled(uart->irq_id, false);
        uart_get_hw(uart->uart_id)->icr = UART_UARTICR_BITS;

        uart->initialized = false;
        uart_instance = NULL;

        uart_set_fifo_enabled(uart->uart_id, false);
        if (uart == &uart_simple_storage)
        {
            uart_simple_storage_used = false;
        }
    }
}

bool uart_simple_init(uart_simple_t *uart)
{
    if (!uart || !uart->initialized)
    {
        return false;
    }
    uart->irq_id = uart->uart_id == uart0 ? UART0_IRQ : UART1_IRQ;
    uart_simple_irq_uart = uart->uart_id;

    uart_init(uart->uart_id, uart->baud_rate);
    gpio_set_function(uart->tx_pin, UART_FUNCSEL_NUM(uart->uart_id, uart->tx_pin));
    gpio_set_function(uart->rx_pin, UART_FUNCSEL_NUM(uart->uart_id, uart->rx_pin));
    uart_set_hw_flow(uart->uart_id, false, false);
    uart_set_fifo_enabled(uart->uart_id, true);

    uart_instance = uart;
    uart_get_hw(uart->uart_id)->icr = UART_UARTICR_BITS;
    irq_set_exclusive_handler(uart->irq_id, uart_simple_on_uart_rx);
    uart_set_irq_enables(uart->uart_id, true, false);
    irq_set_enabled(uart->irq_id, true);
    return true;
}

void uart_simple_print(uart_simple_t *uart, char c)
{
    if (!uart || !uart->initialized)
    {
        return;
    }
    uart_putc(uart->uart_id, c);
}

void uart_simple_println(uart_simple_t *uart, const char *data)
{
    if (!uart || !uart->initialized)
    {
        return;
    }
    uart_write_blocking(uart->uart_id, data, strlen(data));
    uart_putc(uart->uart_id, '\n');
}

void uart_simple_reset(uart_simple_t *uart)
{
    if (!uart || !uart->initialized)
    {
        return;
    }
    uart->buffer[0] = '\0';
    uart->buffer_read = 0;
}

void uart_simple_write(uart_simple_t *uart, void *data, size_t size)
{
    if (!uart || !uart->initialized)
        return;

    // Make sure FIFO is enabled for best DMA throughput
    int chan = dma_claim_unused_channel(true);
    dma_channel_config c = dma_channel_get_default_config(chan);
    channel_config_set_transfer_data_size(&c, DMA_SIZE_8);
    channel_config_set_read_increment(&c, true);
    channel_config_set_write_increment(&c, false);
    channel_config_set_dreq(&c, uart->uart_id == uart0 ? DREQ_UART0_TX : DREQ_UART1_TX);

    dma_channel_configure(chan, &c,
                          &uart_get_hw(uart->uart_id)->dr,
                          data, size,
                          true);

    dma_channel_wait_for_finish_blocking(chan);
    dma_channel_unclaim(chan);
}