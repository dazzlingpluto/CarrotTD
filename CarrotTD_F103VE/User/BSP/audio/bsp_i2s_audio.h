#ifndef __BSP_I2S_AUDIO_H__
#define __BSP_I2S_AUDIO_H__

#include "stm32f10x.h"
#include <stdint.h>

/*
 * MAX98357A I2S2 connections on WildFire Zhinanzhe JP3 (I2S/SPI2):
 *   PB12 -> I2S2_WS  (LRC)
 *   PB13 -> I2S2_CK  (BCLK)
 *   PB15 -> I2S2_SD  (DIN)
 *   5V   -> VIN, GND -> GND, GAIN/SD floating
 */
#define I2S_AUDIO_HALF_FRAMES   256u  /* 256 stereo frames per half (~23.2ms @ 11025Hz) */

typedef void (*I2S_AudioFillCb_t)(int16_t *stereo_buf, uint16_t frame_count);

void I2S_Audio_Init(uint32_t sample_rate_hz, I2S_AudioFillCb_t fill_cb);
void I2S_Audio_DMA_IRQHandler(void);

#endif /* __BSP_I2S_AUDIO_H__ */
