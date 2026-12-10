/**
 * @file    responder.c
 * @brief   Responder board (I2C slave, address 0x42).
 *
 * State machine for incoming transfers:
 *
 *   WAIT_HEADER --(2-byte write: CMD, LEN)--> WAIT_DATA
 *   WAIT_DATA   --(LEN+1-byte write: DATA, CHK)--> check, run command,
 *                 prepare reply ------------------> WAIT_HEADER
 *   WAIT_DATA   --(no data within 200 ms)---------> WAIT_HEADER  (resync)
 *
 * Reads: the first read returns [STATUS, RLEN]; if RLEN > 0, the next
 * read returns the RLEN reply bytes.
 *
 * Commands are carried out right away in the interrupt (they are short).
 * Printing to the terminal is done later in the main loop.
 */
#include "responder.h"
#include "protocol.h"
#include "board.h"
#include "term.h"

#define DATA_TIMEOUT_MS  200U
#define BLINK_HALF_MS    150U
#define EVENT_SLOTS      8U

typedef enum { WAIT_HEADER, WAIT_DATA } rx_state_t;

/* ---- protocol state (shared with the I2C interrupt) ---- */
static volatile rx_state_t rx_state = WAIT_HEADER;
static volatile uint8_t    cur_cmd, cur_len;
static volatile uint32_t   data_deadline;

static uint8_t          resp_status = ST_NO_RESPONSE;
static uint8_t          resp_len;
static uint8_t          resp_data[PROTO_MAX_DATA];
static volatile bool    resp_ready;
static volatile bool    header_sent;

/* ---- work handed to the main loop ---- */
typedef struct {
    uint8_t cmd, len, status;
    uint8_t data[PROTO_MAX_DATA];
    uint8_t chk_rx, chk_calc;
    uint8_t led_state;
} event_t;
static event_t           events[EVENT_SLOTS];
static volatile uint32_t ev_head, ev_tail;
static volatile uint32_t blink_toggles;         /* LED2 toggles still to do */

static uint8_t           accel_raw[6];
static volatile bool     accel_valid;

/* ======================================================================= */
static void set_reply(uint8_t status, const uint8_t *data, uint8_t len)
{
    resp_status = status;
    resp_len = len;
    for (uint8_t i = 0; i < len; i++) { resp_data[i] = data[i]; }
    resp_ready = true;
    header_sent = false;
}

static void push_event(uint8_t cmd, uint8_t len, const uint8_t *data, uint8_t status,
                       uint8_t chk_rx, uint8_t chk_calc, uint8_t led_state)
{
    uint32_t next = (ev_head + 1U) % EVENT_SLOTS;
    if (next == ev_tail) { return; }               /* log full: skip printing */
    event_t *e = &events[ev_head];
    e->cmd = cmd; e->len = len; e->status = status;
    e->chk_rx = chk_rx; e->chk_calc = chk_calc; e->led_state = led_state;
    for (uint8_t i = 0; i < len && i < PROTO_MAX_DATA; i++) { e->data[i] = data[i]; }
    ev_head = next;
}

/* Carry out one checked command and prepare the reply. Returns LED state for the log. */
static uint8_t execute(uint8_t cmd, const uint8_t *d, uint8_t len)
{
    uint8_t reply[PROTO_MAX_DATA];

    switch (cmd) {
    case CMD_PING:                                /* LEN 0 -> "PONG" */
        if (len != 0U) { set_reply(ST_ERR_LENGTH, 0, 0); break; }
        reply[0] = 'P'; reply[1] = 'O'; reply[2] = 'N'; reply[3] = 'G';
        set_reply(ST_OK, reply, 4);
        break;

    case CMD_LED:                                 /* LEN 2: led, action */
        if (len != 2U) { set_reply(ST_ERR_LENGTH, 0, 0); break; }
        if ((d[0] != 1U && d[0] != 2U) || d[1] > LED_TOGGLE) {
            set_reply(ST_ERR_ARGUMENT, 0, 0); break;
        }
        if (d[1] == LED_TOGGLE) { led_toggle(d[0]); }
        else                    { led_set(d[0], d[1] == LED_ON); }
        reply[0] = led_get(d[0]) ? 1U : 0U;
        set_reply(ST_OK, reply, 1);
        return reply[0];

    case CMD_BLINK:                               /* LEN 1: count 1..20 */
        if (len != 1U) { set_reply(ST_ERR_LENGTH, 0, 0); break; }
        if (d[0] < 1U || d[0] > 20U) { set_reply(ST_ERR_ARGUMENT, 0, 0); break; }
        led_set(2, false);
        blink_toggles = 2U * d[0];                /* on + off per blink */
        set_reply(ST_OK, 0, 0);
        break;

    case CMD_MSG:                                 /* LEN 1..32: text */
        if (len < 1U || len > PROTO_MAX_DATA) { set_reply(ST_ERR_LENGTH, 0, 0); break; }
        reply[0] = len;                           /* echo back how many chars arrived */
        set_reply(ST_OK, reply, 1);
        break;

    case CMD_ACCEL:                               /* LEN 0 -> X,Y,Z raw */
        if (len != 0U) { set_reply(ST_ERR_LENGTH, 0, 0); break; }
        if (!accel_valid) { set_reply(ST_ERR_SENSOR, 0, 0); break; }
        set_reply(ST_OK, accel_raw, 6);
        break;

    default:
        set_reply(ST_ERR_UNKNOWN, 0, 0);
        break;
    }
    return 0;
}

/* ======================================================================= */
/* Called from the I2C interrupt                                            */
/* ======================================================================= */
void responder_on_write(const uint8_t *data, uint32_t len)
{
    if (rx_state == WAIT_HEADER) {
        if (len != 2U) {                          /* header must be exactly 2 bytes */
            set_reply(ST_ERR_LENGTH, 0, 0);
            push_event(0xFFU, 0, 0, ST_ERR_LENGTH, 0, 0, 0);
            return;
        }
        cur_cmd = data[0];
        cur_len = data[1];
        resp_ready = false;
        header_sent = false;
        rx_state = WAIT_DATA;
        data_deadline = millis() + DATA_TIMEOUT_MS;
        return;
    }

    /* WAIT_DATA: expect LEN data bytes + 1 checksum byte */
    rx_state = WAIT_HEADER;
    uint8_t cmd = cur_cmd, n = cur_len;
    if (n > PROTO_MAX_DATA || len != (uint32_t)n + 1U) {
        set_reply(ST_ERR_LENGTH, 0, 0);
        push_event(cmd, 0, 0, ST_ERR_LENGTH, 0, 0, 0);
        return;
    }
    uint8_t chk_calc = proto_checksum(cmd, n, data);
    uint8_t chk_rx = data[n];
    if (chk_calc != chk_rx) {
        set_reply(ST_ERR_CHECKSUM, 0, 0);
        push_event(cmd, n, data, ST_ERR_CHECKSUM, chk_rx, chk_calc, 0);
        return;
    }
    uint8_t led_state = execute(cmd, data, n);
    push_event(cmd, n, data, resp_status, chk_rx, chk_calc, led_state);
}

uint32_t responder_on_read_start(uint8_t *out, uint32_t max)
{
    if (!header_sent) {                           /* first read: reply header */
        out[0] = resp_ready ? resp_status : ST_NO_RESPONSE;
        out[1] = resp_ready ? resp_len : 0U;
        return 2U;
    }
    uint32_t n = resp_len < max ? resp_len : max; /* second read: reply data  */
    for (uint32_t i = 0; i < n; i++) { out[i] = resp_data[i]; }
    return n;
}

void responder_on_read_done(void)
{
    if (!header_sent && resp_ready && resp_len > 0U) {
        header_sent = true;                       /* data read comes next */
    } else {
        header_sent = false;                      /* exchange complete    */
        resp_ready = false;
    }
}

/* ======================================================================= */
/* Main loop                                                                */
/* ======================================================================= */
void responder_set_accel(const uint8_t raw[6], bool valid)
{
    irq_lock();      /* copy without interruption */
    for (int i = 0; i < 6; i++) { accel_raw[i] = raw[i]; }
    accel_valid = valid;
    irq_unlock();
}

static void print_event(const event_t *e)
{
    if (e->cmd == 0xFFU) {
        term_puts("\r\n[RX] bad header (not 2 bytes) -> ERROR: wrong length\r\n");
        return;
    }
    term_puts("\r\n[RX] CMD 0x"); term_hex8(e->cmd);
    term_puts(" ("); term_puts(proto_cmd_name(e->cmd));
    term_puts(")  LEN "); term_dec(e->len);
    term_puts("  DATA "); term_bytes(e->data, e->len);
    if (e->status == ST_ERR_CHECKSUM) {
        term_puts("  CHK 0x"); term_hex8(e->chk_rx);
        term_puts(" expected 0x"); term_hex8(e->chk_calc);
    } else if (e->status != ST_ERR_LENGTH) {
        term_puts("  CHK 0x"); term_hex8(e->chk_rx); term_puts(" OK");
    }
    term_puts("\r\n     -> ");

    if (e->status != ST_OK) {
        term_puts(proto_status_name(e->status));
        term_puts("\r\n");
        return;
    }
    switch (e->cmd) {
    case CMD_PING:
        term_puts("ping received, replied PONG");
        break;
    case CMD_LED:
        term_puts("LED"); term_dec(e->data[0]);
        term_puts(e->data[1] == LED_TOGGLE ? " toggled, now " : " is now ");
        term_puts(e->led_state ? "ON" : "OFF");
        break;
    case CMD_BLINK:
        term_puts("blinking LED2 "); term_dec(e->data[0]); term_puts(" times");
        break;
    case CMD_MSG: {
        char text[PROTO_MAX_DATA + 1];
        for (uint8_t i = 0; i < e->len; i++) {
            uint8_t c = e->data[i];
            text[i] = (c >= 32U && c < 127U) ? (char)c : '?';
        }
        text[e->len] = '\0';
        term_puts("message: \""); term_puts(text); term_puts("\"");
        break;
    }
    case CMD_ACCEL:
        term_puts("sent accelerometer reading");
        break;
    default:
        break;
    }
    term_puts("   [OK]\r\n");
}

void responder_poll(void)
{
    static uint32_t last_blink;
    uint32_t now = millis();

    /* Print what the interrupt did */
    while (ev_tail != ev_head) {
        print_event(&events[ev_tail]);
        ev_tail = (ev_tail + 1U) % EVENT_SLOTS;
    }

    /* BLINK command: toggle LED2 every 150 ms */
    if (blink_toggles > 0U && (now - last_blink) >= BLINK_HALF_MS) {
        last_blink = now;
        led_toggle(2);
        blink_toggles--;
    }

    /* Lost data phase: go back to waiting for a header */
    if (rx_state == WAIT_DATA && (int32_t)(now - data_deadline) > 0) {
        irq_lock();
        if (rx_state == WAIT_DATA && (int32_t)(now - data_deadline) > 0) {
            rx_state = WAIT_HEADER;
        }
        irq_unlock();
    }
}
