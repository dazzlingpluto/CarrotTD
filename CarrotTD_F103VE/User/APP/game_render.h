#ifndef __GAME_RENDER_H__
#define __GAME_RENDER_H__

#include <stdint.h>

void GameRender_DrawFullScreen(void);
void GameRender_CaptureFrame(void);
void GameRender_RenderFrame(void);
void GameRender_UpdatePerfHud(uint16_t fps, uint16_t cpu_pct);
void GameRender_DrawBootSplash(uint8_t is_reset, uint8_t init_bg, uint8_t pct,
                               uint8_t anim_frame, const char *status_txt);

#endif /* __GAME_RENDER_H__ */
