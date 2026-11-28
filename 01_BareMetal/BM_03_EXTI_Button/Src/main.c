/*
 * BM_03_EXTI_Button - STM32F439NI, registers only (no HAL)
 *
 * Goal: a peripheral interrupt wired by hand: GPIO -> SYSCFG -> EXTI -> NVIC -> handler.
 *   Button : WAKEUP on PA0 (STM324x9I-EVAL, high when pressed) -> EXTI line 0, rising edge
 *   LED    : PG6 toggles on every press
 *
 * Path of the signal (inspect each register):
 *   SYSCFG->EXTICR[0]  selects which port drives EXTI0 (0 = port A)
 *   EXTI->IMR / RTSR   unmask line 0, trigger on rising edge
 *   NVIC_EnableIRQ     -> core_cm4.h, enables EXTI0_IRQn in the NVIC
 *   EXTI0_IRQHandler   -> name comes from the vector table in startup_stm32f439xx.s
 *   EXTI->PR           pending flag, cleared by writing 1
 *
 * Compare with 02_Interrupts/IRQ_01_GPIO_EXTI, which does the same with HAL
 * (HAL_GPIO_Init -> HAL_GPIO_EXTI_IRQHandler -> HAL_GPIO_EXTI_Callback).
 */
#include "stm32f4xx.h"

#define BTN_PIN   0U      /* PA0 */
#define LED_PIN   6U      /* PG6 */

static volatile uint32_t g_presses;

void EXTI0_IRQHandler(void)
{
    if (EXTI->PR & EXTI_PR_PR0) {
        EXTI->PR = EXTI_PR_PR0;                 /* clear pending: write 1 */
        GPIOG->ODR ^= (1U << LED_PIN);          /* toggle LED */
        g_presses++;                            /* watch this in the debugger */
    }
}

int main(void)
{
    /* Clocks: GPIOA, GPIOG (AHB1) and SYSCFG (APB2) */
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN | RCC_AHB1ENR_GPIOGEN;
    RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN;
    (void)RCC->APB2ENR;

    /* LED: PG6 output */
    GPIOG->MODER = (GPIOG->MODER & ~(3U << (LED_PIN * 2U))) | (1U << (LED_PIN * 2U));

    /* Button: PA0 input (MODER = 00), no pull (board has its own resistor) */
    GPIOA->MODER &= ~(3U << (BTN_PIN * 2U));
    GPIOA->PUPDR &= ~(3U << (BTN_PIN * 2U));

    /* Route PA0 to EXTI line 0 */
    SYSCFG->EXTICR[0] = (SYSCFG->EXTICR[0] & ~SYSCFG_EXTICR1_EXTI0) | SYSCFG_EXTICR1_EXTI0_PA;

    /* EXTI line 0: interrupt unmasked, rising edge */
    EXTI->IMR  |=  EXTI_IMR_MR0;
    EXTI->RTSR |=  EXTI_RTSR_TR0;
    EXTI->FTSR &= ~EXTI_FTSR_TR0;
    EXTI->PR    =  EXTI_PR_PR0;                 /* clear any stale pending flag */

    /* NVIC: 4 priority bits on STM32F4, lower number = higher priority */
    NVIC_SetPriority(EXTI0_IRQn, 5);
    NVIC_EnableIRQ(EXTI0_IRQn);

    while (1) {
        __WFI();                                /* everything happens in the ISR */
    }
}
