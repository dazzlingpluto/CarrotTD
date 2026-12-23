#pragma O2
#include "includes.h"
#include "game_core.h"
#include "game_render.h"
#include "game_assets.h"

/* Helper macro for RGB888 -> RGB565 */
#define RGB565(r, g, b) ((uint16_t)((((uint16_t)(r) & 0xF8u) << 8) | (((uint16_t)(g) & 0xFCu) << 3) | ((uint16_t)(b) >> 3)))

/* Authentic Carrot Fantasy 1 Sky Theme UI Palette */
#define COL_TEAL_DARK     RGB565(  8,  72,  86)
#define COL_TEAL_BD       RGB565(  4,  44,  56)
#define COL_TEAL_HI       RGB565( 22, 114, 130)
#define COL_TEAL_BTN      RGB565( 26, 134, 152)
#define COL_TEAL_BTN_BD   RGB565( 12,  74,  92)
#define COL_TEAL_BTN_HI   RGB565( 64, 178, 198)
#define COL_TEAL_BTN_SH   RGB565( 16,  98, 118)
#define COL_TEAL_SHAD     RGB565(  6,  46,  62)

#define COL_PINK_MAIN     RGB565(242,  82, 118)
#define COL_PINK_HI       RGB565(255, 132, 162)
#define COL_PINK_SH       RGB565(202,  48,  86)
#define COL_PINK_TEXTSH   RGB565(172,  28,  64)

#define COL_SPD_2X        RGB565(255, 206,  46)
#define COL_SPD_2X_BD     RGB565(196, 124,  14)
#define COL_SPD_2X_HI     RGB565(255, 240, 140)
#define COL_SPD_2X_TXT    RGB565(168,  68,  12)

#define COL_UP_MAIN       RGB565( 38, 166, 232)
#define COL_UP_BD         RGB565( 14,  88, 146)
#define COL_UP_HI         RGB565(126, 218, 255)
#define COL_UP_SH         RGB565( 22, 120, 186)

#define COL_SELL_MAIN     RGB565(234,  72,  64)
#define COL_SELL_BD       RGB565(138,  28,  24)
#define COL_SELL_HI       RGB565(255, 146, 136)
#define COL_SELL_SH       RGB565(184,  42,  36)

#define COL_BACK_MAIN     RGB565( 42, 158, 232)
#define COL_BACK_BD       RGB565( 18,  78, 136)
#define COL_BACK_HI       RGB565(126, 214, 255)
#define COL_BACK_SH       RGB565( 28, 114, 182)

#define COL_LCK_MAIN      RGB565(108, 120, 128)
#define COL_LCK_BD        RGB565( 56,  64,  70)
#define COL_LCK_HI        RGB565(142, 154, 162)
#define COL_LCK_SH        RGB565( 80,  90,  98)

#define COL_CREAM_BG      RGB565(255, 248, 228)
#define COL_CREAM_SH      RGB565(226, 210, 174)
#define COL_WOOD_BG       RGB565(244, 214, 142)
#define COL_WOOD_HI       RGB565(255, 236, 184)
#define COL_WOOD_SH       RGB565(212, 166,  92)
#define COL_WOOD_BD       RGB565(148,  96,  42)
#define COL_GOLD_TXT      RGB565(255, 234,  82)
#define COL_CYAN_TXT      RGB565(172, 246, 255)
#define COL_BROWN_TXT     RGB565(102,  56,  20)

/* Static 2KB tile/strip composition buffer (32 x 32 x 2B) */
static uint16_t s_tile_buf[TILE_SIZE * TILE_SIZE];
static int16_t  s_vp_x = 0;
static int16_t  s_vp_y = 0;
static int16_t  s_vp_w = (int16_t)TILE_SIZE;
static int16_t  s_vp_h = (int16_t)TILE_SIZE;

/* Fast shift-only ~1/8 white lighten (proven zero channel overflow/underflow in RGB565) */
static __inline uint16_t LightenRange565(uint16_t c)
{
    return (uint16_t)(c - ((c >> 3) & 0x18E3u) + 0x18E3u);
}

static __inline uint16_t DarkenShadow565(uint16_t c)
{
    return (uint16_t)(((c & 0xF7DEu) >> 1) + ((c & 0xC618u) >> 3));
}

static __inline uint16_t FrostTint565(uint16_t c)
{
    return (uint16_t)(((c & 0xF7DEu) >> 1) + ((0x1C9Fu & 0xF7DEu) >> 1));
}

static __inline uint16_t HalfBlend565(uint16_t bg, uint16_t fg)
{
    return (uint16_t)(((bg & 0xF7DEu) >> 1) + ((fg & 0xF7DEu) >> 1));
}

static void VpBegin(int16_t x, int16_t y, int16_t w, int16_t h)
{
    s_vp_x = x;
    s_vp_y = y;
    s_vp_w = w;
    s_vp_h = h;
}

static void VpFlush(void)
{
    ILI9341_BlitRect((uint16_t)s_vp_x, (uint16_t)s_vp_y, (uint16_t)s_vp_w, (uint16_t)s_vp_h, s_tile_buf);
}

static __inline void VpPutPixel(int16_t gx, int16_t gy, uint16_t col)
{
    int16_t lx = gx - s_vp_x;
    int16_t ly = gy - s_vp_y;
    if ((lx >= 0) && (lx < s_vp_w) && (ly >= 0) && (ly < s_vp_h)) {
        s_tile_buf[(uint32_t)ly * (uint32_t)s_vp_w + (uint32_t)lx] = col;
    }
}

static __inline void VpShadowPixel(int16_t gx, int16_t gy)
{
    int16_t lx = gx - s_vp_x;
    int16_t ly = gy - s_vp_y;
    if ((lx >= 0) && (lx < s_vp_w) && (ly >= 0) && (ly < s_vp_h)) {
        uint32_t idx = (uint32_t)ly * (uint32_t)s_vp_w + (uint32_t)lx;
        s_tile_buf[idx] = DarkenShadow565(s_tile_buf[idx]);
    }
}

static void VpFillRect(int16_t gx, int16_t gy, int16_t w, int16_t h, uint16_t col)
{
    int16_t x0 = gx - s_vp_x;
    int16_t y0 = gy - s_vp_y;
    int16_t x1 = x0 + w;
    int16_t y1 = y0 + h;
    int16_t ix, iy;

    if (x0 < 0) { x0 = 0; }
    if (y0 < 0) { y0 = 0; }
    if (x1 > s_vp_w) { x1 = s_vp_w; }
    if (y1 > s_vp_h) { y1 = s_vp_h; }

    for (iy = y0; iy < y1; iy++) {
        uint16_t *dst = &s_tile_buf[(uint32_t)iy * (uint32_t)s_vp_w + (uint32_t)x0];
        for (ix = x0; ix < x1; ix++) {
            *dst++ = col;
        }
    }
}

static void VpFillDisc(int16_t cx, int16_t cy, int16_t r, uint16_t col, int16_t has_border, uint16_t border_col)
{
    int16_t dy, dx;
    int16_t r2 = r * r;
    int16_t ri2 = (r > 1) ? ((r - 1) * (r - 1) + 1) : 0;

    if ((cx + r < s_vp_x) || (cx - r >= s_vp_x + s_vp_w) ||
        (cy + r < s_vp_y) || (cy - r >= s_vp_y + s_vp_h)) {
        return;
    }

    for (dy = -r; dy <= r; dy++) {
        int16_t gy = cy + dy;
        if ((gy < s_vp_y) || (gy >= (s_vp_y + s_vp_h))) {
            continue;
        }
        for (dx = -r; dx <= r; dx++) {
            int16_t d2 = dx * dx + dy * dy;
            if (d2 <= r2) {
                VpPutPixel(cx + dx, gy, (has_border && (d2 >= ri2)) ? border_col : col);
            }
        }
    }
}

static void VpDrawRoundedRect(int16_t x, int16_t y, int16_t w, int16_t h,
                              uint16_t col, uint16_t border_col,
                              uint16_t top_hi, uint16_t bot_sh)
{
    int16_t yy, xx;
    uint16_t hi_mid = HalfBlend565(col, top_hi);

    if ((x + w <= s_vp_x) || (x >= s_vp_x + s_vp_w) ||
        (y + h <= s_vp_y) || (y >= s_vp_y + s_vp_h)) {
        return;
    }

    for (yy = 0; yy < h; yy++) {
        int16_t gy = y + yy;
        if ((gy < s_vp_y) || (gy >= s_vp_y + s_vp_h)) {
            continue;
        }
        for (xx = 0; xx < w; xx++) {
            int16_t gx = x + xx;
            uint8_t is_border;
            if ((gx < s_vp_x) || (gx >= s_vp_x + s_vp_w)) {
                continue;
            }
            if (((xx == 0) || (xx == w - 1)) && ((yy == 0) || (yy == h - 1))) {
                continue;
            }
            is_border = (uint8_t)((xx == 0) || (xx == w - 1) || (yy == 0) || (yy == h - 1) ||
                                  (((xx == 1) || (xx == w - 2)) && ((yy == 1) || (yy == h - 2))));
            if (is_border) {
                VpPutPixel(gx, gy, border_col);
            } else if ((yy == 1) && (xx > 1) && (xx < w - 2)) {
                VpPutPixel(gx, gy, top_hi);
            } else if ((yy == 2) && (xx > 1) && (xx < w - 2)) {
                VpPutPixel(gx, gy, hi_mid);
            } else if ((yy == h - 2) && (xx > 1) && (xx < w - 2)) {
                VpPutPixel(gx, gy, bot_sh);
            } else {
                VpPutPixel(gx, gy, col);
            }
        }
    }
}

static void VpBlitSpriteEx(const Sprite_t *spr, int16_t gx, int16_t gy,
                           uint8_t flip_x, uint8_t flip_y, uint8_t frost)
{
    int16_t sy, sx;
    int16_t sw, sh;
    int16_t y0, y1, x0, x1;

    if (spr == 0) {
        return;
    }
    sw = (int16_t)spr->w;
    sh = (int16_t)spr->h;

    if ((gx + sw <= s_vp_x) || (gx >= s_vp_x + s_vp_w) ||
        (gy + sh <= s_vp_y) || (gy >= s_vp_y + s_vp_h)) {
        return;
    }

    y0 = (gy < s_vp_y) ? (s_vp_y - gy) : 0;
    y1 = ((gy + sh) > (s_vp_y + s_vp_h)) ? (s_vp_y + s_vp_h - gy) : sh;
    x0 = (gx < s_vp_x) ? (s_vp_x - gx) : 0;
    x1 = ((gx + sw) > (s_vp_x + s_vp_w)) ? (s_vp_x + s_vp_w - gx) : sw;

    for (sy = y0; sy < y1; sy++) {
        int16_t src_y = flip_y ? (sh - 1 - sy) : sy;
        const uint16_t *src_row = &spr->pixels[(uint32_t)src_y * (uint32_t)sw];
        uint16_t *dst_row = &s_tile_buf[(uint32_t)(gy + sy - s_vp_y) * (uint32_t)s_vp_w + (uint32_t)(gx - s_vp_x)];
        if (!flip_x && !frost) {
            for (sx = x0; sx < x1; sx++) {
                uint16_t px = src_row[sx];
                if (px == SPR_KEY_TRANS) {
                    continue;
                }
                if (px == SPR_KEY_SHADOW) {
                    dst_row[sx] = DarkenShadow565(dst_row[sx]);
                } else {
                    dst_row[sx] = px;
                }
            }
        } else {
            for (sx = x0; sx < x1; sx++) {
                uint16_t px = src_row[flip_x ? (sw - 1 - sx) : sx];
                if (px == SPR_KEY_TRANS) {
                    continue;
                }
                if (px == SPR_KEY_SHADOW) {
                    dst_row[sx] = DarkenShadow565(dst_row[sx]);
                } else {
                    dst_row[sx] = frost ? FrostTint565(px) : px;
                }
            }
        }
    }
}

static __inline void VpBlitSprite(const Sprite_t *spr, int16_t gx, int16_t gy)
{
    VpBlitSpriteEx(spr, gx, gy, 0u, 0u, 0u);
}

static uint16_t Text5x7Width(const char *txt, uint8_t scale)
{
    uint16_t len;
    if ((txt == 0) || (txt[0] == '\0')) {
        return 0u;
    }
    len = (uint16_t)strlen(txt);
    return (uint16_t)((len * 6u - 1u) * (uint16_t)scale);
}

static void VpDrawText5x7(int16_t gx, int16_t gy, const char *txt,
                          uint16_t fg, uint8_t has_shadow, uint16_t shadow_col, uint8_t scale)
{
    int16_t cx = gx;
    const char *p = txt;

    if (p == 0) {
        return;
    }

    while (*p != '\0') {
        uint8_t ch = (uint8_t)(*p++);
        uint8_t idx = ((ch >= 32u) && (ch <= 126u)) ? (uint8_t)(ch - 32u) : 0u;
        uint8_t ci, ri, sx, sy;

        if ((cx + (int16_t)(6u * scale) > s_vp_x) && (cx < s_vp_x + s_vp_w) &&
            (gy + (int16_t)(8u * scale) > s_vp_y) && (gy < s_vp_y + s_vp_h)) {
            for (ci = 0u; ci < 5u; ci++) {
                uint8_t bits = g_font5x7[idx][ci];
                for (ri = 0u; ri < 7u; ri++) {
                    if ((bits & (1u << ri)) != 0u) {
                        int16_t px = cx + (int16_t)(ci * scale);
                        int16_t py = gy + (int16_t)(ri * scale);
                        if (has_shadow) {
                            for (sy = 0u; sy < scale; sy++) {
                                for (sx = 0u; sx < scale; sx++) {
                                    VpPutPixel(px + (int16_t)sx + 1, py + (int16_t)sy + 1, shadow_col);
                                }
                            }
                        }
                        for (sy = 0u; sy < scale; sy++) {
                            for (sx = 0u; sx < scale; sx++) {
                                VpPutPixel(px + (int16_t)sx, py + (int16_t)sy, fg);
                            }
                        }
                    }
                }
            }
        }
        cx = (int16_t)(cx + (int16_t)(6u * scale));
    }
}

/* Fast integer clockwise angle 0..255 from 12 o'clock (0=top, 64=right, 128=bottom, 192=left) */
static uint8_t ClockwiseAngle256(int16_t dx, int16_t dy)
{
    int16_t ax = (dx < 0) ? (int16_t)(-dx) : dx;
    int16_t ay = (dy < 0) ? (int16_t)(-dy) : dy;
    uint16_t a;

    if ((ax == 0) && (ay == 0)) {
        return 0u;
    }
    /* Compute angle in [0..64] from vertical axis in first quadrant */
    if (ax <= ay) {
        a = (uint16_t)((uint32_t)ax * 32u / (uint32_t)ay);
    } else {
        a = (uint16_t)(64u - ((uint32_t)ay * 32u / (uint32_t)ax));
    }

    if (dx >= 0) {
        if (dy <= 0) {
            return (uint8_t)a;                  /* Q1: top -> right (0..64) */
        }
        return (uint8_t)(128u - a);             /* Q2: right -> bottom (64..128) */
    }
    if (dy >= 0) {
        return (uint8_t)(128u + a);             /* Q3: bottom -> left (128..192) */
    }
    return (uint8_t)((256u - a) & 0xFFu);       /* Q4: left -> top (192..255) */
}

/* -------------------------------------------------------------------------
 * Title / Main Menu Screen (Carrot Fantasy Splash + dazzlingpluto + Start)
 * ------------------------------------------------------------------------- */
static void GameRender_DrawTitleScreen(void)
{
    int16_t sy, sx;
    for (sy = 0; sy < (int16_t)LCD_H; sy = (int16_t)(sy + 32)) {
        int16_t sh = (((int16_t)LCD_H - sy) > 32) ? 32 : (int16_t)((int16_t)LCD_H - sy);
        for (sx = 0; sx < (int16_t)LCD_W; sx = (int16_t)(sx + 32)) {
            int16_t sw = (((int16_t)LCD_W - sx) > 32) ? 32 : (int16_t)((int16_t)LCD_W - sx);
            int16_t ly, lx;

            VpBegin(sx, sy, sw, sh);
            for (ly = 0; ly < sh; ly++) {
                const uint8_t *src = &g_title_bg_idx[(uint32_t)(sy + ly) * LCD_W + (uint32_t)sx];
                uint16_t *dst = &s_tile_buf[(uint32_t)ly * (uint32_t)sw];
                for (lx = 0; lx < sw; lx++) {
                    dst[lx] = g_title_bg_pal[src[lx]];
                }
            }
            VpFlush();
        }
    }
}

/* -------------------------------------------------------------------------
 * Pre-Baked Indexed Sky Stage 1 Map Tile (320x216 full playfield!)
 * ------------------------------------------------------------------------- */
static void CopySkyBaseTileToBuf(uint8_t col, uint8_t row, uint16_t tile_h)
{
    uint16_t y, x;
    uint32_t src_x = (uint32_t)col * TILE_SIZE;
    uint32_t src_y = (uint32_t)row * TILE_SIZE;
    const uint16_t *pal = g_bg_sky_pal;

    for (y = 0u; y < tile_h; y++) {
        const uint8_t *src = &g_bg_sky_idx[(src_y + y) * LCD_W + src_x];
        uint16_t *dst = &s_tile_buf[(uint32_t)y * TILE_SIZE];
        for (x = 0u; x < TILE_SIZE; x += 4u) {
            dst[x]      = pal[src[x]];
            dst[x + 1u] = pal[src[x + 1u]];
            dst[x + 2u] = pal[src[x + 2u]];
            dst[x + 3u] = pal[src[x + 3u]];
        }
    }
}

static const Sprite_t *GetObstacleSprite(uint8_t type)
{
    if (type == OBS_BALLOON)  { return &g_spr_obs_balloon; }
    if (type == OBS_PLANET)   { return &g_spr_obs_planet; }
    if (type == OBS_RAINBOW)  { return &g_spr_obs_rainbow; }
    if (type == OBS_BIGCLOUD) { return &g_spr_obs_bigcloud; }
    return &g_spr_obs_smcloud;
}

static void DrawObstaclesInTile(int16_t tx0, int16_t ty0)
{
    uint8_t i;

    for (i = 0u; i < GAME_MAX_OBSTACLES; i++) {
        const Obstacle_t *o = &g_game.obstacles[i];
        const Sprite_t *spr;
        float fcx, fcy;
        int16_t cx, cy, sx, sy, sw, sh;

        if (!o->active) {
            continue;
        }
        GameCore_GetObstacleCenter(i, &fcx, &fcy);
        cx = (int16_t)fcx;
        cy = (int16_t)fcy;

        if ((cx < tx0 - 32) || (cx > tx0 + (int16_t)TILE_SIZE + 32) ||
            (cy < ty0 - 30) || (cy > ty0 + s_vp_h + 30)) {
            continue;
        }

        spr = GetObstacleSprite(o->type);
        sw = (int16_t)spr->w;
        sh = (int16_t)spr->h;
        sx = (int16_t)(cx - sw / 2);
        sy = (int16_t)(cy - sh / 2);
        VpBlitSprite(spr, sx, sy);

        if (o->hp < o->max_hp) {
            int16_t bw = (o->w_tiles >= 2u) ? 30 : 22;
            int16_t bx = (int16_t)(cx - bw / 2);
            int16_t by = (int16_t)(sy + sh - 2);
            int16_t fw = (o->max_hp > 0) ? (int16_t)((int32_t)o->hp * bw / o->max_hp) : 0;
            if ((fw < 1) && (o->hp > 0)) { fw = 1; }
            if (fw < 0) { fw = 0; }
            if (fw > bw) { fw = bw; }
            if (by > (int16_t)(MAP_Y_START + GRID_ROWS * TILE_SIZE - 5)) {
                by = (int16_t)(MAP_Y_START + GRID_ROWS * TILE_SIZE - 5);
            }
            VpFillRect(bx - 1, by - 1, bw + 2, 5, RGB565(28, 14, 22));
            VpFillRect(bx, by, bw, 3, RGB565(56, 26, 36));
            if (fw > 0) {
                VpFillRect(bx, by, fw, 3, RGB565(255, 198, 42));
                VpFillRect(bx, by, fw, 1, RGB565(255, 242, 152));
            }
        }

        if (g_game.target_obs == (int8_t)i) {
            int16_t bob = (((g_game.anim_tick / 8u) & 1u) != 0u) ? -2 : 0;
            int16_t py = (int16_t)(sy - 10 + bob);
            if (py < (int16_t)MAP_Y_START) {
                py = (int16_t)MAP_Y_START + (bob + 2);
            }
            VpBlitSprite(&g_spr_ico_target, (int16_t)(cx - (int16_t)g_spr_ico_target.w / 2), py);
        }
    }
}

static const Sprite_t *GetCarrotHpSprite(uint8_t hp)
{
    if (hp >= 10u) {
        return (((g_game.anim_tick / 14u) & 1u) != 0u) ? &g_spr_carrot_hp10_1 : &g_spr_carrot_hp10_0;
    }
    if (hp >= 8u) { return &g_spr_carrot_hp8; }
    if (hp >= 6u) { return &g_spr_carrot_hp6; }
    if (hp >= 4u) { return &g_spr_carrot_hp4; }
    if (hp >= 2u) { return &g_spr_carrot_hp2; }
    return &g_spr_carrot_hp1;
}

static void DrawBigCarrotAndHpInTile(int16_t tx0, int16_t ty0)
{
    const Sprite_t *cspr;
    int16_t shake_x = 0;
    char hp_str[4];
    int16_t tw;
    uint8_t low_hp;

    /* Fast reject if tile does not overlap Giant Carrot OR adjacent HP capsule */
    if ((tx0 + s_vp_w <= CARROT_HP_X - 2) || (tx0 >= BIG_CARROT_X + BIG_CARROT_W + 2) ||
        (ty0 + s_vp_h <= BIG_CARROT_Y - 2) || (ty0 >= BIG_CARROT_Y + BIG_CARROT_H + 2)) {
        return;
    }

    cspr = GetCarrotHpSprite(g_game.carrot_hp);
    if (g_game.hurt_flash_ticks > 0u) {
        shake_x = ((g_game.hurt_flash_ticks & 1u) != 0u) ? -2 : 2;
    }
    VpBlitSprite(cspr, (int16_t)(BIG_CARROT_X + shake_x), BIG_CARROT_Y);

    /* Authentic Pink White-Bordered HP Capsule right next to the Carrot */
    if ((tx0 + s_vp_w > CARROT_HP_X - 2) && (tx0 < CARROT_HP_X + CARROT_HP_W + 2) &&
        (ty0 + s_vp_h > CARROT_HP_Y - 2) && (ty0 < CARROT_HP_Y + CARROT_HP_H + 2)) {
        low_hp = (g_game.carrot_hp <= 3u) ? 1u : 0u;
        /* Soft drop shadow */
        VpFillRect(CARROT_HP_X + 2, CARROT_HP_Y + CARROT_HP_H, CARROT_HP_W - 4, 1, COL_TEAL_SHAD);
        /* Crisp white capsule rim + glossy pink fill */
        VpDrawRoundedRect(CARROT_HP_X, CARROT_HP_Y, CARROT_HP_W, CARROT_HP_H,
                          low_hp ? COL_SELL_MAIN : COL_PINK_MAIN,
                          WHITE,
                          low_hp ? COL_SELL_HI : COL_PINK_HI,
                          low_hp ? COL_SELL_SH : COL_PINK_SH);
        /* Inner glossy yellow heart badge */
        VpFillDisc(CARROT_HP_X + 9, CARROT_HP_Y + 8, 5, RGB565(255, 246, 178), 0, 0u);
        VpBlitSprite(&g_spr_ico_heart, CARROT_HP_X + 3, CARROT_HP_Y + 2);
        /* Crisp white HP number */
        sprintf(hp_str, "%u", (unsigned int)g_game.carrot_hp);
        tw = (int16_t)Text5x7Width(hp_str, 1u);
        VpDrawText5x7((int16_t)(CARROT_HP_X + 16 + (20 - tw) / 2),
                      CARROT_HP_Y + 5,
                      hp_str, WHITE, 1u, COL_PINK_TEXTSH, 1u);
    }
}

static void DrawSelectedRangeOverlayInTile(uint8_t col, uint8_t row)
{
    int8_t tidx;
    const Tower_t *t;
    int16_t rcx, rcy, rr;
    int32_t rr_sq, r_in_sq, r_out_sq;
    int16_t tx0, ty0, lx, ly;

    if ((g_game.sel_col < 0) || (g_game.sel_row < 0)) {
        return;
    }
    tidx = g_game.tower_at[g_game.sel_row][g_game.sel_col];
    if (tidx < 0) {
        return;
    }
    t = &g_game.towers[tidx];
    if (!t->active) {
        return;
    }

    rcx = (int16_t)((uint16_t)g_game.sel_col * TILE_SIZE + (TILE_SIZE / 2u));
    rcy = (int16_t)((uint16_t)MAP_Y_START + (uint16_t)g_game.sel_row * TILE_SIZE + (TILE_SIZE / 2u));
    rr  = (int16_t)GameCore_GetTowerRange((TowerType_t)t->type, t->level);

    tx0 = (int16_t)((uint16_t)col * TILE_SIZE);
    ty0 = (int16_t)((uint16_t)MAP_Y_START + (uint16_t)row * TILE_SIZE);

    if ((tx0 + s_vp_w < rcx - rr - 2) || (tx0 > rcx + rr + 2) ||
        (ty0 + s_vp_h < rcy - rr - 2) || (ty0 > rcy + rr + 2)) {
        return;
    }

    rr_sq    = (int32_t)rr * (int32_t)rr;
    r_in_sq  = (int32_t)(rr - 1) * (int32_t)(rr - 1);
    r_out_sq = (int32_t)(rr + 1) * (int32_t)(rr + 1);

    for (ly = 0; ly < s_vp_h; ly++) {
        int32_t dy = (int32_t)(ty0 + ly - rcy);
        int32_t dy2 = dy * dy;
        uint16_t *row_ptr = &s_tile_buf[(uint32_t)ly * (uint32_t)s_vp_w];
        if (dy2 > r_out_sq) {
            continue;
        }
        for (lx = 0; lx < s_vp_w; lx++) {
            int32_t dx = (int32_t)(tx0 + lx - rcx);
            int32_t d2 = dx * dx + dy2;
            if ((d2 >= r_in_sq) && (d2 <= r_out_sq)) {
                row_ptr[lx] = WHITE;
            } else if (d2 < rr_sq) {
                row_ptr[lx] = LightenRange565(row_ptr[lx]);
            }
        }
    }
}

static void DrawTowerInTile(const Tower_t *t, int16_t tx0, int16_t ty0)
{
    const Sprite_t *spr = 0;
    uint8_t flip_x = 0u;
    uint8_t flip_y = 0u;
    int16_t recoil_x = 0;
    int16_t recoil_y = 0;

    if ((t == 0) || !t->active) {
        return;
    }

    if (t->type == TOWER_BOTTLE) {
        flip_x = (t->aim_dx < 0) ? 1u : 0u;
        flip_y = (t->aim_dy > 0) ? 1u : 0u;
        if (t->cooldown >= ((t->level >= 2u) ? 7u : 10u)) {
            recoil_x = flip_x ? 1 : -1;
            recoil_y = flip_y ? -1 : 1;
        }
        spr = (t->level >= 2u) ? &g_spr_bottle_lv2 : &g_spr_bottle_lv1;
    } else if (t->type == TOWER_ICE) {
        spr = (t->level >= 2u) ? &g_spr_ice_lv2 : &g_spr_ice_lv1;
    } else if (t->type == TOWER_CANNON) {
        flip_x = (t->aim_dx > 0) ? 1u : 0u;
        flip_y = (t->aim_dy > 0) ? 1u : 0u;
        if (t->cooldown >= ((t->level >= 2u) ? 28u : 36u)) {
            recoil_x = flip_x ? -1 : 1;
            recoil_y = flip_y ? -1 : 1;
        }
        spr = (t->level >= 2u) ? &g_spr_cannon_lv2 : &g_spr_cannon_lv1;
    }

    if (spr != 0) {
        VpBlitSpriteEx(spr, tx0 + recoil_x, ty0 + recoil_y, flip_x, flip_y, 0u);
    }

    if (t->level >= 2u) {
        VpBlitSprite(&g_spr_ico_star9, tx0 + 22, ty0 + 1);
    }
}

static void DrawMonstersInTile(int16_t tx0, int16_t ty0)
{
    uint8_t i;

    for (i = 0u; i < GAME_MAX_MONSTERS; i++) {
        const Monster_t *m = &g_game.monsters[i];
        const Sprite_t *spr;
        int16_t mx, my, sw, sh;
        int16_t bw, bx, by, fw;
        uint8_t phase;
        uint16_t hp_col, hp_hi;

        if (!m->active) {
            continue;
        }
        mx = (int16_t)m->x;
        my = (int16_t)m->y;
        if ((mx < tx0 - 28) || (mx > tx0 + s_vp_w + 28) ||
            (my < ty0 - 28) || (my > ty0 + s_vp_h + 28)) {
            continue;
        }

        phase = (uint8_t)(((g_game.anim_tick / 5u) + m->id) & 1u);
        if (m->type == MON_BOSS) {
            spr = phase ? &g_spr_mon_boss1 : &g_spr_mon_boss0;
        } else if (m->type == MON_FAST) {
            spr = phase ? &g_spr_mon_fast1 : &g_spr_mon_fast0;
        } else {
            if ((m->id & 1u) != 0u) {
                spr = phase ? &g_spr_mon_hand1 : &g_spr_mon_hand0;
            } else {
                spr = phase ? &g_spr_mon_norm1 : &g_spr_mon_norm0;
            }
        }

        sw = (int16_t)spr->w;
        sh = (int16_t)spr->h;

        /* Fast shift-blended icy frost puddle beneath slowed monsters */
        if (m->slow_ticks > 0u) {
            int16_t rx = (m->type == MON_BOSS) ? 14 : 9;
            int16_t ry = (m->type == MON_BOSS) ? 4 : 3;
            int16_t dy, dx;
            int16_t fy = my + sh / 2 - 2;
            int32_t rx2 = (int32_t)rx * rx;
            int32_t ry2 = (int32_t)ry * ry;
            int32_t lim = rx2 * ry2;
            uint16_t frost_c = RGB565(64, 196, 255);
            for (dy = -ry; dy <= ry; dy++) {
                int16_t gy = fy + dy;
                int16_t ly = gy - s_vp_y;
                if ((ly < 0) || (ly >= s_vp_h)) {
                    continue;
                }
                for (dx = -rx; dx <= rx; dx++) {
                    int16_t lx = mx + dx - s_vp_x;
                    if ((lx >= 0) && (lx < s_vp_w) &&
                        (((int32_t)dx * dx * ry2 + (int32_t)dy * dy * rx2) <= lim)) {
                        uint32_t idx = (uint32_t)ly * (uint32_t)s_vp_w + (uint32_t)lx;
                        s_tile_buf[idx] = HalfBlend565(s_tile_buf[idx], frost_c);
                    }
                }
            }
        }

        VpBlitSpriteEx(spr, mx - sw / 2, my - sh / 2, m->face_left, 0u, (m->slow_ticks > 0u) ? 1u : 0u);

        bw = (m->type == MON_BOSS) ? 30 : 16;
        bx = mx - bw / 2;
        by = my - sh / 2 - 4;
        if (by < (int16_t)MAP_Y_START + 1) {
            by = (int16_t)MAP_Y_START + 1;
        }
        fw = (m->max_hp > 0) ? (int16_t)((int32_t)m->hp * bw / m->max_hp) : 0;
        if ((fw < 1) && (m->hp > 0)) { fw = 1; }
        if (fw < 0) { fw = 0; }
        if (fw > bw) { fw = bw; }

        VpFillRect(bx - 1, by - 1, bw + 2, 5, RGB565(28, 14, 22));
        VpFillRect(bx, by, bw, 3, RGB565(56, 26, 36));
        if (fw > 0) {
            if (fw * 2 > bw) {
                hp_col = RGB565(96, 236, 74);
                hp_hi  = RGB565(198, 255, 176);
            } else if (fw * 4 > bw) {
                hp_col = RGB565(255, 206, 46);
                hp_hi  = RGB565(255, 242, 152);
            } else {
                hp_col = RGB565(245, 76, 66);
                hp_hi  = RGB565(255, 162, 152);
            }
            VpFillRect(bx, by, fw, 3, hp_col);
            VpFillRect(bx, by, fw, 1, hp_hi);
        }
    }
}

static void DrawBulletsAndEffectsInTile(int16_t tx0, int16_t ty0)
{
    uint8_t i;

    for (i = 0u; i < GAME_MAX_BULLETS; i++) {
        const Bullet_t *b = &g_game.bullets[i];
        int16_t bx, by;

        if (!b->active) {
            continue;
        }
        bx = (int16_t)b->x;
        by = (int16_t)b->y;
        if ((bx < tx0 - 6) || (bx > tx0 + s_vp_w + 6) ||
            (by < ty0 - 6) || (by > ty0 + s_vp_h + 6)) {
            continue;
        }

        if (b->tower_type == TOWER_ICE) {
            VpFillDisc(bx, by, 4, RGB565(64, 176, 255), 0, 0u);
            VpFillDisc(bx, by, 2, RGB565(210, 248, 255), 0, 0u);
            VpPutPixel(bx, by - 4, WHITE);
            VpPutPixel(bx, by + 4, WHITE);
            VpPutPixel(bx - 4, by, WHITE);
            VpPutPixel(bx + 4, by, WHITE);
            VpPutPixel(bx, by, WHITE);
        } else if (b->tower_type == TOWER_CANNON) {
            VpFillDisc(bx, by, 4, RGB565(235, 68, 42), 1, RGB565(136, 22, 14));
            VpFillDisc(bx, by, 2, RGB565(255, 212, 68), 0, 0u);
            VpPutPixel(bx, by, WHITE);
        } else {
            VpFillDisc(bx, by, 4, RGB565(42, 178, 36), 0, 0u);
            VpFillDisc(bx, by, 3, RGB565(152, 250, 58), 0, 0u);
            VpPutPixel(bx - 1, by - 1, WHITE);
            VpPutPixel(bx, by - 1, WHITE);
        }
    }

    for (i = 0u; i < GAME_MAX_EFFECTS; i++) {
        const Effect_t *ef = &g_game.effects[i];
        int16_t ex, ey, r, dy, dx;
        int32_t r_hi, r_lo, r_in;

        if (!ef->active) {
            continue;
        }
        ex = ef->x;
        ey = ef->y;
        if ((ex < tx0 - 38) || (ex > tx0 + s_vp_w + 38) ||
            (ey < ty0 - 38) || (ey > ty0 + s_vp_h + 38)) {
            continue;
        }
        r = (int16_t)((uint16_t)ef->max_r * (7u - ef->ticks_left) / 6u);
        if (r < 3) { r = 3; }

        r_hi = (int32_t)(r + 1) * (int32_t)(r + 1);
        r_lo = (int32_t)(r - 2) * (int32_t)(r - 2);
        r_in = (int32_t)(r / 2) * (int32_t)(r / 2);

        for (dy = -r - 1; dy <= r + 1; dy++) {
            int16_t gy = ey + dy;
            if ((gy < s_vp_y) || (gy >= s_vp_y + s_vp_h)) {
                continue;
            }
            for (dx = -r - 1; dx <= r + 1; dx++) {
                int16_t gx = ex + dx;
                int32_t d2;
                if ((gx < s_vp_x) || (gx >= s_vp_x + s_vp_w)) {
                    continue;
                }
                d2 = (int32_t)dx * dx + (int32_t)dy * dy;
                if ((d2 <= r_hi) && (d2 >= r_lo)) {
                    VpPutPixel(gx, gy, HalfBlend565(s_tile_buf[(uint32_t)(gy - s_vp_y) * (uint32_t)s_vp_w + (uint32_t)(gx - s_vp_x)], ef->color));
                } else if ((d2 < r_in) && (ef->ticks_left >= 4u)) {
                    VpPutPixel(gx, gy, HalfBlend565(s_tile_buf[(uint32_t)(gy - s_vp_y) * (uint32_t)s_vp_w + (uint32_t)(gx - s_vp_x)], WHITE));
                }
            }
        }
    }
}

/* -------------------------------------------------------------------------
 * Floating Near-Tile Build & Upgrade/Sell Context Popup (No Bottom Bar!)
 * ------------------------------------------------------------------------- */
static void DrawPopupBuildCard(const UiRect_t *r, uint8_t affordable,
                               const Sprite_t *icon, const char *cost_str)
{
    uint16_t m_c = affordable ? COL_TEAL_BTN    : COL_LCK_MAIN;
    uint16_t b_c = affordable ? WHITE           : RGB565(184, 194, 200);
    uint16_t h_c = affordable ? COL_TEAL_BTN_HI : COL_LCK_HI;
    uint16_t s_c = affordable ? COL_TEAL_BTN_SH : COL_LCK_SH;
    int16_t tw = (int16_t)Text5x7Width(cost_str, 1u);

    VpDrawRoundedRect(r->x, r->y, r->w, r->h, m_c, b_c, h_c, s_c);
    VpBlitSprite(icon, (int16_t)(r->x + (r->w - (int16_t)icon->w) / 2), r->y + 3);
    /* Bottom gold price strip */
    VpDrawRoundedRect(r->x + 2, r->y + r->h - 12, r->w - 4, 10,
                      affordable ? COL_SPD_2X : COL_LCK_SH,
                      affordable ? COL_SPD_2X_BD : COL_LCK_BD,
                      affordable ? COL_SPD_2X_HI : COL_LCK_MAIN,
                      affordable ? COL_SPD_2X_BD : COL_LCK_BD);
    VpDrawText5x7((int16_t)(r->x + (r->w - tw) / 2), r->y + r->h - 10, cost_str,
                  affordable ? COL_BROWN_TXT : RGB565(212, 218, 224),
                  0u, 0u, 1u);
}

static void DrawPopupActionBadge(const UiRect_t *r, uint16_t main_c, uint16_t hi_c, uint16_t sh_c,
                                 const Sprite_t *icon, const char *label, uint8_t gold_pill)
{
    int16_t cx = (int16_t)(r->x + r->w / 2);
    int16_t cy = (int16_t)(r->y + 14);
    int16_t tw = (int16_t)Text5x7Width(label, 1u);

    /* Glossy circular badge with crisp white ring (authentic Image 2 style) */
    VpFillDisc(cx, cy + 1, 14, COL_TEAL_SHAD, 0, 0u);
    VpFillDisc(cx, cy, 14, WHITE, 0, 0u);
    VpFillDisc(cx, cy, 12, main_c, 0, 0u);
    VpFillDisc(cx, cy - 3, 8, hi_c, 0, 0u);
    VpFillDisc(cx, cy + 1, 9, main_c, 0, 0u);
    if (icon != 0) {
        VpBlitSprite(icon, (int16_t)(cx - (int16_t)icon->w / 2), (int16_t)(cy - (int16_t)icon->h / 2));
    }

    /* Price / MAX pill anchored cleanly at bottom of badge */
    VpDrawRoundedRect(r->x + 1, r->y + r->h - 12, r->w - 2, 11,
                      gold_pill ? COL_SPD_2X : COL_LCK_SH,
                      gold_pill ? COL_SPD_2X_BD : COL_LCK_BD,
                      gold_pill ? COL_SPD_2X_HI : COL_LCK_HI,
                      gold_pill ? sh_c : COL_LCK_BD);
    VpDrawText5x7((int16_t)(r->x + (r->w - tw) / 2), r->y + r->h - 10, label,
                  gold_pill ? COL_BROWN_TXT : WHITE, 0u, 0u, 1u);
}

static void DrawFloatingPopupInTile(int16_t tx0, int16_t ty0)
{
    PopupLayout_t pop;

    if ((g_game.sel_col < 0) || (g_game.sel_row < 0)) {
        return;
    }

    GameCore_GetPopupLayout(&pop);
    if (!pop.active) {
        return;
    }

    if ((tx0 + s_vp_w <= pop.bounds.x) || (tx0 >= pop.bounds.x + pop.bounds.w) ||
        (ty0 + s_vp_h <= pop.bounds.y) || (ty0 >= pop.bounds.y + pop.bounds.h)) {
        return;
    }

    if (!pop.is_tower) {
        uint16_t c1 = GameCore_GetBuildCost(TOWER_BOTTLE);
        uint16_t c2 = GameCore_GetBuildCost(TOWER_ICE);
        uint16_t c3 = GameCore_GetBuildCost(TOWER_CANNON);
        int16_t tcx = (int16_t)((uint16_t)pop.col * TILE_SIZE + (TILE_SIZE / 2u));
        int16_t k;

        /* Soft shadow behind tray */
        VpFillRect(pop.panel.x + 2, pop.panel.y + pop.panel.h, pop.panel.w - 4, 2, COL_TEAL_SHAD);
        VpDrawRoundedRect(pop.panel.x, pop.panel.y, pop.panel.w, pop.panel.h,
                          COL_TEAL_DARK, WHITE, COL_TEAL_HI, COL_TEAL_BD);

        /* Small pointer notch pointing toward selected tile */
        if (pop.row >= 2) {
            int16_t ny = (int16_t)(pop.panel.y + pop.panel.h);
            for (k = 0; k < 4; k++) {
                VpFillRect(tcx - (3 - k), ny + k, (int16_t)((3 - k) * 2 + 1), 1, (k == 3) ? WHITE : COL_TEAL_DARK);
            }
        } else {
            int16_t ny = (int16_t)(pop.panel.y - 1);
            for (k = 0; k < 4; k++) {
                VpFillRect(tcx - (3 - k), ny - k, (int16_t)((3 - k) * 2 + 1), 1, (k == 3) ? WHITE : COL_TEAL_DARK);
            }
        }

        DrawPopupBuildCard(&pop.btn[0], (g_game.gold >= c1) ? 1u : 0u, &g_spr_ico_bottle, "50");
        DrawPopupBuildCard(&pop.btn[1], (g_game.gold >= c2) ? 1u : 0u, &g_spr_ico_ice,    "70");
        DrawPopupBuildCard(&pop.btn[2], (g_game.gold >= c3) ? 1u : 0u, &g_spr_ico_cannon, "100");
    } else {
        int8_t tidx = g_game.tower_at[pop.row][pop.col];
        if (tidx >= 0) {
            const Tower_t *t = &g_game.towers[tidx];
            uint16_t up_cost = GameCore_GetUpgradeCost((TowerType_t)t->type);
            uint16_t refund = GameCore_GetSellRefund(t);
            char lbl_up[8];
            char lbl_sell[8];

            if (t->level >= 2u) {
                DrawPopupActionBadge(&pop.btn[0], COL_LCK_MAIN, COL_LCK_HI, COL_LCK_SH, 0, "MAX", 0u);
                VpDrawText5x7((int16_t)(pop.btn[0].x + 10), (int16_t)(pop.btn[0].y + 11), "LV2", WHITE, 1u, COL_LCK_BD, 1u);
            } else {
                uint8_t can_up = (g_game.gold >= up_cost) ? 1u : 0u;
                sprintf(lbl_up, "%u", (unsigned int)up_cost);
                DrawPopupActionBadge(&pop.btn[0],
                                     can_up ? COL_UP_MAIN : COL_LCK_MAIN,
                                     can_up ? COL_UP_HI   : COL_LCK_HI,
                                     can_up ? COL_UP_SH   : COL_LCK_SH,
                                     &g_spr_ico_up, lbl_up, can_up);
            }

            sprintf(lbl_sell, "+%u", (unsigned int)refund);
            DrawPopupActionBadge(&pop.btn[1], COL_SELL_MAIN, COL_SELL_HI, COL_SELL_SH,
                                 &g_spr_ico_sell, lbl_sell, 1u);
        }
    }
}

/* -------------------------------------------------------------------------
 * Interactive Beginner Tutorial Overlay (Images 1 & 2: HOW TO PLAY? + SKIP)
 * ------------------------------------------------------------------------- */
static void DrawDiagonalBlueArrow(int16_t tip_x, int16_t tip_y)
{
    int16_t k;
    /* Arrow pointing down-left onto (tip_x, tip_y) */
    for (k = 0; k < 12; k++) {
        int16_t ax = (int16_t)(tip_x + k);
        int16_t ay = (int16_t)(tip_y - k);
        VpFillRect(ax - 1, ay - 2, 5, 5, COL_UP_BD);
        VpFillRect(ax, ay - 1, 3, 3, COL_UP_MAIN);
        VpPutPixel(ax + 1, ay - 1, COL_UP_HI);
    }
    /* Arrowhead triangle at tip */
    for (k = 0; k < 8; k++) {
        VpFillRect(tip_x, (int16_t)(tip_y - k), (int16_t)(8 - k), 1, COL_UP_BD);
        if ((k > 0) && (k < 7)) {
            VpFillRect(tip_x + 1, (int16_t)(tip_y - k), (int16_t)(6 - k), 1, COL_UP_MAIN);
        }
    }
}

static void DrawTutorialInTile(int16_t tx0, int16_t ty0)
{
    int16_t bob = (int16_t)((((g_game.anim_tick / 6u) & 1u) != 0u) ? -3 : 0);
    int16_t spot_cx = (int16_t)((uint16_t)TUT_SPOT_COL * TILE_SIZE + (TILE_SIZE / 2u));
    int16_t spot_cy = (int16_t)((uint16_t)MAP_Y_START + (uint16_t)TUT_SPOT_ROW * TILE_SIZE + (TILE_SIZE / 2u));

    if (g_game.tut_step == TUT_NONE) {
        return;
    }

    /* 1. Left-side animated target highlight + blue arrow + tapping glove */
    if ((tx0 < 164) && (ty0 + s_vp_h > 64) && (ty0 < 204)) {
        if (g_game.tut_step == TUT_TAP_SPOT) {
            /* Pulsing glow circle on (2,3) */
            int16_t pr = (int16_t)(16 + ((((g_game.anim_tick / 6u) & 1u) != 0u) ? 2 : 0));
            int16_t dy, dx;
            int32_t r_out = (int32_t)pr * pr;
            int32_t r_in = (int32_t)(pr - 2) * (int32_t)(pr - 2);
            for (dy = -pr; dy <= pr; dy++) {
                int16_t gy = spot_cy + dy;
                if ((gy < s_vp_y) || (gy >= s_vp_y + s_vp_h)) { continue; }
                for (dx = -pr; dx <= pr; dx++) {
                    int16_t gx = spot_cx + dx;
                    int32_t d2;
                    if ((gx < s_vp_x) || (gx >= s_vp_x + s_vp_w)) { continue; }
                    d2 = (int32_t)dx * dx + (int32_t)dy * dy;
                    if ((d2 <= r_out) && (d2 >= r_in)) {
                        VpPutPixel(gx, gy, WHITE);
                    } else if (d2 < r_in) {
                        uint32_t idx = (uint32_t)(gy - s_vp_y) * (uint32_t)s_vp_w + (uint32_t)(gx - s_vp_x);
                        s_tile_buf[idx] = LightenRange565(s_tile_buf[idx]);
                    }
                }
            }
            VpBlitSprite(&g_spr_build_slot, (int16_t)(spot_cx - 16), (int16_t)(spot_cy - 16));
            DrawDiagonalBlueArrow((int16_t)(spot_cx + 12 + bob), (int16_t)(spot_cy - 12 - bob));
            VpBlitSprite(&g_spr_ico_hand, (int16_t)(spot_cx + 4 - bob), (int16_t)(spot_cy + 10 - bob));
        } else if (g_game.tut_step == TUT_PICK_TOWER) {
            PopupLayout_t pop;
            GameCore_GetPopupLayout(&pop);
            if (pop.active) {
                VpBlitSprite(&g_spr_ico_hand, (int16_t)(pop.btn[0].x + 18 - bob), (int16_t)(pop.btn[0].y + 24 - bob));
            }
        } else if (g_game.tut_step == TUT_TAP_TOWER) {
            DrawDiagonalBlueArrow((int16_t)(spot_cx + 12 + bob), (int16_t)(spot_cy - 12 - bob));
            VpBlitSprite(&g_spr_ico_hand, (int16_t)(spot_cx + 4 - bob), (int16_t)(spot_cy + 10 - bob));
        } else if (g_game.tut_step == TUT_UPGRADE) {
            PopupLayout_t pop;
            GameCore_GetPopupLayout(&pop);
            if (pop.active) {
                DrawDiagonalBlueArrow((int16_t)(pop.btn[0].x + pop.btn[0].w + 2 + bob),
                                      (int16_t)(pop.btn[0].y + 10 - bob));
                VpBlitSprite(&g_spr_ico_hand,
                             (int16_t)(pop.btn[0].x + 22 - bob),
                             (int16_t)(pop.btn[0].y + 20 - bob));
            }
        }
    }

    /* 2. Right-side hanging wooden-header HOW TO PLAY? Card + Pink SKIP Ribbon */
    if ((tx0 + s_vp_w <= TUT_CARD_X - 4) || (tx0 >= TUT_CARD_X + TUT_CARD_W + 4) ||
        (ty0 >= TUT_SKIP_Y + TUT_SKIP_H + 4)) {
        return;
    }

    /* Braided hanging rope from top HUD down to card eyelet */
    {
        int16_t rx = (int16_t)(TUT_CARD_X + TUT_CARD_W / 2 - 2);
        int16_t ry;
        for (ry = (int16_t)MAP_Y_START; ry < TUT_CARD_Y + 12; ry++) {
            uint16_t rc = ((ry & 2) != 0) ? RGB565(222, 162, 82) : RGB565(178, 118, 48);
            VpPutPixel(rx,     ry, COL_WOOD_BD);
            VpPutPixel(rx + 1, ry, rc);
            VpPutPixel(rx + 2, ry, RGB565(246, 200, 122));
            VpPutPixel(rx + 3, ry, COL_WOOD_BD);
        }
    }

    /* Pink SKIP Ribbon Bookmark hanging below bottom-right of card */
    if ((tx0 + s_vp_w > TUT_SKIP_X - 2) && (tx0 < TUT_SKIP_X + TUT_SKIP_W + 2) &&
        (ty0 + s_vp_h > TUT_SKIP_Y - 2) && (ty0 < TUT_SKIP_Y + TUT_SKIP_H + 2)) {
        int16_t yy, xx;
        int16_t half_w = (int16_t)(TUT_SKIP_W / 2);
        for (yy = 0; yy < TUT_SKIP_H; yy++) {
            int16_t gy = (int16_t)(TUT_SKIP_Y + yy);
            if ((gy < s_vp_y) || (gy >= s_vp_y + s_vp_h)) { continue; }
            for (xx = 0; xx < TUT_SKIP_W; xx++) {
                int16_t gx = (int16_t)(TUT_SKIP_X + xx);
                int16_t dist_mid = (xx < half_w) ? (int16_t)(half_w - xx) : (int16_t)(xx - half_w);
                int16_t notch_y = (int16_t)(TUT_SKIP_H - 7 + (dist_mid * 7) / half_w);
                if ((gx < s_vp_x) || (gx >= s_vp_x + s_vp_w)) { continue; }
                if (yy > notch_y) { continue; }
                if ((xx == 0) || (xx == TUT_SKIP_W - 1) || (yy == notch_y)) {
                    VpPutPixel(gx, gy, COL_PINK_TEXTSH);
                } else if (((xx == 3) || (xx == TUT_SKIP_W - 4)) && ((yy & 3) < 2)) {
                    VpPutPixel(gx, gy, COL_PINK_TEXTSH);
                } else if (yy < 2) {
                    VpPutPixel(gx, gy, COL_PINK_SH);
                } else {
                    VpPutPixel(gx, gy, COL_PINK_MAIN);
                }
            }
        }
        VpDrawText5x7(TUT_SKIP_X + 12, TUT_SKIP_Y + 6, "SKIP", WHITE, 1u, COL_PINK_TEXTSH, 1u);
    }

    /* Card soft drop shadow */
    VpFillRect(TUT_CARD_X + 3, TUT_CARD_Y + TUT_CARD_H, TUT_CARD_W - 4, 3, COL_TEAL_SHAD);
    VpFillRect(TUT_CARD_X + TUT_CARD_W, TUT_CARD_Y + 4, 2, TUT_CARD_H - 4, COL_TEAL_SHAD);

    /* Main cream card body */
    VpDrawRoundedRect(TUT_CARD_X, TUT_CARD_Y, TUT_CARD_W, TUT_CARD_H,
                      COL_CREAM_BG, COL_WOOD_BD, WHITE, COL_CREAM_SH);

    /* Warm wooden header strip */
    VpDrawRoundedRect(TUT_CARD_X + 1, TUT_CARD_Y + 1, TUT_CARD_W - 2, 22,
                      COL_WOOD_BG, COL_WOOD_BD, COL_WOOD_HI, COL_WOOD_SH);
    /* Scalloped divider & wood screws + rope eyelet */
    VpFillRect(TUT_CARD_X + 3, TUT_CARD_Y + 23, TUT_CARD_W - 6, 2, COL_WOOD_SH);
    VpFillDisc(TUT_CARD_X + 11, TUT_CARD_Y + 12, 3, COL_WOOD_SH, 1, COL_WOOD_BD);
    VpFillDisc(TUT_CARD_X + TUT_CARD_W - 12, TUT_CARD_Y + 12, 3, COL_WOOD_SH, 1, COL_WOOD_BD);
    VpFillDisc(TUT_CARD_X + TUT_CARD_W / 2, TUT_CARD_Y + 12, 3, COL_TEAL_DARK, 1, COL_WOOD_BD);
    /* Title text split neatly around the rope eyelet: "HOW TO"  O  "PLAY?" */
    VpDrawText5x7(TUT_CARD_X + 20, TUT_CARD_Y + 9, "HOW TO", COL_BROWN_TXT, 1u, COL_WOOD_HI, 1u);
    VpDrawText5x7(TUT_CARD_X + 86, TUT_CARD_Y + 9, "PLAY?",  COL_BROWN_TXT, 1u, COL_WOOD_HI, 1u);

    /* Subtle dashed inner stitch border */
    {
        int16_t x0 = (int16_t)(TUT_CARD_X + 5);
        int16_t x1 = (int16_t)(TUT_CARD_X + TUT_CARD_W - 6);
        int16_t y0 = (int16_t)(TUT_CARD_Y + 28);
        int16_t y1 = (int16_t)(TUT_CARD_Y + TUT_CARD_H - 6);
        int16_t p;
        for (p = x0; p <= x1; p++) {
            if ((p & 3) < 2) {
                VpPutPixel(p, y0, COL_CREAM_SH);
                VpPutPixel(p, y1, COL_CREAM_SH);
            }
        }
        for (p = y0; p <= y1; p++) {
            if ((p & 3) < 2) {
                VpPutPixel(x0, p, COL_CREAM_SH);
                VpPutPixel(x1, p, COL_CREAM_SH);
            }
        }
    }

    /* Center illustration & step-specific instructions */
    {
        int16_t icx = (int16_t)(TUT_CARD_X + TUT_CARD_W / 2);
        int16_t icy = (int16_t)(TUT_CARD_Y + 68);
        const char *l1;
        const char *l2;
        int16_t w1, w2;

        VpFillDisc(icx, icy, 26, RGB565(242, 232, 206), 1, COL_CREAM_SH);
        VpFillDisc(icx, icy, 19, WHITE, 1, COL_WOOD_SH);

        if ((g_game.tut_step == TUT_TAP_SPOT) || (g_game.tut_step == TUT_PICK_TOWER)) {
            VpBlitSprite(&g_spr_bottle_lv1, (int16_t)(icx - 16), (int16_t)(icy - 16));
            if (g_game.tut_step == TUT_TAP_SPOT) {
                l1 = "Tap the spot";
                l2 = "to build a tower!";
            } else {
                l1 = "Pick a tower";
                l2 = "to place it here!";
            }
        } else {
            /* Upgrade illustration: bright upward arrow + hand */
            VpFillDisc(icx, icy, 15, COL_UP_MAIN, 1, COL_UP_BD);
            VpBlitSprite(&g_spr_ico_up, (int16_t)(icx - 8), (int16_t)(icy - 8));
            VpBlitSprite(&g_spr_ico_hand, (int16_t)(icx + 4), (int16_t)(icy + 4));
            if (g_game.tut_step == TUT_TAP_TOWER) {
                l1 = "Tap it again";
                l2 = "to upgrade tower!";
            } else {
                l1 = "Tap UPGRADE";
                l2 = "to power it up!";
            }
        }

        w1 = (int16_t)Text5x7Width(l1, 1u);
        w2 = (int16_t)Text5x7Width(l2, 1u);
        VpDrawText5x7((int16_t)(icx - w1 / 2), TUT_CARD_Y + 104, l1, COL_BROWN_TXT, 0u, 0u, 1u);
        VpDrawText5x7((int16_t)(icx - w2 / 2), TUT_CARD_Y + 118, l2, RGB565(178, 98, 34), 0u, 0u, 1u);
    }
}

/* -------------------------------------------------------------------------
 * Pre-Game 3-2-1-GO! Glossy Blue Countdown Medallion (Image 3 style!)
 * ------------------------------------------------------------------------- */
static void DrawCountdownInTile(int16_t tx0, int16_t ty0)
{
    int16_t r_outer = CD_RADIUS;
    int16_t dy, dx;
    uint8_t ticks = g_game.countdown_ticks;
    uint16_t sweep_ang;
    const char *txt;
    uint8_t scale;
    int16_t tw, th;

    if ((ticks == 0u) || (g_game.tut_step != TUT_NONE)) {
        return;
    }

    if ((tx0 + s_vp_w <= CD_CENTER_X - r_outer - 3) || (tx0 >= CD_CENTER_X + r_outer + 3) ||
        (ty0 + s_vp_h <= CD_CENTER_Y - r_outer - 3) || (ty0 >= CD_CENTER_Y + r_outer + 3)) {
        return;
    }

    if (ticks > 70u) {
        txt = "3";
        scale = 4u;
        sweep_ang = (uint16_t)(((uint32_t)(ticks - 70u) * 255u) / 30u);
    } else if (ticks > 40u) {
        txt = "2";
        scale = 4u;
        sweep_ang = (uint16_t)(((uint32_t)(ticks - 40u) * 255u) / 30u);
    } else if (ticks > 10u) {
        txt = "1";
        scale = 4u;
        sweep_ang = (uint16_t)(((uint32_t)(ticks - 10u) * 255u) / 30u);
    } else {
        txt = "GO!";
        scale = 2u;
        sweep_ang = 255u;
    }

    for (dy = (int16_t)(-r_outer - 2); dy <= (int16_t)(r_outer + 2); dy++) {
        int16_t gy = (int16_t)(CD_CENTER_Y + dy);
        if ((gy < s_vp_y) || (gy >= s_vp_y + s_vp_h)) {
            continue;
        }
        for (dx = (int16_t)(-r_outer - 2); dx <= (int16_t)(r_outer + 2); dx++) {
            int16_t gx = (int16_t)(CD_CENTER_X + dx);
            int32_t d2;
            if ((gx < s_vp_x) || (gx >= s_vp_x + s_vp_w)) {
                continue;
            }
            d2 = (int32_t)dx * dx + (int32_t)dy * dy;
            if (d2 > (int32_t)(r_outer + 2) * (r_outer + 2)) {
                continue;
            }
            if (d2 > (int32_t)r_outer * r_outer) {
                VpShadowPixel(gx, gy);
            } else if (d2 > (int32_t)(r_outer - 3) * (r_outer - 3)) {
                /* Deep navy metallic outer bevel */
                VpPutPixel(gx, gy, (dy < 0) ? RGB565(34, 152, 208) : COL_TEAL_BD);
            } else if (d2 > (int32_t)(r_outer - 8) * (r_outer - 8)) {
                /* Sweeping glowing golden progress ring */
                uint8_t ang = ClockwiseAngle256(dx, dy);
                if (ang <= sweep_ang) {
                    if ((sweep_ang - ang) < 12u) {
                        VpPutPixel(gx, gy, WHITE);
                    } else if (d2 > (int32_t)(r_outer - 5) * (r_outer - 5)) {
                        VpPutPixel(gx, gy, RGB565(255, 232, 96));
                    } else {
                        VpPutPixel(gx, gy, RGB565(255, 168, 22));
                    }
                } else {
                    VpPutPixel(gx, gy, COL_TEAL_DARK);
                }
            } else if (d2 > (int32_t)(r_outer - 10) * (r_outer - 10)) {
                VpPutPixel(gx, gy, COL_UP_HI);
            } else {
                /* Glossy sky-blue center medallion with dashed inner ring */
                uint16_t disc_c = (dy < -4) ? RGB565(52, 186, 240)
                                            : ((dy < 8) ? RGB565(26, 154, 218) : RGB565(14, 118, 178));
                if ((d2 >= (int32_t)(r_outer - 13) * (r_outer - 13)) &&
                    (d2 <= (int32_t)(r_outer - 12) * (r_outer - 12)) &&
                    (((dx + dy) & 4) != 0)) {
                    disc_c = RGB565(132, 226, 255);
                }
                VpPutPixel(gx, gy, disc_c);
            }
        }
    }

    tw = (int16_t)Text5x7Width(txt, scale);
    th = (int16_t)(7u * scale);
    VpDrawText5x7((int16_t)(CD_CENTER_X - tw / 2 + 1),
                  (int16_t)(CD_CENTER_Y - th / 2 + 1),
                  txt, COL_TEAL_BD, 0u, 0u, scale);
    VpDrawText5x7((int16_t)(CD_CENTER_X - tw / 2),
                  (int16_t)(CD_CENTER_Y - th / 2),
                  txt, WHITE, 1u, COL_UP_BD, scale);
}

static void GameRender_DrawTile(uint8_t col, uint8_t row)
{
    int16_t tx0 = (int16_t)((uint16_t)col * TILE_SIZE);
    int16_t ty0 = (int16_t)((uint16_t)MAP_Y_START + (uint16_t)row * TILE_SIZE);
    uint16_t tile_h = (row < GRID_ROWS) ? TILE_SIZE : SKIRT_TILE_H;
    uint8_t ttype = (row < GRID_ROWS) ? g_map_tiles[row][col] : TILE_GRASS;
    int8_t tidx = (row < GRID_ROWS) ? g_game.tower_at[row][col] : -1;

    VpBegin(tx0, ty0, (int16_t)TILE_SIZE, (int16_t)tile_h);

    CopySkyBaseTileToBuf(col, row, tile_h);
    DrawSelectedRangeOverlayInTile(col, row);

    if ((row < GRID_ROWS) && (ttype == TILE_START)) {
        VpBlitSprite(&g_spr_sign_start, tx0, ty0 - 2);
    }

    DrawObstaclesInTile(tx0, ty0);

    if (tidx >= 0) {
        DrawTowerInTile(&g_game.towers[tidx], tx0, ty0);
    }

    /* Giant 52x60 Carrot + adjacent pink HP pill */
    DrawBigCarrotAndHpInTile(tx0, ty0);

    if ((row < GRID_ROWS) && (g_game.sel_col == (int8_t)col) && (g_game.sel_row == (int8_t)row)) {
        if (tidx < 0) {
            VpBlitSprite(&g_spr_build_slot, tx0, ty0);
        } else {
            int16_t k;
            for (k = 0; k < 7; k++) {
                VpPutPixel(tx0 + 1 + k, ty0 + 1, WHITE);
                VpPutPixel(tx0 + 1,     ty0 + 1 + k, WHITE);
                VpPutPixel(tx0 + 30 - k, ty0 + 1, WHITE);
                VpPutPixel(tx0 + 30,     ty0 + 1 + k, WHITE);
                VpPutPixel(tx0 + 1 + k, ty0 + 30, WHITE);
                VpPutPixel(tx0 + 1,     ty0 + 30 - k, WHITE);
                VpPutPixel(tx0 + 30 - k, ty0 + 30, WHITE);
                VpPutPixel(tx0 + 30,     ty0 + 30 - k, WHITE);
            }
        }
    }

    DrawMonstersInTile(tx0, ty0);
    DrawBulletsAndEffectsInTile(tx0, ty0);
    DrawFloatingPopupInTile(tx0, ty0);
    DrawTutorialInTile(tx0, ty0);
    DrawCountdownInTile(tx0, ty0);

    VpFlush();
}

/* -------------------------------------------------------------------------
 * Authentic Stitched Teal Top HUD & Perf Widget (HP moved beside Carrot!)
 * ------------------------------------------------------------------------- */
static void CopyTealBarStrip(int16_t sx, int16_t sw)
{
    uint16_t ly;
    for (ly = 0u; ly < HUD_TOP_H; ly++) {
        memcpy(&s_tile_buf[(uint32_t)ly * (uint32_t)sw],
               &g_ui_teal_bar[(uint32_t)ly * LCD_W + (uint32_t)sx],
               (uint32_t)sw * sizeof(uint16_t));
    }
}

static void GameRender_DrawHudTop(void)
{
    char gold_str[8];
    char d1[2];
    char d2[2];
    char wave_tail[8];
    int16_t sx;

    sprintf(gold_str, "%u", (unsigned int)g_game.gold);

    if (g_game.mode == GAME_MODE_VS) {
        d1[0] = (char)('0' + (g_game.vs_time_left / 10u) % 10u);
        d1[1] = '\0';
        d2[0] = (char)('0' + (g_game.vs_time_left % 10u));
        d2[1] = '\0';
        sprintf(wave_tail, "sVS");
    } else {
        d1[0] = (char)('0' + (g_game.wave / 10u) % 10u);
        d1[1] = '\0';
        d2[0] = (char)('0' + (g_game.wave % 10u));
        d2[1] = '\0';
        sprintf(wave_tail, "/%02u", (unsigned int)GAME_TOTAL_WAVES);
    }

    for (sx = 0; sx < 212; sx = (int16_t)(sx + 32)) {
        int16_t sw = ((212 - sx) > 32) ? 32 : (int16_t)(212 - sx);
        VpBegin(sx, 0, sw, (int16_t)HUD_TOP_H);
        CopyTealBarStrip(sx, sw);

        /* Gold coin + value */
        VpBlitSprite(&g_spr_ico_coin, 6, 4);
        VpDrawText5x7(25, 9, gold_str, WHITE, 1u, COL_TEAL_SHAD, 1u);

        /* Wave flip counter or PAUSED pill */
        if (g_game.state == GAME_STATE_PAUSED) {
            VpDrawRoundedRect(60, 4, 58, 16, COL_TEAL_DARK, COL_TEAL_BD, COL_TEAL_HI, COL_TEAL_BD);
            VpDrawText5x7(71, 9, "PAUSED", COL_GOLD_TXT, 1u, COL_TEAL_BD, 1u);
        } else {
            VpDrawRoundedRect(62, 4, 24, 16, COL_TEAL_DARK, COL_TEAL_BD, COL_TEAL_HI, COL_TEAL_BD);
            VpFillRect(74, 5, 1, 14, COL_TEAL_BD);
            VpDrawText5x7(66, 9, d1, COL_GOLD_TXT, 1u, COL_TEAL_BD, 1u);
            VpDrawText5x7(77, 9, d2, COL_GOLD_TXT, 1u, COL_TEAL_BD, 1u);
            VpDrawText5x7(89, 9, wave_tail, WHITE, 1u, COL_TEAL_SHAD, 1u);
        }

        /* Clickable 1X / 2X speed toggle button (x=126..170) */
        if (g_game.speed_mult == 2u) {
            VpDrawRoundedRect(126, 4, 38, 16, COL_SPD_2X, COL_SPD_2X_BD, COL_SPD_2X_HI, COL_SPD_2X_BD);
            VpDrawText5x7(132, 9, "2X", COL_SPD_2X_TXT, 0u, 0u, 1u);
            VpBlitSprite(&g_spr_ico_bolt, 152, 3);
        } else {
            VpDrawRoundedRect(134, 4, 36, 16, COL_TEAL_DARK, COL_TEAL_BD, COL_TEAL_HI, COL_TEAL_BD);
            VpBlitSprite(&g_spr_ico_bolt, 125, 3);
            VpDrawText5x7(148, 9, "1X", COL_CYAN_TXT, 1u, COL_TEAL_BD, 1u);
        }

        /* Clickable Pause / Play button (x=178..206) */
        VpDrawRoundedRect(178, 3, 28, 18, COL_UP_MAIN, COL_UP_BD, COL_UP_HI, COL_UP_SH);
        if (g_game.state == GAME_STATE_PAUSED) {
            VpBlitSprite(&g_spr_ico_play, 183, 3);
        } else {
            VpBlitSprite(&g_spr_ico_pause, 183, 3);
        }

        VpFlush();
    }
}

void GameRender_UpdatePerfHud(uint16_t fps, uint16_t cpu_pct)
{
    char buf[16];
    int16_t sx;
    uint16_t dot_col;

    if (g_game.state == GAME_STATE_TITLE) {
        return;
    }

    if (fps > 99u) {
        fps = 99u;
    }
    if (cpu_pct > 99u) {
        cpu_pct = 99u;
    }

    dot_col = g_game.wifi_ready ? RGB565(92, 248, 118) : RGB565(120, 150, 170);
    sprintf(buf, "F:%02u C:%02u%%", (unsigned int)fps, (unsigned int)cpu_pct);

    for (sx = 212; sx < (int16_t)LCD_W; sx = (int16_t)(sx + 32)) {
        int16_t sw = (((int16_t)LCD_W - sx) > 32) ? 32 : (int16_t)((int16_t)LCD_W - sx);
        VpBegin(sx, 0, sw, (int16_t)HUD_TOP_H);
        CopyTealBarStrip(sx, sw);

        VpDrawRoundedRect(214, 4, 102, 16, COL_TEAL_DARK, COL_TEAL_BD, COL_TEAL_HI, COL_TEAL_BD);
        VpFillDisc(221, 12, 2, dot_col, 0, 0u);
        VpDrawText5x7(228, 9, buf, COL_CYAN_TXT, 1u, COL_TEAL_BD, 1u);

        VpFlush();
    }
}

/* -------------------------------------------------------------------------
 * Authentic Sky-Theme Victory / Game Over Card Banner (with dp emblem)
 * ------------------------------------------------------------------------- */
static void GameRender_DrawEndBanner(void)
{
    int16_t bx = 42, by = 54, bw = 236, bh = 128;
    uint8_t is_win = (g_game.state == GAME_STATE_WIN) ? 1u : 0u;
    const char *title = is_win ? "VICTORY!" : "GAME OVER";
    const char *retry = "TAP TO RETRY";
    char line1[24];
    char line2[24];
    char line3[24];
    int16_t sx, sy;

    if (g_game.mode == GAME_MODE_VS) {
        sprintf(line1, is_win ? "DEFENDED 90S!" : "ATTACKER WINS!");
        sprintf(line2, "KILLS: %u", (unsigned int)g_game.kills);
        sprintf(line3, "CARROT HP: %u", (unsigned int)g_game.carrot_hp);
    } else {
        sprintf(line1, "WAVE: %02u/%02u", (unsigned int)g_game.wave, (unsigned int)GAME_TOTAL_WAVES);
        sprintf(line2, "KILLS: %u", (unsigned int)g_game.kills);
        sprintf(line3, "CARROT HP: %u", (unsigned int)g_game.carrot_hp);
    }

    for (sy = by; sy < by + bh; sy = (int16_t)(sy + 32)) {
        int16_t sh = ((by + bh - sy) > 32) ? 32 : (int16_t)(by + bh - sy);
        for (sx = bx; sx < bx + bw; sx = (int16_t)(sx + 32)) {
            int16_t sw = ((bx + bw - sx) > 32) ? 32 : (int16_t)(bx + bw - sx);
            uint32_t i;
            int16_t tw, rw;

            VpBegin(sx, sy, sw, sh);
            for (i = 0u; i < (uint32_t)(sw * sh); i++) {
                s_tile_buf[i] = COL_TEAL_BD;
            }

            VpDrawRoundedRect(bx, by, bw, bh, COL_CREAM_BG, COL_TEAL_BTN_BD, WHITE, COL_CREAM_SH);

            if (is_win) {
                VpDrawRoundedRect(bx + 4, by + 4, bw - 8, 24, RGB565(46, 174, 62), RGB565(22, 98, 32),
                                  RGB565(118, 226, 128), RGB565(30, 132, 42));
                VpBlitSprite(&g_spr_ico_star, bx + 14, by + 10);
                VpBlitSprite(&g_spr_ico_star, bx + bw - 26, by + 10);
            } else {
                VpDrawRoundedRect(bx + 4, by + 4, bw - 8, 24, COL_SELL_MAIN, COL_SELL_BD, COL_SELL_HI, COL_SELL_SH);
            }

            tw = (int16_t)Text5x7Width(title, 2u);
            VpDrawText5x7((int16_t)(bx + (bw - tw) / 2), by + 10, title,
                          WHITE, 1u, is_win ? RGB565(22, 98, 32) : COL_SELL_BD, 2u);

            VpFillDisc(bx + 36, by + 64, 24,
                       is_win ? RGB565(204, 242, 255) : RGB565(255, 224, 224),
                       1,
                       is_win ? COL_BACK_MAIN : COL_SELL_MAIN);
            VpBlitSprite(is_win ? &g_spr_carrot_hp10_0 : &g_spr_carrot_hp2,
                         bx + 10, by + 33);

            VpDrawText5x7(bx + 70, by + 44, line1, COL_BROWN_TXT, 0u, 0u, 1u);
            VpDrawText5x7(bx + 70, by + 58, line2, RGB565(184, 86, 22), 0u, 0u, 1u);
            VpDrawText5x7(bx + 70, by + 72, line3,
                          is_win ? RGB565(46, 174, 62) : COL_SELL_MAIN, 0u, 0u, 1u);

            VpBlitSprite(&g_spr_ico_dp, bx + bw - 24, by + bh - 24);

            VpDrawRoundedRect(bx + 48, by + 98, 140, 20, COL_SPD_2X, COL_SPD_2X_BD, COL_SPD_2X_HI, COL_SPD_2X_BD);
            rw = (int16_t)Text5x7Width(retry, 1u);
            VpDrawText5x7((int16_t)(bx + 48 + (140 - rw) / 2), by + 105, retry,
                          WHITE, 1u, COL_SPD_2X_TXT, 1u);

            VpFlush();
        }
    }
}

/* -------------------------------------------------------------------------
 * Public Render Entry Points
 * ------------------------------------------------------------------------- */
void GameRender_DrawFullScreen(void)
{
    if (g_game.state == GAME_STATE_TITLE) {
        g_game.title_dirty = 0u;
        g_game.any_dirty = 0u;
        GameRender_DrawTitleScreen();
        return;
    }
    GameRender_UpdatePerfHud(0u, 0u);
    GameCore_MarkAllDirty();
    GameRender_RenderFrame();
}

void GameRender_RenderFrame(void)
{
    uint8_t r, c;

    if (!g_game.any_dirty && !g_game.full_redraw && !g_game.hud_dirty &&
        !g_game.banner_dirty && !g_game.title_dirty) {
        return;
    }
    g_game.any_dirty = 0u;

    if (g_game.state == GAME_STATE_TITLE) {
        if (g_game.title_dirty) {
            g_game.title_dirty = 0u;
            GameRender_DrawTitleScreen();
        }
        return;
    }

    if (g_game.full_redraw) {
        g_game.full_redraw = 0u;
        GameRender_UpdatePerfHud(0u, 0u);
    }

    if (g_game.hud_dirty) {
        g_game.hud_dirty = 0u;
        GameRender_DrawHudTop();
    }

    for (r = 0u; r < SCREEN_ROWS; r++) {
        for (c = 0u; c < GRID_COLS; c++) {
            if (g_game.dirty_tile[r][c]) {
                g_game.dirty_tile[r][c] = 0u;
                GameRender_DrawTile(c, r);
            }
        }
    }

    if (g_game.banner_dirty) {
        g_game.banner_dirty = 0u;
        if ((g_game.state == GAME_STATE_WIN) || (g_game.state == GAME_STATE_LOSE)) {
            GameRender_DrawEndBanner();
        }
    }
}
