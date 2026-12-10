/**
 * @file    uart.h
 * @brief   Interrupt-driven USART1 driver (register level, no HAL).
 *
 * Board : B-L4S5I-IOT01A (STM32L4S5VIT6)
 * Port  : USART1, PB6 = TX, PB7 = RX (AF7), routed to the ST-LINK
 *         virtual COM port on the USB connector CN7.
 * Format: 115200 baud, 8 data bits, no parity, 1 stop bit (8N1).
 */
#ifndef UART_H
#define UART_H

#include <stdint.h>
#include <stdbool.h>

#define UART_BAUDRATE      115200U
#define UART_KERNEL_CLK_HZ 16000000U   /* USART1 clocked from HSI16 */

#define UART_RX_BUF_SIZE   128U        /* must be a power of two */
#define UART_TX_BUF_SIZE   256U        /* must be a power of two */

/* Statistics, updated inside the ISR. */
typedef struct {
    uint32_t rx_bytes;      /* bytes received                       */
    uint32_t tx_bytes;      /* bytes transmitted                    */
    uint32_t rx_dropped;    /* bytes lost because the RX buffer was full */
    uint32_t overruns;      /* hardware overrun errors (ORE)        */
    uint32_t framing_errs;  /* framing errors (FE)                  */
    uint32_t noise_errs;    /* noise errors (NE)                    */
} uart_stats_t;

void uart_init(void);
bool uart_read_byte(uint8_t *byte);      /* non-blocking, true if a byte was read */
void uart_write_byte(uint8_t byte);      /* queues a byte, waits only if TX buffer is full */
void uart_write_str(const char *s);
void uart_write_uint(uint32_t value);
const volatile uart_stats_t *uart_get_stats(void);

#endif /* UART_H */
