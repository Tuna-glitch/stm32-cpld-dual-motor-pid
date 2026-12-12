#include "timer.h"
#include "stm32f4xx.h"

static volatile uint32_t g_sys_tick_ms = 0U;

/* Weak hook overridden by motor control module */
__weak void Motor_ControlTick10ms(void)
{
}

void TIMER1_Init(void)
{
    /* Enable TIM1 clock on APB2 (TIM1CLK = 168 MHz when PPRE2 = /2) */
    RCC->APB2ENR |= RCC_APB2ENR_TIM1EN;

    TIM1->CR1 &= ~TIM_CR1_CEN;

    /* 168 MHz / 1680 = 100 kHz counter clock; 1000 ticks = 10 ms (100 Hz) */
    TIM1->PSC = 1680U - 1U;
    TIM1->ARR = 1000U - 1U;
    TIM1->RCR = 0U;
    TIM1->CNT = 0U;

    /* Generate update event to load PSC & ARR immediately, then clear UIF */
    TIM1->EGR = TIM_EGR_UG;
    TIM1->SR  = 0U;

    /* Enable Update Interrupt */
    TIM1->DIER |= TIM_DIER_UIE;

    /* Priority lower than USART1/DMA RX so serial bytes are never dropped */
    NVIC_SetPriority(TIM1_UP_TIM10_IRQn, 2U);
    NVIC_EnableIRQ(TIM1_UP_TIM10_IRQn);

    /* Enable TIM1 counter */
    TIM1->CR1 |= TIM_CR1_CEN;
}

uint32_t Timer_GetTickMs(void)
{
    return g_sys_tick_ms;
}

void TIM1_UP_TIM10_IRQHandler(void)
{
    if (TIM1->SR & TIM_SR_UIF) {
        TIM1->SR = (uint16_t)(~TIM_SR_UIF);
        g_sys_tick_ms += CONTROL_LOOP_PERIOD_MS;
        Motor_ControlTick10ms();
    }
}
