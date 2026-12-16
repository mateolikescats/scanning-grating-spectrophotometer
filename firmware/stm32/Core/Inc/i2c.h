/**
 * i2c.h: I2C1 maestro a 100 kHz (PB8 SCL / PB9 SDA, AF4, drenador abierto), por sondeo con tiempo límite.
 * Todas las funciones devuelven 0 si todo salió bien o un código negativo; nunca se quedan colgadas.
 */
#ifndef I2C_H
#define I2C_H

#include <stdint.h>

#define I2C_OK        0
#define I2C_TIMEOUT  -1
#define I2C_NACK     -2

void i2c_init(void);
int  i2c_probe(uint8_t addr);                                        /* 0 si responde */
int  i2c_write(uint8_t addr, const uint8_t *d, uint16_t n);
int  i2c_read_reg(uint8_t addr, uint8_t reg, uint8_t *d, uint16_t n); /* escribe reg, repeated START, lee n */

#endif
