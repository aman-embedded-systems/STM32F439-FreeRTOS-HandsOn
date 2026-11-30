/*
 * board.c - register-level clock/tick/LED setup for the SD/SDIO projects.
 * Read together with RM0090 section 6 (RCC) and 3 (Flash wait states).
 */
#include "board.h"

static volatile uint32_t s_ms;

void SysTick_Handler(void)
{
    s_ms++;
}

static void clock_84mhz_with_pll48(void)
{
    /* Voltage scale 1 (needed above 144 MHz only, but keeps us safe) */
    RCC->APB1ENR |= RCC_APB1ENR_PWREN;
    (void)RCC->APB1ENR;
    PWR->CR |= PWR_CR_VOS;

    /* 84 MHz at 2.7-3.6 V needs 2 flash wait states; enable caches + prefetch */
    FLASH->ACR = FLASH_ACR_ICEN | FLASH_ACR_DCEN | FLASH_ACR_PRFTEN | FLASH_ACR_LATENCY_2WS;
    while ((FLASH->ACR & FLASH_ACR_LATENCY) != FLASH_ACR_LATENCY_2WS) { }

    /* PLL from HSI: VCO_in = 16/16 = 1 MHz, VCO = 336 MHz, P = /4 -> 84 MHz, Q = /7 -> 48 MHz */
    RCC->CR &= ~RCC_CR_PLLON;
    while (RCC->CR & RCC_CR_PLLRDY) { }
    uint32_t pll = RCC->PLLCFGR;
    pll &= ~(RCC_PLLCFGR_PLLM | RCC_PLLCFGR_PLLN | RCC_PLLCFGR_PLLP | RCC_PLLCFGR_PLLSRC | RCC_PLLCFGR_PLLQ);
    pll |= (16U  << RCC_PLLCFGR_PLLM_Pos)
         | (336U << RCC_PLLCFGR_PLLN_Pos)
         | (1U   << RCC_PLLCFGR_PLLP_Pos)       /* 01 = divide by 4 */
         | RCC_PLLCFGR_PLLSRC_HSI
         | (7U   << RCC_PLLCFGR_PLLQ_Pos);
    RCC->PLLCFGR = pll;

    /* Bus prescalers before switching: AHB /1, APB1 /2 (max 45 MHz), APB2 /1 (max 90 MHz) */
    RCC->CFGR = (RCC->CFGR & ~(RCC_CFGR_HPRE | RCC_CFGR_PPRE1 | RCC_CFGR_PPRE2))
              | RCC_CFGR_HPRE_DIV1 | RCC_CFGR_PPRE1_DIV2 | RCC_CFGR_PPRE2_DIV1;

    RCC->CR |= RCC_CR_PLLON;
    while (!(RCC->CR & RCC_CR_PLLRDY)) { }

    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | RCC_CFGR_SW_PLL;
    while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_PLL) { }

    SystemCoreClockUpdate();                    /* SystemCoreClock = 84000000 */
}

void board_init(void)
{
    clock_84mhz_with_pll48();

    SysTick_Config(SystemCoreClock / 1000U);
    NVIC_SetPriority(SysTick_IRQn, 15);         /* lowest: SDIO/DMA IRQs must win */

    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL  |= DWT_CTRL_CYCCNTENA_Msk;

    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOGEN;
    (void)RCC->AHB1ENR;
    const uint32_t pins[] = { 6U, 7U, 10U, 12U };
    for (unsigned i = 0; i < 4; i++) {
        GPIOG->MODER = (GPIOG->MODER & ~(3U << (pins[i] * 2U))) | (1U << (pins[i] * 2U));
    }
}

uint32_t board_ms(void)     { return s_ms; }
uint32_t board_cycles(void) { return DWT->CYCCNT; }

void board_delay_ms(uint32_t ms)
{
    uint32_t t0 = s_ms;
    while ((s_ms - t0) < ms) { }
}

void board_led(unsigned led, int on)
{
    static const uint8_t pins[] = { 6U, 7U, 10U, 12U };
    if (led < 1U || led > 4U) return;
    uint32_t pin = pins[led - 1U];
    GPIOG->BSRR = on ? (1U << pin) : (1U << (pin + 16U));
}
