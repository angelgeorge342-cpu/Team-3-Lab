/**
 * @file    protocol.c
 * @brief   Helpers shared by both boards: checksum and readable names.
 */
#include "protocol.h"

uint8_t proto_checksum(uint8_t cmd, uint8_t len, const uint8_t *data)
{
    uint32_t sum = (uint32_t)cmd + len;
    for (uint32_t i = 0; i < len; i++) {
        sum += data[i];
    }
    return (uint8_t)(sum & 0xFFU);
}

const char *proto_cmd_name(uint8_t cmd)
{
    switch (cmd) {
    case CMD_PING:  return "PING";
    case CMD_LED:   return "LED";
    case CMD_BLINK: return "BLINK";
    case CMD_MSG:   return "MSG";
    case CMD_ACCEL: return "ACCEL";
    default:        return "UNKNOWN";
    }
}

const char *proto_status_name(uint8_t status)
{
    switch (status) {
    case ST_OK:           return "OK";
    case ST_ERR_CHECKSUM: return "ERROR: bad checksum";
    case ST_ERR_UNKNOWN:  return "ERROR: unknown command";
    case ST_ERR_LENGTH:   return "ERROR: wrong length";
    case ST_ERR_ARGUMENT: return "ERROR: bad argument";
    case ST_ERR_SENSOR:   return "ERROR: sensor not available";
    case ST_NO_RESPONSE:  return "ERROR: no command received";
    default:              return "ERROR: unknown status";
    }
}
