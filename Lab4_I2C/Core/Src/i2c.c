/**
 * @file    i2c.c
 * @brief   Register-level I2C2 master driver (polling).
 *
 * A register read is done as the LSM6DSL datasheet describes:
 *   START | addr+W | reg | RESTART | addr+R | data... (NACK last) | STOP
 * The STM32L4 I2C peripheral generates START, address, ACK/NACK and STOP
 * itself; software only loads CR2 and moves data through TXDR / RXDR.
 */
#include "stm32l4xx.h"
#include "i2c.h"

#define I2C_TIMEOUT  100000U   /* polling loop limit, about 25 ms at 16 MHz */

static void short_delay(void)
{
    for (volatile int i = 0; i < 40; i++) { }      /* about 5 us at 16 MHz */
}

/* I2C bus recovery (I2C specification, section 3.1.16).
 * If the STM32 is reset while the sensor is sending a byte, the sensor keeps
 * holding SDA low and every new transfer fails. Clocking SCL by hand until
 * the sensor releases SDA (at most 9 pulses), then sending a STOP, frees
 * the bus. The sensor keeps its power during an MCU reset, so this matters. */
static void i2c2_bus_recover(void)
{
    /* SCL (PB10) and SDA (PB11) as open-drain GPIO outputs, released high */
    GPIOB->OTYPER |= GPIO_OTYPER_OT10 | GPIO_OTYPER_OT11;
    GPIOB->BSRR    = GPIO_BSRR_BS10 | GPIO_BSRR_BS11;
    GPIOB->MODER   = (GPIOB->MODER & ~(GPIO_MODER_MODE10 | GPIO_MODER_MODE11))
                   | (1U << GPIO_MODER_MODE10_Pos) | (1U << GPIO_MODER_MODE11_Pos);
    short_delay();

    for (int i = 0; i < 9 && (GPIOB->IDR & GPIO_IDR_ID11) == 0U; i++) {
        GPIOB->BRR  = GPIO_BRR_BR10;  short_delay();    /* SCL low  */
        GPIOB->BSRR = GPIO_BSRR_BS10; short_delay();    /* SCL high */
    }

    /* STOP condition: SDA goes low -> high while SCL is high */
    GPIOB->BRR  = GPIO_BRR_BR10;  short_delay();
    GPIOB->BRR  = GPIO_BRR_BR11;  short_delay();
    GPIOB->BSRR = GPIO_BSRR_BS10; short_delay();
    GPIOB->BSRR = GPIO_BSRR_BS11; short_delay();
}

void i2c2_init(void)
{
    /* 1. Clocks: GPIOB on AHB2, I2C2 on APB1; I2C2 kernel clock = HSI16.
     *    Pulse the I2C2 reset bit so the peripheral starts from a clean state. */
    RCC->AHB2ENR  |= RCC_AHB2ENR_GPIOBEN;
    RCC->APB1ENR1 |= RCC_APB1ENR1_I2C2EN;
    RCC->APB1RSTR1 |=  RCC_APB1RSTR1_I2C2RST;
    RCC->APB1RSTR1 &= ~RCC_APB1RSTR1_I2C2RST;
    RCC->CCIPR = (RCC->CCIPR & ~RCC_CCIPR_I2C2SEL) | (2U << RCC_CCIPR_I2C2SEL_Pos);

    /* 2. Free the bus in case the sensor was left holding SDA low. */
    i2c2_bus_recover();

    /* 3. PB10 (SCL), PB11 (SDA): alternate function AF4, open-drain.
     *    The board already has pull-up resistors on this bus.            */
    GPIOB->OSPEEDR |=  (2U << GPIO_OSPEEDR_OSPEED10_Pos) | (2U << GPIO_OSPEEDR_OSPEED11_Pos);
    GPIOB->AFR[1]  &= ~(GPIO_AFRH_AFSEL10 | GPIO_AFRH_AFSEL11);
    GPIOB->AFR[1]  |=  (4U << GPIO_AFRH_AFSEL10_Pos) | (4U << GPIO_AFRH_AFSEL11_Pos);
    GPIOB->MODER   &= ~(GPIO_MODER_MODE10 | GPIO_MODER_MODE11);
    GPIOB->MODER   |=  (2U << GPIO_MODER_MODE10_Pos) | (2U << GPIO_MODER_MODE11_Pos);

    /* 4. Timing for 100 kHz with a 16 MHz kernel clock (RM0432 example):
     *    PRESC = 3, SCLDEL = 4, SDADEL = 2, SCLH = 0x0F, SCLL = 0x13.      */
    I2C2->CR1     = 0;                  /* PE = 0 while configuring */
    I2C2->TIMINGR = 0x30420F13U;
    I2C2->CR1     = I2C_CR1_PE;         /* enable the peripheral    */
}

/* Wait until 'flag' is set in ISR. Fails on NACK or timeout. */
static bool wait_flag(uint32_t flag)
{
    uint32_t t = I2C_TIMEOUT;
    while ((I2C2->ISR & flag) == 0U) {
        if (I2C2->ISR & I2C_ISR_NACKF) {        /* device did not answer */
            I2C2->ICR = I2C_ICR_NACKCF;
            while ((I2C2->ISR & I2C_ISR_STOPF) == 0U && --t) { }
            I2C2->ICR = I2C_ICR_STOPCF;
            return false;
        }
        if (--t == 0U) {
            /* Timeout: clearing PE resets the peripheral's state machine */
            I2C2->CR1 &= ~I2C_CR1_PE;
            (void)I2C2->CR1;
            I2C2->CR1 |= I2C_CR1_PE;
            return false;
        }
    }
    return true;
}

bool i2c2_write_reg(uint8_t addr, uint8_t reg, uint8_t value)
{
    /* 2 bytes (register, value), STOP generated automatically. */
    I2C2->CR2 = ((uint32_t)addr << 1) | (2U << I2C_CR2_NBYTES_Pos)
              | I2C_CR2_AUTOEND | I2C_CR2_START;

    if (!wait_flag(I2C_ISR_TXIS)) { return false; }
    I2C2->TXDR = reg;
    if (!wait_flag(I2C_ISR_TXIS)) { return false; }
    I2C2->TXDR = value;
    if (!wait_flag(I2C_ISR_STOPF)) { return false; }
    I2C2->ICR = I2C_ICR_STOPCF;
    return true;
}

bool i2c2_read_regs(uint8_t addr, uint8_t reg, uint8_t *buf, uint8_t len)
{
    /* Phase 1: write the register address, no STOP (software end mode). */
    I2C2->CR2 = ((uint32_t)addr << 1) | (1U << I2C_CR2_NBYTES_Pos) | I2C_CR2_START;
    if (!wait_flag(I2C_ISR_TXIS)) { return false; }
    I2C2->TXDR = reg;
    if (!wait_flag(I2C_ISR_TC)) { return false; }

    /* Phase 2: repeated START in read mode, 'len' bytes, then auto STOP. */
    I2C2->CR2 = ((uint32_t)addr << 1) | I2C_CR2_RD_WRN
              | ((uint32_t)len << I2C_CR2_NBYTES_Pos)
              | I2C_CR2_AUTOEND | I2C_CR2_START;

    for (uint8_t i = 0; i < len; i++) {
        if (!wait_flag(I2C_ISR_RXNE)) { return false; }
        buf[i] = (uint8_t)I2C2->RXDR;
    }
    if (!wait_flag(I2C_ISR_STOPF)) { return false; }
    I2C2->ICR = I2C_ICR_STOPCF;
    return true;
}
