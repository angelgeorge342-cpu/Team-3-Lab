/**
 * @file    uart.c
 * @brief   Interrupt-driven USART1 driver (register level, no HAL).
 *
 * Reception : every received byte raises the RXNE interrupt. The ISR copies
 *             it from RDR into a ring buffer that the main loop drains.
 * Transmit  : uart_write_byte() places bytes in a ring buffer and enables the
 *             TXE interrupt. The ISR feeds TDR one byte at a time and turns the
 *             TXE interrupt off again once the buffer is empty.
 *
 * Each ring buffer has one producer and one consumer (main loop and ISR), so
 * the head index is only written by the producer and the tail index only by
 * the consumer. 32-bit index writes are atomic on the Cortex-M4.
 */
#include "stm32l4xx.h"
#include "uart.h"

/* ----------------------------------------------------------------------- */
/* Ring buffers                                                            */
/* ----------------------------------------------------------------------- */
static volatile uint8_t  rx_buf[UART_RX_BUF_SIZE];
static volatile uint32_t rx_head;   /* written by ISR       */
static volatile uint32_t rx_tail;   /* written by main loop */

static volatile uint8_t  tx_buf[UART_TX_BUF_SIZE];
static volatile uint32_t tx_head;   /* written by main loop */
static volatile uint32_t tx_tail;   /* written by ISR       */

static volatile uart_stats_t stats;

/* ----------------------------------------------------------------------- */
/* Initialisation                                                          */
/* ----------------------------------------------------------------------- */
void uart_init(void)
{
    /* 1. Clocks: GPIOB on AHB2, USART1 on APB2. */
    RCC->AHB2ENR |= RCC_AHB2ENR_GPIOBEN;
    RCC->APB2ENR |= RCC_APB2ENR_USART1EN;
    (void)RCC->APB2ENR;                       /* read back: wait for clock */

    /* 2. Select HSI16 as the USART1 kernel clock (USART1SEL = 0b10) so the
     *    baud rate does not depend on the system clock setting.           */
    RCC->CCIPR = (RCC->CCIPR & ~RCC_CCIPR_USART1SEL) | RCC_CCIPR_USART1SEL_1;

    /* 3. PB6 (TX) and PB7 (RX): alternate function 7 = USART1.            */
    GPIOB->MODER   &= ~(GPIO_MODER_MODE6 | GPIO_MODER_MODE7);
    GPIOB->MODER   |=  (2U << GPIO_MODER_MODE6_Pos) | (2U << GPIO_MODER_MODE7_Pos);
    GPIOB->OTYPER  &= ~(GPIO_OTYPER_OT6 | GPIO_OTYPER_OT7);          /* push-pull  */
    GPIOB->OSPEEDR |=  (3U << GPIO_OSPEEDR_OSPEED6_Pos) |
                       (3U << GPIO_OSPEEDR_OSPEED7_Pos);              /* very high  */
    GPIOB->PUPDR   &= ~(GPIO_PUPDR_PUPD6 | GPIO_PUPDR_PUPD7);
    GPIOB->PUPDR   |=  (1U << GPIO_PUPDR_PUPD7_Pos);                 /* RX pull-up */
    GPIOB->AFR[0]  &= ~(GPIO_AFRL_AFSEL6 | GPIO_AFRL_AFSEL7);
    GPIOB->AFR[0]  |=  (7U << GPIO_AFRL_AFSEL6_Pos) | (7U << GPIO_AFRL_AFSEL7_Pos);

    /* 4. USART1 must be disabled (UE = 0) while it is configured.         */
    USART1->CR1 = 0;
    USART1->CR2 = 0;                 /* 1 stop bit                         */
    USART1->CR3 = 0;                 /* no flow control, FIFO disabled     */

    /* 5. Baud rate, oversampling by 16: BRR = f_ck / baud (rounded).
     *    16 000 000 / 115 200 = 138.9 -> 139, actual 115 108 baud (-0.08 %). */
    USART1->BRR = (UART_KERNEL_CLK_HZ + UART_BAUDRATE / 2U) / UART_BAUDRATE;

    /* 6. 8 data bits (M1:M0 = 00), no parity, enable TX, RX and the
     *    receive interrupt, then enable the peripheral.                   */
    USART1->CR1 = USART_CR1_TE | USART_CR1_RE | USART_CR1_RXNEIE_RXFNEIE;
    USART1->CR1 |= USART_CR1_UE;

    /* 7. Wait until the transmitter and receiver report that they are ready. */
    while ((USART1->ISR & (USART_ISR_TEACK | USART_ISR_REACK)) !=
           (USART_ISR_TEACK | USART_ISR_REACK)) { }

    /* 8. NVIC: enable the USART1 interrupt line (IRQ 37).                  */
    NVIC_SetPriority(USART1_IRQn, 1);
    NVIC_ClearPendingIRQ(USART1_IRQn);
    NVIC_EnableIRQ(USART1_IRQn);
}

/* ----------------------------------------------------------------------- */
/* Interrupt service routine (name matches the vector table entry)         */
/* ----------------------------------------------------------------------- */
void USART1_IRQHandler(void)
{
    uint32_t isr = USART1->ISR;

    /* Receive errors. RDR still holds a byte when ORE is set, so it is read
     * below; the flags themselves are cleared through ICR.                */
    if (isr & (USART_ISR_ORE | USART_ISR_FE | USART_ISR_NE)) {
        if (isr & USART_ISR_ORE) { stats.overruns++;     }
        if (isr & USART_ISR_FE)  { stats.framing_errs++; }
        if (isr & USART_ISR_NE)  { stats.noise_errs++;   }
        USART1->ICR = USART_ICR_ORECF | USART_ICR_FECF | USART_ICR_NECF;
    }

    /* Byte received: reading RDR also clears RXNE.                         */
    if (isr & USART_ISR_RXNE_RXFNE) {
        uint8_t  byte = (uint8_t)USART1->RDR;
        uint32_t next = (rx_head + 1U) & (UART_RX_BUF_SIZE - 1U);
        if (next != rx_tail) {
            rx_buf[rx_head] = byte;
            rx_head = next;
            stats.rx_bytes++;
        } else {
            stats.rx_dropped++;                 /* buffer full: drop byte   */
        }
    }

    /* Transmit register empty and TX interrupt enabled: send next byte.    */
    if ((USART1->CR1 & USART_CR1_TXEIE_TXFNFIE) && (isr & USART_ISR_TXE_TXFNF)) {
        if (tx_tail != tx_head) {
            USART1->TDR = tx_buf[tx_tail];      /* writing TDR clears TXE   */
            tx_tail = (tx_tail + 1U) & (UART_TX_BUF_SIZE - 1U);
            stats.tx_bytes++;
        } else {
            USART1->CR1 &= ~USART_CR1_TXEIE_TXFNFIE;   /* nothing left      */
        }
    }
}

/* ----------------------------------------------------------------------- */
/* Application interface                                                   */
/* ----------------------------------------------------------------------- */
bool uart_read_byte(uint8_t *byte)
{
    if (rx_tail == rx_head) {
        return false;                           /* nothing received        */
    }
    *byte = rx_buf[rx_tail];
    rx_tail = (rx_tail + 1U) & (UART_RX_BUF_SIZE - 1U);
    return true;
}

void uart_write_byte(uint8_t byte)
{
    uint32_t next = (tx_head + 1U) & (UART_TX_BUF_SIZE - 1U);

    /* Buffer full: wait for the ISR to free a slot. */
    while (next == tx_tail) { }

    tx_buf[tx_head] = byte;
    tx_head = next;

    /* Enable the TXE interrupt. CR1 is also written by the ISR, so the
     * read-modify-write is done with interrupts briefly masked.            */
    __disable_irq();
    USART1->CR1 |= USART_CR1_TXEIE_TXFNFIE;
    __enable_irq();
}

void uart_write_str(const char *s)
{
    while (*s != '\0') {
        uart_write_byte((uint8_t)*s++);
    }
}

void uart_write_uint(uint32_t value)
{
    char digits[10];
    int  n = 0;

    do {
        digits[n++] = (char)('0' + (value % 10U));
        value /= 10U;
    } while (value != 0U);

    while (n > 0) {
        uart_write_byte((uint8_t)digits[--n]);
    }
}

const volatile uart_stats_t *uart_get_stats(void)
{
    return &stats;
}
