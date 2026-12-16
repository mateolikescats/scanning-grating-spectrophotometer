/**
 * itr.c: los dos ITR9608. PA0 -> EXTI0 (carrusel), PA1 -> EXTI1 (barrido).
 * Colector con pull-up de 10 kOhm a 3V3: bandera dentro de la ranura = haz cortado = pin en 1.
 * Interrupción en el flanco de subida (la bandera entra); solo actúa si hay homing en curso.
 * Para las EXTI hay que encender SYSCFG (APB2) y elegir el puerto en EXTICR1 (PA = 0).
 */
#include "motors.h"
#include "board.h"

void car_on_flag(void);
void sw_on_flag(void);

void itr_init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN;
    gpio_mode(ITR_CAR_PORT, ITR_CAR_PIN, GPIO_IN);
    gpio_mode(ITR_SW_PORT,  ITR_SW_PIN,  GPIO_IN);

    SYSCFG->EXTICR[0] &= ~(SYSCFG_EXTICR1_EXTI0 | SYSCFG_EXTICR1_EXTI1);   /* puerto A */
    EXTI->RTSR |= EXTI_RTSR_TR0 | EXTI_RTSR_TR1;                            /* flanco de subida */
    EXTI->FTSR &= ~(EXTI_FTSR_TR0 | EXTI_FTSR_TR1);
    EXTI->PR    = EXTI_PR_PR0 | EXTI_PR_PR1;
    EXTI->IMR  |= EXTI_IMR_MR0 | EXTI_IMR_MR1;

    NVIC_SetPriority(EXTI0_IRQn, PRIO_EXTI); NVIC_EnableIRQ(EXTI0_IRQn);
    NVIC_SetPriority(EXTI1_IRQn, PRIO_EXTI); NVIC_EnableIRQ(EXTI1_IRQn);
}

void EXTI0_IRQHandler(void)
{
    EXTI->PR = EXTI_PR_PR0;
    car_on_flag();
}

void EXTI1_IRQHandler(void)
{
    EXTI->PR = EXTI_PR_PR1;
    sw_on_flag();
}

int itr_car(void) { return (int)gpio_read(ITR_CAR_PORT, ITR_CAR_PIN); }
int itr_sw(void)  { return (int)gpio_read(ITR_SW_PORT,  ITR_SW_PIN);  }
