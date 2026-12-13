#include "stm32f4xx.h"
#include "hardware.h"
#include "counter.h"

#ifndef DEMO_SIGNAL
#define DEMO_SIGNAL 1
#endif

uint32_t irq_lock(void)
{
    uint32_t key = __get_PRIMASK();
    __disable_irq();
    return key;
}
void irq_unlock(uint32_t previous) { __set_PRIMASK(previous); }

static void gpio_output(GPIO_TypeDef *port, uint32_t pin)
{
    port->BSRR = 1UL << (pin + 16U);
    MODIFY_REG(port->MODER, 3UL << (2U * pin), 1UL << (2U * pin));
    CLEAR_BIT(port->OTYPER, 1UL << pin);
    CLEAR_BIT(port->PUPDR, 3UL << (2U * pin));
}

void hardware_init(void)
{
    /* SystemInit from CMSIS leaves the reset clock at HSI = 16 MHz.
     * No HSE/ST-LINK clock or PLL is required. */
    SET_BIT(RCC->AHB1ENR, RCC_AHB1ENR_GPIOAEN | RCC_AHB1ENR_GPIOBEN |
                            RCC_AHB1ENR_GPIOCEN | RCC_AHB1ENR_GPIOEEN);
    (void)RCC->AHB1ENR;
    gpio_output(GPIOB, 0U);  /* LD1: threshold result, green. */
    gpio_output(GPIOB, 7U);  /* LD2: latch mode, blue. */
    gpio_output(GPIOB, 14U); /* LD3: ADC conversion timeout, red. */
    CLEAR_BIT(GPIOC->MODER, 3UL << 26U); /* B1 / PC13: active high. */
    MODIFY_REG(GPIOC->PUPDR, 3UL << 26U, 2UL << 26U);
    CLEAR_BIT(GPIOE->MODER, 3UL << 18U); /* D6 / PE9: button to ground. */
    MODIFY_REG(GPIOE->PUPDR, 3UL << 18U, 1UL << 18U);

    /* ADC1 channel 0 on PA0 = D32 / CN10-29, NOT Arduino A0 (PA3). */
    SET_BIT(RCC->APB2ENR, RCC_APB2ENR_ADC1EN);
    (void)RCC->APB2ENR;
    SET_BIT(GPIOA->MODER, 3UL);
    CLEAR_BIT(GPIOA->PUPDR, 3UL);
    MODIFY_REG(ADC->CCR, ADC_CCR_ADCPRE, ADC_CCR_ADCPRE_0); /* PCLK2/4 = 4 MHz. */
    ADC1->CR1 = 0U; /* 12-bit, single channel. */
    ADC1->CR2 = ADC_CR2_EOCS;
    MODIFY_REG(ADC1->SMPR2, ADC_SMPR2_SMP0, ADC_SMPR2_SMP0_2); /* 84 cycles. */
    ADC1->SQR1 = 0U;
    ADC1->SQR3 = 0U;
    SET_BIT(ADC1->CR2, ADC_CR2_ADON);

    SET_BIT(RCC->APB1ENR, RCC_APB1ENR_TIM2EN);
    (void)RCC->APB1ENR;
    MODIFY_REG(GPIOA->MODER, 3UL << 10U, 2UL << 10U); /* PA5 alternate mode. */
    MODIFY_REG(GPIOA->AFR[0], 15UL << 20U, 1UL << 20U); /* AF1 / TIM2_CH1. */
    MODIFY_REG(GPIOA->PUPDR, 3UL << 10U, 2UL << 10U);
    TIM2->CR1 = TIM_CR1_ARPE | TIM_CR1_URS;
    TIM2->CR2 = 0U;
    TIM2->DIER = 0U;
    TIM2->CCER = 0U;
    TIM2->CCMR1 = TIM_CCMR1_CC1S_0; /* TI1 direct, no prescaling/filter. */
    TIM2->CCER = TIM_CCER_CC1E; /* Rising edges; CC1P/CC1NP = 0. */
    TIM2->SMCR = TIM_SMCR_TS_2 | TIM_SMCR_TS_0 |
                  TIM_SMCR_SMS_2 | TIM_SMCR_SMS_1 | TIM_SMCR_SMS_0;
    /* TS=101: TI1FP1. SMS=111: external clock mode 1. */
    TIM2->PSC = 0U;
    NVIC_SetPriority(TIM2_IRQn, 1U);
    NVIC_EnableIRQ(TIM2_IRQn);
}

bool hardware_adc_read(uint16_t *value)
{
    (void)ADC1->DR; /* Discard any stale EOC data. */
    ADC1->SR = 0U;
    SET_BIT(ADC1->CR2, ADC_CR2_SWSTART);
    uint32_t started = g_millis;
    while ((ADC1->SR & ADC_SR_EOC) == 0U) {
        if ((uint32_t)(g_millis - started) >= 2U) { return false; }
    }
    *value = (uint16_t)ADC1->DR;
    return true;
}

bool hardware_reset_pressed(void) { return (GPIOC->IDR & (1UL << 13U)) != 0U; }
bool hardware_mode_pressed(void) { return (GPIOE->IDR & (1UL << 9U)) == 0U; }

void leds_write(bool result, bool latch_mode, bool fault)
{
    uint32_t set = (result ? 1UL : 0UL) | (latch_mode ? 1UL << 7U : 0UL) |
                   (fault ? 1UL << 14U : 0UL);
    GPIOB->BSRR = set | (((1UL | (1UL << 7U) | (1UL << 14U)) & ~set) << 16U);
}

void timer_restart(uint32_t n, bool latch)
{
    CLEAR_BIT(TIM2->CR1, TIM_CR1_CEN);
    TIM2->DIER = 0U;
    /* UG can stop a timer in OPM. Set OPM only after loading PSC/ARR. */
    TIM2->CR1 = TIM_CR1_ARPE | TIM_CR1_URS;
    TIM2->PSC = 0U;
    TIM2->ARR = n - 1U; /* Counts 0..N-1: the Nth rising edge generates update. */
    TIM2->CNT = 0U;
    TIM2->EGR = TIM_EGR_UG;
    TIM2->SR = 0U;
    NVIC_ClearPendingIRQ(TIM2_IRQn);
    if (latch) { SET_BIT(TIM2->CR1, TIM_CR1_OPM); }
    TIM2->DIER = TIM_DIER_UIE;
    SET_BIT(TIM2->CR1, TIM_CR1_CEN);
}
void timer_mode(bool latch)
{
    if (latch) { SET_BIT(TIM2->CR1, TIM_CR1_OPM); }
    else { CLEAR_BIT(TIM2->CR1, TIM_CR1_OPM); }
}
bool timer_pending(void) { return (TIM2->SR & TIM_SR_UIF) != 0U; }
void timer_clear_pending(void) { TIM2->SR = ~TIM_SR_UIF; }
uint32_t timer_count(void) { return TIM2->CNT; }
bool timer_running(void) { return (TIM2->CR1 & TIM_CR1_CEN) != 0U; }

void hardware_demo_start(void)
{
#if DEMO_SIGNAL
    /* Optional 10 Hz, 50% PWM on PA6/D12. Physical jumper PA6 -> PA5 required.
     * External source operation: remove jumper and rebuild DEMO_SIGNAL=0. */
    SET_BIT(RCC->APB1ENR, RCC_APB1ENR_TIM3EN);
    (void)RCC->APB1ENR;
    MODIFY_REG(GPIOA->MODER, 3UL << 12U, 2UL << 12U);
    MODIFY_REG(GPIOA->AFR[0], 15UL << 24U, 2UL << 24U); /* AF2 / TIM3_CH1. */
    CLEAR_BIT(GPIOA->OTYPER, 1UL << 6U);
    TIM3->CR1 = TIM_CR1_ARPE;
    TIM3->PSC = SystemCoreClock / 10000U - 1U; /* APB1 prescaler remains /1. */
    TIM3->ARR = 999U;
    TIM3->CCR1 = 500U;
    TIM3->CCMR1 = TIM_CCMR1_OC1M_2 | TIM_CCMR1_OC1M_1 | TIM_CCMR1_OC1PE;
    TIM3->CCER = TIM_CCER_CC1E;
    TIM3->EGR = TIM_EGR_UG;
    TIM3->SR = 0U;
    SET_BIT(TIM3->CR1, TIM_CR1_CEN);
#endif
}
