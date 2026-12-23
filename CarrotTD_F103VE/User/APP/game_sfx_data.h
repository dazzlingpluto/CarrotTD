#ifndef __GAME_SFX_DATA_H__
#define __GAME_SFX_DATA_H__

#include <stdint.h>

#define GAME_SFX_SAMPLE_RATE    11025u
#define GAME_SFX_CLIP_COUNT     17u

typedef struct {
    const uint8_t *data;
    uint32_t       sample_count;
    uint8_t        priority;
    uint8_t        gain_q8;
    uint16_t       min_interval_ms;
} GameSfxClip_t;

extern const GameSfxClip_t g_game_sfx_clips[GAME_SFX_CLIP_COUNT];

#endif /* __GAME_SFX_DATA_H__ */
