/**
 * @file    i2c.h
 * @brief   Register-level I2C2 master driver (polling).
 *
 * I2C2 is pre-wired on the B-L4S5I-IOT01A to the on-board sensors
 * (LSM6DSL, LIS3MDL, LPS22HB, HTS221): PB10 = SCL, PB11 = SDA (AF4).
 * Bus speed: 100 kHz (standard mode), kernel clock HSI16.
 */
#ifndef I2C_H
#define I2C_H

#include <stdint.h>
#include <stdbool.h>

void i2c2_init(void);

/* Write one byte to register 'reg' of the device at 7-bit address 'addr'. */
bool i2c2_write_reg(uint8_t addr, uint8_t reg, uint8_t value);

/* Read 'len' bytes starting at register 'reg' (repeated-start read). */
bool i2c2_read_regs(uint8_t addr, uint8_t reg, uint8_t *buf, uint8_t len);

#endif /* I2C_H */
