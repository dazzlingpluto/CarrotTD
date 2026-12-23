#ifndef __BSP_BT_HC04_H__
#define __BSP_BT_HC04_H__

#include <stdint.h>

/*
 * HC-04D / HC-05 Bluetooth UART on Zhinanzhe JP5 (USART2):
 *   PA2 (USART2_TX) -> HC-04D RXD
 *   PA3 (USART2_RX) -> HC-04D TXD
 *   5V / GND        -> HC-04D VCC / GND (from JP4)
 * Factory default baud rate of HC-04D is 9600 bps.
 */
#define BT_HC04_DEFAULT_BAUD    9600u

void     BT_HC04_Init(uint32_t baudrate);
void     BT_HC04_SendBytes(const uint8_t *buf, uint16_t len);
void     BT_HC04_SendString(const char *str);
uint16_t BT_HC04_RxRead(uint8_t *out, uint16_t max_len);
uint8_t  BT_HC04_WaitRx(uint32_t timeout_ms);
void     BT_HC04_USART2_IRQHandler(void);

#endif /* __BSP_BT_HC04_H__ */
