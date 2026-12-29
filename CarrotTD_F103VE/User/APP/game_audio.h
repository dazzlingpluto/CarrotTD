#ifndef __GAME_AUDIO_H__
#define __GAME_AUDIO_H__

#include <stdint.h>

typedef enum {
    AUDIO_SFX_BUILD = 0,
    AUDIO_SFX_UPGRADE,
    AUDIO_SFX_SELL,
    AUDIO_SFX_SELECT,
    AUDIO_SFX_FAULT,
    AUDIO_SFX_SHOOT_BOTTLE,
    AUDIO_SFX_SHOOT_ICE,
    AUDIO_SFX_SHOOT_CANNON,
    AUDIO_SFX_KILL,
    AUDIO_SFX_KILL_BOSS,
    AUDIO_SFX_OBJ_CLEAR,
    AUDIO_SFX_HURT,
    AUDIO_SFX_COUNTDOWN,
    AUDIO_SFX_GO,
    AUDIO_SFX_FINAL_WAVE,
    AUDIO_SFX_WIN,
    AUDIO_SFX_LOSE,
    AUDIO_SFX_COUNT
} AudioSfxId_t;

typedef enum {
    BGM_TRACK_NONE   = 0,
    BGM_TRACK_MAIN   = 1,
    BGM_TRACK_BATTLE = 2,
    BGM_TRACK_WIN    = 3
} BgmTrackId_t;

typedef void (*GameAudioUploadReqCb_t)(void);

void        GameAudio_Init(void);
void        GameAudio_Play(AudioSfxId_t sfx);
void        GameAudio_SetVolume(uint8_t pct);
uint8_t     GameAudio_GetVolume(void);
void        GameAudio_SetSfxEnabled(uint8_t en);
uint8_t     GameAudio_GetSfxEnabled(void);
void        GameAudio_SetBgmEnabled(uint8_t en);
uint8_t     GameAudio_GetBgmEnabled(void);
void        GameAudio_SetMuted(uint8_t muted);
uint8_t     GameAudio_IsMuted(void);
void        GameAudio_ToggleMute(void);
void        GameAudio_StopAll(void);
void        GameAudio_SetUploadCallback(GameAudioUploadReqCb_t cb);
void        GameAudio_SetBgm(BgmTrackId_t track);
void        GameAudio_SetBgmPaused(uint8_t paused);
void        GameAudio_SetBgmVolume(uint8_t pct);
const char *GameAudio_GetName(AudioSfxId_t sfx);

#endif /* __GAME_AUDIO_H__ */
