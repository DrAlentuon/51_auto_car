#ifndef __UART_H__
#define __UART_H__

#include "common.h"

void uart_init(void);
void uart_putc(u8 c);
void uart_puts(char code *s);
s16  uart_getc(void);
void uart_clear_rx(void);

#endif
