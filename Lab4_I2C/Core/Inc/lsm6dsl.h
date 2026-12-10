/**
 * @file    lsm6dsl.h
 * @brief   LSM6DSL accelerometer driver (I2C).
 *
 * Register addresses and bit values are taken from the LSM6DSL datasheet
 * (ST DocID028475), section 9 "Register description".
 */
#ifndef LSM6DSL_H
#define LSM6DSL_H

#include <stdint.h>
#include <stdbool.h>

/* 7-bit I2C address. SA0 is tied low on the board -> 0x6A (0xD4 for write). */
#define LSM6DSL_ADDR        0x6AU
#define LSM6DSL_ADDR_ALT    0x6BU   /* SA0 high, tried if 0x6A does not answer */

/* Registers used */
#define LSM6DSL_WHO_AM_I    0x0FU   /* reads 0x6A                               */
#define LSM6DSL_CTRL1_XL    0x10U   /* accel output data rate and full scale    */
#define LSM6DSL_CTRL3_C     0x12U   /* BDU, auto-increment, software reset      */
#define LSM6DSL_STATUS_REG  0x1EU   /* bit 0 XLDA = new accel data available    */
#define LSM6DSL_OUTX_L_XL   0x28U   /* 6 bytes: X_L X_H Y_L Y_H Z_L Z_H         */

#define LSM6DSL_WHO_AM_I_VALUE  0x6AU

/* Sensitivity at +/-2 g full scale: 0.061 mg/LSB (datasheet table 3). */
#define LSM6DSL_SENS_2G_MG  0.061f

typedef struct {
    int16_t x, y, z;        /* raw two's-complement samples */
} lsm6dsl_raw_t;

/* Checks WHO_AM_I and configures the accelerometer.
 * Returns the WHO_AM_I value read (0 if the device did not answer). */
uint8_t lsm6dsl_init(void);

bool lsm6dsl_data_ready(void);
bool lsm6dsl_read_accel(lsm6dsl_raw_t *raw);

#endif /* LSM6DSL_H */
