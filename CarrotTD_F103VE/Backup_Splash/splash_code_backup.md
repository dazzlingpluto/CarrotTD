# dazzlingpluto 开机个人标识启动动画备份

本目录（`CarrotTD_F103VE/Backup_Splash/`）未加入 Keil 工程，不占用 Flash / SRAM。
资源数组已完整保存在同目录的 `splash_assets_backup.c` 中（`g_splash_pal[256]` + `g_splash_idx[39424]`，约 39 KB）。

## 1. `User/APP/game_assets.c`

将 `splash_assets_backup.c` 中的 `g_splash_pal` 和 `g_splash_idx` 粘贴回 `game_assets.c` 末尾即可。

## 2. `User/APP/game_assets.h`

在 `extern const uint16_t g_title_bg_pal[256];` 之前加回：

```c
extern const uint8_t  g_font5x7[95][5];
extern const uint16_t g_splash_pal[256];
extern const uint8_t  g_splash_idx[224u * 176u];
extern const uint16_t g_title_bg_pal[256];
extern const uint8_t  g_title_bg_idx[320u * 240u];
```

## 3. `User/APP/game_core.h`

### 3.1 宏定义（放在 `CD_TOTAL_TICKS` 之后）

```c
/* Boot personal logo splash (dazzlingpluto, ~2.8s @ 30Hz) */
#define SPLASH_LOGO_W       224u
#define SPLASH_LOGO_H       176u
#define SPLASH_LOGO_X       48
#define SPLASH_LOGO_Y       22
#define SPLASH_TOTAL_TICKS  84u
```

### 3.2 枚举 `GamePlayState_t`

```c
typedef enum {
    GAME_STATE_RUNNING = 0,
    GAME_STATE_PAUSED  = 1,
    GAME_STATE_WIN     = 2,
    GAME_STATE_LOSE    = 3,
    GAME_STATE_TITLE   = 4,
    GAME_STATE_SPLASH  = 5
} GamePlayState_t;
```

### 3.3 `GameState_t` 字段

```c
    uint8_t  countdown_ticks;
    uint8_t  tut_step;
    uint8_t  splash_tick;
    uint8_t  splash_bg_drawn;
    int8_t   sel_col;
```

## 4. `User/APP/game_core.c`

### 4.1 `GameCore_MarkAllDirty()`

```c
{
    uint8_t r, c;
    if (g_game.state == GAME_STATE_SPLASH) {
        g_game.splash_bg_drawn = 0u;
        g_game.any_dirty = 1u;
        return;
    }
    if (g_game.state == GAME_STATE_TITLE) {
        g_game.title_dirty = 1u;
        g_game.any_dirty = 1u;
        return;
    }
```

### 4.2 `FinishSplashToTitle()` / `GameCore_Init()` / `GameCore_SetWifiReady()`

```c
static void FinishSplashToTitle(void)
{
    g_game.state = GAME_STATE_TITLE;
    g_game.title_dirty = 1u;
    g_game.any_dirty = 1u;
}

void GameCore_Init(void)
{
    GameCore_InitMode(GAME_MODE_SOLO);
    g_game.state = GAME_STATE_SPLASH;
    g_game.splash_tick = 0u;
    g_game.splash_bg_drawn = 0u;
    g_game.title_dirty = 0u;
    g_game.any_dirty = 1u;
    g_game.full_redraw = 0u;
    g_game.countdown_ticks = 0u;
}

void GameCore_StartFromTitle(void)
{
    GameCore_InitMode(GAME_MODE_SOLO);
    if (!s_tut_completed) {
        g_game.tut_step = TUT_TAP_SPOT;
        g_game.countdown_ticks = 0u;
    }
    GameAudio_Play(AUDIO_SFX_UPGRADE);
}

void GameCore_SetWifiReady(uint8_t ready)
{
    g_game.wifi_ready = ready ? 1u : 0u;
    if ((g_game.state != GAME_STATE_TITLE) && (g_game.state != GAME_STATE_SPLASH)) {
        g_game.hud_dirty = 1u;
        g_game.any_dirty = 1u;
    }
}
```

### 4.3 `GameCore_Step()`

```c
    /* Boot personal logo splash animation before Title Screen */
    if (g_game.state == GAME_STATE_SPLASH) {
        g_game.splash_tick++;
        if (g_game.splash_tick == 20u) {
            GameAudio_Play(AUDIO_SFX_UPGRADE);
        }
        if (g_game.splash_tick >= SPLASH_TOTAL_TICKS) {
            FinishSplashToTitle();
        } else if ((g_game.splash_tick <= 21u) ||
                   ((g_game.splash_tick >= 22u) && (g_game.splash_tick <= 55u)) ||
                   (g_game.splash_tick >= 66u)) {
            g_game.any_dirty = 1u;
        }
        return;
    }
```

### 4.4 `GameCore_HandleTouch()`

```c
    if (g_game.state == GAME_STATE_SPLASH) {
        if (g_game.splash_tick >= 6u) {
            FinishSplashToTitle();
        }
        return;
    }
```

### 4.5 `GameCore_TogglePause()`

```c
void GameCore_TogglePause(void)
{
    if (g_game.state == GAME_STATE_SPLASH) {
        FinishSplashToTitle();
        return;
    }
    if (g_game.state == GAME_STATE_TITLE) {
        GameCore_StartFromTitle();
```

### 4.6 `GameCore_ToggleSpeed()`

```c
void GameCore_ToggleSpeed(void)
{
    if ((g_game.state == GAME_STATE_TITLE) || (g_game.state == GAME_STATE_SPLASH)) {
        return;
    }
    if (g_game.mode == GAME_MODE_VS) {
```

## 5. `User/APP/game_render.c`

### 5.1 静态缓冲区 `s_splash_lut[256]`

```c
/* Static 2KB tile/strip composition buffer (32 x 32 x 2B) & 512B splash fade LUT */
static uint16_t s_tile_buf[TILE_SIZE * TILE_SIZE];
static uint16_t s_splash_lut[256];
static int16_t  s_vp_x = 0;
```

### 5.2 启动动画渲染函数（放在 `GameRender_DrawTitleScreen()` 之前）

```c
/* -------------------------------------------------------------------------
 * Boot Personal Logo Splash (dazzlingpluto: fade-in, glossy sweep, fade-out)
 * ------------------------------------------------------------------------- */
static uint16_t Blend565Lut(uint16_t bg, uint16_t fg, uint16_t alpha256)
{
    uint32_t ia = 256u - (uint32_t)alpha256;
    uint32_t r = ((((uint32_t)(bg >> 11) & 0x1Fu) * ia) + (((uint32_t)(fg >> 11) & 0x1Fu) * (uint32_t)alpha256)) >> 8;
    uint32_t g = ((((uint32_t)(bg >> 5)  & 0x3Fu) * ia) + (((uint32_t)(fg >> 5)  & 0x3Fu) * (uint32_t)alpha256)) >> 8;
    uint32_t b = ((((uint32_t)bg         & 0x1Fu) * ia) + (((uint32_t)fg         & 0x1Fu) * (uint32_t)alpha256)) >> 8;
    return (uint16_t)((r << 11) | (g << 5) | b);
}

static void VpDrawSparkle4(int16_t cx, int16_t cy, int16_t rad, uint16_t col)
{
    int16_t k;
    if ((rad <= 0) ||
        (cx + rad < s_vp_x) || (cx - rad >= s_vp_x + s_vp_w) ||
        (cy + rad < s_vp_y) || (cy - rad >= s_vp_y + s_vp_h)) {
        return;
    }
    VpPutPixel(cx, cy, WHITE);
    for (k = 1; k <= rad; k++) {
        uint16_t c = (k <= (rad / 2)) ? col : HalfBlend565(col, WHITE);
        VpPutPixel((int16_t)(cx - k), cy, c);
        VpPutPixel((int16_t)(cx + k), cy, c);
        VpPutPixel(cx, (int16_t)(cy - k), c);
        VpPutPixel(cx, (int16_t)(cy + k), c);
    }
    if (rad >= 3) {
        VpPutPixel((int16_t)(cx - 1), (int16_t)(cy - 1), col);
        VpPutPixel((int16_t)(cx + 1), (int16_t)(cy - 1), col);
        VpPutPixel((int16_t)(cx - 1), (int16_t)(cy + 1), col);
        VpPutPixel((int16_t)(cx + 1), (int16_t)(cy + 1), col);
    }
}

static int16_t SparklePulseRad(uint8_t tick, uint8_t start_t, int16_t max_r)
{
    int16_t dt;
    if ((tick < start_t) || (tick >= (uint8_t)(start_t + 16u))) {
        return 0;
    }
    dt = (int16_t)(tick - start_t);
    if (dt > 8) {
        dt = (int16_t)(16 - dt);
    }
    return (int16_t)((dt * max_r) / 8);
}

static void GameRender_DrawSplashFrame(void)
{
    uint8_t  tick = g_game.splash_tick;
    uint16_t bg_col = g_splash_pal[0];
    uint16_t cap_col;
    uint16_t sky_fade = RGB565(188, 234, 255);
    uint8_t  shimmer_on = 0u;
    int16_t  diag_pos = -100;
    uint16_t i;
    int16_t  sy, sx;
    int16_t  sp_r[4];
    static const int16_t sp_x[4] = { 76, 248, 86, 232 };
    static const int16_t sp_y[4] = { 46, 40, 124, 134 };
    static const uint16_t sp_c[4] = {
        RGB565( 56, 214, 248),
        RGB565(138, 132, 252),
        RGB565( 64, 184, 255),
        RGB565(104, 152, 252)
    };
    const char *cap = "P R E S E N T S";
    int16_t cap_w;

    if (!g_game.splash_bg_drawn) {
        g_game.splash_bg_drawn = 1u;
        ILI9341_FillRectColor(0u, 0u, LCD_W, LCD_H, bg_col);
    }

    if (tick <= 20u) {
        /* Phase 1: Quadratic ease-out fade-in from pure studio white */
        uint32_t rem = (uint32_t)(20u - tick);
        uint16_t alpha = (uint16_t)(256u - (rem * rem * 256u) / 400u);
        for (i = 0u; i < 256u; i++) {
            s_splash_lut[i] = Blend565Lut(bg_col, g_splash_pal[i], alpha);
        }
        cap_col = Blend565Lut(bg_col, RGB565(122, 168, 214), alpha);
    } else if (tick <= 65u) {
        /* Phase 2 & 3: Full-clarity logo + glossy diagonal shimmer (21..54) + twinkle stars */
        memcpy(s_splash_lut, g_splash_pal, sizeof(s_splash_lut));
        cap_col = RGB565(122, 168, 214);
        if (tick <= 54u) {
            shimmer_on = 1u;
            diag_pos = (int16_t)(-36 + ((int32_t)(tick - 21u) * 390) / 33);
        }
    } else {
        /* Phase 4: Smooth cross-fade to sky cyan before entering Title Screen */
        uint16_t f = (uint16_t)(((uint32_t)(tick - 65u) * 256u) / (SPLASH_TOTAL_TICKS - 65u));
        if (f > 256u) { f = 256u; }
        bg_col = Blend565Lut(g_splash_pal[0], sky_fade, f);
        for (i = 0u; i < 256u; i++) {
            s_splash_lut[i] = Blend565Lut(g_splash_pal[i], sky_fade, f);
        }
        cap_col = Blend565Lut(RGB565(122, 168, 214), sky_fade, f);

        /* Fade outer margins smoothly in sync with the logo */
        ILI9341_FillRectColor(0u, 0u, LCD_W, (uint16_t)SPLASH_LOGO_Y, bg_col);
        ILI9341_FillRectColor(0u, (uint16_t)(SPLASH_LOGO_Y + SPLASH_LOGO_H), LCD_W,
                              (uint16_t)(LCD_H - (SPLASH_LOGO_Y + SPLASH_LOGO_H)), bg_col);
        ILI9341_FillRectColor(0u, (uint16_t)SPLASH_LOGO_Y, (uint16_t)SPLASH_LOGO_X, SPLASH_LOGO_H, bg_col);
        ILI9341_FillRectColor((uint16_t)(SPLASH_LOGO_X + SPLASH_LOGO_W), (uint16_t)SPLASH_LOGO_Y,
                              (uint16_t)(LCD_W - (SPLASH_LOGO_X + SPLASH_LOGO_W)), SPLASH_LOGO_H, bg_col);
    }

    sp_r[0] = SparklePulseRad(tick, 20u, 6);
    sp_r[1] = SparklePulseRad(tick, 28u, 7);
    sp_r[2] = SparklePulseRad(tick, 36u, 5);
    sp_r[3] = SparklePulseRad(tick, 41u, 6);

    /* Render 224x176 logo area in 32x32 tiles using the 256-entry fade LUT */
    for (sy = 0; sy < (int16_t)SPLASH_LOGO_H; sy = (int16_t)(sy + 32)) {
        int16_t sh = (((int16_t)SPLASH_LOGO_H - sy) > 32) ? 32 : (int16_t)((int16_t)SPLASH_LOGO_H - sy);
        for (sx = 0; sx < (int16_t)SPLASH_LOGO_W; sx = (int16_t)(sx + 32)) {
            int16_t sw = (((int16_t)SPLASH_LOGO_W - sx) > 32) ? 32 : (int16_t)((int16_t)SPLASH_LOGO_W - sx);
            int16_t ly, lx;

            VpBegin((int16_t)(SPLASH_LOGO_X + sx), (int16_t)(SPLASH_LOGO_Y + sy), sw, sh);
            if (!shimmer_on) {
                for (ly = 0; ly < sh; ly++) {
                    const uint8_t *src = &g_splash_idx[(uint32_t)(sy + ly) * SPLASH_LOGO_W + (uint32_t)sx];
                    uint16_t *dst = &s_tile_buf[(uint32_t)ly * (uint32_t)sw];
                    for (lx = 0; lx < sw; lx++) {
                        dst[lx] = s_splash_lut[src[lx]];
                    }
                }
            } else {
                for (ly = 0; ly < sh; ly++) {
                    const uint8_t *src = &g_splash_idx[(uint32_t)(sy + ly) * SPLASH_LOGO_W + (uint32_t)sx];
                    uint16_t *dst = &s_tile_buf[(uint32_t)ly * (uint32_t)sw];
                    int16_t y_half = (int16_t)((sy + ly) >> 1);
                    for (lx = 0; lx < sw; lx++) {
                        uint8_t idx = src[lx];
                        uint16_t c = s_splash_lut[idx];
                        if (idx != 0u) {
                            int16_t d = (int16_t)((sx + lx + y_half) - diag_pos);
                            if (d < 0) { d = (int16_t)(-d); }
                            if (d < 9) {
                                c = HalfBlend565(HalfBlend565(c, WHITE), WHITE);
                            } else if (d < 20) {
                                c = HalfBlend565(c, WHITE);
                            }
                        }
                        dst[lx] = c;
                    }
                }
            }

            /* Overlay twinkling 4-point sparkle stars */
            for (i = 0u; i < 4u; i++) {
                if (sp_r[i] > 0) {
                    VpDrawSparkle4(sp_x[i], sp_y[i], sp_r[i], sp_c[i]);
                }
            }

            VpFlush();
        }
    }

    /* Render subtle centered "P R E S E N T S" caption below logo */
    cap_w = (int16_t)Text5x7Width(cap, 1u);
    for (sx = 96; sx < 224; sx = (int16_t)(sx + 32)) {
        int16_t sw = ((224 - sx) > 32) ? 32 : (int16_t)(224 - sx);
        VpBegin(sx, 208, sw, 12);
        VpFillRect(sx, 208, sw, 12, bg_col);
        VpDrawText5x7((int16_t)((LCD_W - cap_w) / 2), 210, cap, cap_col, 0u, 0u, 1u);
        VpFlush();
    }
}
```

### 5.3 `GameRender_UpdatePerfHud()`

```c
    if ((g_game.state == GAME_STATE_TITLE) || (g_game.state == GAME_STATE_SPLASH)) {
        return;
    }
```

### 5.4 `GameRender_DrawFullScreen()`

```c
void GameRender_DrawFullScreen(void)
{
    if (g_game.state == GAME_STATE_SPLASH) {
        g_game.splash_bg_drawn = 0u;
        g_game.any_dirty = 0u;
        GameRender_DrawSplashFrame();
        return;
    }
    if (g_game.state == GAME_STATE_TITLE) {
        g_game.title_dirty = 0u;
```

### 5.5 `GameRender_RenderFrame()`

```c
    if (g_game.state == GAME_STATE_SPLASH) {
        GameRender_DrawSplashFrame();
        return;
    }
```

## 6. 恢复备注

- 恢复后重新用 Keil 编译即可，开机即会先播放约 2.8 秒的 `dazzlingpluto` 动画再进入标题页。
- `User/APP/app.c` 的 `AppTaskStart()` 末尾此前已移除 `GameAudio_Play(AUDIO_SFX_BUILD);`，因为动画第 20 帧自带 `AUDIO_SFX_UPGRADE` 提示音；如希望在无开机动画期间恢复开机提示音，可自行加回，恢复动画时再移除即可。
- 注意：代码中的 `Bullet_t::splash_r` 为大炮溅射半径字段，与本启动动画无关，请勿改动。
