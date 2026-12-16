/**
 * system.h: reloj a 100 MHz, SysTick de 1 ms, retardos y latido (TIM9 -> PH1).
 */
#ifndef SYSTEM_H
#define SYSTEM_H

#include <stdint.h>

void     clock_init(void);       /* HSI -> PLL a 100 MHz, APB1 /2, APB2 /1  */
void     systick_init(void);     /* interrupción cada 1 ms                  */
void     heartbeat_init(void);   /* TIM9 conmuta PH1 2,5 veces por segundo  */
uint32_t millis(void);
void     delay_ms(uint32_t ms);
void     delay_us(uint32_t us);  /* con el contador de ciclos DWT           */

#endif
