/**
 * @file    controller.h
 * @brief   Controller board: turns typed commands into protocol exchanges.
 */
#ifndef CONTROLLER_H
#define CONTROLLER_H

#include <stdint.h>
#include <stdbool.h>

/* One full protocol exchange (4 I2C transfers). Prints every byte.
 * Returns false if the responder did not answer on the bus.          */
bool link_transact(uint8_t cmd, const uint8_t *data, uint8_t len,
                   uint8_t *status, uint8_t *reply, uint8_t *reply_len,
                   bool corrupt_checksum);

void controller_banner(void);
void controller_handle_line(char *line);   /* run one typed command  */
void controller_poll(void);                /* read keys from PuTTY   */

void controller_main(void);

#endif /* CONTROLLER_H */
