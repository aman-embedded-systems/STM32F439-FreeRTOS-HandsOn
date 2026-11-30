/*
 * log.h - tiny blocking logger on USART1 (PA9 TX / PA10 RX, AF7), 115200 8N1.
 * No printf/newlib needed. Call after board_init() (needs the 84 MHz APB2 clock).
 */
#ifndef LOG_H
#define LOG_H

#include <stdint.h>

void log_init(void);
void log_str(const char *s);
void log_dec(uint32_t v);
void log_hex(uint32_t v, unsigned digits);      /* digits = 2, 4 or 8 */
void log_kv_dec(const char *key, uint32_t v);   /* "key: 123\n"        */
void log_kv_hex(const char *key, uint32_t v);   /* "key: 0x0000ABCD\n" */
void log_hexdump(const void *data, uint32_t len);

#endif
