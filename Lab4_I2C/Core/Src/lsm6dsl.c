/**
 * @file    lsm6dsl.c
 * @brief   LSM6DSL accelerometer driver (I2C).
 */
#include "lsm6dsl.h"
#include "i2c.h"
#include "board.h"

static uint8_t dev_addr = LSM6DSL_ADDR;

uint8_t lsm6dsl_init(void)
{
    uint8_t id = 0;

    /* 1. Identify the device: WHO_AM_I must read 0x6A. Try the board's
     *    address (SA0 low) first, then the alternative, on every call.   */
    static const uint8_t addrs[2] = { LSM6DSL_ADDR, LSM6DSL_ADDR_ALT };
    bool answered = false;
    for (int i = 0; i < 2 && !answered; i++) {
        if (i2c2_read_regs(addrs[i], LSM6DSL_WHO_AM_I, &id, 1)) {
            dev_addr = addrs[i];
            answered = true;
        }
    }
    if (!answered) {
        return 0;                                       /* no answer */
    }
    if (id != LSM6DSL_WHO_AM_I_VALUE) {
        return id;                                      /* wrong chip */
    }

    /* 2. Software reset (CTRL3_C.SW_RESET, bit 0), then wait for it to clear. */
    i2c2_write_reg(dev_addr, LSM6DSL_CTRL3_C, 0x01U);
    delay_ms(10);

    /* 3. CTRL3_C = 0x44:
     *    BDU (bit 6)    = 1  output registers update only after both bytes are read
     *    IF_INC (bit 2) = 1  register address auto-increments in multi-byte reads */
    i2c2_write_reg(dev_addr, LSM6DSL_CTRL3_C, 0x44U);

    /* 4. CTRL1_XL = 0x40:
     *    ODR_XL [7:4] = 0100  104 Hz output data rate
     *    FS_XL  [3:2] = 00    +/-2 g full scale (0.061 mg/LSB)
     *    BW0_XL [0]   = 0     default anti-aliasing bandwidth                  */
    i2c2_write_reg(dev_addr, LSM6DSL_CTRL1_XL, 0x40U);

    delay_ms(20);                                       /* first sample */
    return id;
}

bool lsm6dsl_data_ready(void)
{
    uint8_t status = 0;
    if (!i2c2_read_regs(dev_addr, LSM6DSL_STATUS_REG, &status, 1)) {
        return false;
    }
    return (status & 0x01U) != 0U;                      /* XLDA */
}

bool lsm6dsl_read_accel(lsm6dsl_raw_t *raw)
{
    uint8_t b[6];

    /* One 6-byte burst read from OUTX_L_XL (auto-increment enabled). */
    if (!i2c2_read_regs(dev_addr, LSM6DSL_OUTX_L_XL, b, 6)) {
        return false;
    }

    /* Each axis is a 16-bit two's-complement value, low byte first. */
    raw->x = (int16_t)((uint16_t)b[1] << 8 | b[0]);
    raw->y = (int16_t)((uint16_t)b[3] << 8 | b[2]);
    raw->z = (int16_t)((uint16_t)b[5] << 8 | b[4]);
    return true;
}
