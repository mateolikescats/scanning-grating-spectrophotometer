/**
 * uart.c: USART2 (PA2 TX / PA3 RX, AF7, APB1 50 MHz) y USART6 (PC6 TX / PC7 RX, AF8, APB2 100 MHz).
 *
 * RX: interrupción RXNE -> búfer circular por puerto. El lazo principal arma líneas con uart_getline().
 * TX: por sondeo de TXE (los mensajes son cortos); con tiempo límite para no colgarse nunca.
 * BRR (sobremuestreo x16) = f_PCLK / baudios: 50e6/115200 = 434 y 100e6/115200 = 868.
 */
#include <stdarg.h>
#include <stdio.h>
#include "uart.h"
#include "board.h"
#include "system.h"

#define RXBUF   128u            /* potencia de 2 */
#define LINEMAX 96u

typedef struct {
    USART_TypeDef    *u;
    volatile uint8_t  buf[RXBUF];
    volatile uint16_t head;     /* lo escribe la interrupción */
    uint16_t          tail;     /* lo lee el lazo principal   */
    char              line[LINEMAX];
    uint16_t          len;
    uint8_t           echo;     /* eco solo en la consola de picocom */
} port_t;

static port_t s_p2 = { .u = USART2, .echo = 1 };
static port_t s_p6 = { .u = USART6, .echo = 0 };

static void rx_isr(port_t *p)
{
    uint32_t sr = p->u->SR;
    if (sr & (USART_SR_RXNE | USART_SR_ORE | USART_SR_FE | USART_SR_NE)) {
        uint8_t c = (uint8_t)p->u->DR;              /* leer DR después de SR limpia ORE/FE/NE */
        if (sr & USART_SR_RXNE) {
            uint16_t next = (uint16_t)((p->head + 1u) & (RXBUF - 1u));
            if (next != p->tail) { p->buf[p->head] = c; p->head = next; }
        }
    }
}
void USART2_IRQHandler(void) { rx_isr(&s_p2); }
void USART6_IRQHandler(void) { rx_isr(&s_p6); }

static void port_init(USART_TypeDef *u, uint32_t pclk, IRQn_Type irq)
{
    u->CR1 = 0;
    u->BRR = (pclk + 57600u) / 115200u;             /* redondeado */
    u->CR1 = USART_CR1_UE | USART_CR1_TE | USART_CR1_RE | USART_CR1_RXNEIE;
    NVIC_SetPriority(irq, PRIO_UART);
    NVIC_EnableIRQ(irq);
}

void uart_init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN | RCC_AHB1ENR_GPIOCEN;
    RCC->APB1ENR |= RCC_APB1ENR_USART2EN;
    RCC->APB2ENR |= RCC_APB2ENR_USART6EN;

    gpio_af(GPIOA, 2, 7); gpio_af(GPIOA, 3, 7); gpio_pull(GPIOA, 3, PULL_UP);
    gpio_af(GPIOC, 6, 8); gpio_af(GPIOC, 7, 8); gpio_pull(GPIOC, 7, PULL_UP);   /* RX en reposo = 1 aunque el ESP32 no esté */

    port_init(USART2, APB1_HZ, USART2_IRQn);
    port_init(USART6, APB2_HZ, USART6_IRQn);
}

static void putc_port(USART_TypeDef *u, char c)
{
    uint32_t t0 = millis();
    while (!(u->SR & USART_SR_TXE)) {
        if ((millis() - t0) > 2u) return;           /* nunca bloquear la máquina por la consola */
    }
    u->DR = (uint8_t)c;
}

static void putc_all(char c)
{
    putc_port(USART2, c);
    putc_port(USART6, c);
}

void uart_write(const char *s)
{
    while (*s) {
        if (*s == '\n') putc_all('\r');
        putc_all(*s++);
    }
}

void uart_printf(const char *fmt, ...)
{
    char buf[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    uart_write(buf);
}

/* Procesa lo recibido en un puerto; devuelve la línea cuando llega '\r' o '\n'. */
static const char *port_line(port_t *p)
{
    while (p->tail != p->head) {
        char c = (char)p->buf[p->tail];
        p->tail = (uint16_t)((p->tail + 1u) & (RXBUF - 1u));

        if (c == '\r' || c == '\n') {
            if (p->echo) { putc_port(p->u, '\r'); putc_port(p->u, '\n'); }
            if (p->len == 0u) continue;
            p->line[p->len] = '\0';
            p->len = 0;
            return p->line;
        }
        if (c == 0x08 || c == 0x7F) {                /* borrar */
            if (p->len) { p->len--; if (p->echo) { putc_port(p->u, 0x08); putc_port(p->u, ' '); putc_port(p->u, 0x08); } }
            continue;
        }
        if (c < 0x20 || p->len >= LINEMAX - 1u) continue;
        p->line[p->len++] = c;
        if (p->echo) putc_port(p->u, c);
    }
    return 0;
}

const char *uart_getline(void)
{
    const char *l = port_line(&s_p2);
    return l ? l : port_line(&s_p6);
}

/* Vacía lo recibido; cuenta como tecla cualquier byte que no sea '\r' o '\n'. Así el '\n'
 * que queda de un "\r\n" (panel o ESP32) no detiene un SCAN recién empezado. */
static int drain_keys(port_t *p)
{
    int hit = 0;
    while (p->tail != p->head) {
        uint8_t c = p->buf[p->tail];
        p->tail = (uint16_t)((p->tail + 1u) & (RXBUF - 1u));
        if (c != '\r' && c != '\n') hit = 1;
    }
    return hit;
}

int uart_abort_requested(void)
{
    int h2 = drain_keys(&s_p2);
    int h6 = drain_keys(&s_p6);
    return h2 || h6;
}
