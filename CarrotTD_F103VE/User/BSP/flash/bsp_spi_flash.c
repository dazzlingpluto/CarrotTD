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
