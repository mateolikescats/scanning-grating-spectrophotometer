/**
 * oled.h: OLED de 1,3" (controlador SH1106, 128x64) en 0x3C. 8 renglones de 21 caracteres.
 */
#ifndef OLED_H
#define OLED_H

#include <stdint.h>

#define OLED_ADDR 0x3Cu

int  oled_init(void);                          /* 0 si respondió; si no, el resto no hace nada */
int  oled_present(void);
void oled_clear(void);
void oled_line(uint8_t row, const char *s);    /* row 0..7; rellena con espacios hasta el borde */

#endif
