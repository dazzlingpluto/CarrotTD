#include "includes.h"
#include "./bt/bsp_bt_hc04.h"

#define BT_RX_RING_SIZE     256u
#define BT_TX_RING_SIZE     256u

static OS_SEM   s_bt_rx_sem;
static uint8_t  s_bt_ring[BT_RX_RING_SIZE];
static volatile uint16_t s_bt_head = 0u;
static volatile uint16_t s_bt_tail = 0u;
static uint8_t  s_bt_tx_ring[BT_TX_RING_SIZE];
static volatile uint16_t s_bt_tx_head = 0u;
static volatile uint16_t s_bt_tx_tail = 0u;
static volatile uint8_t  s_bt_inited = 0u;

static void BtRingPush(uint8_t ch)
{
    uint16_t next = (uint16_t)((s_bt_head + 1u) % BT_RX_RING_SIZE);
    if (next == s_bt_tail) {
        s_bt_tail = (uint16_t)((s_bt_tail + 1u) % BT_RX_RING_SIZE);
    }
    s_bt_ring[s_bt_head] = ch;
    s_bt_head = next;
}

void BT_HC04_Init(uint32_t baudrate)
{
    GPIO_InitTypeDef  gpio;
    USART_InitTypeDef usart;
    NVIC_InitTypeDef  nvic;
    OS_ERR            err;

    OSSemCreate(&s_bt_rx_sem, (CPU_CHAR *)"BT HC04 RX Sem", 0u, &err);
    s_bt_head = 0u;
    s_bt_tail = 0u;
    s_bt_tx_head = 0u;
    s_bt_tx_tail = 0u;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_USART2, ENABLE);

    /* PA2: USART2_TX */
    gpio.GPIO_Pin = GPIO_Pin_2;
    gpio.GPIO_Mode = GPIO_Mode_AF_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &gpio);

    /* PA3: USART2_RX */
    gpio.GPIO_Pin = GPIO_Pin_3;
    gpio.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_Init(GPIOA, &gpio);

    USART_DeInit(USART2);
    usart.USART_BaudRate = baudrate;
    usart.USART_WordLength = USART_WordLength_8b;
    usart.USART_StopBits = USART_StopBits_1;
    usart.USART_Parity = USART_Parity_No;
    usart.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    usart.USART_Mode = USART_Mode_Rx | USART_Mode_Tx;
    USART_Init(USART2, &usart);

    USART_ITConfig(USART2, USART_IT_RXNE, ENABLE);
    USART_ITConfig(USART2, USART_IT_IDLE, ENABLE);

    nvic.NVIC_IRQChannel = USART2_IRQn;
    nvic.NVIC_IRQChannelPreemptionPriority = 6u;
    nvic.NVIC_IRQChannelSubPriority = 0u;
    nvic.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&nvic);

    s_bt_inited = 1u;
    USART_Cmd(USART2, ENABLE);
}

void BT_HC04_SendBytes(const uint8_t *buf, uint16_t len)
{
    uint16_t i;
    uint16_t next;
    CPU_SR_ALLOC();

    if (!s_bt_inited || (buf == 0) || (len == 0u)) {
        return;
    }

    /* Non-blocking interrupt-driven TX (eliminates ~68ms busy-wait at 9600 bps) */
    CPU_CRITICAL_ENTER();
    for (i = 0u; i < len; i++) {
        next = (uint16_t)((s_bt_tx_head + 1u) % BT_TX_RING_SIZE);
        if (next == s_bt_tx_tail) {
            break;
        }
        s_bt_tx_ring[s_bt_tx_head] = buf[i];
        s_bt_tx_head = next;
    }
    USART_ITConfig(USART2, USART_IT_TXE, ENABLE);
    CPU_CRITICAL_EXIT();
}

void BT_HC04_SendString(const char *str)
{
    if (str == 0) {
        return;
    }
    BT_HC04_SendBytes((const uint8_t *)str, (uint16_t)strlen(str));
}

uint16_t BT_HC04_RxRead(uint8_t *out, uint16_t max_len)
{
    uint16_t cnt = 0u;
    CPU_SR_ALLOC();

    if ((out == 0) || (max_len == 0u)) {
        return 0u;
    }

    CPU_CRITICAL_ENTER();
    while ((cnt < max_len) && (s_bt_tail != s_bt_head)) {
        out[cnt++] = s_bt_ring[s_bt_tail];
        s_bt_tail = (uint16_t)((s_bt_tail + 1u) % BT_RX_RING_SIZE);
    }
    CPU_CRITICAL_EXIT();

    return cnt;
}

uint8_t BT_HC04_WaitRx(uint32_t timeout_ms)
{
    OS_ERR err;
    CPU_TS ts;

    if (s_bt_head != s_bt_tail) {
        return 1u;
    }

    (void)OSSemPend(&s_bt_rx_sem, (OS_TICK)timeout_ms, OS_OPT_PEND_BLOCKING, &ts, &err);
    return (s_bt_head != s_bt_tail) ? 1u : 0u;
}

void BT_HC04_USART2_IRQHandler(void)
{
    OS_ERR   err;
    uint8_t  ch;
    uint16_t sr;

    OSIntEnter();

    sr = USART2->SR;
    if ((sr & ((uint16_t)USART_FLAG_RXNE | (uint16_t)USART_FLAG_ORE)) != 0u) {
        ch = (uint8_t)(USART_ReceiveData(USART2) & 0xFFu);
        BtRingPush(ch);
        if (ch == '\n') {
            (void)OSSemPost(&s_bt_rx_sem, OS_OPT_POST_1, &err);
        }
    }

    if ((sr & (uint16_t)USART_FLAG_IDLE) != 0u) {
        volatile uint16_t dr_clr = USART2->DR;
        (void)dr_clr;
        (void)OSSemPost(&s_bt_rx_sem, OS_OPT_POST_1, &err);
    }

    if (((USART2->CR1 & USART_CR1_TXEIE) != 0u) && ((sr & (uint16_t)USART_FLAG_TXE) != 0u)) {
        if (s_bt_tx_tail != s_bt_tx_head) {
            USART2->DR = (uint16_t)s_bt_tx_ring[s_bt_tx_tail];
            s_bt_tx_tail = (uint16_t)((s_bt_tx_tail + 1u) % BT_TX_RING_SIZE);
        } else {
            USART_ITConfig(USART2, USART_IT_TXE, DISABLE);
        }
    }

    OSIntExit();
}
