/**
 * @file    i2c_link.c
 * @brief   I2C1 driver for the board-to-board link (register level).
 *
 * The STM32L4 I2C peripheral generates START, address, ACK/NACK and STOP
 * itself. The master side only loads CR2 (address, byte count, direction)
 * and moves bytes through TXDR / RXDR. The slave side answers its own
 * address (OAR1) and is driven by interrupts.
 */
#include "stm32l4xx.h"
#include "i2c_link.h"
#include "board.h"

#define LINK_TIMINGR    0x3042C3C7U   /* 10 kHz with a 16 MHz kernel clock (RM0432):
                                         PRESC=3, SCLDEL=4, SDADEL=2, SCLH=0xC3, SCLL=0xC7 */
#define FLAG_TIMEOUT_MS 50U
#define SLAVE_BUF_SIZE  40U

/* ======================================================================= */
/* Common set-up                                                            */
/* ======================================================================= */
static void link_clock_and_reset(void)
{
    RCC->AHB2ENR  |= RCC_AHB2ENR_GPIOBEN;
    RCC->APB1ENR1 |= RCC_APB1ENR1_I2C1EN;
    RCC->APB1RSTR1 |=  RCC_APB1RSTR1_I2C1RST;      /* start from a clean state */
    RCC->APB1RSTR1 &= ~RCC_APB1RSTR1_I2C1RST;
    RCC->CCIPR = (RCC->CCIPR & ~RCC_CCIPR_I2C1SEL) | RCC_CCIPR_I2C1SEL_1;  /* HSI16 */
}

static void link_pins_af(void)
{
    /* PB8 (SCL), PB9 (SDA): AF4, open-drain, internal pull-up */
    GPIOB->OTYPER  |= GPIO_OTYPER_OT8 | GPIO_OTYPER_OT9;
    GPIOB->PUPDR    = (GPIOB->PUPDR & ~(GPIO_PUPDR_PUPD8 | GPIO_PUPDR_PUPD9))
                    | (1U << GPIO_PUPDR_PUPD8_Pos) | (1U << GPIO_PUPDR_PUPD9_Pos);
    GPIOB->AFR[1]   = (GPIOB->AFR[1] & ~(GPIO_AFRH_AFSEL8 | GPIO_AFRH_AFSEL9))
                    | (4U << GPIO_AFRH_AFSEL8_Pos) | (4U << GPIO_AFRH_AFSEL9_Pos);
    GPIOB->MODER    = (GPIOB->MODER & ~(GPIO_MODER_MODE8 | GPIO_MODER_MODE9))
                    | (2U << GPIO_MODER_MODE8_Pos) | (2U << GPIO_MODER_MODE9_Pos);
}

static void short_delay(void)
{
    for (volatile int i = 0; i < 400; i++) { }     /* about 50 us */
}

/* Bus recovery: if a board was reset in the middle of a transfer, the
 * other board may still hold SDA low. Clock SCL by hand (up to 9 pulses)
 * until SDA is released, then send a STOP.                               */
static void link_bus_recover(void)
{
    GPIOB->OTYPER |= GPIO_OTYPER_OT8 | GPIO_OTYPER_OT9;
    GPIOB->PUPDR   = (GPIOB->PUPDR & ~(GPIO_PUPDR_PUPD8 | GPIO_PUPDR_PUPD9))
                   | (1U << GPIO_PUPDR_PUPD8_Pos) | (1U << GPIO_PUPDR_PUPD9_Pos);
    GPIOB->BSRR    = GPIO_BSRR_BS8 | GPIO_BSRR_BS9;
    GPIOB->MODER   = (GPIOB->MODER & ~(GPIO_MODER_MODE8 | GPIO_MODER_MODE9))
                   | (1U << GPIO_MODER_MODE8_Pos) | (1U << GPIO_MODER_MODE9_Pos);
    short_delay();
    for (int i = 0; i < 9 && (GPIOB->IDR & GPIO_IDR_ID9) == 0U; i++) {
        GPIOB->BRR  = GPIO_BRR_BR8;  short_delay();
        GPIOB->BSRR = GPIO_BSRR_BS8; short_delay();
    }
    GPIOB->BRR  = GPIO_BRR_BR8;  short_delay();       /* STOP: SDA low -> high */
    GPIOB->BRR  = GPIO_BRR_BR9;  short_delay();       /* while SCL is high     */
    GPIOB->BSRR = GPIO_BSRR_BS8; short_delay();
    GPIOB->BSRR = GPIO_BSRR_BS9; short_delay();
}

/* ======================================================================= */
/* Controller: I2C master                                                   */
/* ======================================================================= */
void i2c_link_master_init(void)
{
    link_clock_and_reset();
    link_bus_recover();
    link_pins_af();
    I2C1->CR1     = 0;
    I2C1->TIMINGR = LINK_TIMINGR;
    I2C1->CR1     = I2C_CR1_PE;
}

/* Wait for 'flag'. Returns false on NACK (no device / not ready) or timeout. */
static bool wait_flag(uint32_t flag)
{
    uint32_t start = millis();
    while ((I2C1->ISR & flag) == 0U) {
        if (I2C1->ISR & I2C_ISR_NACKF) {
            I2C1->ICR = I2C_ICR_NACKCF;
            uint32_t t = millis();
            while ((I2C1->ISR & I2C_ISR_STOPF) == 0U && (millis() - t) < FLAG_TIMEOUT_MS) { }
            I2C1->ICR = I2C_ICR_STOPCF;
            return false;
        }
        if ((millis() - start) > FLAG_TIMEOUT_MS) {
            I2C1->CR1 &= ~I2C_CR1_PE;                 /* reset the state machine */
            (void)I2C1->CR1;
            I2C1->CR1 |= I2C_CR1_PE;
            return false;
        }
    }
    return true;
}

bool i2c_link_write(uint8_t addr, const uint8_t *data, uint32_t len)
{
    if (len == 0U || len > 255U) { return false; }
    I2C1->CR2 = ((uint32_t)addr << 1) | (len << I2C_CR2_NBYTES_Pos)
              | I2C_CR2_AUTOEND | I2C_CR2_START;
    for (uint32_t i = 0; i < len; i++) {
        if (!wait_flag(I2C_ISR_TXIS)) { return false; }
        I2C1->TXDR = data[i];
    }
    if (!wait_flag(I2C_ISR_STOPF)) { return false; }
    I2C1->ICR = I2C_ICR_STOPCF;
    return true;
}

bool i2c_link_read(uint8_t addr, uint8_t *data, uint32_t len)
{
    if (len == 0U || len > 255U) { return false; }
    I2C1->CR2 = ((uint32_t)addr << 1) | I2C_CR2_RD_WRN | (len << I2C_CR2_NBYTES_Pos)
              | I2C_CR2_AUTOEND | I2C_CR2_START;
    for (uint32_t i = 0; i < len; i++) {
        if (!wait_flag(I2C_ISR_RXNE)) { return false; }
        data[i] = (uint8_t)I2C1->RXDR;
    }
    if (!wait_flag(I2C_ISR_STOPF)) { return false; }
    I2C1->ICR = I2C_ICR_STOPCF;
    return true;
}

/* ======================================================================= */
/* Responder: I2C slave (interrupt driven)                                  */
/* ======================================================================= */
static link_write_cb_t      cb_write;
static link_read_start_cb_t cb_read_start;
static link_read_done_cb_t  cb_read_done;

static uint8_t           rx_buf[SLAVE_BUF_SIZE];
static volatile uint32_t rx_count;
static uint8_t           tx_buf[SLAVE_BUF_SIZE];
static volatile uint32_t tx_len, tx_idx;
static volatile bool     reading;          /* current transfer: master reads from us */

void i2c_link_slave_init(uint8_t own_addr, link_write_cb_t on_write,
                         link_read_start_cb_t on_read_start,
                         link_read_done_cb_t on_read_done)
{
    cb_write = on_write;
    cb_read_start = on_read_start;
    cb_read_done = on_read_done;

    link_clock_and_reset();
    link_pins_af();

    I2C1->CR1     = 0;
    I2C1->TIMINGR = LINK_TIMINGR;                         /* data setup/hold times */
    I2C1->OAR1    = 0;
    I2C1->OAR1    = I2C_OAR1_OA1EN | ((uint32_t)own_addr << 1);   /* 7-bit address */
    /* Interrupts: address match, byte received, byte needed, STOP, NACK, errors.
     * Clock stretching stays enabled, so the master waits if we are busy.   */
    I2C1->CR1     = I2C_CR1_ADDRIE | I2C_CR1_RXIE | I2C_CR1_TXIE | I2C_CR1_STOPIE
                  | I2C_CR1_NACKIE | I2C_CR1_ERRIE;
    I2C1->CR1    |= I2C_CR1_PE;

    NVIC_SetPriority(I2C1_EV_IRQn, 2);
    NVIC_SetPriority(I2C1_ER_IRQn, 2);
    NVIC_EnableIRQ(I2C1_EV_IRQn);
    NVIC_EnableIRQ(I2C1_ER_IRQn);
}

void I2C1_EV_IRQHandler(void)
{
    uint32_t isr = I2C1->ISR;

    /* Order matters: finish the old transfer (last byte, then STOP)
     * before starting a new one (ADDR), in case both are pending.     */
    if (isr & I2C_ISR_RXNE) {                     /* byte received           */
        uint8_t b = (uint8_t)I2C1->RXDR;
        if (rx_count < SLAVE_BUF_SIZE) { rx_buf[rx_count++] = b; }
    }

    if (isr & I2C_ISR_NACKF) {                    /* master NACKs last byte  */
        I2C1->ICR = I2C_ICR_NACKCF;
    }

    if (isr & I2C_ISR_STOPF) {                    /* transfer finished       */
        I2C1->ICR = I2C_ICR_STOPCF;
        if (reading) {
            if (cb_read_done) { cb_read_done(); }
        } else {
            if (cb_write) { cb_write(rx_buf, rx_count); }
        }
        I2C1->ISR |= I2C_ISR_TXE;                 /* flush unused byte       */
    }

    if (isr & I2C_ISR_ADDR) {                     /* our address was called  */
        if (isr & I2C_ISR_DIR) {                  /* master wants to read    */
            reading = true;
            I2C1->ISR |= I2C_ISR_TXE;             /* flush any old byte      */
            tx_len = cb_read_start ? cb_read_start(tx_buf, SLAVE_BUF_SIZE) : 0U;
            tx_idx = 0;
        } else {                                  /* master wants to write   */
            reading = false;
            rx_count = 0;
        }
        I2C1->ICR = I2C_ICR_ADDRCF;               /* release clock stretching */
    }

    if (isr & I2C_ISR_TXIS) {                     /* next byte needed        */
        I2C1->TXDR = (tx_idx < tx_len) ? tx_buf[tx_idx++] : 0xFFU;
    }
}

void I2C1_ER_IRQHandler(void)
{
    /* Bus error, arbitration loss or overrun: clear and wait for the next transfer */
    I2C1->ICR = I2C_ICR_BERRCF | I2C_ICR_ARLOCF | I2C_ICR_OVRCF;
    rx_count = 0;
    tx_len = 0;
}
