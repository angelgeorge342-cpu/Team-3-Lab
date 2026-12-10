/**
 * @file    i2c_link.h
 * @brief   I2C1 driver for the board-to-board link (register level).
 *
 * Pins (Arduino header, both boards wired pin-to-pin):
 *   D15 = PB8  I2C1_SCL   (AF4, open-drain, internal pull-up)
 *   D14 = PB9  I2C1_SDA   (AF4, open-drain, internal pull-up)
 *   GND must also be connected between the boards.
 * Speed: 10 kHz. The boards have no pull-up resistors on D14/D15, so the
 * weak internal pull-ups are used; a slow clock keeps the signal edges clean.
 */
#ifndef I2C_LINK_H
#define I2C_LINK_H

#include <stdint.h>
#include <stdbool.h>

/* ---------------- Controller side (I2C master, polling) ---------------- */
void i2c_link_master_init(void);
bool i2c_link_write(uint8_t addr, const uint8_t *data, uint32_t len);
bool i2c_link_read(uint8_t addr, uint8_t *data, uint32_t len);

/* ---------------- Responder side (I2C slave, interrupt driven) --------- */
/* Called from the I2C interrupt when the master has finished writing
 * (STOP received) with the bytes it wrote.                              */
typedef void     (*link_write_cb_t)(const uint8_t *data, uint32_t len);
/* Called when the master starts a read: fill 'out' (up to 'max' bytes)
 * and return how many bytes are available.                             */
typedef uint32_t (*link_read_start_cb_t)(uint8_t *out, uint32_t max);
/* Called when the master has finished reading (STOP received).          */
typedef void     (*link_read_done_cb_t)(void);

void i2c_link_slave_init(uint8_t own_addr, link_write_cb_t on_write,
                         link_read_start_cb_t on_read_start,
                         link_read_done_cb_t on_read_done);

#endif /* I2C_LINK_H */
