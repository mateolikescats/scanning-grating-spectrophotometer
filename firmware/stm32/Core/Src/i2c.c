/**
 * i2c.c: I2C1 maestro, modo estándar 100 kHz (RM0383, cap. 18).
 *
 * Configuración con PCLK1 = 50 MHz:
 *   CR2.FREQ = 50          (MHz del APB1)
 *   CCR      = 250         (T_alto = T_bajo = 250 / 50 MHz = 5 us -> 100 kHz)
 *   TRISE    = 51          (1000 ns de subida máx. en modo estándar x 50 MHz + 1)
 *
 * Cada espera tiene tiempo límite. Si algo falla: STOP, reset del periférico y, si el bus quedó
 * tomado (un esclavo sosteniendo SDA), 9 pulsos de SCL a mano para liberarlo.
 */
#include "i2c.h"
#include "board.h"
#include "system.h"

#define SCL_PIN   8u
#define SDA_PIN   9u
#define TO_MS     5u

static void pins_af(void)
{
    for (uint32_t pin = SCL_PIN; pin <= SDA_PIN; pin++) {
        gpio_opendrain(GPIOB, pin);      /* drenador abierto ANTES de activar el periférico */
        gpio_pull(GPIOB, pin, PULL_UP);  /* débil; los módulos traen sus pull-ups          */
        gpio_fast(GPIOB, pin);
        gpio_af(GPIOB, pin, 4);
    }
}

/* Libera el bus si un esclavo quedó a mitad de un byte con SDA en bajo. */
static void bus_recover(void)
{
    gpio_opendrain(GPIOB, SCL_PIN); gpio_opendrain(GPIOB, SDA_PIN);
    gpio_set(GPIOB, SCL_PIN);       gpio_set(GPIOB, SDA_PIN);
    gpio_mode(GPIOB, SCL_PIN, GPIO_OUT);
    gpio_mode(GPIOB, SDA_PIN, GPIO_OUT);
    for (int i = 0; i < 9 && !gpio_read(GPIOB, SDA_PIN); i++) {
        gpio_clr(GPIOB, SCL_PIN); delay_us(5);
        gpio_set(GPIOB, SCL_PIN); delay_us(5);
    }
    /* condición de STOP a mano: SDA sube mientras SCL está en alto */
    gpio_clr(GPIOB, SDA_PIN); delay_us(5);
    gpio_set(GPIOB, SCL_PIN); delay_us(5);
    gpio_set(GPIOB, SDA_PIN); delay_us(5);
}

static void periph_config(void)
{
    I2C1->CR1 = I2C_CR1_SWRST;
    I2C1->CR1 = 0;
    I2C1->CR2   = 50u;
    I2C1->CCR   = 250u;
    I2C1->TRISE = 51u;
    I2C1->CR1   = I2C_CR1_PE;
}

void i2c_init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOBEN;
    RCC->APB1ENR |= RCC_APB1ENR_I2C1EN;
    bus_recover();
    pins_af();
    periph_config();
}

static int fail(int code)
{
    I2C1->CR1 |= I2C_CR1_STOP;
    I2C1->SR1 = 0;                       /* limpia AF, BERR, ARLO */
    if (code == I2C_TIMEOUT) {           /* el bus pudo quedar tomado: reinicio completo */
        bus_recover();
        pins_af();
        periph_config();
    }
    return code;
}

/* Espera un bit de SR1; detecta NACK (AF) y tiempo límite. */
static int wait_sr1(uint32_t mask)
{
    uint32_t t0 = millis();
    while (!(I2C1->SR1 & mask)) {
        if (I2C1->SR1 & I2C_SR1_AF) return I2C_NACK;
        if ((millis() - t0) > TO_MS) return I2C_TIMEOUT;
    }
    return I2C_OK;
}

static int wait_idle(void)
{
    uint32_t t0 = millis();
    while (I2C1->SR2 & I2C_SR2_BUSY) {
        if ((millis() - t0) > TO_MS) return I2C_TIMEOUT;
    }
    return I2C_OK;
}

/* START + dirección. rw = 0 escribir, 1 leer. Deja ADDR puesto (sin limpiar). */
static int start(uint8_t addr, uint8_t rw)
{
    int r;
    I2C1->CR1 |= I2C_CR1_START;
    if ((r = wait_sr1(I2C_SR1_SB)) != I2C_OK) return r;
    I2C1->DR = (uint8_t)((addr << 1) | rw);
    return wait_sr1(I2C_SR1_ADDR);
}

static inline void clear_addr(void) { (void)I2C1->SR1; (void)I2C1->SR2; }

int i2c_probe(uint8_t addr)
{
    int r;
    if ((r = wait_idle()) != I2C_OK) return fail(r);
    if ((r = start(addr, 0)) != I2C_OK) return fail(r);
    clear_addr();
    I2C1->CR1 |= I2C_CR1_STOP;
    return I2C_OK;
}

int i2c_write(uint8_t addr, const uint8_t *d, uint16_t n)
{
    int r;
    if ((r = wait_idle()) != I2C_OK) return fail(r);
    if ((r = start(addr, 0)) != I2C_OK) return fail(r);
    clear_addr();
    for (uint16_t i = 0; i < n; i++) {
        if ((r = wait_sr1(I2C_SR1_TXE)) != I2C_OK) return fail(r);
        I2C1->DR = d[i];
    }
    if ((r = wait_sr1(I2C_SR1_BTF)) != I2C_OK) return fail(r);
    I2C1->CR1 |= I2C_CR1_STOP;
    return I2C_OK;
}

/*
 * Lectura de registro: START, dirección+W, reg, repeated START, dirección+R, n bytes.
 * El NACK del último byte y el STOP se programan según n, como pide el RM0383 (método con BTF):
 *   n = 1: ACK = 0 antes de limpiar ADDR, STOP, leer.
 *   n = 2: POS = 1 y ACK = 0 antes de limpiar ADDR, esperar BTF, STOP, leer 2.
 *   n > 2: leer hasta que queden 3; BTF, ACK = 0, leer; BTF, STOP, leer 2.
 */
volatile uint8_t g_i2c_stage;   /* diagnóstico: 1 dir+W, 2 registro, 3 dir+R, 4 datos */

int i2c_read_reg(uint8_t addr, uint8_t reg, uint8_t *d, uint16_t n)
{
    int r;
    if (n == 0u) return I2C_OK;
    if ((r = wait_idle()) != I2C_OK) return fail(r);

    g_i2c_stage = 1;
    if ((r = start(addr, 0)) != I2C_OK) return fail(r);
    clear_addr();
    g_i2c_stage = 2;
    if ((r = wait_sr1(I2C_SR1_TXE)) != I2C_OK) return fail(r);
    I2C1->DR = reg;
    if ((r = wait_sr1(I2C_SR1_BTF)) != I2C_OK) return fail(r);
    g_i2c_stage = 3;

    if (n == 1u) {
        if ((r = start(addr, 1)) != I2C_OK) return fail(r);
        I2C1->CR1 &= ~I2C_CR1_ACK;
        clear_addr();
        I2C1->CR1 |= I2C_CR1_STOP;
        if ((r = wait_sr1(I2C_SR1_RXNE)) != I2C_OK) return fail(r);
        d[0] = (uint8_t)I2C1->DR;
    } else if (n == 2u) {
        I2C1->CR1 |= I2C_CR1_ACK;
        if ((r = start(addr, 1)) != I2C_OK) return fail(r);
        I2C1->CR1 = (I2C1->CR1 & ~I2C_CR1_ACK) | I2C_CR1_POS;
        clear_addr();
        if ((r = wait_sr1(I2C_SR1_BTF)) != I2C_OK) return fail(r);
        I2C1->CR1 |= I2C_CR1_STOP;
        d[0] = (uint8_t)I2C1->DR;
        d[1] = (uint8_t)I2C1->DR;
        I2C1->CR1 &= ~I2C_CR1_POS;
    } else {
        I2C1->CR1 |= I2C_CR1_ACK;
        if ((r = start(addr, 1)) != I2C_OK) return fail(r);
        clear_addr();
        uint16_t i = 0;
        while ((int)n - (int)i > 3) {
            if ((r = wait_sr1(I2C_SR1_RXNE)) != I2C_OK) return fail(r);
            d[i++] = (uint8_t)I2C1->DR;
        }
        if ((r = wait_sr1(I2C_SR1_BTF)) != I2C_OK) return fail(r);
        I2C1->CR1 &= ~I2C_CR1_ACK;
        d[i++] = (uint8_t)I2C1->DR;
        if ((r = wait_sr1(I2C_SR1_BTF)) != I2C_OK) return fail(r);
        I2C1->CR1 |= I2C_CR1_STOP;
        d[i++] = (uint8_t)I2C1->DR;
        d[i++] = (uint8_t)I2C1->DR;
    }
    return I2C_OK;
}
