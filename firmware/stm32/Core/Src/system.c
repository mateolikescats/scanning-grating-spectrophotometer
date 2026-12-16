/**
 * system.c: reloj, SysTick, retardos y latido.
 *
 * Orden de arranque del reloj (RM0383, cap. 6 RCC y 3 Flash):
 *   1. reloj de PWR y regulador en escala 1 (VOS = 11): sin esto no se puede ir a 100 MHz
 *   2. 3 estados de espera en la flash (tabla de latencia, 90-100 MHz a 3,3 V)
 *   3. PLL: HSI 16 MHz / M=8 = 2 MHz -> x N=100 = 200 MHz (VCO) -> / P=2 = 100 MHz
 *   4. prescalers: AHB /1 (100), APB1 /2 (50, su máximo), APB2 /1 (100)
 *   5. SW = PLL y esperar a que SWS lo confirme
 */
#include "system.h"
#include "board.h"

static volatile uint32_t s_ms;

void clock_init(void)
{
    RCC->APB1ENR |= RCC_APB1ENR_PWREN;
    PWR->CR |= PWR_CR_VOS;                                   /* escala 1 */

    FLASH->ACR = FLASH_ACR_LATENCY_3WS | FLASH_ACR_PRFTEN | FLASH_ACR_ICEN | FLASH_ACR_DCEN;

    RCC->CR |= RCC_CR_HSION;
    while (!(RCC->CR & RCC_CR_HSIRDY)) { }

    RCC->CR &= ~RCC_CR_PLLON;
    while (RCC->CR & RCC_CR_PLLRDY) { }
    RCC->PLLCFGR = (8u   << RCC_PLLCFGR_PLLM_Pos)
                 | (100u << RCC_PLLCFGR_PLLN_Pos)
                 | (0u   << RCC_PLLCFGR_PLLP_Pos)            /* 00 = P/2 */
                 | (4u   << RCC_PLLCFGR_PLLQ_Pos)
                 | RCC_PLLCFGR_PLLSRC_HSI;
    RCC->CR |= RCC_CR_PLLON;
    while (!(RCC->CR & RCC_CR_PLLRDY)) { }

    RCC->CFGR = (RCC->CFGR & ~(RCC_CFGR_HPRE | RCC_CFGR_PPRE1 | RCC_CFGR_PPRE2))
              | RCC_CFGR_HPRE_DIV1 | RCC_CFGR_PPRE1_DIV2 | RCC_CFGR_PPRE2_DIV1;
    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | RCC_CFGR_SW_PLL;
    while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_PLL) { }

    SystemCoreClock = SYSCLK_HZ;

    /* contador de ciclos para delay_us() */
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

void systick_init(void)
{
    SysTick_Config(SYSCLK_HZ / 1000u);                       /* 100 000 ciclos = 1 ms */
}

void SysTick_Handler(void)
{
    s_ms++;
}

uint32_t millis(void)
{
    return s_ms;
}

void delay_ms(uint32_t ms)
{
    uint32_t t0 = s_ms;
    while ((s_ms - t0) < ms) { }
}

void delay_us(uint32_t us)
{
    uint32_t t0 = DWT->CYCCNT, n = us * (SYSCLK_HZ / 1000000u);
    while ((DWT->CYCCNT - t0) < n) { }
}

/*
 * Latido: TIM9 cuenta a 100 MHz. PSC = 10000-1 -> 10 kHz; ARR = 4000-1 -> desborda cada 0,4 s.
 * Cada desborde conmuta PH1: 2,5 conmutaciones por segundo, igual que en la tarea (allí a 16 MHz).
 * TIM9 no tiene salida en PH1, por eso se conmuta el pin dentro de la interrupción.
 */
void heartbeat_init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOHEN;
    gpio_mode(HB_PORT, HB_PIN, GPIO_OUT);

    RCC->APB2ENR |= RCC_APB2ENR_TIM9EN;
    TIM9->PSC  = 10000u - 1u;
    TIM9->ARR  = 4000u - 1u;
    TIM9->EGR  = TIM_EGR_UG;            /* carga PSC ya */
    TIM9->SR   = 0;
    TIM9->DIER = TIM_DIER_UIE;
    TIM9->CR1  = TIM_CR1_CEN;
    NVIC_SetPriority(TIM1_BRK_TIM9_IRQn, PRIO_HB);
    NVIC_EnableIRQ(TIM1_BRK_TIM9_IRQn);
}

void TIM1_BRK_TIM9_IRQHandler(void)
{
    if (TIM9->SR & TIM_SR_UIF) {
        TIM9->SR = ~TIM_SR_UIF;
        HB_PORT->ODR ^= (1u << HB_PIN);
    }
}
