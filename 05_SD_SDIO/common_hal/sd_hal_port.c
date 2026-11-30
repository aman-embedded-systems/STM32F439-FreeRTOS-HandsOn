#include "sd_hal_port.h"

SD_HandleTypeDef hsd;
static DMA_HandleTypeDef hdma_sd_rx;
static DMA_HandleTypeDef hdma_sd_tx;

volatile int sd_rx_done, sd_tx_done, sd_error;

/* ------------------------------------------------------------------ MSP (board part) */

static void sd_dma_init(DMA_HandleTypeDef *h, DMA_Stream_TypeDef *stream, uint32_t direction)
{
    h->Instance                 = stream;
    h->Init.Channel             = DMA_CHANNEL_4;          /* SDIO is on channel 4 */
    h->Init.Direction           = direction;
    h->Init.PeriphInc           = DMA_PINC_DISABLE;       /* always SDIO->FIFO */
    h->Init.MemInc              = DMA_MINC_ENABLE;
    h->Init.PeriphDataAlignment = DMA_PDATAALIGN_WORD;
    h->Init.MemDataAlignment    = DMA_MDATAALIGN_WORD;
    h->Init.Mode                = DMA_PFCTRL;             /* SDIO is the flow controller */
    h->Init.Priority            = DMA_PRIORITY_VERY_HIGH;
    h->Init.FIFOMode            = DMA_FIFOMODE_ENABLE;
    h->Init.FIFOThreshold       = DMA_FIFO_THRESHOLD_FULL;
    h->Init.MemBurst            = DMA_MBURST_INC4;
    h->Init.PeriphBurst         = DMA_PBURST_INC4;
    if (HAL_DMA_DeInit(h) != HAL_OK || HAL_DMA_Init(h) != HAL_OK) {
        while (1) { }
    }
}

void HAL_SD_MspInit(SD_HandleTypeDef *h)
{
    __HAL_RCC_SDIO_CLK_ENABLE();
    __HAL_RCC_DMA2_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_GPIOD_CLK_ENABLE();

    GPIO_InitTypeDef g = { 0 };
    g.Mode      = GPIO_MODE_AF_PP;
    g.Pull      = GPIO_PULLUP;
    g.Speed     = GPIO_SPEED_FREQ_VERY_HIGH;
    g.Alternate = GPIO_AF12_SDIO;
    g.Pin = GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 | GPIO_PIN_11 | GPIO_PIN_12;   /* D0-D3, CK */
    HAL_GPIO_Init(GPIOC, &g);
    g.Pin = GPIO_PIN_2;                                                          /* CMD */
    HAL_GPIO_Init(GPIOD, &g);

    sd_dma_init(&hdma_sd_rx, DMA2_Stream3, DMA_PERIPH_TO_MEMORY);
    __HAL_LINKDMA(h, hdmarx, hdma_sd_rx);
    sd_dma_init(&hdma_sd_tx, DMA2_Stream6, DMA_MEMORY_TO_PERIPH);
    __HAL_LINKDMA(h, hdmatx, hdma_sd_tx);

    /* SDIO IRQ (end of transfer / errors) gets a higher priority than the DMA stream IRQs,
       and both are above SysTick (TICK_INT_PRIORITY = 15) */
    HAL_NVIC_SetPriority(SDIO_IRQn, 5, 0);
    HAL_NVIC_EnableIRQ(SDIO_IRQn);
    HAL_NVIC_SetPriority(DMA2_Stream3_IRQn, 6, 0);
    HAL_NVIC_EnableIRQ(DMA2_Stream3_IRQn);
    HAL_NVIC_SetPriority(DMA2_Stream6_IRQn, 6, 0);
    HAL_NVIC_EnableIRQ(DMA2_Stream6_IRQn);
}

void HAL_SD_MspDeInit(SD_HandleTypeDef *h)
{
    (void)h;
    HAL_NVIC_DisableIRQ(SDIO_IRQn);
    HAL_NVIC_DisableIRQ(DMA2_Stream3_IRQn);
    HAL_NVIC_DisableIRQ(DMA2_Stream6_IRQn);
    HAL_DMA_DeInit(&hdma_sd_rx);
    HAL_DMA_DeInit(&hdma_sd_tx);
    __HAL_RCC_SDIO_CLK_DISABLE();
}

/* ------------------------------------------------------------------ interrupt vectors */

__attribute__((weak)) void sd_hal_sdio_irq_hook(void) { }

void SDIO_IRQHandler(void)
{
    sd_hal_sdio_irq_hook();            /* lets a demo count/trace interrupts */
    HAL_SD_IRQHandler(&hsd);
}
void DMA2_Stream3_IRQHandler(void) { HAL_DMA_IRQHandler(hsd.hdmarx); }
void DMA2_Stream6_IRQHandler(void) { HAL_DMA_IRQHandler(hsd.hdmatx); }

/* ------------------------------------------------------------------ HAL callbacks (weak in the HAL) */

void HAL_SD_RxCpltCallback(SD_HandleTypeDef *h) { (void)h; sd_rx_done = 1; }
void HAL_SD_TxCpltCallback(SD_HandleTypeDef *h) { (void)h; sd_tx_done = 1; }
void HAL_SD_ErrorCallback(SD_HandleTypeDef *h)  { (void)h; sd_error = 1; }
void HAL_SD_AbortCallback(SD_HandleTypeDef *h)  { (void)h; sd_error = 1; }

/* ------------------------------------------------------------------ API */

HAL_StatusTypeDef sd_hal_init(uint32_t clock_div)
{
    hsd.Instance                 = SDIO;
    hsd.Init.ClockEdge           = SDIO_CLOCK_EDGE_RISING;          /* never FALLING on F4 (errata) */
    hsd.Init.ClockBypass         = SDIO_CLOCK_BYPASS_DISABLE;
    hsd.Init.ClockPowerSave      = SDIO_CLOCK_POWER_SAVE_DISABLE;
    hsd.Init.BusWide             = SDIO_BUS_WIDE_1B;                /* identification is 1-bit */
    hsd.Init.HardwareFlowControl = SDIO_HARDWARE_FLOW_CONTROL_DISABLE;
    hsd.Init.ClockDiv            = clock_div;

    /* HAL_SD_Init: MspInit, 400 kHz, power on, CMD0/8/ACMD41, CMD2/3/9/7 */
    if (HAL_SD_Init(&hsd) != HAL_OK) return HAL_ERROR;

    /* ACMD6 + CLKCR.WIDBUS; re-applies hsd.Init (incl. ClockDiv) */
    return HAL_SD_ConfigWideBusOperation(&hsd, SDIO_BUS_WIDE_4B);
}

void sd_hal_set_clock_div(uint32_t clock_div)
{
    hsd.Init.ClockDiv = clock_div;
    MODIFY_REG(SDIO->CLKCR, SDIO_CLKCR_CLKDIV, clock_div & SDIO_CLKCR_CLKDIV);
}

HAL_StatusTypeDef sd_hal_wait_ready(uint32_t timeout_ms)
{
    uint32_t t0 = HAL_GetTick();
    while (HAL_SD_GetCardState(&hsd) != HAL_SD_CARD_TRANSFER) {   /* CMD13 under the hood */
        if ((HAL_GetTick() - t0) > timeout_ms) return HAL_TIMEOUT;
    }
    return HAL_OK;
}

static HAL_StatusTypeDef wait_flag(volatile int *flag, uint32_t timeout_ms)
{
    uint32_t t0 = HAL_GetTick();
    while (!*flag && !sd_error) {
        if ((HAL_GetTick() - t0) > timeout_ms) return HAL_TIMEOUT;
        __WFI();
    }
    return sd_error ? HAL_ERROR : HAL_OK;
}

HAL_StatusTypeDef sd_hal_wait_rx(uint32_t timeout_ms) { return wait_flag(&sd_rx_done, timeout_ms); }
HAL_StatusTypeDef sd_hal_wait_tx(uint32_t timeout_ms) { return wait_flag(&sd_tx_done, timeout_ms); }

const char *sd_hal_error_str(uint32_t err)
{
    if (err == HAL_SD_ERROR_NONE)          return "none";
    if (err & HAL_SD_ERROR_CMD_RSP_TIMEOUT) return "command response timeout";
    if (err & HAL_SD_ERROR_CMD_CRC_FAIL)    return "command CRC";
    if (err & HAL_SD_ERROR_DATA_CRC_FAIL)   return "data CRC";
    if (err & HAL_SD_ERROR_DATA_TIMEOUT)    return "data timeout";
    if (err & HAL_SD_ERROR_RX_OVERRUN)      return "RX FIFO overrun";
    if (err & HAL_SD_ERROR_TX_UNDERRUN)     return "TX FIFO underrun";
    if (err & HAL_SD_ERROR_ADDR_OUT_OF_RANGE) return "address out of range";
    if (err & HAL_SD_ERROR_DMA)             return "DMA";
    if (err & HAL_SD_ERROR_TIMEOUT)         return "software timeout";
    if (err & HAL_SD_ERROR_UNSUPPORTED_FEATURE) return "unsupported card";
    return "other (see HAL_SD_ERROR_* bits)";
}
