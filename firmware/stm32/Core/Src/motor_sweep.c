/**
 * motor_sweep.c: 28BYJ-48 (versión de 12 V) con ULN2003. IN1..IN4 = PC0, PC1, PB0, PA4.
 *
 * TIM5 cuenta a 1 MHz y su interrupción de update da UN medio paso: avanza o retrocede un
 * estado en la tabla de 8 y escribe los 4 pines. Frecuencia de la interrupción = medios pasos/s.
 * Al terminar, IN1-IN4 = 0: la reductora sostiene el carro y el motor no se calienta.
 *
 * Juego de la reductora: todas las posiciones se alcanzan subiendo (+). Si el destino está
 * por debajo, se baja BACKLASH medios pasos de más y se sube hasta él.
 */
#include "motors.h"
#include "board.h"
#include "system.h"

#define F_RUN      500u      /* medios pasos/s */
#define F_HOME     350u
#define BACKLASH   40        /* medios pasos (~0,4 mm) */
#define DIR_SIGN   1         /* si "+" aleja el carro del origen al revés, pon -1 */

static GPIO_TypeDef *const s_port[4] = { GPIOC, GPIOC, GPIOB, GPIOA };
static const uint8_t       s_pin[4]  = { 0, 1, 0, 4 };

static const uint8_t SEQ[8] = {          /* bit0 = IN1 ... bit3 = IN4 (docs/MOTORES.md) */
    0x1, 0x3, 0x2, 0x6, 0x4, 0xC, 0x8, 0x9
};

static volatile int32_t s_pos, s_target;
static volatile uint8_t s_phase, s_busy, s_homing, s_homed;

static void coils(uint8_t m)
{
    for (int i = 0; i < 4; i++) {
        if (m & (1u << i)) gpio_set(s_port[i], s_pin[i]); else gpio_clr(s_port[i], s_pin[i]);
    }
}

void sw_init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN | RCC_AHB1ENR_GPIOBEN | RCC_AHB1ENR_GPIOCEN;
    RCC->APB1ENR |= RCC_APB1ENR_TIM5EN;
    coils(0);
    for (int i = 0; i < 4; i++) gpio_mode(s_port[i], s_pin[i], GPIO_OUT);

    TIM5->PSC  = 100u - 1u;                        /* 1 MHz */
    TIM5->ARR  = 1000000u / F_RUN - 1u;
    TIM5->CR1  = TIM_CR1_URS;
    TIM5->EGR  = TIM_EGR_UG;
    TIM5->SR   = 0;
    TIM5->DIER = TIM_DIER_UIE;
    NVIC_SetPriority(TIM5_IRQn, PRIO_MOTOR);
    NVIC_EnableIRQ(TIM5_IRQn);
}

static void stop(void)
{
    TIM5->CR1 &= ~TIM_CR1_CEN;
    TIM5->SR = 0;                                  /* descarta un update pendiente */
    NVIC_ClearPendingIRQ(TIM5_IRQn);
    coils(0);
    s_busy = 0;
}

void TIM5_IRQHandler(void)
{
    if (!(TIM5->SR & TIM_SR_UIF)) return;
    TIM5->SR = ~TIM_SR_UIF;
    if (s_pos == s_target) { stop(); return; }
    int8_t step = (s_target > s_pos) ? 1 : -1;
    s_phase = (uint8_t)((s_phase + step * DIR_SIGN) & 7u);
    coils(SEQ[s_phase]);
    s_pos += step;
}

/* Lo llama la interrupción EXTI1 (flanco de subida del ITR del barrido). */
void sw_on_flag(void)
{
    if (!s_homing) return;
    stop();
    s_pos = 0;
    s_target = 0;
    s_homing = 0;
    s_homed = 1;
}

static int run_to(int32_t target, uint32_t f)
{
    if (target == s_pos) return 0;
    uint32_t n = (uint32_t)((target > s_pos) ? target - s_pos : s_pos - target);
    s_target = target;
    s_busy = 1;
    coils(SEQ[s_phase]);                           /* energizar en la fase actual antes de moverse */
    TIM5->ARR = 1000000u / f - 1u;
    TIM5->EGR = TIM_EGR_UG;
    TIM5->CNT = 0;
    TIM5->CR1 |= TIM_CR1_CEN;
    uint32_t t0 = millis(), to = 1000u + n * 1000u / f * 2u;
    while (s_busy) {
        if ((millis() - t0) > to) { stop(); return -1; }
    }
    return 0;
}

int sw_move_rel(int32_t hs)
{
    return run_to(s_pos + hs, F_RUN);
}

int sw_goto(int32_t hs)
{
    if (!s_homed) return -3;
    if (hs < 0) hs = 0;
    if (hs > SW_MAX_HS) hs = SW_MAX_HS;
    if (hs < s_pos) {                              /* bajar de más y subir: mismo lado siempre */
        int r = run_to(hs - BACKLASH, F_RUN);
        if (r) return r;
    }
    return run_to(hs, F_RUN);
}

/*
 * Homing del barrido: el ITR marca el orden 0, en el extremo "-" del recorrido.
 *   1. Si la bandera ya está adentro, subir hasta salir.
 *   2. Bajar despacio hasta el flanco de subida del ITR: ahí pos = 0.
 */
int sw_home(void)
{
    s_homed = 0;
    if (itr_sw()) {
        run_to(s_pos + 400, F_HOME);
        if (itr_sw()) return -1;
    }
    s_homing = 1;
    run_to(s_pos - (SW_MAX_HS + 800), F_HOME);
    s_homing = 0;
    if (!s_homed) { stop(); return -1; }
    return 0;
}

void    sw_release(void) { stop(); }
/* Respaldo del ITR: el usuario dejó el sensor sobre el orden 0; esta posición pasa a ser 0. */
void sw_set_zero(void)
{
    s_pos   = 0;
    s_homed = 1;
}

int32_t sw_pos(void)     { return s_pos; }
int     sw_homed(void)   { return s_homed; }
