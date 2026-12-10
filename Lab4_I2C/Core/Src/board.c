/**
 * @file    board.c
 * @brief   Clock, 1 ms time base, delays and the two user LEDs.
 */
#include "stm32l4xx.h"
#include "board.h"

static volatile uint32_t ms_ticks;

/* Turn on the FPU before main() runs (the start-up file of an "Empty"
 * STM32CubeIDE project does not call SystemInit(), which normally does this). */
__attribute__((constructor)) static void fpu_enable(void)
{
    SCB->CPACR |= (3UL << 20) | (3UL << 22);
    __DSB();
    __ISB();
}

/* Switch SYSCLK from the 4 MHz MSI to the 16 MHz HSI16 oscillator.
 * At 16 MHz the flash needs no wait states.                         */
void clock_init(void)
{
    RCC->CR |= RCC_CR_HSION;
    while ((RCC->CR & RCC_CR_HSIRDY) == 0U) { }
    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | RCC_CFGR_SW_HSI;
    while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_HSI) { }
    SystemCoreClockUpdate();
}

void systick_init(void)
{
    SysTick_Config(SystemCoreClock / 1000U);     /* interrupt every 1 ms */
}

void SysTick_Handler(void)
{
    ms_ticks++;
}

uint32_t millis(void)
{
    return ms_ticks;
}

void delay_ms(uint32_t ms)
{
    uint32_t start = ms_ticks;
    while ((ms_ticks - start) < ms) { }
}

void irq_lock(void)   { __disable_irq(); }
void irq_unlock(void) { __enable_irq(); }

void led_init(void)
{
    RCC->AHB2ENR |= RCC_AHB2ENR_GPIOAEN | RCC_AHB2ENR_GPIOBEN;
    (void)RCC->AHB2ENR;
    GPIOA->MODER = (GPIOA->MODER & ~GPIO_MODER_MODE5)  | (1U << GPIO_MODER_MODE5_Pos);
    GPIOB->MODER = (GPIOB->MODER & ~GPIO_MODER_MODE14) | (1U << GPIO_MODER_MODE14_Pos);
    led_set(1, false);
    led_set(2, false);
}

void led_set(int led, bool on)
{
    if (led == 1) {
        if (on) { GPIOA->BSRR = GPIO_BSRR_BS5; }  else { GPIOA->BRR = GPIO_BRR_BR5; }
    } else if (led == 2) {
        if (on) { GPIOB->BSRR = GPIO_BSRR_BS14; } else { GPIOB->BRR = GPIO_BRR_BR14; }
    }
}

bool led_get(int led)
{
    if (led == 1) { return (GPIOA->ODR & GPIO_ODR_OD5)  != 0U; }
    if (led == 2) { return (GPIOB->ODR & GPIO_ODR_OD14) != 0U; }
    return false;
}

void led_toggle(int led)
{
    led_set(led, !led_get(led));
}
