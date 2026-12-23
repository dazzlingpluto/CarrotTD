#ifndef __GAME_RENDER_H__
#define __GAME_RENDER_H__

#include <stdint.h>

void GameRender_DrawFullScreen(void);
void GameRender_RenderFrame(void);
void GameRender_UpdatePerfHud(uint16_t fps, uint16_t cpu_pct);

#endif /* __GAME_RENDER_H__ */
