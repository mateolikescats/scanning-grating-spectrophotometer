/**
 * tsl2561.h: los dos sensores de luz. Se usan las cuentas crudas de CH0 (no lux): protocolo.md.
 */
#ifndef TSL2561_H
#define TSL2561_H

#include <stdint.h>

#define TSL_MAIN  0x39u   /* detector en el carro (ADDR al aire) */
#define TSL_REF   0x29u   /* referencia junto al LED (ADDR a GND) */

int      tsl_init(uint8_t addr, uint8_t *id);         /* enciende y aplica ganancia/tiempo */
#define TSL_REINIT (-3)   /* el sensor estaba apagado (perdió la alimentación): se reencendió, la lectura no vale */

int      tsl_read(uint8_t addr, uint16_t *ch0, uint16_t *ch1);
int      tsl_set_timing(uint8_t gain16, uint8_t integ); /* integ: 0=13,7 ms 1=101 ms 2=402 ms */
uint32_t tsl_integ_ms(void);
uint16_t tsl_full_scale(void);                         /* cuentas de saturación para ese tiempo */
uint8_t  tsl_gain16(void);

#endif
