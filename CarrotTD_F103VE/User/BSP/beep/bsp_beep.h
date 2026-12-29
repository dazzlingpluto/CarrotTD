#ifndef __BEEP_H
#define	__BEEP_H


#include "stm32f10x.h"


/* 定义蜂鸣器连接的GPIO端口, 用户只需要修改下面的代码即可改变控制的蜂鸣器引脚 */
#define BEEP_GPIO_PORT    	GPIOA			              /* GPIO端口 */
#define BEEP_GPIO_CLK 	    RCC_APB2Periph_GPIOA		/* GPIO端口时钟 */
#define BEEP_GPIO_PIN		  GPIO_Pin_8			        /* 连接到蜂鸣器的GPIO */

/* 高电平时，蜂鸣器响 */
#define ON  1
#define OFF 0

/* 带参宏，可以像内联函数一样使用 */
#define BEEP(a)	if (a)	\
					GPIO_SetBits(BEEP_GPIO_PORT,BEEP_GPIO_PIN);\
					else		\
					GPIO_ResetBits(BEEP_GPIO_PORT,BEEP_GPIO_PIN)

/* JP2 C6: MH-FMD at 3V3, active low. PA8 is active high. */
#define BEEP_EXT_GPIO_PORT  GPIOC
#define BEEP_EXT_GPIO_CLK   RCC_APB2Periph_GPIOC
#define BEEP_EXT_GPIO_PIN   GPIO_Pin_6
void BEEP_GPIO_Config(void);
void BEEP_SetPair(uint8_t on);
					
#endif /* __BEEP_H */
