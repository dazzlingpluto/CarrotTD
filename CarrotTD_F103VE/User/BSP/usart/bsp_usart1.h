#ifndef __BSP_USART1_H
#define __BSP_USART1_H

#include "stm32f10x.h"
#include <stdio.h>
#include <stdint.h>

void    USART1_Init(uint32_t baudrate);
void    USART1_SendByte(uint8_t ch);
void    USART1_SendString(const char *str);
void    USART1_EnableBgmRxTrigger(void);
void    USART1_DisableRxIT(void);
void    USART1_IRQHandler_Cb(void);
uint8_t USART1_IsBgmUploadRequested(void);
void    USART1_ClearBgmUploadRequest(void);
uint8_t USART1_RecvByteTimeout(uint8_t *out, uint32_t timeout_loops);
void    USART1_FlushRx(void);
void    USART1_DrainIdle(uint32_t idle_loops);

#endif /* __BSP_USART1_H */
