#ifndef __BSP_ESP8266_H
#define __BSP_ESP8266_H

#include "stm32f10x.h"
#include <stdint.h>

/* WildFire STM32F103VE Zhinanzhe onboard ESP8266 pins (Schematic p.4):
 * PB8  -> WIFI_EN  (CHIP_EN, active HIGH)
 * PB9  -> WIFI_RST (EX_RSTB, active LOW)
 * PB10 -> USART3_TX -> URXD (via JP5 jumper)
 * PB11 -> USART3_RX <- UTXD (via JP5 jumper)
 */
#define ESP_EN_GPIO_PORT    GPIOB
#define ESP_EN_GPIO_PIN     GPIO_Pin_8
#define ESP_RST_GPIO_PORT   GPIOB
#define ESP_RST_GPIO_PIN    GPIO_Pin_9

void     ESP8266_Init(uint32_t baudrate);
void     ESP8266_HwReset(void);
void     ESP8266_SendBytes(const uint8_t *buf, uint16_t len);
void     ESP8266_SendString(const char *str);
void     ESP8266_RxFlush(void);
uint16_t ESP8266_RxRead(uint8_t *out, uint16_t max_len);
uint8_t  ESP8266_WaitRx(uint32_t timeout_ms);
void     ESP8266_USART3_IRQHandler(void);

#endif /* __BSP_ESP8266_H */
