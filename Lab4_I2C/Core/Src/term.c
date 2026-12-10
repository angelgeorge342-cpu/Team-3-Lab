/**
 * @file    term.c
 * @brief   Small number-printing helpers for the serial terminal.
 */
#include "term.h"
#include "uart.h"

void term_puts(const char *s)
{
    uart_write_str(s);
}

void term_hex8(uint8_t v)
{
    static const char hex[] = "0123456789ABCDEF";
    uart_write_byte((uint8_t)hex[v >> 4]);
    uart_write_byte((uint8_t)hex[v & 0x0F]);
}

void term_dec(int32_t v)
{
    if (v < 0) {
        uart_write_byte('-');
        v = -v;
    }
    uart_write_uint((uint32_t)v);
}

void term_milli(int32_t milli)
{
    uart_write_byte(milli < 0 ? '-' : '+');
    if (milli < 0) { milli = -milli; }
    uart_write_uint((uint32_t)(milli / 1000));
    uart_write_byte('.');
    int32_t frac = milli % 1000;
    uart_write_byte((uint8_t)('0' + frac / 100));
    uart_write_byte((uint8_t)('0' + (frac / 10) % 10));
    uart_write_byte((uint8_t)('0' + frac % 10));
}

void term_bytes(const uint8_t *b, uint32_t n)
{
    if (n == 0U) {
        uart_write_byte('-');
        return;
    }
    for (uint32_t i = 0; i < n; i++) {
        if (i > 0U) { uart_write_byte(' '); }
        term_hex8(b[i]);
    }
}
