#include "./usart/bsp_usart1.h"

static const uint8_t     s_bgm_magic[8] = { 'C', 'B', 'G', 'M', '_', 'W', 'R', '!' };
static volatile uint8_t  s_bgm_match_idx = 0u;
static volatile uint8_t  s_bgm_upload_req = 0u;

void USART1_Init(uint32_t baudrate)
{
    GPIO_InitTypeDef gpio;
    USART_InitTypeDef usart;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_USART1, ENABLE);

    /* PA9: USART1_TX */
    gpio.GPIO_Pin = GPIO_Pin_9;
    gpio.GPIO_Mode = GPIO_Mode_AF_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &gpio);

    /* PA10: USART1_RX */
    gpio.GPIO_Pin = GPIO_Pin_10;
    gpio.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_Init(GPIOA, &gpio);

    usart.USART_BaudRate = baudrate;
    usart.USART_WordLength = USART_WordLength_8b;
    usart.USART_StopBits = USART_StopBits_1;
    usart.USART_Parity = USART_Parity_No;
    usart.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    usart.USART_Mode = USART_Mode_Rx | USART_Mode_Tx;
    USART_Init(USART1, &usart);

    USART_Cmd(USART1, ENABLE);
}

void USART1_SendByte(uint8_t ch)
{
    while (USART_GetFlagStatus(USART1, USART_FLAG_TXE) == RESET) {
    }
    USART_SendData(USART1, (uint16_t)ch);
}

void USART1_SendString(const char *str)
{
    if (str == 0) {
        return;
    }
    while (*str != '\0') {
        USART1_SendByte((uint8_t)(*str++));
    }
}

void USART1_EnableBgmRxTrigger(void)
{
    NVIC_InitTypeDef nvic;

    s_bgm_match_idx = 0u;
    s_bgm_upload_req = 0u;
    USART1_FlushRx();

    nvic.NVIC_IRQChannel = USART1_IRQn;
    nvic.NVIC_IRQChannelPreemptionPriority = 6u;
    nvic.NVIC_IRQChannelSubPriority = 0u;
    nvic.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&nvic);

    USART_ITConfig(USART1, USART_IT_RXNE, ENABLE);
}

void USART1_DisableRxIT(void)
{
    USART_ITConfig(USART1, USART_IT_RXNE, DISABLE);
}

void USART1_IRQHandler_Cb(void)
{
    uint16_t sr;
    uint8_t  ch;

    sr = USART1->SR;
    if ((sr & (USART_FLAG_RXNE | USART_FLAG_ORE)) != 0u) {
        ch = (uint8_t)(USART1->DR & 0xFFu);
        if (ch == s_bgm_magic[s_bgm_match_idx]) {
            s_bgm_match_idx++;
            if (s_bgm_match_idx >= 8u) {
                s_bgm_match_idx = 0u;
                s_bgm_upload_req = 1u;
            }
        } else {
            s_bgm_match_idx = (ch == s_bgm_magic[0]) ? 1u : 0u;
        }
    }
}

uint8_t USART1_IsBgmUploadRequested(void)
{
    return s_bgm_upload_req;
}

void USART1_ClearBgmUploadRequest(void)
{
    s_bgm_upload_req = 0u;
    s_bgm_match_idx = 0u;
}

uint8_t USART1_RecvByteTimeout(uint8_t *out, uint32_t timeout_loops)
{
    uint16_t sr;
    uint8_t  ch;

    while (timeout_loops > 0u) {
        sr = USART1->SR;
        if ((sr & (USART_FLAG_RXNE | USART_FLAG_ORE)) != 0u) {
            ch = (uint8_t)(USART1->DR & 0xFFu);
            if (out != 0) {
                *out = ch;
            }
            return 1u;
        }
        timeout_loops--;
    }
    return 0u;
}

void USART1_FlushRx(void)
{
    uint32_t guard;

    guard = 64u;
    while ((((USART1->SR) & (USART_FLAG_RXNE | USART_FLAG_ORE)) != 0u) && (guard > 0u)) {
        (void)USART1->DR;
        guard--;
    }
}

void USART1_DrainIdle(uint32_t idle_loops)
{
    uint32_t quiet;

    quiet = idle_loops;
    while (quiet > 0u) {
        if ((USART1->SR & (USART_FLAG_RXNE | USART_FLAG_ORE)) != 0u) {
            (void)USART1->DR;
            quiet = idle_loops;
        } else {
            quiet--;
        }
    }
}

int fputc(int ch, FILE *f)
{
    (void)f;
    if (ch == '\n') {
        USART1_SendByte((uint8_t)'\r');
    }
    USART1_SendByte((uint8_t)ch);
    return ch;
}
