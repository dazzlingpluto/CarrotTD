#include "./audio/bsp_i2s_audio.h"

#define I2S_AUDIO_DMA_SAMPLES   (I2S_AUDIO_HALF_FRAMES * 2u * 2u) /* 2 halves * stereo */

static int16_t           s_i2s_dma_buf[I2S_AUDIO_DMA_SAMPLES];
static I2S_AudioFillCb_t s_fill_cb = 0;

void I2S_Audio_Init(uint32_t sample_rate_hz, I2S_AudioFillCb_t fill_cb)
{
    GPIO_InitTypeDef gpio;
    I2S_InitTypeDef  i2s;
    DMA_InitTypeDef  dma;
    NVIC_InitTypeDef nvic;
    uint32_t         i;

    s_fill_cb = fill_cb;
    for (i = 0u; i < I2S_AUDIO_DMA_SAMPLES; i++) {
        s_i2s_dma_buf[i] = 0;
    }

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_SPI2, ENABLE);
    RCC_AHBPeriphClockCmd(RCC_AHBPeriph_DMA1, ENABLE);

    /* PB12 = I2S2_WS (LRC), PB13 = I2S2_CK (BCLK), PB15 = I2S2_SD (DIN) */
    gpio.GPIO_Pin   = GPIO_Pin_12 | GPIO_Pin_13 | GPIO_Pin_15;
    gpio.GPIO_Mode  = GPIO_Mode_AF_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOB, &gpio);

    SPI_I2S_DeInit(SPI2);
    i2s.I2S_Mode       = I2S_Mode_MasterTx;
    i2s.I2S_Standard   = I2S_Standard_Phillips;
    i2s.I2S_DataFormat = I2S_DataFormat_16b;
    i2s.I2S_MCLKOutput = I2S_MCLKOutput_Disable;
    i2s.I2S_AudioFreq  = sample_rate_hz;
    i2s.I2S_CPOL       = I2S_CPOL_Low;
    I2S_Init(SPI2, &i2s);

    DMA_DeInit(DMA1_Channel5);
    dma.DMA_PeripheralBaseAddr = (uint32_t)&SPI2->DR;
    dma.DMA_MemoryBaseAddr     = (uint32_t)s_i2s_dma_buf;
    dma.DMA_DIR                = DMA_DIR_PeripheralDST;
    dma.DMA_BufferSize         = I2S_AUDIO_DMA_SAMPLES;
    dma.DMA_PeripheralInc      = DMA_PeripheralInc_Disable;
    dma.DMA_MemoryInc          = DMA_MemoryInc_Enable;
    dma.DMA_PeripheralDataSize = DMA_PeripheralDataSize_HalfWord;
    dma.DMA_MemoryDataSize     = DMA_MemoryDataSize_HalfWord;
    dma.DMA_Mode               = DMA_Mode_Circular;
    dma.DMA_Priority           = DMA_Priority_High;
    dma.DMA_M2M                = DMA_M2M_Disable;
    DMA_Init(DMA1_Channel5, &dma);

    DMA_ITConfig(DMA1_Channel5, DMA_IT_HT | DMA_IT_TC, ENABLE);

    nvic.NVIC_IRQChannel                   = DMA1_Channel5_IRQn;
    nvic.NVIC_IRQChannelPreemptionPriority = 4u;
    nvic.NVIC_IRQChannelSubPriority        = 0u;
    nvic.NVIC_IRQChannelCmd                = ENABLE;
    NVIC_Init(&nvic);

    SPI_I2S_DMACmd(SPI2, SPI_I2S_DMAReq_Tx, ENABLE);
    DMA_Cmd(DMA1_Channel5, ENABLE);
    I2S_Cmd(SPI2, ENABLE);
}

void I2S_Audio_DMA_IRQHandler(void)
{
    if (DMA_GetITStatus(DMA1_IT_HT5) != RESET) {
        DMA_ClearITPendingBit(DMA1_IT_HT5);
        if (s_fill_cb != 0) {
            s_fill_cb(&s_i2s_dma_buf[0], I2S_AUDIO_HALF_FRAMES);
        }
    }
    if (DMA_GetITStatus(DMA1_IT_TC5) != RESET) {
        DMA_ClearITPendingBit(DMA1_IT_TC5);
        if (s_fill_cb != 0) {
            s_fill_cb(&s_i2s_dma_buf[I2S_AUDIO_HALF_FRAMES * 2u], I2S_AUDIO_HALF_FRAMES);
        }
    }
}
