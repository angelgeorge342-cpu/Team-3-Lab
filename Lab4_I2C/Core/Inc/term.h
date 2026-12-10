/**
 * @file    term.h
 * @brief   Small number-printing helpers for the serial terminal.
 */
#ifndef TERM_H
#define TERM_H

#include <stdint.h>

void term_puts(const char *s);
void term_hex8(uint8_t v);                  /* "3F"                       */
void term_dec(int32_t v);                   /* "-42"                      */
void term_milli(int32_t milli);             /* 1234 -> "+1.234"           */
void term_bytes(const uint8_t *b, uint32_t n);   /* "01 02 0A" or "-"     */

#endif /* TERM_H */
