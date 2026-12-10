/**
 * @file    board.h
 * @brief   Clock, 1 ms time base, delays and the two user LEDs
 *          of the B-L4S5I-IOT01A.
 *
 *   LED1 (green) : PA5
 *   LED2 (green) : PB14
 */
#ifndef BOARD_H
#define BOARD_H

#include <stdint.h>
#include <stdbool.h>

void     clock_init(void);       /* SYSCLK = HSI16 (16 MHz)        */
void     systick_init(void);     /* 1 ms tick                      */
uint32_t millis(void);           /* ms since start-up              */
void     delay_ms(uint32_t ms);

void     irq_lock(void);         /* mask interrupts (short critical section) */
void     irq_unlock(void);

void     led_init(void);
void     led_set(int led, bool on);   /* led = 1 or 2 */
void     led_toggle(int led);
bool     led_get(int led);

#endif /* BOARD_H */
