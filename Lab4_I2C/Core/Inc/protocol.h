/**
 * @file    protocol.h
 * @brief   Custom command protocol on top of I2C between two boards.
 *
 * Every command is one exchange of four short I2C transfers:
 *
 *   1. Controller WRITES the fixed 2-byte header:   [CMD] [LEN]
 *   2. Controller WRITES the data and a checksum:   [DATA 0 .. DATA LEN-1] [CHK]
 *   3. Controller READS the fixed 2-byte reply header: [STATUS] [RLEN]
 *   4. Controller READS the reply data (only if RLEN > 0): [RDATA 0 .. RDATA RLEN-1]
 *
 *   CHK = (CMD + LEN + DATA 0 + ... + DATA LEN-1) modulo 256
 *
 * The first transfer always has the same size, so the responder always
 * knows how many bytes to expect next.
 */
#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <stdint.h>

#define RESPONDER_ADDR    0x42U    /* 7-bit I2C address of the responder board */
#define PROTO_MAX_DATA    32U      /* largest data block in either direction   */

/* Command codes */
#define CMD_PING          0x01U    /* LEN 0                    reply "PONG"           */
#define CMD_LED           0x02U    /* LEN 2: led(1|2), action  reply new state (0/1)  */
#define CMD_BLINK         0x03U    /* LEN 1: count (1..20)     no reply data          */
#define CMD_MSG           0x04U    /* LEN 1..32: text          reply number of chars  */
#define CMD_ACCEL         0x05U    /* LEN 0                    reply X,Y,Z raw (6 B)  */

/* LED actions (second data byte of CMD_LED) */
#define LED_OFF           0x00U
#define LED_ON            0x01U
#define LED_TOGGLE        0x02U

/* Status codes returned by the responder */
#define ST_OK             0x00U
#define ST_ERR_CHECKSUM   0x01U    /* checksum did not match                     */
#define ST_ERR_UNKNOWN    0x02U    /* command code not known                     */
#define ST_ERR_LENGTH     0x03U    /* wrong number of data bytes                 */
#define ST_ERR_ARGUMENT   0x04U    /* data value out of range                    */
#define ST_ERR_SENSOR     0x05U    /* accelerometer not available                */
#define ST_NO_RESPONSE    0xFFU    /* reply read before any command was received */

uint8_t     proto_checksum(uint8_t cmd, uint8_t len, const uint8_t *data);
const char *proto_cmd_name(uint8_t cmd);
const char *proto_status_name(uint8_t status);

#endif /* PROTOCOL_H */
