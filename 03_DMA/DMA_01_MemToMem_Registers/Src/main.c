/*
 * DMA_01_MemToMem_Registers - STM32F439NI, registers only (no HAL)
 *
 * Goal: program a DMA stream by hand. Copy a table from FLASH to SRAM with
 * DMA2 Stream0 (only DMA2 can do memory-to-memory), get a transfer-complete
 * interrupt, then check the data.
 *   Result: LED1 (PG6) on = copy OK, LED3 (PG10) on = mismatch or DMA error.
 *
 * Register walk-through (RM0090 section 10):
 *   SxCR   : channel, direction (DIR=10 M2M), increments, data sizes, IRQ enables, EN
 *   SxPAR  : in memory-to-memory mode this is the SOURCE address
 *   SxM0AR : destination address
 *   SxNDTR : number of data items (here 32-bit words)
 *   SxFCR  : FIFO; direct mode is not allowed in M2M, so DMDIS = 1
 *   LISR/LIFCR : status / clear flags of streams 0..3
 *
 * Note: DMA cannot reach the 64 KB CCM RAM at 0x10000000; buffers must be in normal SRAM.
 * Compare with DMA_02_FLASHToRAM_HAL (same transfer through HAL_DMA_Start_IT).
 */
#include "stm32f4xx.h"

#define WORDS  32U

static const uint32_t src[WORDS] = {
    0x01020304, 0x05060708, 0x090A0B0C, 0x0D0E0F10, 0x11121314, 0x15161718, 0x191A1B1C, 0x1D1E1F20,
    0x21222324, 0x25262728, 0x292A2B2C, 0x2D2E2F30, 0x31323334, 0x35363738, 0x393A3B3C, 0x3D3E3F40,
    0x41424344, 0x45464748, 0x494A4B4C, 0x4D4E4F50, 0x51525354, 0x55565758, 0x595A5B5C, 0x5D5E5F60,
    0x61626364, 0x65666768, 0x696A6B6C, 0x6D6E6F70, 0x71727374, 0x75767778, 0x797A7B7C, 0x7D7E7F80
};
static uint32_t dst[WORDS];

static volatile int g_done;     /* 1 = complete, -1 = error */

#define STREAM0_FLAGS (DMA_LIFCR_CTCIF0 | DMA_LIFCR_CHTIF0 | DMA_LIFCR_CTEIF0 | DMA_LIFCR_CDMEIF0 | DMA_LIFCR_CFEIF0)

void DMA2_Stream0_IRQHandler(void)
{
    uint32_t isr = DMA2->LISR;
    if (isr & DMA_LISR_TCIF0) {
        DMA2->LIFCR = DMA_LIFCR_CTCIF0;
        g_done = 1;
    }
    if (isr & (DMA_LISR_TEIF0 | DMA_LISR_DMEIF0 | DMA_LISR_FEIF0)) {
        DMA2->LIFCR = DMA_LIFCR_CTEIF0 | DMA_LIFCR_CDMEIF0 | DMA_LIFCR_CFEIF0;
        g_done = -1;
    }
}

static void leds_init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOGEN;
    (void)RCC->AHB1ENR;
    GPIOG->MODER = (GPIOG->MODER & ~((3U << 12) | (3U << 20))) | ((1U << 12) | (1U << 20));
}

int main(void)
{
    leds_init();

    RCC->AHB1ENR |= RCC_AHB1ENR_DMA2EN;
    (void)RCC->AHB1ENR;

    DMA_Stream_TypeDef *s = DMA2_Stream0;

    /* A stream can only be configured while disabled */
    s->CR &= ~DMA_SxCR_EN;
    while (s->CR & DMA_SxCR_EN) { }
    DMA2->LIFCR = STREAM0_FLAGS;

    s->PAR  = (uint32_t)src;            /* source      */
    s->M0AR = (uint32_t)dst;            /* destination */
    s->NDTR = WORDS;

    s->FCR = DMA_SxFCR_DMDIS | DMA_SxFCR_FTH;     /* FIFO mode, threshold = full */

    s->CR = (0U << DMA_SxCR_CHSEL_Pos)  /* channel 0 (any channel works for M2M) */
          | DMA_SxCR_DIR_1              /* 10: memory-to-memory   */
          | DMA_SxCR_PINC               /* source address ++      */
          | DMA_SxCR_MINC               /* destination address ++ */
          | DMA_SxCR_PSIZE_1            /* source: 32-bit         */
          | DMA_SxCR_MSIZE_1            /* destination: 32-bit    */
          | DMA_SxCR_PL_1               /* high priority          */
          | DMA_SxCR_TCIE | DMA_SxCR_TEIE | DMA_SxCR_DMEIE;
    s->FCR |= DMA_SxFCR_FEIE;

    NVIC_SetPriority(DMA2_Stream0_IRQn, 4);
    NVIC_EnableIRQ(DMA2_Stream0_IRQn);

    s->CR |= DMA_SxCR_EN;               /* go: the CPU is free while the DMA copies */

    while (g_done == 0) {
        __WFI();
    }

    int ok = (g_done == 1);
    for (unsigned i = 0; ok && i < WORDS; i++) {
        ok = (dst[i] == src[i]);
    }

    GPIOG->BSRR = ok ? (1U << 6) : (1U << 10);
    while (1) {
        __WFI();
    }
}
