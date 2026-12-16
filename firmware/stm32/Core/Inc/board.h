/**
 * board.h: relojes, pines y utilidades de GPIO por registros.
 * Mapa completo y justificación: docs/PINES_NUCLEO.md.
 */
#ifndef BOARD_H
#define BOARD_H

#include <stdint.h>
#include "stm32f4xx.h"

/* ---- Relojes (ver system.c) ---- */
#define SYSCLK_HZ     100000000u   /* HSI 16 MHz -> PLL (M=8, N=100, P=2) */
#define APB1_HZ        50000000u   /* USART2, I2C1                        */
#define APB2_HZ       100000000u   /* USART6, SYSCFG                      */
#define TIMCLK_HZ     100000000u   /* TIM2/TIM5 (APB1 x2) y TIM9 (APB2)   */

/* ---- Pines ---- */
#define LED_PORT      GPIOC        /* base del 2N2222 (LED de medición)   */
#define LED_PIN       4u
#define HB_PORT       GPIOH        /* LED de latido de la tarjeta         */
#define HB_PIN        1u

#define CAR_DIR_PORT  GPIOA        /* A4988 DIR                           */
#define CAR_DIR_PIN   8u
#define CAR_STEP_PORT GPIOB        /* A4988 STEP = TIM2_CH3, AF1          */
#define CAR_STEP_PIN  10u
#define CAR_EN_PORT   GPIOB        /* A4988 EN (activo en bajo)           */
#define CAR_EN_PIN    5u

#define ITR_CAR_PORT  GPIOA        /* ITR9608 carrusel: EXTI0             */
#define ITR_CAR_PIN   0u
#define ITR_SW_PORT   GPIOA        /* ITR9608 barrido: EXTI1              */
#define ITR_SW_PIN    1u

/* ULN2003 IN1..IN4: PC0, PC1, PB0, PA4 (en motor_sweep.c) */

/* ---- GPIO por registros ---- */
enum { GPIO_IN = 0u, GPIO_OUT = 1u, GPIO_AF = 2u, GPIO_AN = 3u };
enum { PULL_NONE = 0u, PULL_UP = 1u, PULL_DOWN = 2u };

static inline void gpio_mode(GPIO_TypeDef *p, uint32_t pin, uint32_t mode)
{
    p->MODER = (p->MODER & ~(3u << (2u * pin))) | (mode << (2u * pin));
}
static inline void gpio_pull(GPIO_TypeDef *p, uint32_t pin, uint32_t pull)
{
    p->PUPDR = (p->PUPDR & ~(3u << (2u * pin))) | (pull << (2u * pin));
}
static inline void gpio_fast(GPIO_TypeDef *p, uint32_t pin)          /* velocidad alta */
{
    p->OSPEEDR |= (3u << (2u * pin));
}
static inline void gpio_opendrain(GPIO_TypeDef *p, uint32_t pin)
{
    p->OTYPER |= (1u << pin);
}
static inline void gpio_af(GPIO_TypeDef *p, uint32_t pin, uint32_t af)
{
    volatile uint32_t *r = &p->AFR[pin >> 3];
    uint32_t sh = 4u * (pin & 7u);
    *r = (*r & ~(0xFu << sh)) | (af << sh);
    gpio_mode(p, pin, GPIO_AF);
}
static inline void gpio_set(GPIO_TypeDef *p, uint32_t pin)  { p->BSRR = (1u << pin); }
static inline void gpio_clr(GPIO_TypeDef *p, uint32_t pin)  { p->BSRR = (1u << (pin + 16u)); }
static inline uint32_t gpio_read(GPIO_TypeDef *p, uint32_t pin) { return (p->IDR >> pin) & 1u; }

/* ---- Prioridades de interrupción (0 = la más alta) ---- */
#define PRIO_EXTI     0u   /* el homing tiene que frenar el motor ya      */
#define PRIO_MOTOR    1u   /* TIM2 y TIM5: un paso por interrupción       */
#define PRIO_UART     2u
#define PRIO_HB       3u
/* SysTick queda en la más baja (la pone SysTick_Config) */

#endif
