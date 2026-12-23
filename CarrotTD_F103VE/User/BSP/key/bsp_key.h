#ifndef __BSP_KEY_H
#define __BSP_KEY_H

#include "stm32f10x.h"

#define KEY1_GPIO_CLK     RCC_APB2Periph_GPIOA
#define KEY1_GPIO_PORT    GPIOA
#define KEY1_GPIO_PIN     GPIO_Pin_0

#define KEY2_GPIO_CLK     RCC_APB2Periph_GPIOC
#define KEY2_GPIO_PORT    GPIOC
#define KEY2_GPIO_PIN     GPIO_Pin_13

#define KEY_ID_1          1u
#define KEY_ID_2          2u

#define KEY_ON            1u
#define KEY_OFF           0u

void    Key_GPIO_Config(void);
uint8_t Key_ReadRaw(uint8_t key_id);

#endif /* __BSP_KEY_H */
