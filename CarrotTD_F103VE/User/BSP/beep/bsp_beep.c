/**
  ******************************************************************************
  * @file    bsp_beep.c
  * @author  fire
  * @version V3.0
  * @date    2015-xx-xx
  * @brief   蜂鸣器应用函数接口
  ******************************************************************************
  * @attention
  *
  * 实验平台:野火 指南者 STM32 开发板 
  * 论坛    :http://www.firebbs.cn
  * 淘宝    :http://fire-stm32.taobao.com
  *
  ******************************************************************************
  */
  
#include "./beep/bsp_beep.h"   

 /**
  * @brief  初始化控制蜂鸣器的IO
  * @param  无
  * @retval 无
  */
void BEEP_GPIO_Config(void)
{
    GPIO_InitTypeDef gpio;
    RCC_APB2PeriphClockCmd(BEEP_GPIO_CLK | BEEP_EXT_GPIO_CLK, ENABLE);
    /* Preload both inactive levels before switching either pin to output. */
    BEEP_SetPair(0u);
    gpio.GPIO_Mode = GPIO_Mode_Out_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    gpio.GPIO_Pin = BEEP_GPIO_PIN;
    GPIO_Init(BEEP_GPIO_PORT, &gpio);
    gpio.GPIO_Speed = GPIO_Speed_2MHz;
    gpio.GPIO_Pin = BEEP_EXT_GPIO_PIN;
    GPIO_Init(BEEP_EXT_GPIO_PORT, &gpio);
}

void BEEP_SetPair(uint8_t on)
{
    if (on) {
        GPIO_SetBits(BEEP_GPIO_PORT, BEEP_GPIO_PIN);
        GPIO_ResetBits(BEEP_EXT_GPIO_PORT, BEEP_EXT_GPIO_PIN);
    } else {
        GPIO_ResetBits(BEEP_GPIO_PORT, BEEP_GPIO_PIN);
        GPIO_SetBits(BEEP_EXT_GPIO_PORT, BEEP_EXT_GPIO_PIN);
    }
}
/*********************************************END OF FILE**********************/
