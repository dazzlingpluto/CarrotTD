#pragma O2
#include "includes.h"
#include "game_core.h"
#include "game_render.h"
#include "game_assets.h"
#include "game_audio.h"
#include "game_bgm_flash.h"

typedef struct {
    const Sprite_t *level[GAME_MAX_LEVEL];
    const Sprite_t *icon;
    const char *title;
    const char *attack;
    const char *tip;
} TowerArt_t;

#include "game_towers.inc"
#include "game_battle_ui.inc"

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
/* A single coherent copy lets the game advance while SPI/LCD work runs. */
static GameState_t s_frame;
static GameStats_t s_stats;
static uint8_t s_map[GRID_ROWS][GRID_COLS];
static PopupLayout_t s_popup;
static uint8_t s_guide_visible;
static uint16_t s_tile_buf[TILE_SIZE * TILE_SIZE];
/* Static W25Q64 UI streaming palette + index strip (1.5 KB) + active map palette (0.5 KB) */
static uint16_t s_ui_pal[256];
static uint16_t s_map_pal[256];
static uint8_t  s_map_pal_stage = 0xFFu;
static uint8_t  s_ui_idx_buf[TILE_SIZE * TILE_SIZE];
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

    if ((x0 >= x1) || (y0 >= y1)) { return; }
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
        uint16_t *dst_row = &s_tile_buf[(uint32_t)(gy + sy - s_vp_y) * (uint32_t)s_vp_w + (uint32_t)(gx + x0 - s_vp_x)];
        if (!flip_x && !frost) {
            for (sx = x0; sx < x1; sx++) {
                uint16_t px = src_row[sx];
                if (px == SPR_KEY_TRANS) {
                    continue;
                }
                if (px == SPR_KEY_SHADOW) {
                    dst_row[sx - x0] = DarkenShadow565(dst_row[sx - x0]);
                } else {
                    dst_row[sx - x0] = px;
                }
            }
        } else {
            for (sx = x0; sx < x1; sx++) {
                uint16_t px = src_row[flip_x ? (sw - 1 - sx) : sx];
                if (px == SPR_KEY_TRANS) {
                    continue;
                }
                if (px == SPR_KEY_SHADOW) {
                    dst_row[sx - x0] = DarkenShadow565(dst_row[sx - x0]);
                } else {
                    dst_row[sx - x0] = frost ? FrostTint565(px) : px;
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

/* 2-bit coverage masks are clipped to the current strip. */
static void MenuInk(const uint8_t *mask, int16_t x, int16_t y, int16_t w, int16_t h,
                    uint16_t ink, int16_t highlight_x, int16_t highlight_w)
{
    int16_t i, j, left, right;
    if (y >= s_vp_y + s_vp_h || y + h <= s_vp_y) { return; }
    left = (s_vp_x > x) ? (int16_t)(s_vp_x - x) : 0;
    right = (int16_t)(s_vp_x + s_vp_w - x);
    if (right > w) { right = w; }
    for (j = 0; j < h; j++) {
        if (j + y < s_vp_y || j + y >= s_vp_y + s_vp_h) { continue; }
        for (i = left; i < right; i++) {
            uint8_t a = (uint8_t)((mask[(j * w + i) / 4] >> (6 - (i & 3) * 2)) & 3u);
            uint16_t *p;
            uint16_t fg = (x+i >= highlight_x && x+i < highlight_x+highlight_w) ? WHITE : ink;
            if (!a) { continue; }
            p = &s_tile_buf[(y + j - s_vp_y) * s_vp_w + x + i - s_vp_x];
            *p = (a == 3u) ? fg : HalfBlend565(HalfBlend565(fg, *p), a == 1u ? *p : fg);
        }
    }
}

static void MenuPill(int16_t x, int16_t y, int16_t width, int16_t radius, uint16_t color)
{
    VpFillRect(x + radius, y - radius, width - 2 * radius, 2 * radius + 1, color);
    VpFillDisc(x + radius, y, radius, color, 0, 0u);
    VpFillDisc(x + width - radius - 1, y, radius, color, 0, 0u);
}

/* The old v2 pack has a different tab order and a third guide page. Replace
 * only the header and page counter in the incoming strip, before its flush. */
static void DrawAboutStrip(void)
{
    if (s_vp_y < 36) {
        static const int16_t edges[] = { ABOUT_X0, ABOUT_X1, ABOUT_X2, ABOUT_X3, 311 };
        uint8_t tab = (uint8_t)(s_frame.about_tab % GAME_ABOUT_TABS);
        int16_t x = edges[tab] + 3;
        int16_t w = edges[tab+1u] - x - 3;
        VpDrawRoundedRect(52, 6, 259, 30, COL_WOOD_BG, COL_BROWN_TXT, COL_WOOD_HI, COL_WOOD_SH);
        MenuPill(x, 21, w, 12, COL_BROWN_TXT);
        MenuPill(x + 1, 20, w - 2, 10, COL_WOOD_BD);
        MenuInk(s_about_tabs, 52, 11, 260, 20, COL_BROWN_TXT, x, w);
    } else if (s_frame.about_tab == ABOUT_DEVICE && s_vp_y >= 210 && s_vp_y < 231) {
        const uint8_t *page = s_device_pages + (s_frame.about_device_page % GAME_DEVICE_PAGES) * 256u;
        VpFillRect(128, 213, 64, 16, RGB565(13, 86, 33));
        MenuInk(page, 128, 213, 64, 16, WHITE, 0, 0);
    }
}

static uint8_t DrawW25Q64UiScreen(uint8_t scr_id)
{
    uint16_t y;
    uint16_t rows;
    uint32_t px_off;
    uint32_t cnt;
    uint32_t i;

    if (UiFlash_ReadScreenPalette(scr_id, s_ui_pal) == 0u) {
        return 0u;
    }

    for (y = 0u; y < LCD_H; y = (uint16_t)(y + 3u)) {
        rows = ((LCD_H - y) >= 3u) ? 3u : (uint16_t)(LCD_H - y);
        cnt = (uint32_t)LCD_W * (uint32_t)rows;
        px_off = (uint32_t)y * (uint32_t)LCD_W;
        if (UiFlash_ReadScreenPixels(scr_id, px_off, s_ui_idx_buf, cnt) == 0u) {
            return 0u;
        }
        VpBegin(0, (int16_t)y, (int16_t)LCD_W, (int16_t)rows);
        for (i = 0u; i < cnt; i++) {
            s_tile_buf[i] = s_ui_pal[s_ui_idx_buf[i]];
        }
        if (s_frame.state == GAME_STATE_ABOUT) { DrawAboutStrip(); }
        VpFlush();
    }
    return 1u;
}

static void DrawMenuStripOverlay(int16_t x0, int16_t y0, int16_t w, int16_t h,
                                 uint16_t bg, uint16_t bd, uint16_t hi, uint16_t sh,
                                 const char *txt, uint16_t txt_col, uint16_t txt_sh, uint8_t align_right)
{
    int16_t sx, sy;
    int16_t tw = (int16_t)Text5x7Width(txt, 1u);
    int16_t tx = align_right ? (int16_t)(x0 + w - tw - 6) : (int16_t)(x0 + (w - tw) / 2);

    /* Fallback stage cards are 166 pixels high. Bound BOTH axes to the
     * 1024-pixel scratch buffer even when the external UI pack is missing. */
    for (sy = y0; sy < y0 + h; sy += 32) {
        int16_t height = (y0 + h - sy > 32) ? 32 : (int16_t)(y0 + h - sy);
        for (sx = x0; sx < x0 + w; sx += 32) {
            int16_t sw = (x0 + w - sx > 32) ? 32 : (int16_t)(x0 + w - sx);
            VpBegin(sx, sy, sw, height);
            VpFillRect(sx, sy, sw, height, bd);
            VpDrawRoundedRect(x0, y0, w, h, bg, bd, hi, sh);
            VpDrawText5x7(tx, (int16_t)(y0 + (h - 7) / 2), txt, txt_col, 1u, txt_sh, 1u);
            VpFlush();
        }
    }
}

static void DrawSettingsStatsValuesOverlay(void)
{
    static const int16_t s_cy[5] = { 71, 103, 135, 167, 199 };
    static const int16_t s_rx[5] = { 274, 274, 274, 274, 274 };
    char buf[5][16];
    uint8_t i;

    sprintf(buf[0], "%u/%u", (unsigned int)s_stats.cleared_count, (unsigned int)GAME_STAGE_COUNT);
    sprintf(buf[1], "%lu", (unsigned long)s_stats.total_kills);
    sprintf(buf[2], "%lu", (unsigned long)s_stats.total_towers);
    sprintf(buf[3], "%lu", (unsigned long)s_stats.total_gold);
    sprintf(buf[4], "%u", (unsigned int)s_stats.vs_wins);

    for (i = 0u; i < 5u; i++) {
        int16_t tw = (int16_t)Text5x7Width(buf[i], 2u);
        int16_t vx = (int16_t)(s_rx[i] - tw);
        int16_t vy = (int16_t)(s_cy[i] - 7);
        int16_t by = (int16_t)(s_cy[i] - 9);
        int16_t box_w = (int16_t)(tw + 8);
        int16_t box_x;
        int16_t sx;

        if (box_w > 112) {
            box_w = 112;
        }
        box_x = (int16_t)(s_rx[i] - box_w + 4);
        if (vx < box_x) {
            vx = box_x;
        }
        for (sx = box_x; sx < (int16_t)(box_x + box_w); sx = (int16_t)(sx + 32)) {
            int16_t sw = (((int16_t)(box_x + box_w) - sx) > 32) ? 32 : (int16_t)((int16_t)(box_x + box_w) - sx);
            VpBegin(sx, by, sw, 18);
            VpFillRect(box_x, by, box_w, 18, RGB565(138, 86, 38));
            VpDrawText5x7(vx, vy, buf[i], COL_GOLD_TXT, 1u, RGB565(76, 38, 10), 2u);
            VpFlush();
        }
    }
}

static void DrawSelectToastOverlay(void)
{
    const char *msg;
    uint16_t bg;
    uint16_t bd;
    uint16_t hi;
    uint16_t sh;

    if (s_frame.menu_toast_ticks == 0u) {
        return;
    }

    if (s_frame.menu_toast_kind == 1u) {
        msg = "github.com/dazzlingpluto/CarrotTD";
        bg = RGB565(32, 38, 48);
        bd = COL_SPD_2X;
        hi = RGB565(74, 84, 98);
        sh = RGB565(18, 22, 28);
    } else {
        msg = "COMING SOON - STAY TUNED!";
        bg = COL_SELL_MAIN;
        bd = COL_SELL_BD;
        hi = COL_SELL_HI;
        sh = COL_SELL_SH;
    }

    DrawMenuStripOverlay(46, 186, 228, 20, bg, bd, hi, sh, msg, WHITE, RGB565(20, 20, 20), 0u);
}

static void DrawChapterBookmarkProgressOverlay(void)
{
    uint8_t theme_id;
    uint8_t cleared;
    char buf[8];
    int16_t tw;
    int16_t tx;

    if ((s_frame.select_idx < 1u) || (s_frame.select_idx > GAME_THEME_COUNT)) {
        return;
    }

    theme_id = (uint8_t)(s_frame.select_idx - 1u);
    cleared = (uint8_t)(s_stats.stage_cleared[theme_id * GAME_STAGES_PER_THEME] +
                        s_stats.stage_cleared[theme_id * GAME_STAGES_PER_THEME + 1u]);
    sprintf(buf, "%u/%u", (unsigned int)cleared, (unsigned int)GAME_STAGES_PER_THEME);
    tw = (int16_t)Text5x7Width(buf, 1u);
    tx = (int16_t)(212 - tw / 2);

    VpBegin(196, 188, 32, 16);
    VpFillRect(196, 188, 32, 16, RGB565(222, 74, 78));
    VpDrawText5x7(tx, 193, buf, WHITE, 1u, RGB565(132, 24, 28), 1u);
    VpFlush();
}

/* Seven towers share a single backdrop and use the actual gameplay costs. */
static void DrawTowerGuide(void)
{
    TowerType_t type = (TowerType_t)(1u + s_frame.about_tower_page % GAME_TOWER_PAGES);
    const TowerArt_t *art = &s_art[type];
    char prices[GAME_MAX_LEVEL][8], page[8];
    int16_t sx, sy;
    uint8_t k;
    sprintf(prices[0], "%u", (unsigned int)GameCore_GetBuildCost(type));
    for (k = 1u; k < GAME_MAX_LEVEL; k++) {
        sprintf(prices[k], "+%u", (unsigned int)GameCore_GetUpgradeCost(type, k));
    }
    sprintf(page, "%u / %u", (unsigned int)type, (unsigned int)GAME_TOWER_PAGES);
    for (sy = 52; sy < 198; sy += 32) {
        int16_t sh = (198 - sy > 32) ? 32 : (int16_t)(198 - sy);
        for (sx = 28; sx < 292; sx += 32) {
            int16_t sw = (292 - sx > 32) ? 32 : (int16_t)(292 - sx);
            VpBegin(sx, sy, sw, sh);
            VpFillRect(sx, sy, sw, sh, COL_CREAM_BG);
            VpDrawRoundedRect(90, 55, 140, 26, COL_WOOD_BD, COL_BROWN_TXT, COL_WOOD_SH, COL_BROWN_TXT);
            VpDrawText5x7((int16_t)(160 - Text5x7Width(art->title, 2u) / 2),
                          61, art->title, COL_CREAM_BG, 1u, COL_BROWN_TXT, 2u);
            for (k = 0u; k < GAME_MAX_LEVEL; k++) {
                int16_t cx = (int16_t)(74 + k * 86);
                const char *price = prices[k];
                VpDrawText5x7(cx - 8, 86, k ? (k == 1u ? "LV2" : "LV3") : "LV1",
                              COL_BROWN_TXT, 0u, 0u, 1u);
                VpFillDisc(cx, 117, 21, COL_WOOD_BG, 1, COL_WOOD_SH);
                VpBlitSprite(art->level[k], cx - 16, 101);
                VpDrawRoundedRect(cx - 27, 140, 54, 18, COL_SPD_2X, COL_SPD_2X_BD,
                                  COL_SPD_2X_HI, COL_SPD_2X_BD);
                VpBlitSprite(&g_spr_ico_coin, cx - 24, 141);
                VpDrawText5x7((int16_t)(cx + 8 - Text5x7Width(price, 1u) / 2),
                              146, price, COL_BROWN_TXT, 0u, 0u, 1u);
            }
            VpDrawText5x7((int16_t)(160 - Text5x7Width(art->attack, 1u) / 2),
                          166, art->attack, COL_TEAL_BTN_BD, 0u, 0u, 1u);
            VpDrawText5x7((int16_t)(160 - Text5x7Width(art->tip, 1u) / 2),
                          181, art->tip, COL_BROWN_TXT, 0u, 0u, 1u);
            VpFlush();
        }
    }
    DrawMenuStripOverlay(126, 210, 68, 23, COL_TEAL_DARK, COL_TEAL_BD, COL_TEAL_HI,
                         COL_TEAL_BD, page, WHITE, COL_TEAL_BD, 0u);
}

static void DrawMenuFallbackScreen(void)
{
    uint16_t bg;
    const char *title;
    const char *hint;
    int16_t sy;
    int16_t sx;
    int16_t tw;
    char line[40];

    if (s_frame.state == GAME_STATE_SETTINGS) {
        bg = RGB565(30, 122, 198);
        title = (s_frame.settings_tab == 0u) ? "SETTINGS - OPTIONS"
                : ((s_frame.settings_tab == 1u) ? "SETTINGS - STATS" : "SETTINGS - CREDITS");
    } else if (s_frame.state == GAME_STATE_ABOUT) {
        bg = RGB565(48, 168, 46);
        title = (s_frame.about_tab == ABOUT_DEVICE) ? "DEVICE GUIDE" :
                (s_frame.about_tab == ABOUT_HELP) ? "ABOUT - HELP"
                : ((s_frame.about_tab == ABOUT_MONSTERS) ? "ABOUT - MONSTERS" : "ABOUT - TOWERS");
    } else {
        bg = RGB565(24, 42, 54);
        title = "SELECT THEME";
    }
    hint = "Upload Tools/CarrotTD_UI.bin for HD UI";

    for (sy = 0; sy < (int16_t)LCD_H; sy = (int16_t)(sy + 32)) {
        int16_t sh = (((int16_t)LCD_H - sy) > 32) ? 32 : (int16_t)((int16_t)LCD_H - sy);
        for (sx = 0; sx < (int16_t)LCD_W; sx = (int16_t)(sx + 32)) {
            int16_t sw = (((int16_t)LCD_W - sx) > 32) ? 32 : (int16_t)((int16_t)LCD_W - sx);
            uint32_t i;
            VpBegin(sx, sy, sw, sh);
            for (i = 0u; i < (uint32_t)(sw * sh); i++) {
                s_tile_buf[i] = bg;
            }
            VpFlush();
        }
    }

    DrawMenuStripOverlay(8, 6, 42, 18, COL_UP_MAIN, COL_UP_BD, COL_UP_HI, COL_UP_SH, "HOME", WHITE, COL_UP_BD, 0u);
    tw = (int16_t)Text5x7Width(title, 1u);
    DrawMenuStripOverlay((int16_t)(160 - (tw + 20) / 2), 6, (int16_t)(tw + 20), 18,
                         COL_TEAL_DARK, COL_TEAL_BD, COL_TEAL_HI, COL_TEAL_BD, title, COL_GOLD_TXT, COL_TEAL_BD, 0u);

    if (s_frame.state == GAME_STATE_SETTINGS) {
        if (s_frame.settings_tab == 0u) {
            sprintf(line, "SFX: %s", GameAudio_GetSfxEnabled() ? "ON" : "OFF");
            DrawMenuStripOverlay(88, 108, 68, 30, COL_SPD_2X, COL_SPD_2X_BD, COL_SPD_2X_HI, COL_SPD_2X_BD, line, COL_BROWN_TXT, WHITE, 0u);
            sprintf(line, "BGM: %s", GameAudio_GetBgmEnabled() ? "ON" : "OFF");
            DrawMenuStripOverlay(166, 108, 68, 30, COL_SPD_2X, COL_SPD_2X_BD, COL_SPD_2X_HI, COL_SPD_2X_BD, line, COL_BROWN_TXT, WHITE, 0u);
        } else if (s_frame.settings_tab == 1u) {
            sprintf(line, "CLR:%u/%u K:%lu", (unsigned int)s_stats.cleared_count, (unsigned int)GAME_STAGE_COUNT, (unsigned long)s_stats.total_kills);
            DrawMenuStripOverlay(54, 92, 212, 22, COL_WOOD_BG, COL_WOOD_BD, COL_WOOD_HI, COL_WOOD_SH, line, COL_BROWN_TXT, WHITE, 0u);
            sprintf(line, "TWR:%lu G:%lu VS:%u", (unsigned long)s_stats.total_towers, (unsigned long)s_stats.total_gold, (unsigned int)s_stats.vs_wins);
            DrawMenuStripOverlay(54, 122, 212, 22, COL_WOOD_BG, COL_WOOD_BD, COL_WOOD_HI, COL_WOOD_SH, line, COL_BROWN_TXT, WHITE, 0u);
        } else {
            DrawMenuStripOverlay(44, 100, 232, 24, COL_WOOD_BG, COL_WOOD_BD, COL_WOOD_HI, COL_WOOD_SH,
                                 "github.com/dazzlingpluto/CarrotTD", COL_BROWN_TXT, WHITE, 0u);
        }
    } else if (s_frame.state == GAME_STATE_SELECT) {
        static const char *s_ch[5] = { "GITHUB STAR", "SKY (2 STAGES)", "JUNGLE (2 STAGES)", "DESERT (2 STAGES)", "DEEPSEA (2 STAGES)" };
        DrawMenuStripOverlay(12, 108, 40, 26, COL_UP_MAIN, COL_UP_BD, COL_UP_HI, COL_UP_SH, "<", WHITE, COL_UP_BD, 0u);
        DrawMenuStripOverlay(268, 108, 40, 26, COL_UP_MAIN, COL_UP_BD, COL_UP_HI, COL_UP_SH, ">", WHITE, COL_UP_BD, 0u);
        DrawMenuStripOverlay(68, 86, 184, 72, COL_CREAM_BG, COL_WOOD_BD, WHITE, COL_CREAM_SH,
                             s_ch[s_frame.select_idx % 5u], COL_BROWN_TXT, WHITE, 0u);
    } else if ((s_frame.state == GAME_STATE_ABOUT) && (s_frame.about_tab == ABOUT_TOWERS)) {
        DrawTowerGuide();
        return;
    } else if ((s_frame.state == GAME_STATE_ABOUT) && (s_frame.about_tab == ABOUT_DEVICE)) {
        static const char *tips[GAME_DEVICE_PAGES][3] = {
            { "K1: PAUSE / RESUME", "K2: MUTE / UNMUTE", "HOLD K2: 4-POINT CALIBRATION" },
            { "ON / OFF: MASTER SOUND", "FPS: FRAMES DRAWN PER SECOND", "CPU: PROCESSOR USAGE" }
        };
        uint8_t page = (uint8_t)(s_frame.about_device_page % GAME_DEVICE_PAGES);
        uint8_t i;
        for (i = 0u; i < 3u; i++) {
            DrawMenuStripOverlay(40, (int16_t)(56 + 42 * i), 240, 32, COL_CREAM_BG, COL_WOOD_BD,
                                 WHITE, COL_CREAM_SH, tips[page][i], COL_BROWN_TXT, WHITE, 0u);
        }
    } else {
        sprintf(line, "TAB:%u H:%u/3 T:%u/%u",
                (unsigned int)(s_frame.about_tab + 1u),
                (unsigned int)(s_frame.about_help_page + 1u),
                (unsigned int)(s_frame.about_tower_page + 1u), (unsigned int)GAME_TOWER_PAGES);
        DrawMenuStripOverlay(64, 106, 192, 28, COL_CREAM_BG, COL_WOOD_BD, WHITE, COL_CREAM_SH, line, COL_BROWN_TXT, WHITE, 0u);
    }

    DrawMenuStripOverlay(30, 214, 260, 18, COL_TEAL_DARK, COL_TEAL_BD, COL_TEAL_HI, COL_TEAL_BD, hint, COL_CYAN_TXT, COL_TEAL_BD, 0u);
}

static uint8_t GetMenuUiScreenId(void)
{
    uint8_t sfx_en;
    uint8_t bgm_en;

    if (s_frame.state == GAME_STATE_SETTINGS) {
        if (s_frame.settings_tab == 0u) {
            sfx_en = GameAudio_GetSfxEnabled() ? 1u : 0u;
            bgm_en = GameAudio_GetBgmEnabled() ? 1u : 0u;
            if (sfx_en && bgm_en) { return (uint8_t)UI_SCR_SETTINGS_OPT_11; }
            if (!sfx_en && bgm_en) { return (uint8_t)UI_SCR_SETTINGS_OPT_01; }
            if (sfx_en && !bgm_en) { return (uint8_t)UI_SCR_SETTINGS_OPT_10; }
            return (uint8_t)UI_SCR_SETTINGS_OPT_00;
        }
        if (s_frame.settings_tab == 1u) {
            return (uint8_t)UI_SCR_SETTINGS_STATS;
        }
        return (uint8_t)UI_SCR_SETTINGS_CREDITS;
    }

    if (s_frame.state == GAME_STATE_ABOUT) {
        if (s_frame.about_tab == ABOUT_HELP) {
            return (uint8_t)(UI_SCR_ABOUT_HELP_1 + (s_frame.about_help_page % GAME_HELP_PAGES));
        }
        if (s_frame.about_tab == ABOUT_MONSTERS) {
            return (uint8_t)UI_SCR_ABOUT_MONSTERS;
        }
        if (s_frame.about_tab == ABOUT_DEVICE) {
            static const uint8_t device_id[GAME_DEVICE_PAGES] = {
                UI_SCR_ABOUT_DEVICE_1, UI_SCR_ABOUT_DEVICE_2
            };
            return device_id[s_frame.about_device_page % GAME_DEVICE_PAGES];
        }
        return (uint8_t)UI_SCR_ABOUT_TOWER_1;
    }

    return (uint8_t)(UI_SCR_SELECT_GITHUB + (s_frame.select_idx % 5u));
}

static void DrawStageSelect(void);

static void GameRender_DrawMenuScreen(void)
{
    uint8_t scr_id;
    uint8_t ok;

    if (s_frame.state == GAME_STATE_TITLE) {
        GameRender_DrawTitleScreen();
        return;
    }

    if (s_frame.state == GAME_STATE_STAGE_SELECT) {
        DrawStageSelect();
        return;
    }
    scr_id = GetMenuUiScreenId();
    ok = (UiFlash_IsReady() != 0u) ? DrawW25Q64UiScreen(scr_id) : 0u;
    if (ok == 0u) {
        DrawMenuFallbackScreen();
    } else if ((s_frame.state == GAME_STATE_ABOUT) && (s_frame.about_tab == ABOUT_TOWERS)) {
        DrawTowerGuide();
    } else if ((s_frame.state == GAME_STATE_SETTINGS) && (s_frame.settings_tab == 1u)) {
        DrawSettingsStatsValuesOverlay();
    } else if (s_frame.state == GAME_STATE_SELECT) {
        DrawChapterBookmarkProgressOverlay();
    }

    if (s_frame.state == GAME_STATE_SELECT) {
        DrawSelectToastOverlay();
    }
}

/* -------------------------------------------------------------------------
 * Active Stage Tile Background (W25Q64 tile-major pack + procedural fallback)
 * ------------------------------------------------------------------------- */
static void FillFallbackThemeTile(uint8_t col, uint8_t row)
{
    static const uint16_t s_bg_col[4] = {
        RGB565( 22, 162, 224), RGB565( 78, 198,  48), RGB565(192, 132,  24), RGB565( 18, 142, 214)
    };
    static const uint16_t s_rd_col[4] = {
        RGB565(232, 246, 255), RGB565(168, 114,  24), RGB565(216, 184, 108), RGB565(244, 230, 186)
    };
    static const uint16_t s_sk_col[4] = {
        RGB565(120, 206, 248), RGB565( 32, 142,  36), RGB565(146,  92,  14), RGB565( 12,  96, 164)
    };
    uint8_t th = (uint8_t)(s_frame.theme_id % GAME_THEME_COUNT);
    uint16_t fill_c;
    uint32_t cnt = (uint32_t)s_vp_w * (uint32_t)s_vp_h;
    uint32_t i;

    if (row >= GRID_ROWS) {
        fill_c = s_sk_col[th];
    } else if (s_map[row][col] != TILE_GRASS) {
        fill_c = s_rd_col[th];
    } else {
        fill_c = s_bg_col[th];
    }
    for (i = 0u; i < cnt; i++) {
        s_tile_buf[i] = fill_c;
    }
}

/* Cache unmodified 8-bit map indices in 32 x 8 strips. No quantization,
 * no sprite data in the cache, no change to the on-board UI pack. */
#define STRIP_H          8u
#define STRIPS_PER_TILE  (TILE_SIZE / STRIP_H)
#define STRIP_BYTES      (TILE_SIZE * STRIP_H)
#define CACHE_SLOTS      80u
#define STRIP_COUNT      (SCREEN_ROWS * GRID_COLS * STRIPS_PER_TILE)

static uint8_t s_cache[CACHE_SLOTS][STRIP_BYTES];
static uint8_t s_lookup[STRIP_COUNT]; /* slot + 1, or zero for a miss */
static uint16_t s_tags[CACHE_SLOTS];
static uint8_t s_victims[CACHE_SLOTS];
static uint8_t s_available;

static void PrepareMapCache(void)
{
    uint8_t i;
    if ((s_frame.stage_id == 0u) || !UiFlash_IsReady()) { return; }
    if (s_map_pal_stage != s_frame.stage_id) {
        uint8_t screen = (uint8_t)(UI_SCR_MAP_SKY_1 + s_frame.stage_id);
        memset(s_lookup, 0, sizeof(s_lookup));
        memset(s_tags, 0xFF, sizeof(s_tags));
        s_map_pal_stage = UiFlash_ReadScreenPalette(screen, s_map_pal) ? s_frame.stage_id : 0xFFu;
    }
    /* Protect all upcoming hits before raster order can evict them. If a
     * frame exceeds capacity, stream the excess from the scratch buffer. */
    s_available = 0u;
    for (i = 0u; i < CACHE_SLOTS; i++) {
        uint16_t id = s_tags[i];
        if (id < STRIP_COUNT) {
            uint16_t tile = (uint16_t)(id / STRIPS_PER_TILE);
            uint8_t y = (uint8_t)(id % STRIPS_PER_TILE * STRIP_H);
            const DirtyRect_t *d = &s_frame.dirty_tile[tile / GRID_COLS][tile % GRID_COLS];
            if (d->x1 && (d->y0 < y + STRIP_H) && (d->y1 > y)) { continue; }
        }
        s_victims[s_available++] = i;
    }
}

static uint8_t MapStrips(uint8_t col, uint8_t row, const DirtyRect_t *d, const uint8_t **src)
{
    uint16_t base = (uint16_t)((row * GRID_COLS + col) * STRIPS_PER_TILE);
    uint8_t screen = (uint8_t)(UI_SCR_MAP_SKY_1 + s_frame.stage_id);
    uint8_t end = (uint8_t)((d->y1 + STRIP_H - 1u) / STRIP_H);
    uint8_t k = (uint8_t)(d->y0 / STRIP_H);
    while (k < end) {
        uint8_t hit = s_lookup[base + k];
        if (hit != 0u) {
            src[k] = s_cache[hit - 1u];
            k++;
        } else {
            uint8_t first = k;
            uint8_t j;
            do { k++; } while ((k < end) && !s_lookup[base + k]);
            /* Read adjacent misses in a single transaction. */
            if (!UiFlash_ReadMapRows(screen, col, row, (uint8_t)(first * STRIP_H),
                                     &s_ui_idx_buf[first * STRIP_BYTES],
                                     (uint16_t)((k - first) * STRIP_BYTES))) { return 0u; }
            for (j = first; j < k; j++) {
                src[j] = &s_ui_idx_buf[j * STRIP_BYTES];
                if (s_available != 0u) {
                    uint8_t slot = s_victims[--s_available];
                    if (s_tags[slot] < STRIP_COUNT) { s_lookup[s_tags[slot]] = 0u; }
                    s_tags[slot] = (uint16_t)(base + j);
                    s_lookup[base + j] = (uint8_t)(slot + 1u);
                    memcpy(s_cache[slot], src[j], STRIP_BYTES);
                }
            }
        }
    }
    return 1u;
}

static void CopyStageBaseTileToBuf(uint8_t col, uint8_t row, const DirtyRect_t *d)
{
    const uint8_t *strips[STRIPS_PER_TILE];
    const uint16_t *pal = g_bg_sky_pal;
    uint16_t *dst = s_tile_buf;
    uint16_t y, x;
    if (s_frame.stage_id != 0u) {
        if (!UiFlash_IsReady() || (s_map_pal_stage != s_frame.stage_id) ||
            !MapStrips(col, row, d, strips)) {
            FillFallbackThemeTile(col, row);
            return;
        }
        pal = s_map_pal;
    }
    for (y = d->y0; y < d->y1; y++) {
        const uint8_t *src;
        if (s_frame.stage_id == 0u) {
            src = &g_bg_sky_idx[(row * TILE_SIZE + y) * LCD_W + col * TILE_SIZE];
        } else {
            src = &strips[y / STRIP_H][(y % STRIP_H) * TILE_SIZE];
        }
        for (x = d->x0; x < d->x1; x++) { *dst++ = pal[src[x]]; }
    }
}

static const Sprite_t *GetObstacleSprite(uint8_t type)
{
    switch (type) {
    case OBS_BALLOON:    return &g_spr_obs_balloon;
    case OBS_PLANET:     return &g_spr_obs_planet;
    case OBS_RAINBOW:    return &g_spr_obs_rainbow;
    case OBS_BIGCLOUD:   return &g_spr_obs_bigcloud;
    case OBS_J_LADYBIRD: return &g_spr_obs_j_ladybird;
    case OBS_J_VINE:     return &g_spr_obs_j_vine;
    case OBS_J_TREE:     return &g_spr_obs_j_tree;
    case OBS_J_STUMP:    return &g_spr_obs_j_stump;
    case OBS_J_WINDMILL: return &g_spr_obs_j_windmill;
    case OBS_D_CACTUS:   return &g_spr_obs_d_cactus;
    case OBS_D_CHEST:    return &g_spr_obs_d_chest;
    case OBS_D_REDBOX:   return &g_spr_obs_d_redbox;
    case OBS_D_SKULL:    return &g_spr_obs_d_skull;
    case OBS_D_ROCKS:    return &g_spr_obs_d_rocks;
    case OBS_S_STARFISH: return &g_spr_obs_s_starfish;
    case OBS_S_YFISH:    return &g_spr_obs_s_yfish;
    case OBS_S_OFISH:    return &g_spr_obs_s_ofish;
    case OBS_S_CHEST:    return &g_spr_obs_s_chest;
    case OBS_S_CORAL:    return &g_spr_obs_s_coral;
    default:             return &g_spr_obs_smcloud;
    }
}

static void DrawObstaclesInTile(int16_t tx0, int16_t ty0)
{
    uint8_t i;

    for (i = 0u; i < GAME_MAX_OBSTACLES; i++) {
        const Obstacle_t *o = &s_frame.obstacles[i];
        const Sprite_t *spr;
        int16_t cx, cy, sx, sy, sw, sh;

        if (!o->active) {
            continue;
        }
        GameCore_GetObstacleCenter(o, &cx, &cy);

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

        if (s_frame.target_obs == (int8_t)i) {
            int16_t bob = (((s_frame.anim_tick / 8u) & 1u) != 0u) ? -2 : 0;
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
        return (((s_frame.anim_tick / 14u) & 1u) != 0u) ? &g_spr_carrot_hp10_1 : &g_spr_carrot_hp10_0;
    }
    if (hp >= 8u) { return &g_spr_carrot_hp8; }
    if (hp >= 6u) { return &g_spr_carrot_hp6; }
    if (hp >= 4u) { return &g_spr_carrot_hp4; }
    if (hp >= 2u) { return &g_spr_carrot_hp2; }
    return &g_spr_carrot_hp1;
}

static void DrawBigCarrotAndHpInTile(int16_t tx0, int16_t ty0)
{
    const StageDef_t *st = GameCore_GetStage(s_frame.stage_id);
    const Sprite_t *cspr;
    int16_t shake_x = 0;
    int16_t cx = st->carrot_x;
    int16_t cy = st->carrot_y;
    int16_t hx = st->hp_x;
    int16_t hy = st->hp_y;
    int16_t bx0 = (cx < hx) ? cx : hx;
    int16_t by0 = (cy < hy) ? cy : hy;
    int16_t bx1 = ((int16_t)(cx + BIG_CARROT_W) > (int16_t)(hx + CARROT_HP_W))
                  ? (int16_t)(cx + BIG_CARROT_W) : (int16_t)(hx + CARROT_HP_W);
    int16_t by1 = ((int16_t)(cy + BIG_CARROT_H) > (int16_t)(hy + CARROT_HP_H))
                  ? (int16_t)(cy + BIG_CARROT_H) : (int16_t)(hy + CARROT_HP_H);
    char hp_str[4];
    int16_t tw;
    uint8_t low_hp;

    /* Fast reject if tile does not overlap Giant Carrot OR adjacent HP capsule */
    if ((tx0 + s_vp_w <= bx0 - 2) || (tx0 >= bx1 + 2) ||
        (ty0 + s_vp_h <= by0 - 2) || (ty0 >= by1 + 2)) {
        return;
    }

    cspr = GetCarrotHpSprite(s_frame.carrot_hp);
    if (s_frame.hurt_flash_ticks > 0u) {
        shake_x = ((s_frame.hurt_flash_ticks & 1u) != 0u) ? -2 : 2;
    }
    VpBlitSprite(cspr, (int16_t)(cx + shake_x), cy);

    /* Authentic Pink White-Bordered HP Capsule right next to the Carrot */
    if ((tx0 + s_vp_w > hx - 2) && (tx0 < hx + CARROT_HP_W + 2) &&
        (ty0 + s_vp_h > hy - 2) && (ty0 < hy + CARROT_HP_H + 2)) {
        low_hp = (s_frame.carrot_hp <= 3u) ? 1u : 0u;
        /* Soft drop shadow */
        VpFillRect(hx + 2, hy + CARROT_HP_H, CARROT_HP_W - 4, 1, COL_TEAL_SHAD);
        /* Crisp white capsule rim + glossy pink fill */
        VpDrawRoundedRect(hx, hy, CARROT_HP_W, CARROT_HP_H,
                          low_hp ? COL_SELL_MAIN : COL_PINK_MAIN,
                          WHITE,
                          low_hp ? COL_SELL_HI : COL_PINK_HI,
                          low_hp ? COL_SELL_SH : COL_PINK_SH);
        /* Inner glossy yellow heart badge */
        VpFillDisc((int16_t)(hx + 9), (int16_t)(hy + 8), 5, RGB565(255, 246, 178), 0, 0u);
        VpBlitSprite(&g_spr_ico_heart, (int16_t)(hx + 3), (int16_t)(hy + 2));
        /* Crisp white HP number */
        sprintf(hp_str, "%u", (unsigned int)s_frame.carrot_hp);
        tw = (int16_t)Text5x7Width(hp_str, 1u);
        VpDrawText5x7((int16_t)(hx + 16 + (20 - tw) / 2),
                      (int16_t)(hy + 5),
                      hp_str, WHITE, 1u, COL_PINK_TEXTSH, 1u);
    }
}

static void DrawSelectedRangeOverlayInTile(void)
{
    int8_t tidx;
    const Tower_t *t;
    int16_t rcx, rcy, rr;
    int32_t rr_sq, r_in_sq, r_out_sq;
    int16_t tx0, ty0, lx, ly;

    if ((s_frame.sel_col < 0) || (s_frame.sel_row < 0)) {
        return;
    }
    tidx = s_frame.tower_at[s_frame.sel_row][s_frame.sel_col];
    if (tidx < 0) {
        return;
    }
    t = &s_frame.towers[tidx];
    if (!t->active) {
        return;
    }

    rcx = (int16_t)((uint16_t)s_frame.sel_col * TILE_SIZE + (TILE_SIZE / 2u));
    rcy = (int16_t)((uint16_t)MAP_Y_START + (uint16_t)s_frame.sel_row * TILE_SIZE + (TILE_SIZE / 2u));
    rr  = (int16_t)GameCore_GetTowerRange((TowerType_t)t->type, t->level);

    tx0 = s_vp_x;
    ty0 = s_vp_y;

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

    if ((t == 0) || !t->active || (t->type >= TOWER_COUNT)) {
        return;
    }

    if (!t->level || t->level > GAME_MAX_LEVEL) { return; }
    spr = s_art[t->type].level[t->level - 1u];
    if (t->type == TOWER_BOTTLE) {
        flip_x = (t->aim_dx < 0) ? 1u : 0u;
        flip_y = (t->aim_dy > 0) ? 1u : 0u;
        if (GameCore_TowerRecoil(t)) {
            recoil_x = flip_x ? 1 : -1;
            recoil_y = flip_y ? -1 : 1;
        }
    } else if (t->type == TOWER_CANNON) {
        flip_x = (t->aim_dx > 0) ? 1u : 0u;
        flip_y = (t->aim_dy > 0) ? 1u : 0u;
        if (GameCore_TowerRecoil(t)) {
            recoil_x = flip_x ? -1 : 1;
            recoil_y = flip_y ? -1 : 1;
        }
    }

    if (spr != 0) {
        VpBlitSpriteEx(spr, tx0 + recoil_x, ty0 + recoil_y, flip_x, flip_y, 0u);
    }

    if (t->level >= 2u) {
        VpBlitSprite(&g_spr_ico_star9, tx0 + 22, ty0 + 1);
        if (t->level == GAME_MAX_LEVEL) {
            VpBlitSprite(&g_spr_ico_star9, tx0 + 13, ty0 + 1);
        }
    }
}

static void DrawMonstersInTile(int16_t tx0, int16_t ty0)
{
    uint8_t i;

    for (i = 0u; i < GAME_MAX_MONSTERS; i++) {
        const Monster_t *m = &s_frame.monsters[i];
        const Sprite_t *spr;
        int16_t mx, my, sw, sh;
        int16_t bw, bx, by, fw;
        int16_t bob_y = 0;
        uint8_t phase;
        uint16_t hp_col, hp_hi;

        if (!m->active) {
            continue;
        }
        mx = (int16_t)(m->x100 / 100);
        my = (int16_t)(m->y100 / 100);
        if ((mx < tx0 - 28) || (mx > tx0 + s_vp_w + 28) ||
            (my < ty0 - 28) || (my > ty0 + s_vp_h + 28)) {
            continue;
        }

        phase = (uint8_t)(((s_frame.anim_tick / 5u) + m->id) & 1u);
        if (m->type == MON_BOSS) {
            if (s_frame.theme_id == THEME_JUNGLE) {
                spr = &g_spr_mon_j_pirate;
                bob_y = phase ? -1 : 0;
            } else if (s_frame.theme_id == THEME_DESERT) {
                spr = &g_spr_mon_d_mummy;
                bob_y = phase ? -1 : 0;
            } else if (s_frame.theme_id == THEME_DEEPSEA) {
                spr = &g_spr_mon_s_crab;
                bob_y = phase ? -1 : 0;
            } else {
                spr = phase ? &g_spr_mon_boss1 : &g_spr_mon_boss0;
            }
        } else if (m->type == MON_FAST) {
            if (s_frame.theme_id == THEME_DESERT) {
                spr = &g_spr_mon_d_horns;
                bob_y = phase ? -1 : 0;
            } else {
                spr = phase ? &g_spr_mon_fast1 : &g_spr_mon_fast0;
            }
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

        VpBlitSpriteEx(spr, (int16_t)(mx - sw / 2), (int16_t)(my - sh / 2 + bob_y),
                       m->face_left, 0u, (m->slow_ticks > 0u) ? 1u : 0u);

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

static void DrawBeam(const Beam_t *b)
{
    int16_t x = b->x0, y = b->y0;
    int16_t sx = (x < b->x1) ? 1 : -1;
    int16_t sy = (y < b->y1) ? 1 : -1;
    int16_t dx = (int16_t)((b->x1 - x) * sx);
    int16_t dy = (int16_t)((y - b->y1) * sy);
    int16_t err = dx + dy;
    if (((x + 1 < s_vp_x) && (b->x1 + 1 < s_vp_x)) ||
        ((y + 1 < s_vp_y) && (b->y1 + 1 < s_vp_y)) ||
        ((x - 1 >= s_vp_x + s_vp_w) && (b->x1 - 1 >= s_vp_x + s_vp_w)) ||
        ((y - 1 >= s_vp_y + s_vp_h) && (b->y1 - 1 >= s_vp_y + s_vp_h))) { return; }
    for (;;) {
        int16_t twice = (int16_t)(2 * err);
        if (dx > -dy) {
            VpPutPixel(x, y - 1, b->color);
            VpPutPixel(x, y + 1, b->color);
        } else {
            VpPutPixel(x - 1, y, b->color);
            VpPutPixel(x + 1, y, b->color);
        }
        VpPutPixel(x, y, WHITE);
        if ((x == b->x1) && (y == b->y1)) { break; }
        if (twice >= dy) { err += dy; x += sx; }
        if (twice <= dx) { err += dx; y += sy; }
    }
}

static void DrawBulletsAndEffectsInTile(int16_t tx0, int16_t ty0)
{
    uint8_t i;

    for (i = 0u; i < GAME_MAX_BULLETS; i++) {
        const Bullet_t *b = &s_frame.bullets[i];
        int16_t bx, by;

        if (!b->active) {
            continue;
        }
        bx = (int16_t)(b->x100 / 100);
        by = (int16_t)(b->y100 / 100);
        if ((bx < tx0 - 6) || (bx > tx0 + s_vp_w + 6) ||
            (by < ty0 - 6) || (by > ty0 + s_vp_h + 6)) {
            continue;
        }

        if (b->tower_type == TOWER_FISHBONE) {
            VpFillDisc(bx, by, 4, WHITE, 1, COL_TEAL_BD);
            VpFillRect(bx - 2, by - 1, 5, 3, COL_PINK_MAIN);
        } else if (b->tower_type == TOWER_ICE) {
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

    for (i = 0u; i < GAME_MAX_BEAMS; i++) {
        const Beam_t *b = &s_frame.beams[i];
        if (b->ticks_left) { DrawBeam(b); }
    }
    for (i = 0u; i < GAME_MAX_EFFECTS; i++) {
        const Effect_t *ef = &s_frame.effects[i];
        int16_t ex, ey, r, dy, dx, x0, x1, y0, y1;
        int32_t r_hi, r_lo, r_in;

        if (!ef->active) {
            continue;
        }
        ex = ef->x;
        ey = ef->y;
        r = GameCore_EffectRadius(ef);
        x0 = (int16_t)(tx0 - ex);
        x1 = (int16_t)(x0 + s_vp_w);
        y0 = (int16_t)(ty0 - ey);
        y1 = (int16_t)(y0 + s_vp_h);
        if (x0 < -r - 1) { x0 = -r - 1; }
        if (y0 < -r - 1) { y0 = -r - 1; }
        if (x1 > r + 2) { x1 = r + 2; }
        if (y1 > r + 2) { y1 = r + 2; }
        if ((x1 <= x0) || (y1 <= y0)) { continue; }

        r_hi = (int32_t)(r + 1) * (int32_t)(r + 1);
        r_lo = (int32_t)(r - 2) * (int32_t)(r - 2);
        r_in = (int32_t)(r / 2) * (int32_t)(r / 2);

        for (dy = y0; dy < y1; dy++) {
            uint16_t *dst = &s_tile_buf[(ey + dy - ty0) * s_vp_w + (ex + x0 - tx0)];
            int32_t dy2 = (int32_t)dy * dy;
            for (dx = x0; dx < x1; dx++, dst++) {
                int32_t d2 = (int32_t)dx * dx + dy2;
                if ((d2 <= r_hi) && (d2 >= r_lo)) {
                    *dst = HalfBlend565(*dst, ef->color);
                } else if ((d2 < r_in) && (ef->ticks_left >= 4u)) {
                    *dst = HalfBlend565(*dst, WHITE);
                }
            }
        }
    }
}

/* -------------------------------------------------------------------------
 * Floating Near-Tile Build & Upgrade/Sell Context Popup (No Bottom Bar!)
 * ------------------------------------------------------------------------- */
/* Numeric glyphs have a fixed advance of 9 (HUD) or 7 (price). */
static void VpDigits(int16_t x, int16_t y, const char *text, uint16_t color, uint8_t big)
{
    int16_t w = big ? 8 : 6;
    int16_t h = big ? 13 : 9;
    const uint8_t *font = big ? s_big_digits : s_price_digits;
    if (y >= s_vp_y + s_vp_h || y + h <= s_vp_y) { return; }
    while (*text) {
        int16_t digit = (int16_t)(*text++ - '0');
        if (digit >= 0 && digit <= 9 && x < s_vp_x + s_vp_w && x + w > s_vp_x) {
            int16_t i, j;
            for (i = 0; i < h; i++) {
                uint8_t bits = font[digit * h + i];
                for (j = 0; j < w; j++) {
                    if (bits & (0x80u >> j)) { VpPutPixel(x + j, y + i, color); }
                }
            }
        }
        x = (int16_t)(x + w + 1);
    }
}

/* Scale each 32-pixel map cell independently. Reuse the menu palette,
 * index buffer and tile buffer, leaving the in-game strip cache untouched. */
static void DrawStageMap(uint8_t id, const StageDef_t *stage)
{
    uint8_t row, col, k;
    uint8_t scr = (uint8_t)(UI_SCR_MAP_SKY_1 + id);
    uint8_t ready = (uint8_t)(id && UiFlash_IsReady() && UiFlash_ReadScreenPalette(scr, s_ui_pal));
    const uint16_t *pal = id ? s_ui_pal : g_bg_sky_pal;
    for (row = 0; row < SCREEN_ROWS; row++) {
        uint16_t src_h = (row < GRID_ROWS) ? TILE_SIZE : SKIRT_TILE_H;
        int16_t h = (row < GRID_ROWS) ? 18 : STAGE_MAP_H - 18 * GRID_ROWS;
        for (col = 0; col < GRID_COLS; col++) {
            int16_t x, y;
            VpBegin(STAGE_MAP_X + col * 18, STAGE_MAP_Y + row * 18, 18, h);
            if (!id || (ready && UiFlash_ReadMapRows(scr, col, row, 0u, s_ui_idx_buf, src_h * TILE_SIZE))) {
                for (y = 0; y < h; y++) {
                    uint16_t sy = (uint16_t)(((2 * y + 1) * src_h) / (2 * h));
                    const uint8_t *src = id ? &s_ui_idx_buf[sy * TILE_SIZE] :
                        &g_bg_sky_idx[(row * TILE_SIZE + sy) * LCD_W + col * TILE_SIZE];
                    for (x = 0; x < 18; x++) {
                        s_tile_buf[18*y+x] = pal[src[(2*x + 1) * 32 / 36]];
                    }
                }
            } else {
                uint16_t color = COL_TEAL_DARK;
                for (k = 0; k < stage->path_len; k++) {
                    if (stage->path_col[k] == col && stage->path_row[k] == row) { color = COL_CREAM_BG; }
                }
                VpFillRect(s_vp_x, s_vp_y, 18, h, color);
            }
            /* Start sign and goal use the same endpoints as the monsters. */
            for (k = 0; k < 2; k++) {
                uint8_t idx = k ? (uint8_t)(stage->path_len - 1u) : 0u;
                if (stage->path_col[idx] == col && stage->path_row[idx] == row) {
                    const Sprite_t *sp = k ? &g_spr_carrot_hp10_0 : &g_spr_sign_start;
                    for (y = 0; y < h; y++) {
                        for (x = 0; x < 18; x++) {
                            uint16_t c = sp->pixels[(y * sp->h / h) * sp->w + x * sp->w / 18];
                            if (c > SPR_KEY_SHADOW) { s_tile_buf[y*18+x] = c; }
                        }
                    }
                }
            }
            VpFlush();
        }
    }
}

/* Both control shapes are capsules, with the arrow mirrored for Back. */
static void StageButton(int16_t cx, int16_t cy, int16_t w, int16_t h,
                        const uint8_t *pixels, const uint16_t *palette, uint8_t flip)
{
    int16_t i, j;
    int16_t r = h / 2;
    int16_t x0 = cx - w / 2, y0 = cy - r;
    if (y0 + h <= s_vp_y || y0 >= s_vp_y+s_vp_h ||
        x0 + w <= s_vp_x || x0 >= s_vp_x+s_vp_w) { return; }
    for (j = 0; j < h; j++) {
        int16_t dy = j-r;
        if (y0 + j < s_vp_y || y0 + j >= s_vp_y+s_vp_h) { continue; }
        for (i = 0; i < w; i++) {
            int16_t dx = (i < r) ? r-i : (i > w-r ? i-(w-r) : 0);
            int16_t p = (int16_t)(j*w + (flip ? w-1-i : i));
            uint8_t pair = pixels[p / 2];
            if (dx*dx + dy*dy <= r*r) {
                VpPutPixel(x0+i, y0+j, palette[(p & 1) ? pair & 15u : pair >> 4]);
            }
        }
    }
}

static void DrawStageSelect(void)
{
    static const Sprite_t * const decor[GAME_THEME_COUNT][2] = {
        { &g_spr_obs_rainbow, &g_spr_obs_balloon },
        { &g_spr_obs_j_tree, &g_spr_obs_j_ladybird },
        { &g_spr_obs_d_cactus, &g_spr_obs_d_chest },
        { &g_spr_obs_s_coral, &g_spr_obs_s_starfish }
    };
    uint8_t id = GameCore_SelectedStage(&s_frame);
    const StageDef_t *st = GameCore_GetStage(id);
    char num[4], waves[12], gold[8];
    int16_t sx, sy;
    uint8_t i;
    sprintf(num, "%02u", (unsigned int)(st->stage_in_theme + 1u));
    sprintf(gold, "%u", (unsigned int)st->start_gold);
    sprintf(waves, "%u WAVES", (unsigned int)GAME_TOTAL_WAVES);
    for (sy = 0; sy < (int16_t)LCD_H; sy += 32) {
        int16_t sh = (int16_t)((sy + 32 > (int16_t)LCD_H) ? (int16_t)LCD_H - sy : 32);
        for (sx = 0; sx < (int16_t)LCD_W; sx += 32) {
            int16_t x, y;
            uint16_t *p = s_tile_buf;
            if (sx >= STAGE_MAP_X && sx+32 <= STAGE_MAP_X+STAGE_MAP_W &&
                sy >= STAGE_MAP_Y && sy+sh <= STAGE_MAP_Y+STAGE_MAP_H) { continue; }
            VpBegin(sx, sy, 32, sh);
            for (y = sy; y < sy + sh; y++) {
                for (x = sx; x < sx + 32; x++) {
                    int16_t dx = x-160, dy = y-112;
                    int16_t v = (int16_t)(36 - ((dx*dx + dy*dy) >> 10));
                    if (v < 0) { v = 0; }
                    v = (int16_t)(v + ((x*13 + y*7 + x*y) & 3));
                    *p++ = RGB565(7 + v, 22 + v*2, 36 + v*2);
                }
            }
            VpFillRect(0, 0, 320, 23, RGB565(18,54,78));
            VpFillRect(0, 22, 320, 1, RGB565(56,99,121));
            VpBlitSprite(&g_spr_ico_back, 19, 5);
            MenuInk(s_stage_title, 102, 3, 116, 16, WHITE, 0, 0);
            VpDrawText5x7(109, 29, st->name_short, COL_CYAN_TXT, 1u, COL_TEAL_SHAD, 1u);
            VpDrawText5x7(191, 29, waves, WHITE, 1u, COL_TEAL_SHAD, 1u);
            VpDrawRoundedRect(66, 40, 188, 132, WHITE, COL_CREAM_BG, WHITE, COL_CREAM_SH);
            if (st->stage_in_theme) {
                StageButton(32, 105, 34, 34, s_stage_arrow_idx, s_stage_arrow_pal, 1u);
            }
            if (st->stage_in_theme + 1u < GAME_STAGES_PER_THEME) {
                StageButton(288, 105, 34, 34, s_stage_arrow_idx, s_stage_arrow_pal, 0u);
            }
            for (i = 0; i < st->tower_count; i++) {
                int16_t cx = (int16_t)(160 + (2*i + 1 - st->tower_count)*16);
                VpFillDisc(cx, 189, 12, COL_UP_MAIN, 1, WHITE);
                VpBlitSprite(s_art[st->tower_types[i]].icon, cx-9, 180);
            }
            VpBlitSprite(decor[st->theme_id][0], 4, 206);
            VpBlitSprite(decor[st->theme_id][1], 277, 205);
            VpBlitSprite(&g_spr_ico_coin, 53, 213);
            VpDigits(71, 217, gold, COL_GOLD_TXT, 0u);
            StageButton(160, STAGE_PLAY_Y + 15, 102, 30, s_stage_play_idx, s_stage_play_pal, 0u);
            if (s_stats.stage_cleared[id]) {
                VpBlitSprite(&g_spr_ico_star, 222, 215);
                VpDrawText5x7(237, 218, "CLEAR", COL_GOLD_TXT, 1u, COL_TEAL_SHAD, 1u);
            }
            VpFlush();
        }
    }
    DrawStageMap(id, st);
    VpBegin(74, 26, 29, 29);
    VpFillRect(74, 26, 29, 29, COL_PINK_SH);
    VpDrawRoundedRect(74, 26, 29, 29, COL_PINK_MAIN, COL_PINK_TEXTSH, COL_PINK_HI, COL_PINK_SH);
    VpDigits(80, 34, num, WHITE, 1u);
    VpFlush();
}

static void DrawPopupBuildCard(const UiRect_t *r, uint8_t affordable,
                               const TowerArt_t *art, const char *cost_str)
{
    int16_t cx = (int16_t)(r->x + 20);
    int16_t cy = (int16_t)(r->y + 19);
    int16_t tw = (int16_t)(7u * strlen(cost_str) - 1u);
    uint16_t rim = affordable ? WHITE : COL_LCK_HI;
    uint16_t price = affordable ? COL_SPD_2X_HI : COL_LCK_SH;
    VpFillDisc(cx, cy + 1, 19, COL_TEAL_SHAD, 0, 0u);
    VpFillDisc(cx, cy, 19, rim, 0, 0u);
    VpFillDisc(cx, cy, 17, affordable ? COL_BACK_SH : COL_LCK_SH, 0, 0u);
    VpFillDisc(cx, cy + 2, 15, affordable ? COL_BACK_HI : COL_LCK_HI, 0, 0u);
    VpBlitSprite(art->level[0], cx - 16, cy - 16);
    VpDrawRoundedRect(r->x, r->y + 35, 40, 14, price,
                      affordable ? COL_SPD_2X_BD : COL_LCK_BD, rim,
                      affordable ? COL_SPD_2X : COL_LCK_MAIN);
    VpFillDisc(r->x + 8, r->y + 42, 5, COL_SPD_2X, 1, COL_SPD_2X_BD);
    VpFillRect(r->x + 7, r->y + 39, 2, 5, WHITE);
    VpDigits((int16_t)(cx + 6 - tw / 2), r->y + 38, cost_str,
             affordable ? COL_BROWN_TXT : WHITE, 0u);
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

static void DrawPopupFocusRect(const UiRect_t *r)
{
    int16_t x0 = (int16_t)(r->x - 1);
    int16_t y0 = (int16_t)(r->y - 1);
    int16_t w  = (int16_t)(r->w + 2);
    int16_t h  = (int16_t)(r->h + 2);
    int16_t x1 = (int16_t)(x0 + w - 1);
    int16_t y1 = (int16_t)(y0 + h - 1);

    VpFillRect(x0, y0, w, 2, COL_SPD_2X);
    VpFillRect(x0, y1 - 1, w, 2, COL_SPD_2X);
    VpFillRect(x0, y0, 2, h, COL_SPD_2X);
    VpFillRect(x1 - 1, y0, 2, h, COL_SPD_2X);

    VpPutPixel(x0, y0, WHITE);
    VpPutPixel(x1, y0, WHITE);
    VpPutPixel(x0, y1, WHITE);
    VpPutPixel(x1, y1, WHITE);
}

static void DrawGamepadCursorInTile(int16_t tx0, int16_t ty0, uint8_t col, uint8_t row)
{
    uint16_t main_c;
    int16_t k;

    if ((row >= GRID_ROWS) || (s_frame.gp_active == 0u) ||
        (s_frame.gp_col != (int8_t)col) || (s_frame.gp_row != (int8_t)row)) {
        return;
    }

    main_c = ((s_map[row][col] == TILE_GRASS) || (s_frame.obs_at[row][col] >= 0))
             ? COL_SPD_2X : COL_SELL_MAIN;

    /* Outer 1px dark contrast border for the 4 corner L-brackets (9px arms) */
    for (k = 0; k < 9; k++) {
        VpPutPixel(tx0 + k,      ty0,      COL_TEAL_BD);
        VpPutPixel(tx0,          ty0 + k,  COL_TEAL_BD);
        VpPutPixel(tx0 + 31 - k, ty0,      COL_TEAL_BD);
        VpPutPixel(tx0 + 31,     ty0 + k,  COL_TEAL_BD);
        VpPutPixel(tx0 + k,      ty0 + 31, COL_TEAL_BD);
        VpPutPixel(tx0,          ty0 + 31 - k, COL_TEAL_BD);
        VpPutPixel(tx0 + 31 - k, ty0 + 31, COL_TEAL_BD);
        VpPutPixel(tx0 + 31,     ty0 + 31 - k, COL_TEAL_BD);
    }

    /* Inner 2px bright cursor brackets */
    for (k = 1; k < 9; k++) {
        VpPutPixel(tx0 + k,      ty0 + 1,  main_c);
        VpPutPixel(tx0 + k,      ty0 + 2,  main_c);
        VpPutPixel(tx0 + 1,      ty0 + k,  main_c);
        VpPutPixel(tx0 + 2,      ty0 + k,  main_c);

        VpPutPixel(tx0 + 31 - k, ty0 + 1,  main_c);
        VpPutPixel(tx0 + 31 - k, ty0 + 2,  main_c);
        VpPutPixel(tx0 + 30,     ty0 + k,  main_c);
        VpPutPixel(tx0 + 29,     ty0 + k,  main_c);

        VpPutPixel(tx0 + k,      ty0 + 30, main_c);
        VpPutPixel(tx0 + k,      ty0 + 29, main_c);
        VpPutPixel(tx0 + 1,      ty0 + 31 - k, main_c);
        VpPutPixel(tx0 + 2,      ty0 + 31 - k, main_c);

        VpPutPixel(tx0 + 31 - k, ty0 + 30, main_c);
        VpPutPixel(tx0 + 31 - k, ty0 + 29, main_c);
        VpPutPixel(tx0 + 30,     ty0 + 31 - k, main_c);
        VpPutPixel(tx0 + 29,     ty0 + 31 - k, main_c);
    }

    /* Crisp white corner accents */
    VpPutPixel(tx0 + 1,  ty0 + 1,  WHITE);
    VpPutPixel(tx0 + 30, ty0 + 1,  WHITE);
    VpPutPixel(tx0 + 1,  ty0 + 30, WHITE);
    VpPutPixel(tx0 + 30, ty0 + 30, WHITE);
}

static void DrawFloatingPopupInTile(int16_t tx0, int16_t ty0)
{
    PopupLayout_t pop;

    if ((s_frame.sel_col < 0) || (s_frame.sel_row < 0)) {
        return;
    }

    pop = s_popup;
    if (!pop.active) {
        return;
    }

    if ((tx0 + s_vp_w <= pop.bounds.x) || (tx0 >= pop.bounds.x + pop.bounds.w) ||
        (ty0 + s_vp_h <= pop.bounds.y) || (ty0 >= pop.bounds.y + pop.bounds.h)) {
        return;
    }

    if (!pop.is_tower) {
        const StageDef_t *st = GameCore_GetStage(s_frame.stage_id);
        uint8_t slot;
        for (slot = 0u; slot < st->tower_count; slot++) {
            const UiRect_t *btn = &pop.btn[slot];
            TowerType_t type = (TowerType_t)st->tower_types[slot];
            uint16_t cost = GameCore_GetBuildCost(type);
            char price[6];
            if ((btn->x >= tx0 + s_vp_w) || (btn->x + btn->w <= tx0)) { continue; }
            sprintf(price, "%u", (unsigned int)cost);
            DrawPopupBuildCard(btn, (uint8_t)(s_frame.gold >= cost), &s_art[type], price);
        }
        if ((s_frame.gp_active != 0u) && (s_frame.gp_popup_idx < st->tower_count)) {
            DrawPopupFocusRect(&pop.btn[s_frame.gp_popup_idx]);
        }
    } else {
        int8_t tidx = s_frame.tower_at[pop.row][pop.col];
        if (tidx >= 0) {
            const Tower_t *t = &s_frame.towers[tidx];
            uint16_t up_cost = GameCore_GetUpgradeCost((TowerType_t)t->type, t->level);
            uint16_t refund = GameCore_GetSellRefund(t);
            char lbl_up[8];
            char lbl_sell[8];

            if (t->level >= GAME_MAX_LEVEL) {
                DrawPopupActionBadge(&pop.btn[0], COL_LCK_MAIN, COL_LCK_HI, COL_LCK_SH, 0, "MAX", 0u);
                VpDrawText5x7((int16_t)(pop.btn[0].x + 10), (int16_t)(pop.btn[0].y + 11), "LV3", WHITE, 1u, COL_LCK_BD, 1u);
            } else {
                uint8_t can_up = (s_frame.gold >= up_cost) ? 1u : 0u;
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
            if ((s_frame.gp_active != 0u) && (s_frame.gp_popup_idx < 2u)) {
                DrawPopupFocusRect(&pop.btn[s_frame.gp_popup_idx]);
            }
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
    int16_t bob = (int16_t)((((s_frame.anim_tick / 6u) & 1u) != 0u) ? -3 : 0);
    int16_t spot_cx = (int16_t)((uint16_t)TUT_SPOT_COL * TILE_SIZE + (TILE_SIZE / 2u));
    int16_t spot_cy = (int16_t)((uint16_t)MAP_Y_START + (uint16_t)TUT_SPOT_ROW * TILE_SIZE + (TILE_SIZE / 2u));

    if (s_frame.tut_step == TUT_NONE) {
        return;
    }

    /* 1. Left-side animated target highlight + blue arrow + tapping glove */
    if ((tx0 < 164) && (ty0 + s_vp_h > 64) && (ty0 < 204)) {
        if (s_frame.tut_step == TUT_TAP_SPOT) {
            /* Pulsing glow circle on (2,3) */
            int16_t pr = (int16_t)(16 + ((((s_frame.anim_tick / 6u) & 1u) != 0u) ? 2 : 0));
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
        } else if (s_frame.tut_step == TUT_PICK_TOWER) {
            PopupLayout_t pop;
            pop = s_popup;
            if (pop.active) {
                VpBlitSprite(&g_spr_ico_hand, (int16_t)(pop.btn[0].x + 18 - bob), (int16_t)(pop.btn[0].y + 19 - bob));
            }
        } else if (s_frame.tut_step == TUT_TAP_TOWER) {
            DrawDiagonalBlueArrow((int16_t)(spot_cx + 12 + bob), (int16_t)(spot_cy - 12 - bob));
            VpBlitSprite(&g_spr_ico_hand, (int16_t)(spot_cx + 4 - bob), (int16_t)(spot_cy + 10 - bob));
        } else if (s_frame.tut_step == TUT_UPGRADE) {
            PopupLayout_t pop;
            pop = s_popup;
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

        if ((s_frame.tut_step == TUT_TAP_SPOT) || (s_frame.tut_step == TUT_PICK_TOWER)) {
            VpBlitSprite(&g_spr_bottle_lv1, (int16_t)(icx - 16), (int16_t)(icy - 16));
            if (s_frame.tut_step == TUT_TAP_SPOT) {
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
            if (s_frame.tut_step == TUT_TAP_TOWER) {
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
    uint8_t ticks = s_frame.countdown_ticks;
    uint16_t sweep_ang;
    const char *txt;
    uint8_t scale;
    int16_t tw, th;

    if ((ticks == 0u) || (s_frame.tut_step != TUT_NONE)) {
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

/* The menu is decoded only on open or when its selection changes. */
static void DrawPauseMenuInTile(void)
{
    int16_t x, y;
    uint16_t *p = s_tile_buf;
    for (y = s_vp_y; y < s_vp_y + s_vp_h; y++) {
        int16_t py = (int16_t)(y - 47);
        for (x = s_vp_x; x < s_vp_x + s_vp_w; x++, p++) {
            int16_t px = (int16_t)(x - 92);
            uint16_t color = 0u;
            if (((uint16_t)px < 136u) && ((uint16_t)py < 170u)) {
                uint8_t pair = s_panel_idx[py * 68 + px / 2];
                uint8_t idx = (uint8_t)((px & 1) ? (pair & 15u) : (pair >> 4));
                color = s_panel_pal[(py / 8) * 16 + idx];
            }
            *p = color ? color : (uint16_t)((*p & 0xF7DEu) >> 1);
        }
    }
    if (s_frame.gp_active) {
        int16_t cy = (int16_t)(PAUSE_BTN_Y + PAUSE_BTN_STEP * s_frame.pause_choice + PAUSE_BTN_H / 2);
        VpBlitSprite(&g_spr_ico_star9, PAUSE_BTN_X - 10, cy - 4);
    }
}

static void GameRender_DrawTile(uint8_t col, uint8_t row)
{
    int16_t tx0 = (int16_t)((uint16_t)col * TILE_SIZE);
    int16_t ty0 = (int16_t)((uint16_t)MAP_Y_START + (uint16_t)row * TILE_SIZE);
    const DirtyRect_t *d = &s_frame.dirty_tile[row][col];
    uint8_t ttype = (row < GRID_ROWS) ? s_map[row][col] : TILE_GRASS;
    int8_t tidx = (row < GRID_ROWS) ? s_frame.tower_at[row][col] : -1;

    VpBegin(tx0 + d->x0, ty0 + d->y0, d->x1 - d->x0, d->y1 - d->y0);
    CopyStageBaseTileToBuf(col, row, d);
    DrawSelectedRangeOverlayInTile();

    if ((row < GRID_ROWS) && (ttype == TILE_START)) {
        VpBlitSprite(&g_spr_sign_start, tx0, ty0 - 2);
    }

    DrawObstaclesInTile(s_vp_x, s_vp_y);

    if (tidx >= 0) {
        DrawTowerInTile(&s_frame.towers[tidx], tx0, ty0);
    }

    /* Giant 52x60 Carrot + adjacent pink HP pill */
    DrawBigCarrotAndHpInTile(s_vp_x, s_vp_y);

    if ((row < GRID_ROWS) && (s_frame.sel_col == (int8_t)col) && (s_frame.sel_row == (int8_t)row)) {
        if (tidx < 0) {
            VpBlitSprite(&g_spr_build_slot, tx0, ty0);
            VpFillRect(tx0 + 10, ty0 + 15, 13, 3, WHITE);
            VpFillRect(tx0 + 15, ty0 + 10, 3, 13, WHITE);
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

    if (!s_frame.pause_menu) { DrawGamepadCursorInTile(tx0, ty0, col, row); }

    DrawMonstersInTile(s_vp_x, s_vp_y);
    DrawBulletsAndEffectsInTile(s_vp_x, s_vp_y);
    DrawFloatingPopupInTile(s_vp_x, s_vp_y);
    DrawTutorialInTile(s_vp_x, s_vp_y);
    DrawCountdownInTile(s_vp_x, s_vp_y);
    if (s_frame.pause_menu) { DrawPauseMenuInTile(); }

    VpFlush();
}

/* -------------------------------------------------------------------------
 * Authentic Stitched Teal Top HUD & Perf Widget (HP moved beside Carrot!)
 * ------------------------------------------------------------------------- */
static void BeginHudStrip(int16_t x, int16_t width)
{
    int16_t y;
    VpBegin(x, 0, width, (int16_t)HUD_TOP_H);
    for (y = 0; y < (int16_t)HUD_TOP_H; y++) {
        memcpy(&s_tile_buf[y * width], &s_hud_tile[y * 32], width * sizeof(uint16_t));
    }
}

/* The packed HUD buttons already include the matching teal backdrop. */
static void HudButton(int16_t x, int16_t width, const uint16_t *src)
{
    int16_t lo = (s_vp_x > x) ? s_vp_x : x;
    int16_t hi = (int16_t)(s_vp_x + s_vp_w);
    int16_t y;
    if (hi > x + width) { hi = (int16_t)(x + width); }
    if (lo >= hi) { return; }
    for (y = 0; y < (int16_t)HUD_TOP_H; y++) {
        memcpy(&s_tile_buf[y * s_vp_w + lo - s_vp_x], &src[y * width + lo - x],
               (hi - lo) * sizeof(uint16_t));
    }
}

static void GameRender_DrawHudTop(void)
{
    char gold[8], wave[4], total[5];
    int16_t sx;
    uint8_t muted = GameAudio_IsMuted();
    uint8_t vs = (uint8_t)(s_frame.mode == GAME_MODE_VS);
    sprintf(gold, "%u", (unsigned int)s_frame.gold);
    sprintf(wave, "%02u", (unsigned int)(vs ? s_frame.vs_time_left : s_frame.wave));
    sprintf(total, "/%02u", (unsigned int)GAME_TOTAL_WAVES);

    for (sx = 0; sx < HUD_PERF_X; sx += 32) {
        BeginHudStrip(sx, (HUD_PERF_X - sx > 32) ? 32 : (int16_t)(HUD_PERF_X - sx));
        VpBlitSprite(&g_spr_ico_coin, 1, 4);
        if (s_frame.gold < 10000u) {
            VpDigits(18, 6, gold, WHITE, 1u);
        } else {
            VpDrawText5x7(19, 9, gold, WHITE, 1u, COL_TEAL_SHAD, 1u);
        }
        VpDrawRoundedRect(55, 2, 28, 20, COL_TEAL_DARK, COL_TEAL_BD, COL_TEAL_HI, COL_TEAL_BD);
        VpFillRect(68, 3, 1, 18, COL_TEAL_BD);
        VpDigits(60, 6, wave, COL_GOLD_TXT, 1u);
        VpDrawText5x7(86, 3, vs ? "SEC" : total, WHITE, 1u, COL_TEAL_SHAD, 1u);
        VpDrawText5x7(85, 13, vs ? "VS" : "WAVES", WHITE, 1u, COL_TEAL_SHAD, 1u);

        VpDrawRoundedRect(HUD_SPEED_X + 7, 5, 29, 14, COL_TEAL_DARK, COL_TEAL_BD, COL_TEAL_HI, COL_TEAL_BD);
        VpBlitSprite(&g_spr_ico_bolt, HUD_SPEED_X + 1, 3);
        VpDrawText5x7(HUD_SPEED_X + 21, 9, (s_frame.speed_mult == 2u) ? "2X" : "1X",
                      COL_GOLD_TXT, 1u, COL_TEAL_BD, 1u);
        VpBlitSprite((s_frame.state == GAME_STATE_PAUSED) ? &g_spr_ico_play : &g_spr_ico_pause,
                     HUD_PAUSE_X + 4, 3);
        HudButton(HUD_MENU_X + 1, 24, s_hud_menu);
        if (muted) {
            VpDrawRoundedRect(HUD_SOUND_X + 2, 5, 41, 15, COL_LCK_MAIN, COL_LCK_BD, COL_LCK_HI, COL_LCK_SH);
            VpFillDisc(HUD_SOUND_X + 11, 12, 9, COL_LCK_SH, 1, COL_LCK_HI);
            VpDrawText5x7(HUD_SOUND_X + 9, 9, "X", WHITE, 0u, 0u, 1u);
            VpDrawText5x7(HUD_SOUND_X + 23, 9, "OFF", WHITE, 1u, COL_LCK_BD, 1u);
        } else {
            HudButton(HUD_SOUND_X + 2, 42, s_hud_sound);
        }
        VpFlush();
    }
}

static void DrawPerfValues(const char *top, const char *bottom)
{
    int16_t sx;
    uint16_t dot = s_frame.wifi_ready ? RGB565(92, 248, 118) : RGB565(120, 150, 170);
    if (GAME_IS_MENU_STATE(s_frame.state)) { return; }
    for (sx = HUD_PERF_X; sx < (int16_t)LCD_W; sx += 32) {
        int16_t sw = (int16_t)((int16_t)LCD_W - sx);
        BeginHudStrip(sx, (sw > 32) ? 32 : sw);
        VpDrawRoundedRect(HUD_PERF_X, 1, 64, 22, COL_TEAL_BD, COL_TEAL_DARK, COL_TEAL_HI, COL_TEAL_BD);
        VpDrawText5x7(HUD_PERF_X + 6, 4, top, WHITE, 0u, 0u, 1u);
        VpFillDisc(HUD_PERF_X + 56, 7, 2, dot, 0, 0u);
        VpDrawText5x7(HUD_PERF_X + 6, 13, bottom, COL_CYAN_TXT, 0u, 0u, 1u);
        VpFlush();
    }
}

void GameRender_UpdatePerfHud(uint16_t fps, uint16_t cpu_pct)
{
    char top[12], bottom[12];
    if (fps > 99u) { fps = 99u; }
    if (cpu_pct > 100u) { cpu_pct = 100u; }
    sprintf(top, "FPS %02u", (unsigned int)fps);
    sprintf(bottom, "CPU %02u%%", (unsigned int)cpu_pct);
    DrawPerfValues(top, bottom);
}

/* -------------------------------------------------------------------------
 * Authentic Sky-Theme Victory / Game Over Card Banner (with dp emblem)
 * ------------------------------------------------------------------------- */
static void GameRender_DrawEndBanner(void)
{
    const StageDef_t *st = GameCore_GetStage(s_frame.stage_id);
    int16_t bx = 42, by = 54, bw = 236, bh = 128;
    uint8_t is_win = (s_frame.state == GAME_STATE_WIN) ? 1u : 0u;
    uint8_t has_next = (uint8_t)(is_win && (s_frame.mode == GAME_MODE_SOLO) &&
                                 ((uint8_t)(s_frame.stage_id + 1u) < GAME_STAGE_COUNT));
    const char *title = is_win ? "VICTORY!" : "GAME OVER";
    const char *right_lbl = has_next ? "NEXT" : "RETRY";
    char line1[24];
    char line2[24];
    char line3[24];
    int16_t sx, sy;

    if (s_frame.mode == GAME_MODE_VS) {
        sprintf(line1, is_win ? "DEFENDED 90S!" : "ATTACKER WINS!");
        sprintf(line2, "KILLS: %u", (unsigned int)s_frame.kills);
        sprintf(line3, "CARROT HP: %u", (unsigned int)s_frame.carrot_hp);
    } else {
        sprintf(line1, "%s", st->name_short);
        sprintf(line2, "W:%02u/%02u K:%u", (unsigned int)s_frame.wave, (unsigned int)GAME_TOTAL_WAVES, (unsigned int)s_frame.kills);
        sprintf(line3, "CARROT HP: %u", (unsigned int)s_frame.carrot_hp);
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

            VpDrawRoundedRect(bx + 18, by + 98, 92, 20, COL_UP_MAIN, COL_UP_BD, COL_UP_HI, COL_UP_SH);
            rw = (int16_t)Text5x7Width("MENU", 1u);
            VpDrawText5x7((int16_t)(bx + 18 + (92 - rw) / 2), by + 105, "MENU",
                          WHITE, 1u, COL_UP_BD, 1u);

            VpDrawRoundedRect(bx + 126, by + 98, 92, 20, COL_SPD_2X, COL_SPD_2X_BD, COL_SPD_2X_HI, COL_SPD_2X_BD);
            rw = (int16_t)Text5x7Width(right_lbl, 1u);
            VpDrawText5x7((int16_t)(bx + 126 + (92 - rw) / 2), by + 105, right_lbl,
                          WHITE, 1u, COL_SPD_2X_TXT, 1u);

            VpFlush();
        }
    }
}

/* -------------------------------------------------------------------------
 * Public Render Entry Points
 * ------------------------------------------------------------------------- */
/* Caller holds the game mutex only for this handoff. New damage accumulates
 * in g_game independently, including frames coalesced during long transfers. */
void GameRender_CaptureFrame(void)
{
    s_frame = g_game;
    s_stats = g_stats;
    memcpy(s_map, g_map_tiles, sizeof(s_map));
    GameCore_GetPopupLayout(&s_popup);
    memset(g_game.dirty_tile, 0, sizeof(g_game.dirty_tile));
    g_game.title_dirty = 0u;
    g_game.hud_dirty = 0u;
    g_game.banner_dirty = 0u;
    g_game.full_redraw = 0u;
    g_game.any_dirty = 0u;
}

void GameRender_DrawFullScreen(void)
{
    s_map_pal_stage = 0xFFu;
    GameCore_MarkAllDirty();
    g_game.full_redraw = 1u;
    GameRender_CaptureFrame();
    GameRender_RenderFrame();
}

void GameRender_RenderFrame(void)
{
    uint8_t r, c;

    if (GAME_IS_MENU_STATE(s_frame.state)) {
        uint8_t guide = (uint8_t)((s_frame.state == GAME_STATE_ABOUT) && (s_frame.about_tab == ABOUT_TOWERS));
        if (s_frame.title_dirty) {
            if (guide && s_guide_visible && !s_frame.full_redraw) {
                DrawTowerGuide();
            } else {
                GameRender_DrawMenuScreen();
            }
            s_guide_visible = guide;
        }
        return;
    }
    s_guide_visible = 0u;
    if (s_frame.full_redraw) { DrawPerfValues("FPS --", "CPU --%"); }
    if (s_frame.hud_dirty) { GameRender_DrawHudTop(); }

    PrepareMapCache();
    for (r = 0u; r < SCREEN_ROWS; r++) {
        for (c = 0u; c < GRID_COLS; c++) {
            if (s_frame.dirty_tile[r][c].x1 != 0u) {
                GameRender_DrawTile(c, r);
            }
        }
    }
    if (s_frame.banner_dirty && ((s_frame.state == GAME_STATE_WIN) ||
                                 (s_frame.state == GAME_STATE_LOSE))) {
        GameRender_DrawEndBanner();
    }
}

/* -------------------------------------------------------------------------
 * Boot / Hardware Reset Animated Splash Screen (320x240, tile-streamed)
 * ------------------------------------------------------------------------- */
static const uint8_t s_splash_cn20[6][60] = {
    /* 0: 正 */
    {
        0x00u, 0x00u, 0x00u,
        0x7Fu, 0xFFu, 0xC0u,
        0x7Fu, 0xFFu, 0xC0u,
        0x3Fu, 0xFFu, 0xC0u,
        0x00u, 0x70u, 0x00u,
        0x00u, 0x70u, 0x00u,
        0x1Cu, 0x70u, 0x00u,
        0x1Cu, 0x70u, 0x00u,
        0x1Cu, 0x7Fu, 0x80u,
        0x1Cu, 0x7Fu, 0x80u,
        0x1Cu, 0x7Fu, 0x80u,
        0x1Cu, 0x70u, 0x00u,
        0x1Cu, 0x70u, 0x00u,
        0x1Cu, 0x70u, 0x00u,
        0x1Cu, 0x70u, 0x00u,
        0x1Cu, 0x70u, 0x00u,
        0xFFu, 0xFFu, 0xE0u,
        0xFFu, 0xFFu, 0xE0u,
        0x7Fu, 0xFFu, 0xC0u,
        0x00u, 0x00u, 0x00u
    },
    /* 1: 在 */
    {
        0x03u, 0x80u, 0x00u,
        0x03u, 0x80u, 0x00u,
        0x7Fu, 0xFFu, 0xE0u,
        0x7Fu, 0xFFu, 0xE0u,
        0x7Fu, 0xFFu, 0xC0u,
        0x0Eu, 0x1Cu, 0x00u,
        0x0Eu, 0x1Cu, 0x00u,
        0x1Cu, 0x1Cu, 0x00u,
        0x3Cu, 0x1Cu, 0x00u,
        0x39u, 0xFFu, 0xC0u,
        0x79u, 0xFFu, 0xC0u,
        0xF8u, 0x3Cu, 0x00u,
        0x78u, 0x1Cu, 0x00u,
        0x58u, 0x1Cu, 0x00u,
        0x18u, 0x1Cu, 0x00u,
        0x18u, 0x1Cu, 0x00u,
        0x1Bu, 0xFFu, 0xE0u,
        0x1Bu, 0xFFu, 0xE0u,
        0x18u, 0x00u, 0x00u,
        0x00u, 0x00u, 0x00u
    },
    /* 2: 开 */
    {
        0x00u, 0x00u, 0x00u,
        0x7Fu, 0xFFu, 0xC0u,
        0x7Fu, 0xFFu, 0xC0u,
        0x0Fu, 0x0Eu, 0x00u,
        0x06u, 0x0Eu, 0x00u,
        0x06u, 0x0Eu, 0x00u,
        0x06u, 0x0Eu, 0x00u,
        0x06u, 0x0Eu, 0x00u,
        0x06u, 0x0Eu, 0x00u,
        0xFFu, 0xFFu, 0xE0u,
        0xFFu, 0xFFu, 0xE0u,
        0x0Fu, 0x0Eu, 0x00u,
        0x0Eu, 0x0Eu, 0x00u,
        0x0Eu, 0x0Eu, 0x00u,
        0x0Eu, 0x0Eu, 0x00u,
        0x1Cu, 0x0Eu, 0x00u,
        0x7Cu, 0x0Eu, 0x00u,
        0x78u, 0x0Eu, 0x00u,
        0x30u, 0x0Eu, 0x00u,
        0x00u, 0x00u, 0x00u
    },
    /* 3: 机 */
    {
        0x18u, 0x00u, 0x00u,
        0x18u, 0xFFu, 0x00u,
        0x18u, 0xFFu, 0x00u,
        0x18u, 0xFFu, 0x00u,
        0xFEu, 0xE7u, 0x00u,
        0xFEu, 0xE7u, 0x00u,
        0x7Eu, 0xE7u, 0x00u,
        0x38u, 0xE7u, 0x00u,
        0x3Cu, 0xE7u, 0x00u,
        0x3Eu, 0xE7u, 0x00u,
        0x7Eu, 0xE7u, 0x00u,
        0x7Au, 0xE7u, 0x40u,
        0xF8u, 0xC7u, 0x60u,
        0xF8u, 0xC7u, 0x60u,
        0x59u, 0xC7u, 0x60u,
        0x19u, 0xC7u, 0x60u,
        0x19u, 0xC7u, 0xC0u,
        0x1Bu, 0x87u, 0xC0u,
        0x1Bu, 0x80u, 0x00u,
        0x19u, 0x00u, 0x00u
    },
    /* 4: 重 */
    {
        0x00u, 0x00u, 0x00u,
        0x00u, 0x1Fu, 0x80u,
        0x3Fu, 0xFFu, 0x80u,
        0x3Cu, 0xE0u, 0x00u,
        0x00u, 0xE0u, 0x00u,
        0xFFu, 0xFFu, 0xE0u,
        0x7Fu, 0xFFu, 0xE0u,
        0x00u, 0xE0u, 0x00u,
        0x3Fu, 0xFFu, 0x80u,
        0x38u, 0xE3u, 0x80u,
        0x3Fu, 0xFFu, 0x80u,
        0x38u, 0xE3u, 0x80u,
        0x1Fu, 0xFFu, 0x80u,
        0x00u, 0xE0u, 0x00u,
        0x7Fu, 0xFFu, 0xC0u,
        0x3Fu, 0xFFu, 0x80u,
        0x00u, 0xE0u, 0x00u,
        0xFFu, 0xFFu, 0xE0u,
        0x7Fu, 0xFFu, 0xE0u,
        0x00u, 0x00u, 0x00u
    },
    /* 5: 置 */
    {
        0x00u, 0x00u, 0x00u,
        0x7Fu, 0xFFu, 0xC0u,
        0x73u, 0x19u, 0xC0u,
        0x73u, 0x19u, 0xC0u,
        0x3Fu, 0xFFu, 0x80u,
        0x00u, 0xE0u, 0x00u,
        0x7Fu, 0xFFu, 0xC0u,
        0x00u, 0xE0u, 0x00u,
        0x3Fu, 0xFFu, 0x80u,
        0x38u, 0x03u, 0x80u,
        0x3Fu, 0xFFu, 0x80u,
        0x38u, 0x03u, 0x80u,
        0x3Fu, 0xFFu, 0x80u,
        0x38u, 0x03u, 0x80u,
        0x3Fu, 0xFFu, 0x80u,
        0x38u, 0x03u, 0x80u,
        0xFFu, 0xFFu, 0xE0u,
        0xFFu, 0xFFu, 0xE0u,
        0x00u, 0x00u, 0x00u,
        0x00u, 0x00u, 0x00u
    }
};

static void VpDrawCn20(int16_t gx, int16_t gy, uint8_t glyph_idx,
                       uint16_t fg, uint8_t has_shadow, uint16_t shadow_col)
{
    const uint8_t *bmp;
    int16_t r;
    int16_t c;

    if ((glyph_idx >= 6u) ||
        ((gx + 21) <= s_vp_x) || (gx >= (s_vp_x + s_vp_w)) ||
        ((gy + 21) <= s_vp_y) || (gy >= (s_vp_y + s_vp_h))) {
        return;
    }

    bmp = s_splash_cn20[glyph_idx];
    if (has_shadow != 0u) {
        for (r = 0; r < 20; r++) {
            const uint8_t *row = &bmp[(uint32_t)r * 3u];
            for (c = 0; c < 20; c++) {
                if ((row[c >> 3] & (uint8_t)(0x80u >> (c & 7))) != 0u) {
                    VpPutPixel(gx + c + 1, gy + r + 1, shadow_col);
                }
            }
        }
    }

    for (r = 0; r < 20; r++) {
        const uint8_t *row = &bmp[(uint32_t)r * 3u];
        for (c = 0; c < 20; c++) {
            if ((row[c >> 3] & (uint8_t)(0x80u >> (c & 7))) != 0u) {
                VpPutPixel(gx + c, gy + r, fg);
            }
        }
    }
}

static uint16_t SplashBgColorAtY(uint8_t is_reset, int16_t y)
{
    uint32_t t;
    uint32_t r;
    uint32_t g;
    uint32_t b;

    if (y < 0) {
        y = 0;
    } else if (y > 239) {
        y = 239;
    }
    t = (uint32_t)y;

    if (is_reset == 0u) {
        r = 34u + ((126u - 34u) * t) / 239u;
        g = 152u + ((214u - 152u) * t) / 239u;
        b = 232u + ((255u - 232u) * t) / 239u;
    } else {
        r = 22u + ((42u - 22u) * t) / 239u;
        g = 68u + ((120u - 68u) * t) / 239u;
        b = 98u + ((152u - 98u) * t) / 239u;
    }
    return RGB565(r, g, b);
}

static void SplashFillBgTile(uint8_t is_reset)
{
    int16_t  lx;
    int16_t  ly;
    int16_t  gx;
    int16_t  gy;
    int16_t  off1;
    int16_t  off2;
    int16_t  y1;
    int16_t  y2;
    int16_t  hill_y;
    uint16_t sky_col;
    uint16_t hill_rim;
    uint16_t hill_fill;

    hill_rim  = (is_reset == 0u) ? RGB565(152, 234, 118) : RGB565(56, 138, 162);
    hill_fill = (is_reset == 0u) ? RGB565(98, 206, 86)   : RGB565(24, 86, 108);

    for (ly = 0; ly < s_vp_h; ly++) {
        uint16_t *dst = &s_tile_buf[(uint32_t)ly * (uint32_t)s_vp_w];
        gy = s_vp_y + ly;
        sky_col = SplashBgColorAtY(is_reset, gy);
        if (gy < 206) {
            for (lx = 0; lx < s_vp_w; lx++) {
                dst[lx] = sky_col;
            }
        } else {
            for (lx = 0; lx < s_vp_w; lx++) {
                gx = s_vp_x + lx;
                off1 = gx - 96;
                off2 = gx - 232;
                y1 = (int16_t)(209 + ((int32_t)off1 * (int32_t)off1) / 2400);
                y2 = (int16_t)(211 + ((int32_t)off2 * (int32_t)off2) / 2000);
                hill_y = (y1 < y2) ? y1 : y2;
                if (gy < hill_y) {
                    dst[lx] = sky_col;
                } else if (gy <= (hill_y + 1)) {
                    dst[lx] = hill_rim;
                } else {
                    dst[lx] = hill_fill;
                }
            }
        }
    }

    VpBlitSprite(&g_spr_obs_bigcloud, 18, 28);
    VpBlitSprite(&g_spr_obs_smcloud, 258, 36);
}

static void SplashRenderTile(int16_t tx, int16_t ty, int16_t tw, int16_t th,
                             uint8_t is_reset, uint8_t pct,
                             uint8_t anim_frame, const char *status_txt)
{
    static const int8_t hop_lut[8] = { 0, -3, -6, -8, -6, -3, 0, 2 };
    int16_t  dy;
    int16_t  rx;
    int16_t  ry;
    int16_t  sx;
    int16_t  sy;
    int16_t  inner_w;
    int16_t  xx;
    int16_t  yy;
    int16_t  title_w;
    int16_t  pct_w;
    int16_t  sub_w;
    uint8_t  dots;
    uint8_t  di;
    uint16_t shadow_col;
    uint16_t cn_col;
    uint16_t bar_base;
    uint16_t bar_hi;
    uint16_t bar_sh;
    uint16_t px_col;
    uint16_t sub_col;
    char     pct_buf[8];
    const Sprite_t *carrot_spr;

    shadow_col = (is_reset == 0u) ? RGB565(12, 62, 108)  : RGB565(8, 30, 46);
    cn_col     = (is_reset == 0u) ? WHITE                : RGB565(255, 226, 96);
    bar_base   = (is_reset == 0u) ? RGB565(74, 214, 92)  : RGB565(250, 174, 42);
    bar_hi     = (is_reset == 0u) ? RGB565(166, 248, 172): RGB565(255, 232, 138);
    bar_sh     = (is_reset == 0u) ? RGB565(44, 168, 60)  : RGB565(204, 126, 18);
    sub_col    = (is_reset == 0u) ? WHITE                : COL_CYAN_TXT;

    VpBegin(tx, ty, tw, th);
    SplashFillBgTile(is_reset);

    /* Top title */
    if ((ty < 36) && ((ty + th) > 10)) {
        title_w = (int16_t)Text5x7Width("CARROT TD", 2u);
        VpDrawText5x7((int16_t)((320 - title_w) / 2), 14, "CARROT TD",
                      WHITE, 1u, shadow_col, 2u);
    }

    /* Bouncing carrot & dynamic ground shadow */
    if ((tx < 196) && ((tx + tw) > 124) && (ty < 126) && ((ty + th) > 38)) {
        dy = (int16_t)hop_lut[anim_frame & 7u];
        rx = (dy < -4) ? 14 : ((dy < 0) ? 16 : 19);
        ry = 4;
        for (sy = -ry; sy <= ry; sy++) {
            for (sx = -rx; sx <= rx; sx++) {
                int32_t lhs = (int32_t)sx * (int32_t)sx * (int32_t)(ry * ry) +
                              (int32_t)sy * (int32_t)sy * (int32_t)(rx * rx);
                int32_t rhs = (int32_t)(rx * rx) * (int32_t)(ry * ry);
                if (lhs <= rhs) {
                    VpShadowPixel(160 + sx, 114 + sy);
                }
            }
        }
        carrot_spr = (((anim_frame >> 2u) & 1u) != 0u) ? &g_spr_carrot_hp10_1 : &g_spr_carrot_hp10_0;
        VpBlitSprite(carrot_spr, 134, (int16_t)(52 + dy));
    }

    /* Chinese status text ("正在开机" / "正在重置") + animated dots */
    if ((ty < 156) && ((ty + th) > 126)) {
        VpDrawCn20(104, 130, 0u, cn_col, 1u, shadow_col);
        VpDrawCn20(126, 130, 1u, cn_col, 1u, shadow_col);
        VpDrawCn20(148, 130, (is_reset != 0u) ? 4u : 2u, cn_col, 1u, shadow_col);
        VpDrawCn20(170, 130, (is_reset != 0u) ? 5u : 3u, cn_col, 1u, shadow_col);

        dots = (uint8_t)((anim_frame >> 1u) & 3u);
        for (di = 0u; di < dots; di++) {
            VpFillRect((int16_t)(196 + (int16_t)di * 8 + 1), 145, 3, 3, shadow_col);
            VpFillRect((int16_t)(196 + (int16_t)di * 8),     144, 3, 3, cn_col);
        }
    }

    /* Rounded progress bar with animated diagonal candy sheen */
    if ((ty < 190) && ((ty + th) > 164) && (tx < 272) && ((tx + tw) > 48)) {
        VpDrawRoundedRect(52, 166, 216, 18, RGB565(18, 56, 74), COL_TEAL_BD,
                          RGB565(36, 90, 114), RGB565(10, 34, 48));

        inner_w = (int16_t)(((uint32_t)pct * 210u + 50u) / 100u);
        if (inner_w > 210) {
            inner_w = 210;
        }
        if (inner_w > 0) {
            int16_t x0 = 55;
            int16_t x1 = (int16_t)(55 + inner_w);
            int16_t y0 = 169;
            int16_t y1 = 181;
            if (x0 < tx) { x0 = tx; }
            if (x1 > (tx + tw)) { x1 = (int16_t)(tx + tw); }
            if (y0 < ty) { y0 = ty; }
            if (y1 > (ty + th)) { y1 = (int16_t)(ty + th); }

            for (yy = y0; yy < y1; yy++) {
                uint16_t row_col = (yy <= 171) ? bar_hi : ((yy >= 178) ? bar_sh : bar_base);
                for (xx = x0; xx < x1; xx++) {
                    px_col = row_col;
                    if ((((xx + yy) - (int16_t)((uint16_t)anim_frame * 2u)) & 15) < 4) {
                        px_col = LightenRange565(px_col);
                    }
                    VpPutPixel(xx, yy, px_col);
                }
            }
        }

        sprintf(pct_buf, "%u%%", (unsigned int)pct);
        pct_w = (int16_t)Text5x7Width(pct_buf, 1u);
        VpDrawText5x7((int16_t)(160 - pct_w / 2), 172, pct_buf,
                      WHITE, 1u, shadow_col, 1u);
    }

    /* Sub-status text */
    if ((status_txt != 0) && (ty < 208) && ((ty + th) > 190)) {
        sub_w = (int16_t)Text5x7Width(status_txt, 1u);
        VpDrawText5x7((int16_t)(160 - sub_w / 2), 194, status_txt,
                      sub_col, 1u, shadow_col, 1u);
    }

    VpFlush();
}

void GameRender_DrawBootSplash(uint8_t is_reset, uint8_t init_bg, uint8_t pct,
                               uint8_t anim_frame, const char *status_txt)
{
    int16_t tx;
    int16_t ty;
    int16_t tw;
    int16_t th;

    if (pct > 100u) {
        pct = 100u;
    }

    if (init_bg != 0u) {
        for (ty = 0; ty < 240; ty += (int16_t)TILE_SIZE) {
            th = ((240 - ty) < (int16_t)TILE_SIZE) ? (int16_t)(240 - ty) : (int16_t)TILE_SIZE;
            for (tx = 0; tx < 320; tx += (int16_t)TILE_SIZE) {
                tw = (int16_t)TILE_SIZE;
                SplashRenderTile(tx, ty, tw, th, is_reset, pct, anim_frame, status_txt);
            }
        }
        return;
    }

    /* Partial dirty-region animation updates (zero flicker, < 4 ms/frame) */
    for (ty = 32; ty < 128; ty += (int16_t)TILE_SIZE) {
        for (tx = 128; tx < 192; tx += (int16_t)TILE_SIZE) {
            SplashRenderTile(tx, ty, (int16_t)TILE_SIZE, (int16_t)TILE_SIZE,
                             is_reset, pct, anim_frame, status_txt);
        }
    }

    SplashRenderTile(192, 128, (int16_t)TILE_SIZE, (int16_t)TILE_SIZE,
                     is_reset, pct, anim_frame, status_txt);

    for (ty = 160; ty < 224; ty += (int16_t)TILE_SIZE) {
        for (tx = 32; tx < 288; tx += (int16_t)TILE_SIZE) {
            SplashRenderTile(tx, ty, (int16_t)TILE_SIZE, (int16_t)TILE_SIZE,
                             is_reset, pct, anim_frame, status_txt);
        }
    }
}
