/**
 * @file    controller.c
 * @brief   Controller board (I2C master): reads commands typed in PuTTY,
 *          sends them to the responder with the custom protocol, and
 *          prints every byte that goes over the bus.
 */
#include <string.h>
#include "controller.h"
#include "protocol.h"
#include "i2c_link.h"
#include "board.h"
#include "uart.h"
#include "term.h"

#define LINE_MAX      64U
#define PHASE_GAP_MS  2U      /* pause between the four transfers */

/* ======================================================================= */
/* Protocol exchange                                                        */
/* ======================================================================= */
bool link_transact(uint8_t cmd, const uint8_t *data, uint8_t len,
                   uint8_t *status, uint8_t *reply, uint8_t *reply_len,
                   bool corrupt_checksum)
{
    uint8_t header[2] = { cmd, len };
    uint8_t frame[PROTO_MAX_DATA + 1U];
    uint8_t rx_head[2];

    for (uint8_t i = 0; i < len; i++) { frame[i] = data[i]; }
    frame[len] = proto_checksum(cmd, len, data);
    if (corrupt_checksum) { frame[len] ^= 0x5AU; }   /* test: wrong checksum */

    /* 1. fixed-size header */
    term_puts("  1. write header : "); term_bytes(header, 2);
    term_puts("      (CMD 0x"); term_hex8(cmd); term_puts(" "); term_puts(proto_cmd_name(cmd));
    term_puts(", LEN "); term_dec(len); term_puts(")\r\n");
    if (!i2c_link_write(RESPONDER_ADDR, header, 2)) { goto no_answer; }
    delay_ms(PHASE_GAP_MS);

    /* 2. data + checksum */
    term_puts("  2. write data   : "); term_bytes(frame, len);
    term_puts("  CHK "); term_hex8(frame[len]);
    term_puts(corrupt_checksum ? "  (deliberately wrong)\r\n" : "\r\n");
    if (!i2c_link_write(RESPONDER_ADDR, frame, (uint32_t)len + 1U)) { goto no_answer; }
    delay_ms(PHASE_GAP_MS);

    /* 3. fixed-size reply header */
    if (!i2c_link_read(RESPONDER_ADDR, rx_head, 2)) { goto no_answer; }
    *status = rx_head[0];
    *reply_len = rx_head[1] > PROTO_MAX_DATA ? PROTO_MAX_DATA : rx_head[1];
    term_puts("  3. read status  : "); term_bytes(rx_head, 2);
    term_puts("      ("); term_puts(proto_status_name(*status));
    term_puts(", "); term_dec(*reply_len);
    term_puts(*reply_len == 1U ? " reply byte)\r\n" : " reply bytes)\r\n");

    /* 4. reply data */
    if (*reply_len > 0U) {
        delay_ms(PHASE_GAP_MS);
        if (!i2c_link_read(RESPONDER_ADDR, reply, *reply_len)) { goto no_answer; }
        term_puts("  4. read data    : "); term_bytes(reply, *reply_len); term_puts("\r\n");
    }
    return true;

no_answer:
    term_puts("\r\n  No answer from the responder at address 0x"); term_hex8(RESPONDER_ADDR);
    term_puts(".\r\n  Check D14-D14, D15-D15 and GND-GND, and that board B runs the RESPONDER program.\r\n");
    return false;
}

/* ======================================================================= */
/* Command line                                                             */
/* ======================================================================= */
static char *next_token(char **p)
{
    while (**p == ' ') { (*p)++; }
    if (**p == '\0') { return 0; }
    char *start = *p;
    while (**p != ' ' && **p != '\0') { (*p)++; }
    if (**p == ' ') { **p = '\0'; (*p)++; }
    return start;
}

static void to_lower(char *s)
{
    for (; *s; s++) { if (*s >= 'A' && *s <= 'Z') { *s = (char)(*s - 'A' + 'a'); } }
}

static bool parse_uint(const char *s, uint32_t *out)
{
    uint32_t v = 0;
    if (!s || !*s) { return false; }
    for (; *s; s++) {
        if (*s < '0' || *s > '9' || v > 100000U) { return false; }
        v = v * 10U + (uint32_t)(*s - '0');
    }
    *out = v;
    return true;
}

static bool parse_hex8(const char *s, uint8_t *out)
{
    uint32_t v = 0;
    int digits = 0;
    if (!s) { return false; }
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) { s += 2; }
    for (; *s; s++, digits++) {
        char c = *s;
        uint32_t d;
        if (c >= '0' && c <= '9')      { d = (uint32_t)(c - '0'); }
        else if (c >= 'a' && c <= 'f') { d = (uint32_t)(c - 'a' + 10); }
        else if (c >= 'A' && c <= 'F') { d = (uint32_t)(c - 'A' + 10); }
        else { return false; }
        v = v * 16U + d;
    }
    if (digits < 1 || digits > 2) { return false; }
    *out = (uint8_t)v;
    return true;
}

static void print_help(void)
{
    term_puts(
        "\r\nCommands (sent to the responder board over I2C):"
        "\r\n  ping                      check the link (reply \"PONG\")"
        "\r\n  led <1|2> <on|off|toggle> switch an LED on the responder"
        "\r\n  blink <1-20>              blink LED2 on the responder n times"
        "\r\n  msg <text>                show a message (max 32 chars) on the responder's terminal"
        "\r\n  accel                     read the responder's accelerometer (g)"
        "\r\n  raw <cmd> [bytes...]      send any command code and data (hex) - for testing"
        "\r\n  badchk                    send PING with a wrong checksum - for testing"
        "\r\n  help                      show this list\r\n");
}

/* Run one exchange and print the result in plain words */
static void send_and_report(uint8_t cmd, const uint8_t *data, uint8_t len, bool bad_chk)
{
    uint8_t status = 0, reply[PROTO_MAX_DATA], rlen = 0;

    term_puts("\r\n");
    if (!link_transact(cmd, data, len, &status, reply, &rlen, bad_chk)) { return; }

    term_puts("  Result: ");
    if (status != ST_OK) {
        term_puts(proto_status_name(status));
        term_puts("\r\n");
        return;
    }
    switch (cmd) {
    case CMD_PING:
        term_puts("responder answered \"");
        for (uint8_t i = 0; i < rlen; i++) { uart_write_byte(reply[i]); }
        term_puts("\" - link OK");
        break;
    case CMD_LED:
        term_puts("LED"); term_dec(data[0]); term_puts(" on the responder is now ");
        term_puts(rlen > 0U && reply[0] ? "ON" : "OFF");
        break;
    case CMD_BLINK:
        term_puts("LED2 on the responder blinks "); term_dec(data[0]); term_puts(" times");
        break;
    case CMD_MSG:
        term_puts("responder received "); term_dec(rlen > 0U ? reply[0] : 0);
        term_puts(" characters");
        break;
    case CMD_ACCEL:
        if (rlen == 6U) {
            static const char axis[3] = { 'X', 'Y', 'Z' };
            for (int i = 0; i < 3; i++) {
                int16_t raw = (int16_t)((uint16_t)reply[2 * i + 1] << 8 | reply[2 * i]);
                int32_t milli_g = (int32_t)raw * 61 / 1000;    /* 0.061 mg per count */
                uart_write_byte((uint8_t)axis[i]); term_puts(" ");
                term_milli(milli_g); term_puts(" g   ");
            }
        }
        break;
    default:
        term_puts("OK");
        break;
    }
    term_puts("\r\n");
}

void controller_handle_line(char *line)
{
    char *p = line;
    char *cmd = next_token(&p);
    if (!cmd) { return; }
    to_lower(cmd);

    if (strcmp(cmd, "help") == 0 || strcmp(cmd, "?") == 0) {
        print_help();
    } else if (strcmp(cmd, "ping") == 0) {
        send_and_report(CMD_PING, 0, 0, false);
    } else if (strcmp(cmd, "led") == 0) {
        char *n = next_token(&p), *a = next_token(&p);
        uint8_t d[2];
        if (a) { to_lower(a); }
        if (!n || !a || (strcmp(n, "1") != 0 && strcmp(n, "2") != 0)) {
            term_puts("\r\nUsage: led <1|2> <on|off|toggle>\r\n"); return;
        }
        d[0] = (uint8_t)(n[0] - '0');
        if      (strcmp(a, "on") == 0)     { d[1] = LED_ON; }
        else if (strcmp(a, "off") == 0)    { d[1] = LED_OFF; }
        else if (strcmp(a, "toggle") == 0) { d[1] = LED_TOGGLE; }
        else { term_puts("\r\nUsage: led <1|2> <on|off|toggle>\r\n"); return; }
        send_and_report(CMD_LED, d, 2, false);
    } else if (strcmp(cmd, "blink") == 0) {
        uint32_t n;
        if (!parse_uint(next_token(&p), &n) || n < 1U || n > 20U) {
            term_puts("\r\nUsage: blink <1-20>\r\n"); return;
        }
        uint8_t d = (uint8_t)n;
        send_and_report(CMD_BLINK, &d, 1, false);
    } else if (strcmp(cmd, "msg") == 0) {
        while (*p == ' ') { p++; }
        uint32_t n = (uint32_t)strlen(p);
        if (n == 0U || n > PROTO_MAX_DATA) {
            term_puts("\r\nUsage: msg <text>   (1 to 32 characters)\r\n"); return;
        }
        send_and_report(CMD_MSG, (const uint8_t *)p, (uint8_t)n, false);
    } else if (strcmp(cmd, "accel") == 0) {
        send_and_report(CMD_ACCEL, 0, 0, false);
    } else if (strcmp(cmd, "raw") == 0) {
        uint8_t c, d[PROTO_MAX_DATA], n = 0;
        char *t;
        if (!parse_hex8(next_token(&p), &c)) {
            term_puts("\r\nUsage: raw <cmd> [bytes...]   e.g. raw 09   or   raw 02 03 01\r\n"); return;
        }
        while ((t = next_token(&p)) != 0) {
            if (n >= PROTO_MAX_DATA || !parse_hex8(t, &d[n])) {
                term_puts("\r\nBytes must be hex, 00 to FF, at most 32\r\n"); return;
            }
            n++;
        }
        send_and_report(c, d, n, false);
    } else if (strcmp(cmd, "badchk") == 0) {
        send_and_report(CMD_PING, 0, 0, true);
    } else {
        term_puts("\r\nUnknown command - type help\r\n");
    }
}

void controller_banner(void)
{
    term_puts("\r\n=== Lab 4: I2C link - CONTROLLER (I2C master) ===");
    term_puts("\r\nResponder address 0x"); term_hex8(RESPONDER_ADDR);
    term_puts(", I2C1 on D14 (SDA) / D15 (SCL), 10 kHz\r\n");
    print_help();
}

void controller_poll(void)
{
    static char line[LINE_MAX];
    static uint32_t len;
    uint8_t c;

    while (uart_read_byte(&c)) {
        if (c == '\r' || c == '\n') {
            if (c == '\n' && len == 0U) { continue; }
            line[len] = '\0';
            controller_handle_line(line);
            len = 0;
            term_puts("\r\n> ");
        } else if ((c == 8U || c == 127U) && len > 0U) {
            len--;
            term_puts("\b \b");
        } else if (c >= 32U && c < 127U && len < LINE_MAX - 1U) {
            line[len++] = (char)c;
            uart_write_byte(c);
        }
    }
}
