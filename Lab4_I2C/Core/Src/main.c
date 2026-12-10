/**
 * @file    main.c
 * @brief   Lab 4 - I2C communication between two B-L4S5I-IOT01A boards.
 *
 * Board A (CONTROLLER): I2C1 master. Commands are typed in PuTTY
 *                       (USART1, 115200 8N1) and sent to board B.
 * Board B (RESPONDER) : I2C1 slave at address 0x42. Carries out the
 *                       commands (LEDs, blink, message, accelerometer)
 *                       and prints what it received in its own PuTTY.
 *
 * Wiring: D14-D14 (SDA), D15-D15 (SCL), GND-GND. Each board is powered
 * by its own USB cable. The role is chosen in config.h.
 */
#include "stm32l4xx.h"
#include "config.h"
#include "board.h"
#include "uart.h"
#include "term.h"
#include "protocol.h"
#include "i2c_link.h"
#include "controller.h"
#include "responder.h"
#include "i2c.h"
#include "lsm6dsl.h"

#define ACCEL_PERIOD_MS  50U

void controller_main(void)
{
    i2c_link_master_init();
    controller_banner();

    term_puts("\r\nChecking the link with PING...\r\n");
    delay_ms(500);                                /* let board B start up */
    char first[] = "ping";
    controller_handle_line(first);
    term_puts("\r\n> ");

    for (;;) {
        controller_poll();
    }
}

void responder_main(void)
{
    uint8_t raw[6] = { 0 };
    bool sensor_ok;
    uint32_t last_read = 0;

    /* On-board accelerometer on I2C2 (same driver as Lab 2) */
    i2c2_init();
    sensor_ok = (lsm6dsl_init() == LSM6DSL_WHO_AM_I_VALUE);
    responder_set_accel(raw, false);

    i2c_link_slave_init(RESPONDER_ADDR, responder_on_write,
                        responder_on_read_start, responder_on_read_done);

    term_puts("\r\n=== Lab 4: I2C link - RESPONDER (I2C slave) ===");
    term_puts("\r\nListening at address 0x"); term_hex8(RESPONDER_ADDR);
    term_puts(" on D14 (SDA) / D15 (SCL)");
    term_puts(sensor_ok ? "\r\nAccelerometer LSM6DSL found\r\n"
                        : "\r\nAccelerometer not found - ACCEL will return an error\r\n");
    term_puts("Waiting for commands from the controller...\r\n");

    for (;;) {
        responder_poll();

        if (sensor_ok && (millis() - last_read) >= ACCEL_PERIOD_MS) {
            last_read = millis();
            lsm6dsl_raw_t s;
            if (lsm6dsl_read_accel(&s)) {
                raw[0] = (uint8_t)s.x; raw[1] = (uint8_t)((uint16_t)s.x >> 8);
                raw[2] = (uint8_t)s.y; raw[3] = (uint8_t)((uint16_t)s.y >> 8);
                raw[4] = (uint8_t)s.z; raw[5] = (uint8_t)((uint16_t)s.z >> 8);
                responder_set_accel(raw, true);
            }
        }
    }
}

int main(void)
{
    clock_init();
    systick_init();
    led_init();
    uart_init();

#if BOARD_ROLE == ROLE_CONTROLLER
    controller_main();
#elif BOARD_ROLE == ROLE_RESPONDER
    responder_main();
#else
#error "Set BOARD_ROLE in config.h"
#endif
    for (;;) { }
}
