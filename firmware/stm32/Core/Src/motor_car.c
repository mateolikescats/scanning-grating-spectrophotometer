/**
 * motor_car.c: carrusel con A4988. STEP = PB10 = TIM2_CH3 (AF1); DIR = PA8; EN = PB5 (activo en bajo).
 *
 * TIM2 cuenta a 1 MHz (PSC = 99). Período = ARR + 1 us = 1 / f_pasos.
 * Canal 3 en PWM modo 2: la salida está en 0 mientras CNT < CCR3 y en 1 después. Con
 * CCR3 = ARR + 1 - 10, cada período termina con un pulso de 10 us (el A4988 pide >= 1 us).
 * Cada desborde (update) = 1 pulso ya dado: la interrupción cuenta y, al llegar a N, apaga el
 * contador. Como el contador vuelve a 0 en el update, la salida queda en 0: salen exactamente N pulsos.
 *
 * Rampa: la frecuencia sube de F_START a F_MAX en RAMP pasos y baja igual al final, para no
 * perder pasos (el par de un paso a paso baja con la velocidad).
 */
#include "motors.h"
#include "board.h"
#include "system.h"

#define PULSE_US   10u
#define F_START    (150u * CAR_USTEP)    /* Hz */
#define F_MAX      (500u * CAR_USTEP)
#define F_HOME     (120u * CAR_USTEP)
#define RAMP       (30 * CAR_USTEP)      /* pasos de aceleración */

int32_t g_car_offset = 0;

static volatile int32_t s_pos;           /* pasos absolutos, 0 = flanco de la bandera */
static volatile int32_t s_total, s_done;
static volatile int8_t  s_dir;
static volatile uint8_t s_busy, s_homing, s_homed;
static volatile uint32_t s_fmax, s_f0;      /* frecuencia de crucero y de arranque de la rampa */
static int s_cuv;

static void set_freq(uint32_t f)
{
    uint32_t arr = 1000000u / f - 1u;
    TIM2->ARR  = arr;
    TIM2->CCR3 = arr + 1u - PULSE_US;
}

void car_init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN | RCC_AHB1ENR_GPIOBEN;
    RCC->APB1ENR |= RCC_APB1ENR_TIM2EN;

    gpio_set(CAR_EN_PORT, CAR_EN_PIN);                 /* motor suelto al arrancar */
    gpio_mode(CAR_EN_PORT, CAR_EN_PIN, GPIO_OUT);
    gpio_mode(CAR_DIR_PORT, CAR_DIR_PIN, GPIO_OUT);
    gpio_af(CAR_STEP_PORT, CAR_STEP_PIN, 1);

    TIM2->CR1   = TIM_CR1_ARPE | TIM_CR1_URS;          /* URS: solo el desborde genera interrupción */
    TIM2->PSC   = 100u - 1u;                           /* 100 MHz / 100 = 1 MHz */
    TIM2->CCMR2 = (7u << TIM_CCMR2_OC3M_Pos) | TIM_CCMR2_OC3PE;   /* PWM modo 2 con precarga */
    TIM2->CCER  = TIM_CCER_CC3E;
    set_freq(F_START);
    TIM2->EGR   = TIM_EGR_UG;
    TIM2->SR    = 0;
    TIM2->DIER  = TIM_DIER_UIE;
    NVIC_SetPriority(TIM2_IRQn, PRIO_MOTOR);
    NVIC_EnableIRQ(TIM2_IRQn);
}

static void stop(void)
{
    TIM2->CR1 &= ~TIM_CR1_CEN;
    TIM2->SR = 0;                                       /* descarta un update pendiente */
    NVIC_ClearPendingIRQ(TIM2_IRQn);
    s_busy = 0;
}

void TIM2_IRQHandler(void)
{
    if (!(TIM2->SR & TIM_SR_UIF)) return;
    TIM2->SR = ~TIM_SR_UIF;
    s_pos += s_dir;
    s_done++;
    if (s_done >= s_total) { stop(); return; }

    int32_t k = s_done;                                 /* pasos dados */
    int32_t left = s_total - s_done;                    /* pasos que faltan */
    if (left < k) k = left;
    if (k > RAMP) k = RAMP;
    /* s_f0 <= s_fmax siempre (ver start), así que la resta no se desborda */
    set_freq(s_f0 + (s_fmax - s_f0) * (uint32_t)k / (uint32_t)RAMP);
}

/* Lo llama la interrupción EXTI0 (flanco de subida del ITR del carrusel). */
void car_on_flag(void)
{
    if (!s_homing) return;
    stop();
    s_pos = 0;
    s_homing = 0;
    s_homed = 1;
}

static void start(int32_t steps, uint32_t fmax)
{
    if (steps == 0) return;
    s_dir = (steps > 0) ? 1 : -1;
    if (s_dir > 0) gpio_set(CAR_DIR_PORT, CAR_DIR_PIN); else gpio_clr(CAR_DIR_PORT, CAR_DIR_PIN);
    gpio_clr(CAR_EN_PORT, CAR_EN_PIN);                 /* energizar */
    delay_us(20);                                       /* DIR estable antes del primer flanco */
    s_total = (steps > 0) ? steps : -steps;
    s_done  = 0;
    s_fmax  = fmax;
    s_f0    = (fmax < F_START) ? fmax : F_START;   /* homing (F_HOME < F_START): velocidad constante */
    s_busy  = 1;
    set_freq(s_f0);
    TIM2->EGR = TIM_EGR_UG;                             /* carga ARR/CCR3 ya (sin interrupción, URS = 1) */
    TIM2->CNT = 0;
    TIM2->CR1 |= TIM_CR1_CEN;
}

/* Espera a que termine el movimiento, con tiempo límite. */
static int wait_done(uint32_t timeout_ms)
{
    uint32_t t0 = millis();
    while (s_busy) {
        if ((millis() - t0) > timeout_ms) { stop(); return -1; }
    }
    return 0;
}

int car_move_rel(int32_t steps)
{
    s_cuv = 0;
    start(steps, F_MAX);
    int32_t n = steps > 0 ? steps : -steps;
    return wait_done(2000u + (uint32_t)n * 1000u / F_START);
}

/*
 * Homing: el ITR da 1 cuando la bandera está en la ranura.
 *   1. Si la bandera ya está adentro, avanzar hasta salir.
 *   2. Avanzar despacio (siempre en el mismo sentido) hasta el flanco de subida: ahí pos = 0.
 *   3. Ir al desplazamiento de la cubeta 1 (g_car_offset).
 */
int car_home(void)
{
    s_homed = 0;
    s_cuv = 0;
    for (int i = 0; i < CAR_SPR && itr_car(); i += 2 * CAR_USTEP) {
        start(2 * CAR_USTEP, F_HOME);
        if (wait_done(500)) return -2;
    }
    if (itr_car()) return -1;                           /* nunca salió: ITR o bandera mal */

    s_homing = 1;
    start((CAR_SPR * 12) / 10, F_HOME);                 /* hasta 1,2 vueltas buscando */
    wait_done(20000u);
    s_homing = 0;
    if (!s_homed) return -1;

    delay_ms(50);
    return car_goto_cuvette(1);
}

int car_goto_cuvette(int n)
{
    if (!s_homed) return -3;
    if (n < 1 || n > CAR_NCUV) return -4;
    /* posición absoluta desde el origen, redondeada: el error no se acumula de cubeta en cubeta */
    int32_t target = g_car_offset + ((2 * (n - 1) * CAR_SPR + CAR_NCUV) / (2 * CAR_NCUV));
    int32_t delta  = (target - s_pos) % CAR_SPR;
    if (delta < 0) delta += CAR_SPR;                    /* siempre hacia adelante */
    int r = 0;
    if (delta) {
        start(delta, F_MAX);
        r = wait_done(2000u + (uint32_t)delta * 1000u / F_START);
    }
    s_pos = ((s_pos % CAR_SPR) + CAR_SPR) % CAR_SPR;
    if (r == 0) s_cuv = n;
    return r;
}

/* Respaldo del ITR: el usuario dejó la cubeta 1 frente al haz; desde aquí se cuentan las demás. */
void car_set_zero(void)
{
    s_pos   = ((g_car_offset % CAR_SPR) + CAR_SPR) % CAR_SPR;   /* = posición de la cubeta 1 */
    s_homed = 1;
    s_cuv   = 1;
}

void car_release(void)
{
    stop();
    gpio_set(CAR_EN_PORT, CAR_EN_PIN);
}

int32_t car_pos(void)     { return s_pos; }
int     car_homed(void)   { return s_homed; }
int     car_cuvette(void) { return s_cuv; }
