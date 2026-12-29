#include "includes.h"
#include "./flash/bsp_spi_flash.h"

#define W25X_CMD_WRITE_ENABLE       0x06u
#define W25X_CMD_WRITE_STATUS1      0x01u
#define W25X_CMD_READ_STATUS1       0x05u
#define W25X_CMD_READ_DATA          0x03u
#define W25X_CMD_PAGE_PROGRAM       0x02u
#define W25X_CMD_SECTOR_ERASE_4K    0x20u
#define W25X_CMD_BLOCK_ERASE_64K    0xD8u
#define W25X_CMD_RELEASE_PD         0xABu
#define W25X_CMD_JEDEC_ID           0x9Fu
#define W25X_STATUS_BUSY_BIT        0x01u
#define W25X_DUMMY_BYTE             0xFFu
#define SPI_FLASH_TIMEOUT           200000u

static void FlashCsLow(void)
{
    GPIO_ResetBits(SPI_FLASH_CS_PORT, SPI_FLASH_CS_PIN);
}

static void FlashCsHigh(void)
{
    GPIO_SetBits(SPI_FLASH_CS_PORT, SPI_FLASH_CS_PIN);
}

static uint8_t FlashSendByte(uint8_t byte_val)
{
    uint32_t timeout;

    timeout = SPI_FLASH_TIMEOUT;
    while ((SPI_I2S_GetFlagStatus(SPI1, SPI_I2S_FLAG_TXE) == RESET) && (timeout > 0u)) {
        timeout--;
    }
    SPI_I2S_SendData(SPI1, (uint16_t)byte_val);

    timeout = SPI_FLASH_TIMEOUT;
    while ((SPI_I2S_GetFlagStatus(SPI1, SPI_I2S_FLAG_RXNE) == RESET) && (timeout > 0u)) {
        timeout--;
    }
    return (uint8_t)SPI_I2S_ReceiveData(SPI1);
}

static void FlashWriteEnable(void)
{
    FlashCsLow();
    (void)FlashSendByte(W25X_CMD_WRITE_ENABLE);
    FlashCsHigh();
}

static void FlashWaitForWriteEnd(void)
{
    uint8_t  status;
    uint32_t guard;

    guard = 4000000u;
    FlashCsLow();
    (void)FlashSendByte(W25X_CMD_READ_STATUS1);
    do {
        status = FlashSendByte(W25X_DUMMY_BYTE);
        guard--;
    } while (((status & W25X_STATUS_BUSY_BIT) != 0u) && (guard > 0u));
    FlashCsHigh();
}

static void FlashSendAddr24(uint32_t addr)
{
    (void)FlashSendByte((uint8_t)((addr >> 16u) & 0xFFu));
    (void)FlashSendByte((uint8_t)((addr >> 8u)  & 0xFFu));
    (void)FlashSendByte((uint8_t)(addr & 0xFFu));
}

static void FlashPageProgram(uint32_t addr, const uint8_t *buf, uint16_t len)
{
    uint16_t i;

    if ((buf == 0) || (len == 0u)) {
        return;
    }
    if (len > SPI_FLASH_PAGE_SIZE) {
        len = SPI_FLASH_PAGE_SIZE;
    }

    FlashWriteEnable();
    FlashCsLow();
    (void)FlashSendByte(W25X_CMD_PAGE_PROGRAM);
    FlashSendAddr24(addr);
    for (i = 0u; i < len; i++) {
        (void)FlashSendByte(buf[i]);
    }
    FlashCsHigh();
    FlashWaitForWriteEnd();
}

void SPI_Flash_Init(void)
{
    GPIO_InitTypeDef gpio;
    SPI_InitTypeDef  spi;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOC |
                           RCC_APB2Periph_SPI1, ENABLE);

    /* PC0: CS (idle HIGH) */
    GPIO_SetBits(SPI_FLASH_CS_PORT, SPI_FLASH_CS_PIN);
    gpio.GPIO_Pin   = SPI_FLASH_CS_PIN;
    gpio.GPIO_Mode  = GPIO_Mode_Out_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(SPI_FLASH_CS_PORT, &gpio);

    /* PA5: SCK, PA7: MOSI (AF_PP); PA6: MISO (IN_FLOATING for SPI Master) */
    gpio.GPIO_Pin   = GPIO_Pin_5 | GPIO_Pin_7;
    gpio.GPIO_Mode  = GPIO_Mode_AF_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &gpio);

    gpio.GPIO_Pin   = GPIO_Pin_6;
    gpio.GPIO_Mode  = GPIO_Mode_IN_FLOATING;
    GPIO_Init(GPIOA, &gpio);

    SPI_I2S_DeInit(SPI1);
    spi.SPI_Direction         = SPI_Direction_2Lines_FullDuplex;
    spi.SPI_Mode              = SPI_Mode_Master;
    spi.SPI_DataSize          = SPI_DataSize_8b;
    spi.SPI_CPOL              = SPI_CPOL_Low;
    spi.SPI_CPHA              = SPI_CPHA_1Edge;
    spi.SPI_NSS               = SPI_NSS_Soft;
    spi.SPI_BaudRatePrescaler = SPI_BaudRatePrescaler_8; /* 72MHz / 8 = 9MHz */
    spi.SPI_FirstBit          = SPI_FirstBit_MSB;
    spi.SPI_CRCPolynomial     = 7u;
    SPI_Init(SPI1, &spi);
    SPI_Cmd(SPI1, ENABLE);

    /* Release from possible deep power-down */
    FlashCsLow();
    (void)FlashSendByte(W25X_CMD_RELEASE_PD);
    FlashCsHigh();
}

uint32_t SPI_Flash_ReadJedecId(void)
{
    uint32_t b0;
    uint32_t b1;
    uint32_t b2;

    FlashCsLow();
    (void)FlashSendByte(W25X_CMD_JEDEC_ID);
    b0 = (uint32_t)FlashSendByte(W25X_DUMMY_BYTE);
    b1 = (uint32_t)FlashSendByte(W25X_DUMMY_BYTE);
    b2 = (uint32_t)FlashSendByte(W25X_DUMMY_BYTE);
    FlashCsHigh();

    return (b0 << 16u) | (b1 << 8u) | b2;
}

uint8_t SPI_Flash_ReadStatus1(void)
{
    uint8_t sr1;

    FlashCsLow();
    (void)FlashSendByte(W25X_CMD_READ_STATUS1);
    sr1 = FlashSendByte(W25X_DUMMY_BYTE);
    FlashCsHigh();

    return sr1;
}

void SPI_Flash_ClearBlockProtect(void)
{
    uint8_t sr1;

    sr1 = SPI_Flash_ReadStatus1();
    if ((sr1 & 0x3Cu) != 0u) {
        FlashWaitForWriteEnd();
        FlashWriteEnable();
        FlashCsLow();
        (void)FlashSendByte(W25X_CMD_WRITE_STATUS1);
        (void)FlashSendByte(0x00u);
        FlashCsHigh();
        FlashWaitForWriteEnd();
    }
}

void SPI_Flash_ReadBuffer(uint32_t addr, uint8_t *buf, uint32_t len)
{
    uint32_t i;

    if ((buf == 0) || (len == 0u)) {
        return;
    }

    FlashCsLow();
    (void)FlashSendByte(W25X_CMD_READ_DATA);
    FlashSendAddr24(addr);
    for (i = 0u; i < len; i++) {
        buf[i] = FlashSendByte(W25X_DUMMY_BYTE);
    }
    FlashCsHigh();
}

/* UI reads are serialized with audio by the existing Flash mutex. On this
 * F103 SPI1 uses DMA1 channel 2 (RX) and 3 (TX). I2S2 uses channel 5. */
static OS_SEM s_rx_done;
static uint8_t s_dma_ready;
static volatile uint8_t s_rx_ok;
static const uint8_t s_dummy = W25X_DUMMY_BYTE;

void SPI_Flash_InitReadDma(void)
{
    OS_ERR err;
    NVIC_InitTypeDef nvic;
    OSSemCreate(&s_rx_done, (CPU_CHAR *)"SPI1 UI RX", 0u, &err);
    if (err != OS_ERR_NONE) { return; }
    RCC_AHBPeriphClockCmd(RCC_AHBPeriph_DMA1, ENABLE);
    DMA1_Channel2->CCR = 0u;
    DMA1_Channel3->CCR = 0u;
    DMA1->IFCR = DMA_IFCR_CGIF2 | DMA_IFCR_CGIF3;
    DMA1_Channel2->CPAR = (uint32_t)&SPI1->DR;
    DMA1_Channel3->CPAR = (uint32_t)&SPI1->DR;
    DMA1_Channel3->CMAR = (uint32_t)&s_dummy;
    nvic.NVIC_IRQChannel = DMA1_Channel2_IRQn;
    nvic.NVIC_IRQChannelPreemptionPriority = 6u;
    nvic.NVIC_IRQChannelSubPriority = 0u;
    nvic.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&nvic);
    s_dma_ready = 1u;
}

void SPI_Flash_RxDmaIRQ(void)
{
    OS_ERR err;
    uint32_t status;
    OSIntEnter();
    status = DMA1->ISR;
    DMA1->IFCR = DMA_IFCR_CGIF2;
    if ((status & (DMA_ISR_TCIF2 | DMA_ISR_TEIF2)) != 0u) {
        s_rx_ok = (uint8_t)((status & (DMA_ISR_TEIF2 | DMA_ISR_TEIF3)) == 0u);
        (void)OSSemPost(&s_rx_done, OS_OPT_POST_1, &err);
    }
    OSIntExit();
}

void SPI_Flash_ReadUi(uint32_t addr, uint8_t *buf, uint32_t len)
{
    OS_ERR err;
    CPU_TS ts;
    uint32_t guard;
    /* Only the UI's bounded tile/strip transfers run on this path. Keep
     * startup probes, serial programming and scheduler-locked reads polled. */
    if (!s_dma_ready || (buf == 0) || (len < 128u) || (len > 1024u) ||
        (OSRunning != OS_STATE_OS_RUNNING) || (OSSchedLockNestingCtr != 0u)) {
        SPI_Flash_ReadBuffer(addr, buf, len);
        return;
    }

    s_rx_ok = 0u;
    DMA1_Channel2->CMAR = (uint32_t)buf;
    DMA1_Channel2->CNDTR = len;
    DMA1_Channel3->CNDTR = len;
    FlashCsLow();
    (void)FlashSendByte(W25X_CMD_READ_DATA);
    FlashSendAddr24(addr);
    DMA1_Channel2->CCR = DMA_CCR1_MINC | DMA_CCR1_PL_1 | DMA_CCR1_TCIE |
                         DMA_CCR1_TEIE | DMA_CCR1_EN;
    DMA1_Channel3->CCR = DMA_CCR1_DIR | DMA_CCR1_PL_0 | DMA_CCR1_EN;
    SPI1->CR2 |= SPI_CR2_RXDMAEN | SPI_CR2_TXDMAEN;
    (void)OSSemPend(&s_rx_done, 10u, OS_OPT_PEND_BLOCKING, &ts, &err);
    SPI1->CR2 &= ~(SPI_CR2_RXDMAEN | SPI_CR2_TXDMAEN);
    DMA1_Channel3->CCR = 0u;
    DMA1_Channel2->CCR = 0u;
    DMA1->IFCR = DMA_IFCR_CGIF2 | DMA_IFCR_CGIF3;
    guard = SPI_FLASH_TIMEOUT;
    while ((SPI1->SR & SPI_SR_BSY) && (guard > 0u)) { guard--; }
    FlashCsHigh();
    if ((err != OS_ERR_NONE) || !s_rx_ok || !guard || (SPI1->SR & SPI_SR_OVR)) {
        /* Drain DR/SR (including overrun) and retry the entire read. A late
         * completion cannot satisfy a new request after DMA is disabled. */
        s_dma_ready = 0u;
        (void)SPI1->DR;
        (void)SPI1->SR;
        SPI_Flash_ReadBuffer(addr, buf, len);
    }
}

void SPI_Flash_EraseSector4K(uint32_t addr)
{
    FlashWaitForWriteEnd();
    FlashWriteEnable();
    FlashCsLow();
    (void)FlashSendByte(W25X_CMD_SECTOR_ERASE_4K);
    FlashSendAddr24(addr);
    FlashCsHigh();
    FlashWaitForWriteEnd();
}

void SPI_Flash_EraseBlock64K(uint32_t addr)
{
    FlashWaitForWriteEnd();
    FlashWriteEnable();
    FlashCsLow();
    (void)FlashSendByte(W25X_CMD_BLOCK_ERASE_64K);
    FlashSendAddr24(addr);
    FlashCsHigh();
    FlashWaitForWriteEnd();
}

void SPI_Flash_WriteBuffer(uint32_t addr, const uint8_t *buf, uint32_t len)
{
    uint32_t page_rem;
    uint32_t chunk;

    if ((buf == 0) || (len == 0u)) {
        return;
    }

    while (len > 0u) {
        page_rem = SPI_FLASH_PAGE_SIZE - (addr & (SPI_FLASH_PAGE_SIZE - 1u));
        chunk = (len < page_rem) ? len : page_rem;
        FlashPageProgram(addr, buf, (uint16_t)chunk);
        addr += chunk;
        buf  += chunk;
        len  -= chunk;
    }
}
