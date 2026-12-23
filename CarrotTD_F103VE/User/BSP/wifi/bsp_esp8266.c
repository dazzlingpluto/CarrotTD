#include "includes.h"
#include "./wifi/bsp_esp8266.h"

#define ESP_RX_RING_SIZE    1024u

static OS_SEM   s_esp_rx_sem;
static OS_SEM   s_esp_tx_done_sem;
static uint8_t  s_rx_ring[ESP_RX_RING_SIZE];
static volatile uint16_t s_rx_head = 0u;
static volatile uint16_t s_rx_tail = 0u;
static volatile uint16_t s_rx_chunk = 0u;
static const uint8_t *volatile s_esp_tx_ptr = 0;
static volatile uint16_t       s_esp_tx_rem = 0u;

static void RingPushByte(uint8_t ch)
{
    uint16_t next = (uint16_t)((s_rx_head + 1u) % ESP_RX_RING_SIZE);
    if (next == s_rx_tail) {
        /* Overwrite oldest byte to keep stream moving cleanly */
        s_rx_tail = (uint16_t)((s_rx_tail + 1u) % ESP_RX_RING_SIZE);
    }
    s_rx_ring[s_rx_head] = ch;
    s_rx_head = next;
}

void ESP8266_Init(uint32_t baudrate)
{
    GPIO_InitTypeDef  gpio;
    USART_InitTypeDef usart;
    NVIC_InitTypeDef  nvic;
    OS_ERR            err;

    OSSemCreate(&s_esp_rx_sem, (CPU_CHAR *)"ESP8266 RX Sem", 0u, &err);
    OSSemCreate(&s_esp_tx_done_sem, (CPU_CHAR *)"ESP8266 TX Sem", 0u, &err);

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_USART3, ENABLE);

    /* PB8: WIFI_EN (active high), PB9: WIFI_RST (active low) */
    GPIO_SetBits(ESP_EN_GPIO_PORT, ESP_EN_GPIO_PIN);
    GPIO_SetBits(ESP_RST_GPIO_PORT, ESP_RST_GPIO_PIN);
    gpio.GPIO_Pin = ESP_EN_GPIO_PIN | ESP_RST_GPIO_PIN;
    gpio.GPIO_Mode = GPIO_Mode_Out_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOB, &gpio);

    /* PB10: USART3_TX */
    gpio.GPIO_Pin = GPIO_Pin_10;
    gpio.GPIO_Mode = GPIO_Mode_AF_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOB, &gpio);

    /* PB11: USART3_RX */
    gpio.GPIO_Pin = GPIO_Pin_11;
    gpio.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_Init(GPIOB, &gpio);

    USART_DeInit(USART3);
    usart.USART_BaudRate = baudrate;
    usart.USART_WordLength = USART_WordLength_8b;
    usart.USART_StopBits = USART_StopBits_1;
    usart.USART_Parity = USART_Parity_No;
    usart.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    usart.USART_Mode = USART_Mode_Rx | USART_Mode_Tx;
    USART_Init(USART3, &usart);

    USART_ITConfig(USART3, USART_IT_RXNE, ENABLE);
    USART_ITConfig(USART3, USART_IT_IDLE, ENABLE);

    nvic.NVIC_IRQChannel = USART3_IRQn;
    nvic.NVIC_IRQChannelPreemptionPriority = 5u;
    nvic.NVIC_IRQChannelSubPriority = 0u;
    nvic.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&nvic);

    USART_Cmd(USART3, ENABLE);
}

void ESP8266_HwReset(void)
{
    OS_ERR err;

    GPIO_SetBits(ESP_EN_GPIO_PORT, ESP_EN_GPIO_PIN);
    GPIO_ResetBits(ESP_RST_GPIO_PORT, ESP_RST_GPIO_PIN);
    OSTimeDlyHMSM(0u, 0u, 0u, 100u, OS_OPT_TIME_HMSM_STRICT, &err);

    GPIO_SetBits(ESP_RST_GPIO_PORT, ESP_RST_GPIO_PIN);
    OSTimeDlyHMSM(0u, 0u, 1u, 200u, OS_OPT_TIME_HMSM_STRICT, &err);
    ESP8266_RxFlush();
}

void ESP8266_SendBytes(const uint8_t *buf, uint16_t len)
{
    OS_ERR err;
    CPU_TS ts;
    CPU_SR_ALLOC();

    if ((buf == 0) || (len == 0u)) {
        return;
    }

    /* Interrupt-driven TX: sleeps on semaphore instead of busy-waiting up to 850ms */
    (void)OSSemSet(&s_esp_tx_done_sem, 0u, &err);
    CPU_CRITICAL_ENTER();
    s_esp_tx_ptr = buf;
    s_esp_tx_rem = len;
    USART_ITConfig(USART3, USART_IT_TXE, ENABLE);
    CPU_CRITICAL_EXIT();

    (void)OSSemPend(&s_esp_tx_done_sem, 2000u, OS_OPT_PEND_BLOCKING, &ts, &err);
    if (err != OS_ERR_NONE) {
        CPU_CRITICAL_ENTER();
        USART_ITConfig(USART3, USART_IT_TXE, DISABLE);
        s_esp_tx_rem = 0u;
        s_esp_tx_ptr = 0;
        CPU_CRITICAL_EXIT();
    }
}

void ESP8266_SendString(const char *str)
{
    if (str == 0) {
        return;
    }
    ESP8266_SendBytes((const uint8_t *)str, (uint16_t)strlen(str));
}

void ESP8266_RxFlush(void)
{
    OS_ERR err;
    CPU_SR_ALLOC();

    CPU_CRITICAL_ENTER();
    s_rx_head = 0u;
    s_rx_tail = 0u;
    s_rx_chunk = 0u;
    CPU_CRITICAL_EXIT();

    (void)OSSemSet(&s_esp_rx_sem, 0u, &err);
}

uint16_t ESP8266_RxRead(uint8_t *out, uint16_t max_len)
{
    uint16_t cnt = 0u;
    CPU_SR_ALLOC();

    if ((out == 0) || (max_len == 0u)) {
        return 0u;
    }

    CPU_CRITICAL_ENTER();
    while ((cnt < max_len) && (s_rx_tail != s_rx_head)) {
        out[cnt++] = s_rx_ring[s_rx_tail];
        s_rx_tail = (uint16_t)((s_rx_tail + 1u) % ESP_RX_RING_SIZE);
    }
    CPU_CRITICAL_EXIT();

    return cnt;
}

uint8_t ESP8266_WaitRx(uint32_t timeout_ms)
{
    OS_ERR err;
    CPU_TS ts;
    OS_TICK ticks = (OS_TICK)timeout_ms;

    if (s_rx_head != s_rx_tail) {
        return 1u;
    }

    (void)OSSemPend(&s_esp_rx_sem, ticks, OS_OPT_PEND_BLOCKING, &ts, &err);
    return (s_rx_head != s_rx_tail) ? 1u : 0u;
}

void ESP8266_USART3_IRQHandler(void)
{
    OS_ERR err;
    uint8_t ch;
    uint16_t sr;

    OSIntEnter();

    sr = USART3->SR;
    if ((sr & ((uint16_t)USART_FLAG_RXNE | (uint16_t)USART_FLAG_ORE)) != 0u) {
        ch = (uint8_t)(USART_ReceiveData(USART3) & 0xFFu);
        RingPushByte(ch);
        s_rx_chunk++;
        if (s_rx_chunk >= 64u) {
            s_rx_chunk = 0u;
            (void)OSSemPost(&s_esp_rx_sem, OS_OPT_POST_1, &err);
        }
    }

    if ((sr & (uint16_t)USART_FLAG_IDLE) != 0u) {
        volatile uint16_t dr_clr = USART3->DR;
        (void)dr_clr;
        s_rx_chunk = 0u;
        (void)OSSemPost(&s_esp_rx_sem, OS_OPT_POST_1, &err);
    }

    if (((USART3->CR1 & USART_CR1_TXEIE) != 0u) && ((sr & (uint16_t)USART_FLAG_TXE) != 0u)) {
        if (s_esp_tx_rem > 0u) {
            USART3->DR = (uint16_t)(*s_esp_tx_ptr++);
            s_esp_tx_rem--;
        } else {
            USART_ITConfig(USART3, USART_IT_TXE, DISABLE);
            (void)OSSemPost(&s_esp_tx_done_sem, OS_OPT_POST_1, &err);
        }
    }

    OSIntExit();
}
