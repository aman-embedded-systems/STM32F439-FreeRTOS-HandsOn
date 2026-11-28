/*
 * BM_01_GPIO_Blink - STM32F439NI, registers only (no HAL)
 *
 * Goal: drive a GPIO pin by writing the peripheral registers yourself.
 *   LED1 on the STM324x9I-EVAL = PG6 (change LED_PORT/LED_PIN for your board).
 *
 * Clock: after reset the core runs from HSI = 16 MHz (SystemInit leaves it there).
 *
 * Things to inspect (Ctrl+Click on the names):
 *   RCC->AHB1ENR, RCC_AHB1ENR_GPIOGEN       -> stm32f439xx.h (register map + bit masks)
 *   GPIO_TypeDef (MODER, OTYPER, BSRR, ODR) -> stm32f439xx.h
 *   Reference manual RM0090: section 6 (RCC) and 8 (GPIO)
 */
#include "stm32f4xx.h"

#define LED_PORT   GPIOG
#define LED_PIN    6U

static void delay_loop(volatile uint32_t count)
{
    while (count--) {
        __NOP();
    }
}

int main(void)
{
    /* 1. Enable the clock of GPIO port G (AHB1 bus). Without it, writes are ignored. */
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOGEN;
    (void)RCC->AHB1ENR;                       /* read back: wait for the clock to be on */

    /* 2. PG6 as general-purpose output: MODER[13:12] = 01 */
    LED_PORT->MODER &= ~(3U << (LED_PIN * 2U));
    LED_PORT->MODER |=  (1U << (LED_PIN * 2U));

    /* 3. Push-pull (OTYPER = 0), low speed, no pull-up/down */
    LED_PORT->OTYPER  &= ~(1U << LED_PIN);
    LED_PORT->OSPEEDR &= ~(3U << (LED_PIN * 2U));
    LED_PORT->PUPDR   &= ~(3U << (LED_PIN * 2U));

    while (1) {
        LED_PORT->BSRR = (1U << LED_PIN);           /* set   (atomic, no read-modify-write) */
        delay_loop(800000);
        LED_PORT->BSRR = (1U << (LED_PIN + 16U));   /* reset (upper half of BSRR) */
        delay_loop(800000);
    }
}
