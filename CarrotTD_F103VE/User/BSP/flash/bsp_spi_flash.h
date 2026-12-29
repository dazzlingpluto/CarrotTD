#ifndef __BSP_SPI_FLASH_H__
#define __BSP_SPI_FLASH_H__

#include "stm32f10x.h"
#include <stdint.h>

/*
 * WildFire STM32F103VE Zhinanzhe onboard W25Q64 (8 MB, Schematic p.2):
 *   CS   -> PC0
 *   SCK  -> PA5 (SPI1_SCK)
 *   MISO -> PA6 (SPI1_MISO)
 *   MOSI -> PA7 (SPI1_MOSI)
 */
#define SPI_FLASH_CS_PORT       GPIOC
#define SPI_FLASH_CS_PIN        GPIO_Pin_0
#define SPI_FLASH_PAGE_SIZE     256u
#define SPI_FLASH_SECTOR_SIZE   4096u
#define SPI_FLASH_BLOCK_SIZE    65536u

void     SPI_Flash_Init(void);
uint32_t SPI_Flash_ReadJedecId(void);
uint8_t  SPI_Flash_ReadStatus1(void);
void     SPI_Flash_ClearBlockProtect(void);
void     SPI_Flash_ReadBuffer(uint32_t addr, uint8_t *buf, uint32_t len);
void     SPI_Flash_InitReadDma(void);
void     SPI_Flash_ReadUi(uint32_t addr, uint8_t *buf, uint32_t len);
void     SPI_Flash_RxDmaIRQ(void);
void     SPI_Flash_EraseSector4K(uint32_t addr);
void     SPI_Flash_EraseBlock64K(uint32_t addr);
void     SPI_Flash_WriteBuffer(uint32_t addr, const uint8_t *buf, uint32_t len);

#endif /* __BSP_SPI_FLASH_H__ */
