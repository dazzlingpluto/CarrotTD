#ifndef __BSP_XPT2046_LCD_H
#define __BSP_XPT2046_LCD_H

#include "stm32f10x.h"

/* XPT2046 interrupt pin (active low) */
#define macXPT2046_INT_GPIO_CLK     RCC_APB2Periph_GPIOE
#define macXPT2046_INT_GPIO_PORT    GPIOE
#define macXPT2046_INT_GPIO_PIN     GPIO_Pin_4
#define macXPT2046_INT_Read()       GPIO_ReadInputDataBit(macXPT2046_INT_GPIO_PORT, macXPT2046_INT_GPIO_PIN)
#define macXPT2046_INT_ActiveLevel  0

/* XPT2046 software SPI pins */
#define macXPT2046_SPI_GPIO_CLK     (RCC_APB2Periph_GPIOD | RCC_APB2Periph_GPIOE)

#define macXPT2046_SPI_CS_PIN       GPIO_Pin_13
#define macXPT2046_SPI_CS_PORT      GPIOD

#define macXPT2046_SPI_CLK_PIN      GPIO_Pin_0
#define macXPT2046_SPI_CLK_PORT     GPIOE

#define macXPT2046_SPI_MOSI_PIN     GPIO_Pin_2
#define macXPT2046_SPI_MOSI_PORT    GPIOE

#define macXPT2046_SPI_MISO_PIN     GPIO_Pin_3
#define macXPT2046_SPI_MISO_PORT    GPIOE

#define macXPT2046_CS_ENABLE()      GPIO_ResetBits(macXPT2046_SPI_CS_PORT, macXPT2046_SPI_CS_PIN)
#define macXPT2046_CS_DISABLE()     GPIO_SetBits(macXPT2046_SPI_CS_PORT, macXPT2046_SPI_CS_PIN)

#define macXPT2046_CLK_HIGH()       GPIO_SetBits(macXPT2046_SPI_CLK_PORT, macXPT2046_SPI_CLK_PIN)
#define macXPT2046_CLK_LOW()        GPIO_ResetBits(macXPT2046_SPI_CLK_PORT, macXPT2046_SPI_CLK_PIN)

#define macXPT2046_MISO()           GPIO_ReadInputDataBit(macXPT2046_SPI_MISO_PORT, macXPT2046_SPI_MISO_PIN)

#define macXPT2046_CHANNEL_X        0x90u
#define macXPT2046_CHANNEL_Y        0xD0u

/* Last 2 KB Flash page on STM32F103VET6 (512 KB high-density Flash). */
#define XPT2046_CALIB_FLASH_ADDR    ((uint32_t)0x0807F800u)

typedef struct {
    float dX_X;
    float dX_Y;
    float dX;
    float dY_X;
    float dY_Y;
    float dY;
} XPT2046_Calib_t;

typedef struct {
    int16_t  x;
    int16_t  y;
    uint16_t adx;
    uint16_t ady;
} XPT2046_Point_t;

void    XPT2046_Init(void);
uint8_t XPT2046_IsPressed(void);
uint16_t XPT2046_ReadAdc_Fliter(uint8_t channel);
uint8_t XPT2046_ReadRaw(uint16_t *adx, uint16_t *ady);
uint8_t XPT2046_ReadPoint(XPT2046_Point_t *pt);
void    XPT2046_SetCalib(const XPT2046_Calib_t *cal);
void    XPT2046_GetCalib(XPT2046_Calib_t *cal);
void    XPT2046_ResetDefaultCalib(uint8_t scan_mode);
uint8_t XPT2046_SolveCalib3Pt(const int16_t disp_x[3], const int16_t disp_y[3],
                              const uint16_t ad_x[3], const uint16_t ad_y[3],
                              XPT2046_Calib_t *out);
uint8_t XPT2046_SolveCalib4Pt(const int16_t disp_x[4], const int16_t disp_y[4],
                              const uint16_t ad_x[4], const uint16_t ad_y[4],
                              XPT2046_Calib_t *out, float *max_err_px);
uint8_t XPT2046_LoadCalibFromFlash(uint8_t scan_mode, uint16_t lcd_id);
uint8_t XPT2046_SaveCalibToFlash(uint8_t scan_mode, uint16_t lcd_id,
                                 const XPT2046_Calib_t *cal);
uint8_t XPT2046_HasFlashCalib(void);

#endif /* __BSP_XPT2046_LCD_H */
