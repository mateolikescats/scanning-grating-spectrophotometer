/**
 * motors.h: carrusel (STP-42D166 + A4988, TIM2) y barrido (28BYJ-48 + ULN2003, TIM5),
 * con homing por los ITR9608 (EXTI0 carrusel, EXTI1 barrido).
 * Cómo funcionan los motores: docs/MOTORES.md.
 */
#ifndef MOTORS_H
#define MOTORS_H

#include <stdint.h>

/* ---- Carrusel ---- */
#define CAR_USTEP      1        /* MS1-MS3 sueltos = paso completo; 16 si los pones a 3V3 */
#define CAR_SPR        (200 * CAR_USTEP)   /* pasos por vuelta */
#define CAR_NCUV       6

void    car_init(void);
int     car_home(void);                  /* 0 = ok, <0 = no encontró la bandera */
int     car_goto_cuvette(int n);         /* 1..6; exige homing                 */
int     car_move_rel(int32_t steps);     /* prueba: N pasos (signo = sentido)  */
void    car_release(void);               /* EN = 1: bobinas sueltas            */
void    car_set_zero(void);              /* sin ITR: la cubeta 1 está en el haz */
int32_t car_pos(void);
int     car_homed(void);
int     car_cuvette(void);               /* 0 = desconocida                    */
extern int32_t g_car_offset;             /* pasos de la bandera a la cubeta 1  */

/* ---- Barrido ---- */
#define SW_MAX_HS      5400     /* límite blando, en medios pasos desde el origen (~50 mm) */

void    sw_init(void);
int     sw_home(void);
int     sw_goto(int32_t hs);             /* medios pasos absolutos, llegando siempre desde abajo */
int     sw_move_rel(int32_t hs);         /* prueba: N medios pasos sin límites */
void    sw_release(void);                /* IN1-IN4 = 0 */
void    sw_set_zero(void);               /* sin ITR: el sensor está en el orden 0 */
int32_t sw_pos(void);
int     sw_homed(void);

/* ---- ITR ---- */
void    itr_init(void);
int     itr_car(void);                   /* 1 = bandera dentro de la ranura */
int     itr_sw(void);

#endif
