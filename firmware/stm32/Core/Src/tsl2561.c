/**
 * tsl2561.c: TSL2561 por I2C.
 *
 * Cada acceso lleva un byte de comando: bit 7 (CMD) = 1, bit 5 (WORD) = 1 para leer 16 bits,
 * bits 3:0 = registro. CONTROL (0x0) = 0x03 enciende. TIMING (0x1): bit 4 = ganancia 16x,
 * bits 1:0 = tiempo de integración. DATA0 (0xC-0xD) = CH0, DATA1 (0xE-0xF) = CH1.
 *
 * Se lee DATA0 como palabra en UNA transacción: al leer el byte bajo, el sensor congela el alto.
 * Si se leyeran bajo y alto en transacciones separadas, podría terminar una integración en medio
 * y mezclar dos medidas distintas (la nota del datasheet).
 */
#include "tsl2561.h"
#include "i2c.h"

#define CMD      0x80u
#define WORD     0x20u
#define R_CTRL   0x00u
#define R_TIMING 0x01u
#define R_ID     0x0Au
#define R_DATA0  0x0Cu
#define R_DATA1  0x0Eu

static uint8_t s_gain16 = 0;      /* 1x */
static uint8_t s_integ  = 1;      /* 101 ms */

static int write_reg(uint8_t addr, uint8_t reg, uint8_t v)
{
    uint8_t b[2] = { (uint8_t)(CMD | reg), v };
    return i2c_write(addr, b, 2);
}

static int apply_timing(uint8_t addr)
{
    return write_reg(addr, R_TIMING, (uint8_t)((s_gain16 ? 0x10u : 0u) | (s_integ & 3u)));
}

int tsl_init(uint8_t addr, uint8_t *id)
{
    int r = write_reg(addr, R_CTRL, 0x03u);
    if (r) return r;
    if (id && (r = i2c_read_reg(addr, CMD | R_ID, id, 1)) != 0) return r;
    return apply_timing(addr);
}

int tsl_set_timing(uint8_t gain16, uint8_t integ)
{
    s_gain16 = gain16 ? 1u : 0u;
    s_integ  = integ > 2u ? 2u : integ;
    int r1 = apply_timing(TSL_MAIN);
    int r2 = apply_timing(TSL_REF);
    return r1 ? r1 : r2;
}

int tsl_read(uint8_t addr, uint16_t *ch0, uint16_t *ch1)
{
    uint8_t b[2];
    int r = i2c_read_reg(addr, CMD | WORD | R_DATA0, b, 2);
    if (r) return r;
    *ch0 = (uint16_t)(b[0] | (b[1] << 8));
    if (ch1) {
        if ((r = i2c_read_reg(addr, CMD | WORD | R_DATA1, b, 2)) != 0) return r;
        *ch1 = (uint16_t)(b[0] | (b[1] << 8));
    }
    return 0;
}

uint32_t tsl_integ_ms(void)
{
    static const uint16_t ms[3] = { 14u, 101u, 402u };
    return ms[s_integ];
}

uint16_t tsl_full_scale(void)
{
    static const uint16_t fs[3] = { 5047u, 37177u, 65535u };
    return fs[s_integ];
}

uint8_t tsl_gain16(void) { return s_gain16; }
