/**
 * uart.h: consola USART2 (ST-LINK, picocom) y USART6 (ESP32, J6), 115200 8N1.
 * Lo que se escribe sale por las dos; las líneas que llegan de cualquiera van al mismo intérprete.
 */
#ifndef UART_H
#define UART_H

#include <stdint.h>

void        uart_init(void);
void        uart_write(const char *s);                /* '\n' sale como "\r\n"          */
void        uart_printf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
const char *uart_getline(void);                       /* línea completa o NULL          */
int         uart_abort_requested(void);               /* 1 si llegó cualquier tecla     */

#endif
