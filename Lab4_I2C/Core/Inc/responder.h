/**
 * @file    responder.h
 * @brief   Responder board: receives commands over I2C and carries them out.
 */
#ifndef RESPONDER_H
#define RESPONDER_H

#include <stdint.h>
#include <stdbool.h>

/* Protocol state machine (called from the I2C interrupt) */
void     responder_on_write(const uint8_t *data, uint32_t len);
uint32_t responder_on_read_start(uint8_t *out, uint32_t max);
void     responder_on_read_done(void);

/* Main-loop work: printing, blinking, timeouts, sensor reading */
void responder_poll(void);
void responder_set_accel(const uint8_t raw[6], bool valid);

void responder_main(void);

#endif /* RESPONDER_H */
