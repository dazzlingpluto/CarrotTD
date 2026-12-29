#pragma O2
#include "includes.h"
#include "game_core.h"
#include "game_audio.h"

GameState_t g_game;
GameStats_t g_stats;

static uint8_t s_tut_completed = 0u;

/* Active stage 10x6 tile map (populated dynamically in GameCore_InitStage) */
uint8_t g_map_tiles[GRID_ROWS][GRID_COLS];

static const StageDef_t s_stages[GAME_STAGE_COUNT] = {
    /* 0: Sky 1-1 */
    {
        THEME_SKY, 0u, 18u, 100u, 220u,
        272, 26, 236, 55,
        "SKY 1-1",
        3u, { TOWER_BOTTLE, TOWER_ICE, TOWER_CANNON },
        { 0u,0u,0u,0u,1u,2u,3u,3u,4u,5u,6u,6u,7u,8u,9u,9u,9u,9u },
        { 1u,2u,3u,4u,4u,4u,4u,3u,3u,3u,3u,4u,4u,4u,4u,3u,2u,1u },
        {
            { OBS_BIGCLOUD, 2u, 0u, 1u, 120,  75u },
            { OBS_BALLOON,  4u, 0u, 2u, 220, 150u },
            { OBS_BIGCLOUD, 7u, 0u, 1u, 120,  75u },
            { OBS_SMCLOUD,  1u, 2u, 1u,  70,  50u },
            { OBS_PLANET,   3u, 2u, 1u, 140,  85u },
            { OBS_PLANET,   6u, 2u, 1u, 140,  85u },
            { OBS_SMCLOUD,  8u, 2u, 1u,  70,  50u },
            { OBS_RAINBOW,  4u, 4u, 2u, 180, 120u }
        }
    },
    /* 1: Sky 1-2 */
    {
        THEME_SKY, 1u, 22u, 112u, 240u,
        182, 154, 232, 186,
        "SKY 1-2",
        4u, { TOWER_BOTTLE, TOWER_ICE, TOWER_SUN, TOWER_CANNON },
        { 3u,4u,5u,6u,7u,8u,8u,8u,7u,6u,5u,4u,3u,2u,1u,1u,1u,2u,3u,4u,5u,6u },
        { 1u,1u,1u,1u,1u,1u,2u,3u,3u,3u,3u,3u,3u,3u,3u,4u,5u,5u,5u,5u,5u,5u },
        {
            { OBS_BIGCLOUD, 1u, 1u, 1u, 120,  75u },
            { OBS_BALLOON,  8u, 0u, 2u, 220, 150u },
            { OBS_PLANET,   3u, 2u, 1u, 140,  85u },
            { OBS_SMCLOUD,  5u, 2u, 1u,  70,  50u },
            { OBS_PLANET,   6u, 2u, 1u, 140,  85u },
            { OBS_SMCLOUD,  4u, 4u, 1u,  80,  55u },
            { OBS_RAINBOW,  7u, 4u, 2u, 180, 120u },
            { OBS_PLANET,   0u, 4u, 1u, 140,  85u }
        }
    },
    /* 2: Jungle 2-1 */
    {
        THEME_JUNGLE, 0u, 26u, 110u, 240u,
        214, 154, 264, 186,
        "JUNGLE 2-1",
        4u, { TOWER_BOTTLE, TOWER_ICE, TOWER_FAN, TOWER_SUN },
        { 0u,1u,2u,3u,4u,5u,6u,7u,8u,8u,8u,7u,6u,5u,4u,3u,2u,1u,1u,1u,2u,3u,4u,5u,6u,7u },
        { 1u,1u,1u,1u,1u,1u,1u,1u,1u,2u,3u,3u,3u,3u,3u,3u,3u,3u,4u,5u,5u,5u,5u,5u,5u,5u },
        {
            { OBS_J_STUMP,    2u, 0u, 1u, 110,  70u },
            { OBS_J_WINDMILL, 4u, 0u, 2u, 240, 160u },
            { OBS_J_LADYBIRD, 6u, 0u, 1u,  90,  60u },
            { OBS_J_TREE,     8u, 0u, 1u, 130,  80u },
            { OBS_J_STUMP,    4u, 2u, 1u, 120,  75u },
            { OBS_J_LADYBIRD, 6u, 2u, 1u,  90,  60u },
            { OBS_J_VINE,     2u, 4u, 1u,  85,  55u },
            { OBS_J_TREE,     9u, 3u, 1u, 130,  80u }
        }
    },
    /* 3: Jungle 2-2 */
    {
        THEME_JUNGLE, 1u, 20u, 122u, 250u,
        272, 26, 236, 55,
        "JUNGLE 2-2",
        4u, { TOWER_BOTTLE, TOWER_FAN, TOWER_MAGIC, TOWER_CANNON },
        { 1u,1u,1u,1u,2u,3u,4u,4u,4u,4u,4u,5u,6u,6u,6u,6u,7u,8u,9u,9u },
        { 4u,3u,2u,1u,1u,1u,1u,2u,3u,4u,5u,5u,5u,4u,3u,2u,2u,2u,2u,1u },
        {
            { OBS_J_WINDMILL, 2u, 2u, 2u, 240, 160u },
            { OBS_J_STUMP,    3u, 0u, 1u, 120,  75u },
            { OBS_J_STUMP,    6u, 0u, 1u, 120,  75u },
            { OBS_J_LADYBIRD, 5u, 1u, 1u,  95,  65u },
            { OBS_J_WINDMILL, 7u, 3u, 2u, 240, 160u },
            { OBS_J_TREE,     0u, 1u, 1u, 130,  80u },
            { OBS_J_TREE,     2u, 4u, 1u, 130,  80u },
            { OBS_J_VINE,     5u, 3u, 1u,  90,  60u }
        }
    },
    /* 4: Desert 3-1 */
    {
        THEME_DESERT, 0u, 21u, 125u, 250u,
        272, 26, 236, 55,
        "DESERT 3-1",
        4u, { TOWER_BOTTLE, TOWER_ICE, TOWER_SUN, TOWER_MAGIC },
        { 0u,1u,1u,1u,1u,2u,3u,3u,3u,4u,5u,6u,6u,6u,7u,8u,9u,9u,9u,9u,9u },
        { 2u,2u,3u,4u,5u,5u,5u,4u,3u,3u,3u,3u,4u,5u,5u,5u,5u,4u,3u,2u,1u },
        {
            { OBS_D_CHEST,  4u, 4u, 2u, 280, 190u },
            { OBS_D_SKULL,  4u, 0u, 2u, 200, 130u },
            { OBS_D_CACTUS, 2u, 1u, 1u, 130,  80u },
            { OBS_D_CACTUS, 6u, 1u, 1u, 130,  80u },
            { OBS_D_REDBOX, 2u, 4u, 1u, 140,  95u },
            { OBS_D_REDBOX, 7u, 4u, 1u, 140,  95u },
            { OBS_D_ROCKS,  0u, 4u, 1u,  95,  60u },
            { OBS_D_CACTUS, 4u, 2u, 1u, 130,  80u }
        }
    },
    /* 5: Desert 3-2 */
    {
        THEME_DESERT, 1u, 24u, 135u, 260u,
        20, 120, 64, 154,
        "DESERT 3-2",
        4u, { TOWER_BOTTLE, TOWER_FAN, TOWER_SUN, TOWER_CANNON },
        { 7u,6u,5u,4u,3u,2u,2u,3u,3u,3u,4u,5u,6u,7u,8u,8u,7u,6u,5u,4u,3u,2u,1u,1u },
        { 1u,1u,1u,1u,1u,1u,2u,2u,3u,4u,4u,4u,4u,4u,4u,5u,5u,5u,5u,5u,5u,5u,5u,4u },
        {
            { OBS_D_CHEST,  5u, 2u, 2u, 280, 190u },
            { OBS_D_REDBOX, 4u, 0u, 1u, 140,  95u },
            { OBS_D_ROCKS,  2u, 0u, 1u,  95,  60u },
            { OBS_D_ROCKS,  7u, 0u, 1u,  95,  60u },
            { OBS_D_SKULL,  7u, 2u, 2u, 200, 130u },
            { OBS_D_CACTUS, 0u, 2u, 1u, 130,  80u },
            { OBS_D_CACTUS, 9u, 2u, 1u, 130,  80u },
            { OBS_D_REDBOX, 5u, 3u, 1u, 140,  95u }
        }
    },
    /* 6: DeepSea 4-1 */
    {
        THEME_DEEPSEA, 0u, 21u, 132u, 260u,
        86, 26, 134, 55,
        "DEEPSEA 4-1",
        4u, { TOWER_BOTTLE, TOWER_ICE, TOWER_MAGIC, TOWER_FISHBONE },
        { 1u,1u,1u,1u,1u,2u,3u,4u,5u,6u,7u,8u,8u,8u,7u,6u,5u,4u,3u,3u,3u },
        { 1u,2u,3u,4u,5u,5u,5u,5u,5u,5u,5u,5u,4u,3u,3u,3u,3u,3u,3u,2u,1u },
        {
            { OBS_S_CHEST,    6u, 1u, 2u, 280, 190u },
            { OBS_S_STARFISH, 2u, 2u, 1u, 100,  65u },
            { OBS_S_YFISH,    5u, 2u, 1u, 115,  75u },
            { OBS_S_CORAL,    9u, 1u, 1u, 140,  85u },
            { OBS_S_OFISH,    9u, 2u, 1u,  95,  60u },
            { OBS_S_STARFISH, 0u, 4u, 1u, 100,  65u },
            { OBS_S_YFISH,    4u, 4u, 1u, 115,  75u },
            { OBS_S_CORAL,    6u, 4u, 1u, 140,  85u }
        }
    },
    /* 7: DeepSea 4-2 */
    {
        THEME_DEEPSEA, 1u, 21u, 145u, 270u,
        272, 26, 236, 55,
        "DEEPSEA 4-2",
        4u, { TOWER_ICE, TOWER_FAN, TOWER_CANNON, TOWER_FISHBONE },
        { 6u,5u,4u,3u,3u,2u,1u,1u,1u,1u,2u,3u,4u,5u,6u,7u,8u,8u,8u,9u,9u },
        { 2u,2u,2u,2u,1u,1u,1u,2u,3u,4u,4u,4u,4u,4u,4u,4u,4u,3u,2u,2u,1u },
        {
            { OBS_S_CHEST,    4u, 0u, 2u, 290, 195u },
            { OBS_S_CHEST,    4u, 5u, 2u, 290, 195u },
            { OBS_S_CORAL,    1u, 0u, 1u, 140,  85u },
            { OBS_S_STARFISH, 2u, 2u, 1u, 105,  65u },
            { OBS_S_YFISH,    4u, 3u, 1u, 120,  75u },
            { OBS_S_OFISH,    6u, 3u, 1u, 100,  65u },
            { OBS_S_CORAL,    2u, 5u, 1u, 140,  85u },
            { OBS_S_STARFISH, 8u, 5u, 1u, 105,  65u }
        }
    }
};

const StageDef_t *GameCore_GetStage(uint8_t stage_id)
{
    return &s_stages[(stage_id < GAME_STAGE_COUNT) ? stage_id : 0u];
}

const StageDef_t *GameCore_GetCurStage(void)
{
    return GameCore_GetStage(g_game.stage_id);
}

typedef struct {
    uint8_t norm_cnt;
    uint8_t fast_cnt;
    uint8_t boss_cnt;
    uint8_t interval_100ms;
} WaveDef_t;

static const WaveDef_t s_waves[GAME_TOTAL_WAVES] = {
    {  5u, 0u, 0u, 12u }, /* Wave 1 */
    {  6u, 2u, 0u, 11u }, /* Wave 2 */
    {  7u, 3u, 0u, 10u }, /* Wave 3 */
    {  8u, 4u, 0u,  9u }, /* Wave 4 */
    {  7u, 4u, 1u,  9u }, /* Wave 5: first Boss */
    {  8u, 6u, 0u,  8u }, /* Wave 6 */
    {  9u, 6u, 1u,  8u }, /* Wave 7 */
    { 10u, 6u, 2u,  7u }, /* Wave 8 */
    { 10u, 8u, 2u,  7u }, /* Wave 9 */
    { 12u, 8u, 3u,  6u }  /* Wave 10: final Boss wave */
};

/* Fast integer square root for Cortex-M3 (avoids 64-bit software double sqrt) */
static uint32_t FastISqrt32(uint32_t n)
{
    uint32_t op = n;
    uint32_t res = 0u;
    uint32_t one = 1uL << 30;

    while (one > op) {
        one >>= 2;
    }
    while (one != 0u) {
        if (op >= (res + one)) {
            op -= res + one;
            res += one << 1;
        }
        res >>= 1;
        one >>= 2;
    }
    return res;
}

/* Distances use either pixels or hundredths of a pixel. Even the full
 * screen diagonal squared fits in a signed 32-bit integer at 100x. */
static __inline int32_t DistSq(int32_t dx, int32_t dy)
{
    return dx * dx + dy * dy;
}

static uint8_t PointInRect(int16_t x, int16_t y, const UiRect_t *r, int16_t pad)
{
    return ((x >= (r->x - pad)) && (x < (r->x + r->w + pad)) &&
            (y >= (r->y - pad)) && (y < (r->y + r->h + pad))) ? 1u : 0u;
}

static void TileCenter(uint8_t col, uint8_t row, int16_t *cx, int16_t *cy)
{
    *cx = (int16_t)((uint16_t)col * TILE_SIZE + (TILE_SIZE / 2u));
    *cy = (int16_t)(MAP_Y_START + (uint16_t)row * TILE_SIZE + (TILE_SIZE / 2u));
}

static void MarkMonsterDirty(const Monster_t *m)
{
    int16_t x = (int16_t)(m->x100 / 100);
    int16_t y = (int16_t)(m->y100 / 100);
    int16_t w = (m->type == MON_BOSS) ? 22 : 14;
    int16_t h = (m->type == MON_BOSS) ? 21 : 13;
    /* Include the HP bar above the sprite and the ice shadow below it. */
    GameCore_MarkBoxDirty(x - w, y - h - 5, x + w - 1, y + h + 2);
}

static void MarkCarrotAreaDirty(void)
{
    const StageDef_t *st = GameCore_GetCurStage();
    int16_t x0 = (st->carrot_x < st->hp_x) ? st->carrot_x : st->hp_x;
    int16_t y0 = (st->carrot_y < st->hp_y) ? st->carrot_y : st->hp_y;
    int16_t x1 = ((int16_t)(st->carrot_x + BIG_CARROT_W) > (int16_t)(st->hp_x + CARROT_HP_W))
                 ? (int16_t)(st->carrot_x + BIG_CARROT_W)
                 : (int16_t)(st->hp_x + CARROT_HP_W);
    int16_t y1 = ((int16_t)(st->carrot_y + BIG_CARROT_H) > (int16_t)(st->hp_y + CARROT_HP_H))
                 ? (int16_t)(st->carrot_y + BIG_CARROT_H)
                 : (int16_t)(st->hp_y + CARROT_HP_H);

    /* Covers Giant 52x60 Carrot AND adjacent pink HP capsule */
    GameCore_MarkBoxDirty((int16_t)(x0 - 2), (int16_t)(y0 - 2),
                          (int16_t)(x1 + 2), (int16_t)(y1 + 2));
}

static void MarkCountdownAreaDirty(void)
{
    GameCore_MarkRectDirty(CD_CENTER_X, CD_CENTER_Y, CD_RADIUS + 8);
}

static void MarkTutorialAreaDirty(void)
{
    /* Right-side hanging card + rope + SKIP ribbon */
    GameCore_MarkBoxDirty(TUT_CARD_X - 4,
                          (int16_t)MAP_Y_START,
                          TUT_CARD_X + TUT_CARD_W + 4,
                          TUT_SKIP_Y + TUT_SKIP_H + 4);
    /* Left-side highlighted spot (2,3) + bouncing arrow/hand/popup zone */
    GameCore_MarkBoxDirty(14, 68, 160, 200);
}

void GameCore_GetObstacleCenter(const Obstacle_t *o, int16_t *cx, int16_t *cy)
{
    *cx = (int16_t)((uint16_t)o->col * TILE_SIZE + ((uint16_t)o->w_tiles * TILE_SIZE) / 2u);
    *cy = (int16_t)(MAP_Y_START + (uint16_t)o->row * TILE_SIZE + (TILE_SIZE / 2u));
}

static void MarkObstacleDirty(uint8_t idx)
{
    int16_t cx, cy;
    int16_t hw;
    if (idx >= GAME_MAX_OBSTACLES) {
        return;
    }
    GameCore_GetObstacleCenter(&g_game.obstacles[idx], &cx, &cy);
    hw = (g_game.obstacles[idx].w_tiles >= 2u) ? 21 : 16;
    GameCore_MarkBoxDirty(cx - hw, cy - 30, cx + hw - 1, cy + 20);
}

static void ComputePopupLayoutFor(int8_t col, int8_t row, uint8_t is_tower, PopupLayout_t *out)
{
    int16_t tx, ty, tcx;

    memset(out, 0, sizeof(*out));
    if ((col < 0) || (col >= (int8_t)GRID_COLS) || (row < 0) || (row >= (int8_t)GRID_ROWS)) {
        return;
    }

    out->active = 1u;
    out->is_tower = is_tower;
    out->col = col;
    out->row = row;

    tx = (int16_t)((uint16_t)col * TILE_SIZE);
    ty = (int16_t)((uint16_t)MAP_Y_START + (uint16_t)row * TILE_SIZE);
    tcx = (int16_t)(tx + (int16_t)(TILE_SIZE / 2u));

    if (!is_tower) {
        uint8_t count = GameCore_GetCurStage()->tower_count;
        uint8_t slot;
        int16_t pw = (int16_t)(count * 44u + 2u);
        int16_t ph = 56;
        int16_t px = (int16_t)(tcx - pw / 2);
        int16_t py;

        if (px < 4) { px = 4; }
        if (px > ((int16_t)LCD_W - pw - 4)) { px = (int16_t)LCD_W - pw - 4; }

        if (row >= 2) {
            py = (int16_t)(ty - ph - 3);
        } else {
            py = (int16_t)(ty + (int16_t)TILE_SIZE + 3);
        }

        out->panel.x = px;
        out->panel.y = py;
        out->panel.w = pw;
        out->panel.h = ph;

        for (slot = 0u; slot < count; slot++) {
            out->btn[slot].x = (int16_t)(px + 3 + slot * 44);
            out->btn[slot].y = (int16_t)(py + 3);
            out->btn[slot].w = 40;
            out->btn[slot].h = 50;
        }

        out->bounds.x = (int16_t)(px - 2);
        out->bounds.y = (int16_t)(py - 6);
        out->bounds.w = (int16_t)(pw + 4);
        out->bounds.h = (int16_t)(ph + 12);
    } else {
        /* Authentic radial-vertical Upgrade (above) + Sell (below) with screen-edge fallback */
        int16_t bw = 38;
        int16_t bh = 36;
        int16_t bx = (int16_t)(tcx - bw / 2);
        int16_t x0, y0, x1, y1;

        if (bx < 4) { bx = 4; }
        if (bx > ((int16_t)LCD_W - bw - 4)) { bx = (int16_t)LCD_W - bw - 4; }

        if (row == 0) {
            /* Top row: place Upgrade beside tower, Sell below tower */
            out->btn[0].x = (col >= 2) ? (int16_t)(tx - bw - 3) : (int16_t)(tx + (int16_t)TILE_SIZE + 3);
            out->btn[0].y = (int16_t)(ty - 1);
            out->btn[0].w = bw;
            out->btn[0].h = bh;

            out->btn[1].x = bx;
            out->btn[1].y = (int16_t)(ty + (int16_t)TILE_SIZE + 3);
            out->btn[1].w = bw;
            out->btn[1].h = bh;
        } else if (row >= (int8_t)(GRID_ROWS - 1u)) {
            /* Bottom row: place Upgrade above tower, Sell beside tower */
            out->btn[0].x = bx;
            out->btn[0].y = (int16_t)(ty - bh - 3);
            out->btn[0].w = bw;
            out->btn[0].h = bh;

            out->btn[1].x = (col >= 2) ? (int16_t)(tx - bw - 3) : (int16_t)(tx + (int16_t)TILE_SIZE + 3);
            out->btn[1].y = (int16_t)(ty - 1);
            out->btn[1].w = bw;
            out->btn[1].h = bh;
        } else {
            /* Middle rows (1..4): Upgrade directly above, Sell directly below */
            out->btn[0].x = bx;
            out->btn[0].y = (int16_t)(ty - bh - 3);
            out->btn[0].w = bw;
            out->btn[0].h = bh;

            out->btn[1].x = bx;
            out->btn[1].y = (int16_t)(ty + (int16_t)TILE_SIZE + 3);
            out->btn[1].w = bw;
            out->btn[1].h = bh;
        }

        if (out->btn[0].y < (int16_t)HUD_TOP_H) {
            out->btn[0].y = (int16_t)HUD_TOP_H;
        }
        x0 = (out->btn[0].x < out->btn[1].x) ? out->btn[0].x : out->btn[1].x;
        y0 = (out->btn[0].y < out->btn[1].y) ? out->btn[0].y : out->btn[1].y;
        x1 = ((out->btn[0].x + out->btn[0].w) > (out->btn[1].x + out->btn[1].w))
             ? (int16_t)(out->btn[0].x + out->btn[0].w)
             : (int16_t)(out->btn[1].x + out->btn[1].w);
        y1 = ((out->btn[0].y + out->btn[0].h) > (out->btn[1].y + out->btn[1].h))
             ? (int16_t)(out->btn[0].y + out->btn[0].h)
             : (int16_t)(out->btn[1].y + out->btn[1].h);

        out->bounds.x = (int16_t)(x0 - 3);
        out->bounds.y = (int16_t)(y0 - 3);
        out->bounds.w = (int16_t)(x1 - x0 + 6);
        out->bounds.h = (int16_t)(y1 - y0 + 6);
    }
}

void GameCore_GetPopupLayout(PopupLayout_t *out)
{
    uint8_t is_tower;
    if (out == 0) {
        return;
    }
    if ((g_game.sel_col < 0) || (g_game.sel_row < 0) ||
        (g_game.sel_col >= (int8_t)GRID_COLS) || (g_game.sel_row >= (int8_t)GRID_ROWS)) {
        memset(out, 0, sizeof(*out));
        return;
    }
    is_tower = (g_game.tower_at[g_game.sel_row][g_game.sel_col] >= 0) ? 1u : 0u;
    ComputePopupLayoutFor(g_game.sel_col, g_game.sel_row, is_tower, out);
}

static void MarkPopupDirtyOnly(void)
{
    PopupLayout_t pop;
    GameCore_GetPopupLayout(&pop);
    if (pop.active) {
        GameCore_MarkBoxDirty(pop.bounds.x,
                              pop.bounds.y,
                              (int16_t)(pop.bounds.x + pop.bounds.w),
                              (int16_t)(pop.bounds.y + pop.bounds.h));
    }
}

static void MarkSelectedTileAndRangeDirty(int8_t col, int8_t row)
{
    int8_t tidx;
    PopupLayout_t pop;

    if ((col < 0) || (col >= (int8_t)GRID_COLS) || (row < 0) || (row >= (int8_t)GRID_ROWS)) {
        return;
    }
    GameCore_MarkTileDirty((uint8_t)col, (uint8_t)row);
    tidx = g_game.tower_at[row][col];

    ComputePopupLayoutFor(col, row, (tidx >= 0) ? 1u : 0u, &pop);
    if (pop.active) {
        GameCore_MarkBoxDirty(pop.bounds.x,
                              pop.bounds.y,
                              (int16_t)(pop.bounds.x + pop.bounds.w),
                              (int16_t)(pop.bounds.y + pop.bounds.h));
    }

    if (tidx >= 0) {
        const Tower_t *t = &g_game.towers[tidx];
        int16_t cx = (int16_t)((uint16_t)col * TILE_SIZE + (TILE_SIZE / 2u));
        int16_t cy = (int16_t)((uint16_t)MAP_Y_START + (uint16_t)row * TILE_SIZE + (TILE_SIZE / 2u));
        int16_t rng = (int16_t)GameCore_GetTowerRange((TowerType_t)t->type, t->level);
        GameCore_MarkRectDirty(cx, cy, (int16_t)(rng + 4));
    }
}

static void ClearSelection(void)
{
    if ((g_game.sel_col >= 0) && (g_game.sel_row >= 0)) {
        MarkSelectedTileAndRangeDirty(g_game.sel_col, g_game.sel_row);
        g_game.sel_col = -1;
        g_game.sel_row = -1;
    }
}

static void FinishTutorial(void)
{
    if (g_game.tut_step == TUT_NONE) {
        return;
    }
    ClearSelection();
    MarkTutorialAreaDirty();
    g_game.tut_step = TUT_NONE;
    s_tut_completed = 1u;
    g_game.countdown_ticks = CD_TOTAL_TICKS;
    MarkCountdownAreaDirty();
    GameAudio_Play(AUDIO_SFX_SELECT);
}

static void InitStageMapAndObstacles(const StageDef_t *st)
{
    uint8_t r, c, i, k;

    for (r = 0u; r < GRID_ROWS; r++) {
        for (c = 0u; c < GRID_COLS; c++) {
            g_map_tiles[r][c] = TILE_GRASS;
        }
    }

    for (i = 0u; i < st->path_len; i++) {
        uint8_t pc = st->path_col[i];
        uint8_t pr = st->path_row[i];
        if ((pc < GRID_COLS) && (pr < GRID_ROWS)) {
            if (i == 0u) {
                g_map_tiles[pr][pc] = TILE_START;
            } else if (i == (uint8_t)(st->path_len - 1u)) {
                g_map_tiles[pr][pc] = TILE_CARROT;
            } else {
                g_map_tiles[pr][pc] = TILE_PATH;
            }
        }
    }

    for (i = 0u; i < GAME_MAX_OBSTACLES; i++) {
        const ObstacleDef_t *def = &st->obstacles[i];
        Obstacle_t *o = &g_game.obstacles[i];
        o->active  = 1u;
        o->type    = def->type;
        o->col     = def->col;
        o->row     = def->row;
        o->w_tiles = def->w_tiles;
        o->hp      = def->hp;
        o->max_hp  = def->hp;
        o->reward  = def->reward;
        for (k = 0u; k < def->w_tiles; k++) {
            if ((def->col + k) < GRID_COLS) {
                g_game.obs_at[def->row][def->col + k] = (int8_t)i;
            }
        }
    }
}

static void LoadWave(uint8_t wave_num)
{
    const WaveDef_t *w;
    if ((wave_num == 0u) || (wave_num > GAME_TOTAL_WAVES)) {
        return;
    }
    w = &s_waves[wave_num - 1u];
    g_game.wave_rem_norm = w->norm_cnt;
    g_game.wave_rem_fast = w->fast_cnt;
    g_game.wave_rem_boss = w->boss_cnt;
    g_game.wave_spawning = 1u;
    g_game.spawn_cd_100ms = 1u;
}

static uint8_t CountActiveMonsters(void)
{
    uint8_t i;
    uint8_t cnt = 0u;
    for (i = 0u; i < GAME_MAX_MONSTERS; i++) {
        if (g_game.monsters[i].active) {
            cnt++;
        }
    }
    return cnt;
}

uint8_t GameCore_EffectRadius(const Effect_t *effect)
{
    uint8_t r = (uint8_t)(effect->max_r * (7u - effect->ticks_left) / 6u);
    return (r < 3u) ? 3u : r;
}

static void SpawnEffect(int16_t x, int16_t y, uint8_t max_r, uint16_t color)
{
    uint8_t i;
    for (i = 0u; i < GAME_MAX_EFFECTS; i++) {
        if (!g_game.effects[i].active) {
            g_game.effects[i].active = 1u;
            g_game.effects[i].ticks_left = 6u;
            g_game.effects[i].max_r = max_r;
            g_game.effects[i].color = color;
            g_game.effects[i].x = x;
            g_game.effects[i].y = y;
            GameCore_MarkRectDirty(x, y, GameCore_EffectRadius(&g_game.effects[i]) + 1);
            return;
        }
    }
}

static uint16_t MonsterRewardGold(uint8_t type)
{
    if (type == MON_BOSS) { return 45u; }
    if (type == MON_FAST) { return 18u; }
    return 15u;
}

static void DamageMonster(uint8_t idx, int16_t dmg, uint8_t slow_ticks)
{
    Monster_t *m = &g_game.monsters[idx];
    uint8_t applied_slow;

    if (!m->active) {
        return;
    }

    m->hp = (int16_t)(m->hp - dmg);
    if (slow_ticks > 0u) {
        applied_slow = (m->type == MON_BOSS) ? (uint8_t)(slow_ticks / 2u) : slow_ticks;
        if (applied_slow > m->slow_ticks) {
            m->slow_ticks = applied_slow;
        }
    }

    MarkMonsterDirty(m);

    if (m->hp <= 0) {
        uint16_t rwd = MonsterRewardGold(m->type);
        m->active = 0u;
        g_game.gold = (uint16_t)(g_game.gold + rwd);
        g_game.kills++;
        g_stats.total_kills++;
        g_stats.total_gold += (uint32_t)rwd;
        g_game.hud_dirty = 1u;
        g_game.any_dirty = 1u;
        MarkPopupDirtyOnly();
        SpawnEffect((int16_t)(m->x100 / 100), (int16_t)(m->y100 / 100), (m->type == MON_BOSS) ? 20u : 12u, 0xFFE0u);
        GameAudio_Play((m->type == MON_BOSS) ? AUDIO_SFX_KILL_BOSS : AUDIO_SFX_KILL);
    }
}

static void DamageObstacle(uint8_t idx, int16_t dmg)
{
    Obstacle_t *o;
    uint8_t k;
    int16_t cx, cy;

    if (idx >= GAME_MAX_OBSTACLES) {
        return;
    }
    o = &g_game.obstacles[idx];
    if (!o->active) {
        return;
    }

    o->hp = (int16_t)(o->hp - dmg);
    MarkObstacleDirty(idx);

    if (o->hp <= 0) {
        GameCore_GetObstacleCenter(o, &cx, &cy);
        o->active = 0u;
        for (k = 0u; k < o->w_tiles; k++) {
            if ((o->col + k) < GRID_COLS) {
                g_game.obs_at[o->row][o->col + k] = -1;
            }
        }
        if (g_game.target_obs == (int8_t)idx) {
            g_game.target_obs = -1;
        }
        g_game.gold = (uint16_t)(g_game.gold + o->reward);
        g_stats.total_gold += (uint32_t)o->reward;
        g_game.hud_dirty = 1u;
        g_game.any_dirty = 1u;
        MarkPopupDirtyOnly();
        SpawnEffect((int16_t)cx, (int16_t)cy, 18u, 0xFFE0u);
        GameAudio_Play(AUDIO_SFX_OBJ_CLEAR);
    }
}

typedef struct {
    uint8_t range, cooldown, damage, splash, slow;
} TowerLevel_t;

typedef struct {
    uint8_t build, upgrade[GAME_MAX_LEVEL - 1u];
    TowerLevel_t level[GAME_MAX_LEVEL];
} TowerSpec_t;

/* TowerType_t order. Ranges and splash in pixels, times in simulation ticks. */
static const TowerSpec_t s_specs[TOWER_COUNT] = {
    {   0u, {   0u,   0u }, { {   0u,  0u,  0u,  0u,  0u }, {   0u,  0u,  0u,  0u,  0u }, {   0u,   0u,   0u,   0u,   0u } } },
    {  50u, {  60u,  90u }, { {  76u, 12u, 15u,  0u,  0u }, {  90u,  9u, 24u,  0u,  0u }, { 104u,   7u,  35u,   0u,   0u } } }, /* Bottle */
    {  70u, {  80u, 120u }, { {  72u, 25u, 10u, 32u, 60u }, {  84u, 20u, 16u, 40u, 75u }, {  96u,  16u,  23u,  48u,  90u } } }, /* Ice */
    { 100u, { 110u, 165u }, { {  92u, 38u, 35u, 48u,  0u }, { 105u, 30u, 55u, 60u,  0u }, { 120u,  24u,  80u,  70u,   0u } } }, /* Cannon */
    {  90u, { 100u, 150u }, { {  54u, 26u, 20u,  0u,  0u }, {  66u, 21u, 30u,  0u,  0u }, {  78u,  17u,  43u,   0u,   0u } } }, /* Sun */
    {  80u, {  90u, 135u }, { {  96u, 22u, 18u,  0u,  0u }, { 112u, 18u, 28u,  0u,  0u }, { 128u,  15u,  40u,   0u,   0u } } }, /* Fan */
    { 105u, { 115u, 175u }, { {  84u, 27u, 24u,  0u,  0u }, {  96u, 22u, 36u,  0u,  0u }, { 108u,  18u,  50u,   0u,   0u } } }, /* Magic */
    {  95u, { 105u, 160u }, { { 112u, 29u, 42u,  0u,  0u }, { 128u, 23u, 66u,  0u,  0u }, { 144u,  18u,  94u,   0u,   0u } } }  /* Fishbone */
};

static const TowerLevel_t *TowerLevel(TowerType_t type, uint8_t level)
{
    if ((unsigned int)type >= TOWER_COUNT) { type = TOWER_NONE; }
    if (level > GAME_MAX_LEVEL) { level = GAME_MAX_LEVEL; }
    return &s_specs[type].level[level ? level - 1u : 0u];
}

uint8_t GameCore_TowerRecoil(const Tower_t *t)
{
    if ((t->type != TOWER_BOTTLE) && (t->type != TOWER_CANNON)) { return 0u; }
    return (uint8_t)(t->cooldown + 2u >= TowerLevel((TowerType_t)t->type, t->level)->cooldown);
}

static uint8_t TryBuildTower(uint8_t slot_idx)
{
    const StageDef_t *st = GameCore_GetCurStage();
    TowerType_t type;
    uint16_t cost;
    uint8_t i;
    int8_t slot = -1;
    int8_t sc = g_game.sel_col;
    int8_t sr = g_game.sel_row;

    if ((slot_idx >= st->tower_count) || (sc < 0) || (sr < 0) ||
        (sc >= (int8_t)GRID_COLS) || (sr >= (int8_t)GRID_ROWS)) {
        return 0u;
    }
    type = (TowerType_t)st->tower_types[slot_idx];
    if (g_map_tiles[sr][sc] != TILE_GRASS) {
        return 0u;
    }
    if (g_game.obs_at[sr][sc] >= 0) {
        return 0u;
    }
    if (g_game.tower_at[sr][sc] >= 0) {
        return 0u;
    }

    cost = GameCore_GetBuildCost(type);
    if ((cost == 0u) || (g_game.gold < cost)) {
        GameAudio_Play(AUDIO_SFX_FAULT);
        return 0u;
    }

    for (i = 0u; i < GAME_MAX_TOWERS; i++) {
        if (!g_game.towers[i].active) {
            slot = (int8_t)i;
            break;
        }
    }
    if (slot < 0) {
        return 0u;
    }

    /* Erase floating build popup cleanly before closing selection */
    MarkSelectedTileAndRangeDirty(sc, sr);

    g_game.gold = (uint16_t)(g_game.gold - cost);
    g_game.towers[slot].active = 1u;
    g_game.towers[slot].type = (uint8_t)type;
    g_game.towers[slot].level = 1u;
    g_game.towers[slot].col = (uint8_t)sc;
    g_game.towers[slot].row = (uint8_t)sr;
    g_game.towers[slot].spent_gold = cost;
    g_game.towers[slot].cooldown = 2u;
    g_game.towers[slot].aim_dx = 0;
    g_game.towers[slot].aim_dy = -10;

    g_game.tower_at[sr][sc] = slot;
    g_game.sel_col = -1;
    g_game.sel_row = -1;
    g_stats.total_towers++;
    GameCore_MarkTileDirty((uint8_t)sc, (uint8_t)sr);
    g_game.hud_dirty = 1u;
    g_game.any_dirty = 1u;
    GameAudio_Play(AUDIO_SFX_BUILD);
    return 1u;
}

static uint8_t TryUpgradeSelectedTower(void)
{
    int8_t idx;
    Tower_t *t;
    uint16_t cost;
    int8_t sc = g_game.sel_col;
    int8_t sr = g_game.sel_row;

    if ((sc < 0) || (sr < 0)) {
        return 0u;
    }
    idx = g_game.tower_at[sr][sc];
    if (idx < 0) {
        return 0u;
    }

    t = &g_game.towers[idx];
    if (t->level >= GAME_MAX_LEVEL) {
        return 0u;
    }

    cost = GameCore_GetUpgradeCost((TowerType_t)t->type, t->level);
    if ((cost == 0u) || (g_game.gold < cost)) {
        GameAudio_Play(AUDIO_SFX_FAULT);
        return 0u;
    }

    /* Erase old range + popup, apply upgrade, close popup cleanly */
    MarkSelectedTileAndRangeDirty(sc, sr);
    g_game.gold = (uint16_t)(g_game.gold - cost);
    t->level++;
    t->spent_gold = (uint16_t)(t->spent_gold + cost);
    MarkSelectedTileAndRangeDirty(sc, sr);
    g_game.sel_col = -1;
    g_game.sel_row = -1;
    g_game.hud_dirty = 1u;
    g_game.any_dirty = 1u;
    GameAudio_Play(AUDIO_SFX_UPGRADE);
    return 1u;
}

static void SellSelectedTower(void)
{
    int8_t idx;
    Tower_t *t;
    uint16_t refund;

    if ((g_game.sel_col < 0) || (g_game.sel_row < 0)) {
        return;
    }
    idx = g_game.tower_at[g_game.sel_row][g_game.sel_col];
    if (idx < 0) {
        return;
    }

    t = &g_game.towers[idx];
    MarkSelectedTileAndRangeDirty(g_game.sel_col, g_game.sel_row);
    refund = GameCore_GetSellRefund(t);
    g_game.gold = (uint16_t)(g_game.gold + refund);
    t->active = 0u;
    g_game.tower_at[g_game.sel_row][g_game.sel_col] = -1;
    g_game.sel_col = -1;
    g_game.sel_row = -1;
    g_game.hud_dirty = 1u;
    g_game.any_dirty = 1u;
    GameAudio_Play(AUDIO_SFX_SELL);
}

void GameCore_MarkTileDirty(uint8_t col, uint8_t row)
{
    if ((col < GRID_COLS) && (row < SCREEN_ROWS)) {
        DirtyRect_t *d = &g_game.dirty_tile[row][col];
        d->x0 = 0u;
        d->y0 = 0u;
        d->x1 = TILE_SIZE;
        d->y1 = (row < GRID_ROWS) ? TILE_SIZE : SKIRT_TILE_H;
        g_game.any_dirty = 1u;
    }
}

/* Union inclusive world-space boxes into one clipped viewport per tile. */
void GameCore_MarkBoxDirty(int16_t x0, int16_t y0, int16_t x1, int16_t y1)
{
    int16_t tx, ty;
    if ((x0 > x1) || (y0 > y1) || (x1 < 0) || (y1 < (int16_t)MAP_Y_START) ||
        (x0 >= (int16_t)LCD_W) || (y0 >= (int16_t)LCD_H)) { return; }
    if (x0 < 0) { x0 = 0; }
    if (y0 < (int16_t)MAP_Y_START) { y0 = (int16_t)MAP_Y_START; }
    if (x1 >= (int16_t)LCD_W) { x1 = (int16_t)LCD_W - 1; }
    if (y1 >= (int16_t)LCD_H) { y1 = (int16_t)LCD_H - 1; }
    y0 -= (int16_t)MAP_Y_START;
    y1 -= (int16_t)MAP_Y_START;
    for (ty = (int16_t)(y0 & ~((int16_t)TILE_SIZE - 1)); ty <= y1; ty += (int16_t)TILE_SIZE) {
        uint8_t top = (ty < y0) ? (uint8_t)(y0 - ty) : 0u;
        uint8_t bottom = (ty + (int16_t)TILE_SIZE > y1) ? (uint8_t)(y1 - ty + 1) : TILE_SIZE;
        for (tx = (int16_t)(x0 & ~((int16_t)TILE_SIZE - 1)); tx <= x1; tx += (int16_t)TILE_SIZE) {
            DirtyRect_t *d = &g_game.dirty_tile[ty / TILE_SIZE][tx / TILE_SIZE];
            uint8_t left = (tx < x0) ? (uint8_t)(x0 - tx) : 0u;
            uint8_t right = (tx + (int16_t)TILE_SIZE > x1) ? (uint8_t)(x1 - tx + 1) : TILE_SIZE;
            if (!d->x1 || (left < d->x0)) { d->x0 = left; }
            if (!d->x1 || (top < d->y0)) { d->y0 = top; }
            if (!d->x1 || (bottom > d->y1)) { d->y1 = bottom; }
            if (right > d->x1) { d->x1 = right; }
        }
    }
    g_game.any_dirty = 1u;
}

void GameCore_MarkRectDirty(int16_t cx, int16_t cy, int16_t r)
{
    GameCore_MarkBoxDirty((int16_t)(cx - r), (int16_t)(cy - r),
                          (int16_t)(cx + r), (int16_t)(cy + r));
}

void GameCore_MarkAllDirty(void)
{
    uint8_t r, c;
    if (GAME_IS_MENU_STATE(g_game.state)) {
        g_game.title_dirty = 1u;
        g_game.any_dirty = 1u;
        return;
    }
    for (r = 0u; r < SCREEN_ROWS; r++) {
        for (c = 0u; c < GRID_COLS; c++) {
            GameCore_MarkTileDirty(c, r);
        }
    }
    g_game.hud_dirty = 1u;
    g_game.any_dirty = 1u;
    if ((g_game.state == GAME_STATE_WIN) || (g_game.state == GAME_STATE_LOSE)) {
        g_game.banner_dirty = 1u;
    }
}

uint16_t GameCore_GetBuildCost(TowerType_t type)
{
    return ((unsigned int)type < TOWER_COUNT) ? s_specs[type].build : 0u;
}

uint16_t GameCore_GetUpgradeCost(TowerType_t type, uint8_t level)
{
    if (((unsigned int)type >= TOWER_COUNT) || !level || level >= GAME_MAX_LEVEL) { return 0u; }
    return s_specs[type].upgrade[level - 1u];
}

uint16_t GameCore_GetSellRefund(const Tower_t *t)
{
    if (t == 0) {
        return 0u;
    }
    return (uint16_t)((t->spent_gold * 7u) / 10u);
}

uint16_t GameCore_GetTowerRange(TowerType_t type, uint8_t level)
{
    return TowerLevel(type, level)->range;
}

static void RecomputeClearedCount(void)
{
    uint8_t i;
    uint8_t cnt = 0u;
    for (i = 0u; i < GAME_STAGE_COUNT; i++) {
        if (g_stats.stage_cleared[i] != 0u) {
            cnt++;
        }
    }
    g_stats.cleared_count = cnt;
}

void GameCore_InitStage(GameMode_t mode, uint8_t stage_id)
{
    uint8_t r, c;
    uint8_t wifi_keep = g_game.wifi_ready;
    uint8_t sel_keep = g_game.select_idx;
    const StageDef_t *st;

    if (stage_id >= GAME_STAGE_COUNT) {
        stage_id = 0u;
    }
    st = &s_stages[stage_id];

    memset(&g_game, 0, sizeof(g_game));
    g_game.wifi_ready = wifi_keep;
    g_game.select_idx = sel_keep;
    g_game.stage_id = stage_id;
    g_game.theme_id = st->theme_id;
    g_game.stage_pick = st->stage_in_theme;
    g_game.mode = mode;
    g_game.state = GAME_STATE_RUNNING;
    g_game.carrot_hp = 10u;
    g_game.wave = 1u;
    g_game.speed_mult = 1u;
    g_game.sel_col = -1;
    g_game.sel_row = -1;
    g_game.target_obs = -1;
    g_game.gp_active = 0u;
    g_game.gp_col = (int8_t)TUT_SPOT_COL;
    g_game.gp_row = (int8_t)TUT_SPOT_ROW;
    g_game.gp_popup_idx = 0u;
    g_game.next_mon_id = 1u;
    g_game.full_redraw = 1u;
    g_game.tut_step = TUT_NONE;
    g_game.countdown_ticks = CD_TOTAL_TICKS;

    for (r = 0u; r < GRID_ROWS; r++) {
        for (c = 0u; c < GRID_COLS; c++) {
            g_game.tower_at[r][c] = -1;
            g_game.obs_at[r][c] = -1;
        }
    }

    InitStageMapAndObstacles(st);

    if (mode == GAME_MODE_VS) {
        g_game.gold = 220u;
        g_game.vs_energy = 40u;
        g_game.vs_time_left = GAME_VS_DURATION_S;
        g_game.vs_sub_100ms = 0u;
        g_game.vs_income_sec = 0u;
    } else {
        g_game.gold = st->start_gold;
        g_game.wave_break_100ms = 3u;
        LoadWave(1u);
    }

    GameCore_MarkAllDirty();
}

void GameCore_InitMode(GameMode_t mode)
{
    uint8_t sid = (mode == GAME_MODE_VS) ? 0u : g_game.stage_id;
    GameCore_InitStage(mode, sid);
}

void GameCore_Init(void)
{
    memset(&g_stats, 0, sizeof(g_stats));
    GameCore_InitStage(GAME_MODE_SOLO, 0u);
    g_game.state = GAME_STATE_TITLE;
    g_game.settings_tab = 0u;
    g_game.about_tab = ABOUT_DEVICE;
    g_game.about_help_page = 0u;
    g_game.about_tower_page = 0u;
    g_game.select_idx = 1u; /* Default to Skyline chapter */
    g_game.theme_id = THEME_SKY;
    g_game.stage_id = 0u;
    g_game.stage_pick = 0u;
    g_game.menu_toast_ticks = 0u;
    g_game.menu_toast_kind = 0u;
    g_game.touch_down_valid = 0u;
    g_game.title_dirty = 1u;
    g_game.any_dirty = 1u;
    g_game.full_redraw = 0u;
    g_game.countdown_ticks = 0u;
}

void GameCore_EnterMenu(GamePlayState_t menu_st)
{
    if (!GAME_IS_MENU_STATE(menu_st)) {
        menu_st = GAME_STATE_TITLE;
    }
    if (menu_st == GAME_STATE_ABOUT) {
        g_game.about_tab = ABOUT_DEVICE;
        g_game.about_device_page = 0u;
    }
    g_game.state = menu_st;
    g_game.pause_menu = 0u;
    g_game.menu_toast_ticks = 0u;
    g_game.menu_toast_kind = 0u;
    g_game.touch_down_valid = 0u;
    g_game.title_dirty = 1u;
    g_game.any_dirty = 1u;
    g_game.full_redraw = 0u;
    g_game.hud_dirty = 0u;
    g_game.banner_dirty = 0u;
    g_game.countdown_ticks = 0u;
    g_game.tut_step = TUT_NONE;
}

static void StartStageWithTutorialCheck(uint8_t stage_id)
{
    GameCore_InitStage(GAME_MODE_SOLO, stage_id);
    if ((stage_id == 0u) && (g_stats.sky_best_wave < 1u)) {
        g_stats.sky_best_wave = 1u;
    }
    if ((stage_id == 0u) && (!s_tut_completed)) {
        g_game.tut_step = TUT_TAP_SPOT;
        g_game.countdown_ticks = 0u;
    }
    GameAudio_Play(AUDIO_SFX_SELECT);
}

void GameCore_StartFromTitle(void)
{
    StartStageWithTutorialCheck(0u);
}

void GameCore_SetWifiReady(uint8_t ready)
{
    g_game.wifi_ready = ready ? 1u : 0u;
    if (!GAME_IS_MENU_STATE(g_game.state)) {
        g_game.hud_dirty = 1u;
        g_game.any_dirty = 1u;
    }
}

uint8_t GameCore_GetAttackCost(MonsterType_t type)
{
    if (type == MON_BOSS) { return 60u; }
    if (type == MON_FAST) { return 35u; }
    return 20u;
}

uint8_t GameCore_WifiSpawn(MonsterType_t type)
{
    uint8_t cost;

    if ((g_game.mode != GAME_MODE_VS) || (g_game.state != GAME_STATE_RUNNING) ||
        (g_game.tut_step != TUT_NONE) || (g_game.countdown_ticks > 0u)) {
        return 0u;
    }

    cost = GameCore_GetAttackCost(type);
    if (g_game.vs_energy < cost) {
        return 0u;
    }

    if (!GameCore_SpawnMonster(type)) {
        return 0u;
    }

    g_game.vs_energy = (uint8_t)(g_game.vs_energy - cost);
    return 1u;
}

uint8_t GameCore_SpawnMonster(MonsterType_t type)
{
    uint8_t i;
    int16_t base_hp;
    int16_t sx, sy;
    const StageDef_t *st = GameCore_GetCurStage();

    for (i = 0u; i < GAME_MAX_MONSTERS; i++) {
        if (!g_game.monsters[i].active) {
            if (type == MON_BOSS) {
                base_hp = (int16_t)(220 + (int16_t)g_game.wave * 45);
            } else if (type == MON_FAST) {
                base_hp = (int16_t)(38 + (int16_t)g_game.wave * 8);
            } else {
                base_hp = (int16_t)(55 + (int16_t)g_game.wave * 14);
            }
            if ((g_game.mode == GAME_MODE_SOLO) && (st->hp_scale_pct != 100u)) {
                base_hp = (int16_t)(((int32_t)base_hp * (int32_t)st->hp_scale_pct) / 100);
            }

            TileCenter(st->path_col[0], st->path_row[0], &sx, &sy);

            g_game.monsters[i].active = 1u;
            g_game.monsters[i].type = (uint8_t)type;
            g_game.monsters[i].wp_idx = 1u;
            g_game.monsters[i].slow_ticks = 0u;
            g_game.monsters[i].face_left = 0u;
            g_game.monsters[i].x100 = (int16_t)(sx * 100);
            g_game.monsters[i].y100 = (int16_t)(sy * 100);
            g_game.monsters[i].hp = base_hp;
            g_game.monsters[i].max_hp = base_hp;
            g_game.monsters[i].id = g_game.next_mon_id++;
            if (g_game.next_mon_id == 0u) {
                g_game.next_mon_id = 1u;
            }

            MarkMonsterDirty(&g_game.monsters[i]);
            return 1u;
        }
    }
    return 0u;
}

void GameCore_OnWaveTimerTick(void)
{
    uint8_t step;
    MonsterType_t next_type;

    if ((g_game.state != GAME_STATE_RUNNING) ||
        (g_game.tut_step != TUT_NONE) ||
        (g_game.countdown_ticks > 0u)) {
        return;
    }

    if (g_game.mode == GAME_MODE_VS) {
        if (g_game.vs_energy < GAME_VS_MAX_ENERGY) {
            g_game.vs_energy++;
        }
        g_game.vs_sub_100ms++;
        if (g_game.vs_sub_100ms >= 10u) {
            g_game.vs_sub_100ms = 0u;
            if (g_game.vs_time_left > 0u) {
                g_game.vs_time_left--;
            }
            g_game.wave = (uint8_t)(1u + (GAME_VS_DURATION_S - g_game.vs_time_left) / 12u);
            g_game.vs_income_sec++;
            if (g_game.vs_income_sec >= 2u) {
                g_game.vs_income_sec = 0u;
                g_game.gold = (uint16_t)(g_game.gold + 6u);
                MarkPopupDirtyOnly();
            }
            g_game.hud_dirty = 1u;
            g_game.any_dirty = 1u;
            if (g_game.vs_time_left == 0u) {
                g_game.state = GAME_STATE_WIN;
                g_stats.vs_wins++;
                ClearSelection();
                g_game.banner_dirty = 1u;
                g_game.any_dirty = 1u;
                GameAudio_Play(AUDIO_SFX_WIN);
            }
        }
        return;
    }

    for (step = 0u; step < g_game.speed_mult; step++) {
        if (g_game.wave_break_100ms > 0u) {
            g_game.wave_break_100ms--;
            continue;
        }

        if (g_game.wave_spawning) {
            if (g_game.spawn_cd_100ms > 0u) {
                g_game.spawn_cd_100ms--;
            }
            if (g_game.spawn_cd_100ms == 0u) {
                if ((g_game.wave_rem_norm == 0u) &&
                    (g_game.wave_rem_fast == 0u) &&
                    (g_game.wave_rem_boss == 0u)) {
                    g_game.wave_spawning = 0u;
                } else {
                    if ((g_game.wave_rem_norm >= g_game.wave_rem_fast) && (g_game.wave_rem_norm > 0u)) {
                        next_type = MON_NORMAL;
                        g_game.wave_rem_norm--;
                    } else if (g_game.wave_rem_fast > 0u) {
                        next_type = MON_FAST;
                        g_game.wave_rem_fast--;
                    } else {
                        next_type = MON_BOSS;
                        g_game.wave_rem_boss--;
                    }

                    if (GameCore_SpawnMonster(next_type)) {
                        g_game.spawn_cd_100ms = s_waves[g_game.wave - 1u].interval_100ms;
                    } else {
                        if (next_type == MON_NORMAL) { g_game.wave_rem_norm++; }
                        else if (next_type == MON_FAST) { g_game.wave_rem_fast++; }
                        else { g_game.wave_rem_boss++; }
                        g_game.spawn_cd_100ms = 3u;
                    }
                }
            }
        } else {
            if (CountActiveMonsters() == 0u) {
                if (g_game.wave >= GAME_TOTAL_WAVES) {
                    if (g_stats.sky_best_wave < GAME_TOTAL_WAVES) {
                        g_stats.sky_best_wave = GAME_TOTAL_WAVES;
                    }
                    if (g_game.stage_id < GAME_STAGE_COUNT) {
                        g_stats.stage_cleared[g_game.stage_id] = 1u;
                        RecomputeClearedCount();
                    }
                    g_game.state = GAME_STATE_WIN;
                    ClearSelection();
                    g_game.hud_dirty = 1u;
                    g_game.banner_dirty = 1u;
                    g_game.any_dirty = 1u;
                    GameAudio_Play(AUDIO_SFX_WIN);
                    return;
                } else {
                    g_game.wave++;
                    if (g_game.wave > g_stats.sky_best_wave) {
                        g_stats.sky_best_wave = g_game.wave;
                    }
                    LoadWave(g_game.wave);
                    g_game.wave_break_100ms = 25u;
                    g_game.hud_dirty = 1u;
                    g_game.any_dirty = 1u;
                    if (g_game.wave == GAME_TOTAL_WAVES) {
                        GameAudio_Play(AUDIO_SFX_FINAL_WAVE);
                    }
                }
            }
        }
    }
}

static void StepMonsters(void)
{
    uint8_t i;
    Monster_t *m;
    int16_t tx, ty;
    int32_t dx, dy, spd;
    uint8_t dmg;
    const StageDef_t *st = GameCore_GetCurStage();

    for (i = 0u; i < GAME_MAX_MONSTERS; i++) {
        m = &g_game.monsters[i];
        if (!m->active) {
            continue;
        }

        MarkMonsterDirty(m);
        spd = (m->type == MON_FAST) ? 195 : ((m->type == MON_BOSS) ? 85 : 125);
        if (m->slow_ticks > 0u) {
            m->slow_ticks--;
            spd = spd * 3 / 5;
        }

        if (m->wp_idx >= st->path_len) {
            m->active = 0u;
            continue;
        }

        TileCenter(st->path_col[m->wp_idx], st->path_row[m->wp_idx], &tx, &ty);
        dx = tx * 100 - m->x100;
        dy = ty * 100 - m->y100;
        if (dx != 0) { m->face_left = (uint8_t)(dx < 0); }

        /* All eight paths use orthogonal grid segments. Snap at each turn. */
        if ((dx >= -spd) && (dx <= spd) && (dy >= -spd) && (dy <= spd)) {
            m->x100 = (int16_t)(tx * 100);
            m->y100 = (int16_t)(ty * 100);
            m->wp_idx++;
            if (m->wp_idx >= st->path_len) {
                /* Reached Carrot */
                dmg = (m->type == MON_BOSS) ? 3u : 1u;
                m->active = 0u;
                if (g_game.carrot_hp > dmg) {
                    g_game.carrot_hp = (uint8_t)(g_game.carrot_hp - dmg);
                } else {
                    g_game.carrot_hp = 0u;
                }
                g_game.hurt_flash_ticks = 15u;
                MarkCarrotAreaDirty();
                GameAudio_Play(AUDIO_SFX_HURT);
                if (g_game.carrot_hp == 0u) {
                    g_game.state = GAME_STATE_LOSE;
                    ClearSelection();
                    g_game.banner_dirty = 1u;
                    g_game.any_dirty = 1u;
                    GameAudio_Play(AUDIO_SFX_LOSE);
                    return;
                }
                continue;
            }
        } else if (dx != 0) {
            m->x100 = (int16_t)(m->x100 + ((dx > 0) ? spd : -spd));
        } else {
            m->y100 = (int16_t)(m->y100 + ((dy > 0) ? spd : -spd));
        }
        MarkMonsterDirty(m);
    }
}

static void MarkBeamDirty(const Beam_t *b)
{
    int16_t x0 = (b->x0 < b->x1) ? b->x0 : b->x1;
    int16_t y0 = (b->y0 < b->y1) ? b->y0 : b->y1;
    int16_t x1 = (b->x0 > b->x1) ? b->x0 : b->x1;
    int16_t y1 = (b->y0 > b->y1) ? b->y0 : b->y1;
    GameCore_MarkBoxDirty(x0 - 1, y0 - 1, x1 + 1, y1 + 1);
}

/* Visuals have a separate bounded pool. A full pool never cancels a hit. */
static void SpawnBeam(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t color)
{
    uint8_t i;
    for (i = 0u; i < GAME_MAX_BEAMS; i++) {
        Beam_t *b = &g_game.beams[i];
        if (b->ticks_left == 0u) {
            b->x0 = x0;
            b->y0 = y0;
            b->x1 = x1;
            b->y1 = y1;
            b->color = color;
            b->ticks_left = 4u;
            MarkBeamDirty(b);
            return;
        }
    }
}

static void DamageArea(int16_t x100, int16_t y100, uint8_t radius,
                       int16_t damage, uint8_t slow, uint8_t hit_obstacles)
{
    uint8_t i;
    int32_t r = radius * 100;
    int32_t limit = r * r;
    for (i = 0u; i < GAME_MAX_MONSTERS; i++) {
        const Monster_t *m = &g_game.monsters[i];
        if (m->active && (DistSq(m->x100 - x100, m->y100 - y100) <= limit)) {
            DamageMonster(i, damage, slow);
        }
    }
    if (hit_obstacles) {
        for (i = 0u; i < GAME_MAX_OBSTACLES; i++) {
            int16_t x, y;
            if (!g_game.obstacles[i].active) { continue; }
            GameCore_GetObstacleCenter(&g_game.obstacles[i], &x, &y);
            if (DistSq(x * 100 - x100, y * 100 - y100) <= limit) {
                DamageObstacle(i, damage);
            }
        }
    }
}

static void FireFan(int16_t cx, int16_t cy, int16_t tx, int16_t ty,
                    const TowerLevel_t *lv)
{
    int32_t dx = tx - cx;
    int32_t dy = ty - cy;
    int32_t len_sq = DistSq(dx, dy);
    int32_t len = (int32_t)FastISqrt32((uint32_t)len_sq);
    int32_t range_sq = lv->range * lv->range * 10000;
    uint8_t i;

    if (len == 0) { return; }
    SpawnBeam(cx, cy, (int16_t)(cx + dx * lv->range / len),
              (int16_t)(cy + dy * lv->range / len), 0x07F5u);
    /* Forward half-plane, 13 px either side of the ray, clipped to range. */
    for (i = 0u; i < GAME_MAX_MONSTERS; i++) {
        const Monster_t *m = &g_game.monsters[i];
        int32_t mx, my, cross;
        if (!m->active) { continue; }
        mx = m->x100 / 100 - cx;
        my = m->y100 / 100 - cy;
        if ((DistSq(m->x100 - cx * 100, m->y100 - cy * 100) > range_sq) ||
            (dx * mx + dy * my < 0)) { continue; }
        cross = dx * my - dy * mx;
        if (cross * cross <= 13 * 13 * len_sq) {
            DamageMonster(i, lv->damage, 0u);
        }
    }
}

static void FireChain(int16_t cx, int16_t cy, uint8_t target,
                      const TowerLevel_t *lv, uint8_t hits)
{
    uint32_t seen = 0u;
    uint8_t j;
    while ((hits > 0u) && (target < GAME_MAX_MONSTERS)) {
        const Monster_t *m = &g_game.monsters[target];
        int32_t nearest = 56 * 56 + 1;
        int16_t x = (int16_t)(m->x100 / 100);
        int16_t y = (int16_t)(m->y100 / 100);
        SpawnBeam(cx, cy, x, y, 0xC29Fu);
        seen |= 1uL << target;
        DamageMonster(target, lv->damage, 0u);
        hits--;
        if (!hits) { break; }
        target = GAME_MAX_MONSTERS;
        for (j = 0u; j < GAME_MAX_MONSTERS; j++) {
            const Monster_t *next = &g_game.monsters[j];
            int32_t d;
            if (!next->active || (seen & (1uL << j))) { continue; }
            d = DistSq(next->x100 / 100 - x, next->y100 / 100 - y);
            if (d < nearest) {
                nearest = d;
                target = j;
            }
        }
        cx = x;
        cy = y;
    }
}

static void FireTower(Tower_t *t, int16_t cx, int16_t cy, int16_t tx, int16_t ty,
                      uint8_t is_obs, uint8_t target_idx, const TowerLevel_t *lv)
{
    uint8_t i;
    AudioSfxId_t sound = AUDIO_SFX_SHOOT_BOTTLE;

    if (t->type == TOWER_SUN) {
        SpawnEffect(cx, cy, lv->range, 0xFDC0u);
        DamageArea((int16_t)(cx * 100), (int16_t)(cy * 100), lv->range, lv->damage, 0u, 0u);
        if (is_obs) { DamageObstacle(target_idx, lv->damage); }
        sound = AUDIO_SFX_SHOOT_CANNON;
    } else if (t->type == TOWER_FAN) {
        FireFan(cx, cy, tx, ty, lv);
        if (is_obs) { DamageObstacle(target_idx, lv->damage); }
    } else if (t->type == TOWER_MAGIC) {
        if (is_obs) {
            SpawnBeam(cx, cy, tx, ty, 0xC29Fu);
            DamageObstacle(target_idx, lv->damage);
        } else {
            FireChain(cx, cy, target_idx, lv, (uint8_t)(2u + t->level));
        }
        sound = AUDIO_SFX_SHOOT_ICE;
    } else {
        Bullet_t *bl;
        for (i = 0u; i < GAME_MAX_BULLETS; i++) {
            if (!g_game.bullets[i].active) { break; }
        }
        if (i == GAME_MAX_BULLETS) { return; }
        bl = &g_game.bullets[i];
        bl->active = 1u;
        bl->tower_type = t->type;
        bl->level = t->level;
        bl->target_idx = target_idx;
        bl->target_is_obs = is_obs;
        bl->target_id = is_obs ? 0u : g_game.monsters[target_idx].id;
        bl->damage = lv->damage;
        bl->splash_r = lv->splash;
        bl->slow_ticks = lv->slow;
        bl->x100 = (int16_t)(cx * 100);
        bl->y100 = (int16_t)(cy * 100);
        bl->tx100 = (int16_t)(tx * 100);
        bl->ty100 = (int16_t)(ty * 100);
        if (t->type == TOWER_ICE) { sound = AUDIO_SFX_SHOOT_ICE; }
        if (t->type == TOWER_CANNON) { sound = AUDIO_SFX_SHOOT_CANNON; }
    }

    t->cooldown = lv->cooldown;
    t->aim_dx = (int16_t)(tx - cx);
    t->aim_dy = (int16_t)(ty - cy);
    if (GameCore_TowerRecoil(t)) { GameCore_MarkTileDirty(t->col, t->row); }
    GameAudio_Play(sound);
}

static void StepTowers(void)
{
    uint8_t i, j;
    for (i = 0u; i < GAME_MAX_TOWERS; i++) {
        Tower_t *t = &g_game.towers[i];
        const TowerLevel_t *lv;
        int16_t cx, cy;
        int32_t range_sq;
        int8_t best = -1;
        uint8_t best_wp = 0u;
        if (!t->active) { continue; }
        if (t->cooldown > 0u) {
            uint8_t recoil = GameCore_TowerRecoil(t);
            t->cooldown--;
            if (recoil && !GameCore_TowerRecoil(t)) { GameCore_MarkTileDirty(t->col, t->row); }
            continue;
        }
        lv = TowerLevel((TowerType_t)t->type, t->level);
        TileCenter(t->col, t->row, &cx, &cy);
        range_sq = lv->range * lv->range;
        if ((g_game.target_obs >= 0) && (g_game.target_obs < (int8_t)GAME_MAX_OBSTACLES) &&
            g_game.obstacles[g_game.target_obs].active) {
            int16_t ox, oy;
            GameCore_GetObstacleCenter(&g_game.obstacles[g_game.target_obs], &ox, &oy);
            if (DistSq(ox - cx, oy - cy) <= range_sq) {
                FireTower(t, cx, cy, ox, oy, 1u, (uint8_t)g_game.target_obs, lv);
                continue;
            }
        }
        /* Keep targeting in the same units as the hit test, even at the rim. */
        for (j = 0u; j < GAME_MAX_MONSTERS; j++) {
            const Monster_t *m = &g_game.monsters[j];
            if (!m->active || ((best >= 0) && (m->wp_idx <= best_wp))) { continue; }
            if (DistSq(m->x100 - cx * 100, m->y100 - cy * 100) <= range_sq * 10000) {
                best = (int8_t)j;
                best_wp = m->wp_idx;
            }
        }
        if (best >= 0) {
            const Monster_t *m = &g_game.monsters[best];
            FireTower(t, cx, cy, (int16_t)(m->x100 / 100), (int16_t)(m->y100 / 100),
                      0u, (uint8_t)best, lv);
        }
    }
}

static void StepBullets(void)
{
    uint8_t i;
    for (i = 0u; i < GAME_MAX_BULLETS; i++) {
        Bullet_t *bl = &g_game.bullets[i];
        const Monster_t *target = 0;
        int32_t dx, dy, d_sq, spd, dist;
        if (!bl->active) { continue; }

        GameCore_MarkRectDirty((int16_t)(bl->x100 / 100), (int16_t)(bl->y100 / 100), 4);
        if (!bl->target_is_obs && (bl->target_idx < GAME_MAX_MONSTERS)) {
            const Monster_t *m = &g_game.monsters[bl->target_idx];
            if (m->active && (m->id == bl->target_id)) {
                target = m;
                bl->tx100 = m->x100;
                bl->ty100 = m->y100;
            }
        }
        spd = (bl->tower_type == TOWER_CANNON) ? 480 : 620;
        dx = bl->tx100 - bl->x100;
        dy = bl->ty100 - bl->y100;
        d_sq = DistSq(dx, dy);
        if (d_sq > spd * spd) {
            dist = (int32_t)FastISqrt32((uint32_t)d_sq);
            bl->x100 = (int16_t)(bl->x100 + dx * spd / dist);
            bl->y100 = (int16_t)(bl->y100 + dy * spd / dist);
            GameCore_MarkRectDirty((int16_t)(bl->x100 / 100), (int16_t)(bl->y100 / 100), 4);
            continue;
        }
        bl->active = 0u;
        if (bl->splash_r > 0u) {
            uint8_t cannon = (uint8_t)(bl->tower_type == TOWER_CANNON);
            SpawnEffect((int16_t)(bl->tx100 / 100), (int16_t)(bl->ty100 / 100),
                        bl->splash_r, cannon ? 0xFC00u : 0x55FFu);
            DamageArea(bl->tx100, bl->ty100, bl->splash_r, bl->damage, bl->slow_ticks, cannon);
            if (!cannon && bl->target_is_obs) { DamageObstacle(bl->target_idx, bl->damage); }
        } else if (bl->target_is_obs) {
            DamageObstacle(bl->target_idx, bl->damage);
        } else if (target != 0) {
            int16_t dmg = bl->damage;
            if ((bl->tower_type == TOWER_FISHBONE) && (target->type == MON_BOSS)) {
                dmg = (int16_t)(dmg * 2);
            }
            DamageMonster(bl->target_idx, dmg, bl->slow_ticks);
        }
    }
}

static void StepEffects(void)
{
    uint8_t i;
    Effect_t *ef;

    for (i = 0u; i < GAME_MAX_EFFECTS; i++) {
        ef = &g_game.effects[i];
        if (!ef->active) {
            continue;
        }
        if (ef->ticks_left > 1u) {
            ef->ticks_left--;
        } else {
            ef->active = 0u;
        }
        GameCore_MarkRectDirty(ef->x, ef->y, GameCore_EffectRadius(ef) + 1);
    }
    for (i = 0u; i < GAME_MAX_BEAMS; i++) {
        Beam_t *beam = &g_game.beams[i];
        if (beam->ticks_left && (--beam->ticks_left == 0u)) {
            MarkBeamDirty(beam);
        }
    }
}

void GameCore_Step(void)
{
    uint8_t s;

    if (GAME_IS_MENU_STATE(g_game.state)) {
        if (g_game.menu_toast_ticks > 0u) {
            g_game.menu_toast_ticks--;
            if (g_game.menu_toast_ticks == 0u) {
                g_game.menu_toast_kind = 0u;
                g_game.title_dirty = 1u;
                g_game.any_dirty = 1u;
            }
        }
        return;
    }

    if (g_game.state != GAME_STATE_RUNNING) {
        return;
    }

    /* Interactive tutorial: only animate the bouncing pointer/spot & carrot */
    if (g_game.tut_step != TUT_NONE) {
        g_game.anim_tick++;
        if ((g_game.anim_tick % 6u) == 0u) {
            /* Refresh left pointer/hand area without redrawing the whole right card */
            GameCore_MarkBoxDirty(14, 66, 158, 198);
        }
        if ((g_game.carrot_hp == 10u) && ((g_game.anim_tick % 14u) == 0u)) {
            MarkCarrotAreaDirty();
        }
        return;
    }

    /* Pre-game 3-2-1-GO countdown (real-time, independent of 2X speed) */
    if (g_game.countdown_ticks > 0u) {
        if ((g_game.countdown_ticks == 100u) ||
            (g_game.countdown_ticks == 70u) ||
            (g_game.countdown_ticks == 40u)) {
            GameAudio_Play(AUDIO_SFX_COUNTDOWN);
            MarkCountdownAreaDirty();
        } else if (g_game.countdown_ticks == 10u) {
            GameAudio_Play(AUDIO_SFX_GO);
            MarkCountdownAreaDirty();
        }
        g_game.countdown_ticks--;
        if ((g_game.countdown_ticks == 0u) || ((g_game.countdown_ticks % 3u) == 0u)) {
            MarkCountdownAreaDirty();
        }
    }

    for (s = 0u; s < g_game.speed_mult; s++) {
        if (g_game.state != GAME_STATE_RUNNING) {
            break;
        }
        g_game.anim_tick++;
        if ((g_game.carrot_hp == 10u) && ((g_game.anim_tick % 14u) == 0u)) {
            MarkCarrotAreaDirty();
        }
        if ((g_game.target_obs >= 0) && ((g_game.anim_tick % 8u) == 0u)) {
            MarkObstacleDirty((uint8_t)g_game.target_obs);
        }
        if (g_game.hurt_flash_ticks > 0u) {
            g_game.hurt_flash_ticks--;
            MarkCarrotAreaDirty();
        }
        if (g_game.countdown_ticks == 0u) {
            StepMonsters();
            if (g_game.state != GAME_STATE_RUNNING) {
                break;
            }
        }
        StepTowers();
        StepBullets();
        StepEffects();
    }
}

static uint8_t BuildButtonAt(const PopupLayout_t *pop, int16_t x, int16_t y)
{
    uint8_t i;
    for (i = 0u; i < GameCore_GetCurStage()->tower_count; i++) {
        if (PointInRect(x, y, &pop->btn[i], 2)) { return i; }
    }
    return GAME_BUILD_SLOTS;
}

static void HandleTutorialTouch(int16_t x, int16_t y)
{
    UiRect_t skip_r;
    UiRect_t spot_r;
    PopupLayout_t pop;

    skip_r.x = TUT_SKIP_X;
    skip_r.y = TUT_SKIP_Y;
    skip_r.w = TUT_SKIP_W;
    skip_r.h = TUT_SKIP_H;

    spot_r.x = (int16_t)((uint16_t)TUT_SPOT_COL * TILE_SIZE);
    spot_r.y = (int16_t)((uint16_t)MAP_Y_START + (uint16_t)TUT_SPOT_ROW * TILE_SIZE);
    spot_r.w = (int16_t)TILE_SIZE;
    spot_r.h = (int16_t)TILE_SIZE;

    /* Pink SKIP bookmark finishes tutorial immediately */
    if (PointInRect(x, y, &skip_r, 6)) {
        FinishTutorial();
        return;
    }

    if (g_game.tut_step == TUT_TAP_SPOT) {
        if (PointInRect(x, y, &spot_r, 10)) {
            g_game.sel_col = (int8_t)TUT_SPOT_COL;
            g_game.sel_row = (int8_t)TUT_SPOT_ROW;
            g_game.gp_popup_idx = 0u;
            g_game.tut_step = TUT_PICK_TOWER;
            MarkSelectedTileAndRangeDirty(g_game.sel_col, g_game.sel_row);
            MarkTutorialAreaDirty();
            GameAudio_Play(AUDIO_SFX_SELECT);
        }
    } else if (g_game.tut_step == TUT_PICK_TOWER) {
        GameCore_GetPopupLayout(&pop);
        if (pop.active) {
            uint8_t slot = BuildButtonAt(&pop, x, y);
            uint8_t built = TryBuildTower(slot);
            if (built) {
                g_game.tut_step = TUT_TAP_TOWER;
                MarkTutorialAreaDirty();
            }
        }
    } else if (g_game.tut_step == TUT_TAP_TOWER) {
        if (PointInRect(x, y, &spot_r, 10)) {
            g_game.sel_col = (int8_t)TUT_SPOT_COL;
            g_game.sel_row = (int8_t)TUT_SPOT_ROW;
            g_game.tut_step = TUT_UPGRADE;
            MarkSelectedTileAndRangeDirty(g_game.sel_col, g_game.sel_row);
            MarkTutorialAreaDirty();
            GameAudio_Play(AUDIO_SFX_SELECT);
        }
    } else if (g_game.tut_step == TUT_UPGRADE) {
        GameCore_GetPopupLayout(&pop);
        if (pop.active && PointInRect(x, y, &pop.btn[0], 4)) {
            if (TryUpgradeSelectedTower()) {
                FinishTutorial();
            }
        } else if (pop.active && PointInRect(x, y, &pop.btn[1], 4)) {
            SellSelectedTower();
            FinishTutorial();
        }
    }
}

static void FlipAboutPage(uint8_t next)
{
    uint8_t *page;
    uint8_t count;
    switch (g_game.about_tab) {
    case ABOUT_HELP: page = &g_game.about_help_page;   count = GAME_HELP_PAGES;   break;
    case ABOUT_TOWERS: page = &g_game.about_tower_page;  count = GAME_TOWER_PAGES;  break;
    case ABOUT_DEVICE: page = &g_game.about_device_page; count = GAME_DEVICE_PAGES; break;
    default: return;
    }
    *page = (uint8_t)((*page + (next ? 1u : count - 1u)) % count);
    g_game.title_dirty = 1u;
    g_game.any_dirty = 1u;
    GameAudio_Play(AUDIO_SFX_SELECT);
}

uint8_t GameCore_SelectedStage(const GameState_t *state)
{
    return (uint8_t)((state->theme_id % GAME_THEME_COUNT) * GAME_STAGES_PER_THEME +
                     (state->stage_pick % GAME_STAGES_PER_THEME));
}

static void FlipStage(int8_t direction)
{
    int16_t next = (int16_t)(g_game.stage_pick + direction);
    if (next < 0 || next >= (int16_t)GAME_STAGES_PER_THEME) { return; }
    g_game.stage_pick = (uint8_t)next;
    g_game.title_dirty = 1u;
    g_game.any_dirty = 1u;
    GameAudio_Play(AUDIO_SFX_SELECT);
}

static void OpenPauseMenu(void)
{
    if (g_game.tut_step == TUT_NONE) { ClearSelection(); }
    g_game.state = GAME_STATE_PAUSED;
    g_game.pause_menu = 1u;
    g_game.pause_choice = 0u;
    GameCore_MarkAllDirty();
    GameAudio_Play(AUDIO_SFX_SELECT);
}

static void ChoosePauseAction(uint8_t choice)
{
    switch (choice) {
    case 0u:
        g_game.pause_menu = 0u;
        g_game.state = GAME_STATE_RUNNING;
        GameCore_MarkAllDirty();
        break;
    case 1u:
        GameCore_InitStage(g_game.mode, g_game.stage_id);
        break;
    case 2u:
        if (g_game.mode == GAME_MODE_VS) {
            GameCore_EnterMenu(GAME_STATE_TITLE);
        } else {
            g_game.select_idx = (uint8_t)(1u + g_game.theme_id);
            GameCore_EnterMenu(GAME_STATE_STAGE_SELECT);
        }
        break;
    case 3u:
        g_game.select_idx = (uint8_t)(1u + g_game.theme_id);
        GameCore_EnterMenu(GAME_STATE_SELECT);
        break;
    default: return;
    }
    GameAudio_Play(AUDIO_SFX_SELECT);
}

void GameCore_HandleTouch(int16_t x, int16_t y)
{
    int8_t new_col, new_row;
    int8_t oidx;
    PopupLayout_t pop;

    if (g_game.gp_active && !g_game.pause_menu) {
        if ((g_game.gp_col >= 0) && (g_game.gp_row >= 0)) {
            GameCore_MarkTileDirty((uint8_t)g_game.gp_col, (uint8_t)g_game.gp_row);
        }
        g_game.gp_active = 0u;
        MarkPopupDirtyOnly();
    }

    if (g_game.state == GAME_STATE_TITLE) {
        if ((x >= 28) && (x <= 108) && (y >= 124) && (y <= 186)) {
            g_game.settings_tab = 0u;
            GameCore_EnterMenu(GAME_STATE_SETTINGS);
            GameAudio_Play(AUDIO_SFX_SELECT);
        } else if ((x >= 214) && (x <= 298) && (y >= 124) && (y <= 186)) {
            GameCore_EnterMenu(GAME_STATE_ABOUT);
            GameAudio_Play(AUDIO_SFX_SELECT);
        } else if ((x >= 96) && (x <= 224) && (y >= 182) && (y <= 236)) {
            g_game.select_idx = 1u; /* Default to Skyline chapter */
            GameCore_EnterMenu(GAME_STATE_SELECT);
            GameAudio_Play(AUDIO_SFX_SELECT);
        }
        return;
    }

    if (g_game.state == GAME_STATE_SETTINGS) {
        if ((x < 54) && (y < 42)) {
            GameCore_EnterMenu(GAME_STATE_TITLE);
            GameAudio_Play(AUDIO_SFX_SELECT);
        } else if (y < 42) {
            uint8_t new_tab = g_game.settings_tab;
            if ((x >= 54) && (x <= 139)) {
                new_tab = 0u;
            } else if ((x >= 140) && (x <= 224)) {
                new_tab = 1u;
            } else if ((x >= 225) && (x <= 312)) {
                new_tab = 2u;
            }
            if (new_tab != g_game.settings_tab) {
                g_game.settings_tab = new_tab;
                g_game.title_dirty = 1u;
                g_game.any_dirty = 1u;
                GameAudio_Play(AUDIO_SFX_SELECT);
            }
        } else if ((g_game.settings_tab == 0u) && (y >= 72) && (y <= 204)) {
            if ((x >= 24) && (x <= 160)) {
                uint8_t en = GameAudio_GetSfxEnabled() ? 0u : 1u;
                GameAudio_SetSfxEnabled(en);
                g_game.title_dirty = 1u;
                g_game.any_dirty = 1u;
                if (en != 0u) {
                    GameAudio_Play(AUDIO_SFX_SELECT);
                }
            } else if ((x >= 161) && (x <= 296)) {
                uint8_t en = GameAudio_GetBgmEnabled() ? 0u : 1u;
                GameAudio_SetBgmEnabled(en);
                g_game.title_dirty = 1u;
                g_game.any_dirty = 1u;
                GameAudio_Play(AUDIO_SFX_SELECT);
            }
        }
        return;
    }

    if (g_game.state == GAME_STATE_ABOUT) {
        if ((x < ABOUT_X0) && (y < 42)) {
            GameCore_EnterMenu(GAME_STATE_TITLE);
            GameAudio_Play(AUDIO_SFX_SELECT);
        } else if (y < 42) {
            uint8_t new_tab = (x < ABOUT_X1) ? ABOUT_DEVICE : (x < ABOUT_X2) ? ABOUT_HELP :
                              (x < ABOUT_X3) ? ABOUT_MONSTERS : ABOUT_TOWERS;
            if (new_tab != g_game.about_tab) {
                g_game.about_tab = new_tab;
                g_game.title_dirty = 1u;
                g_game.any_dirty = 1u;
                GameAudio_Play(AUDIO_SFX_SELECT);
            }
        } else {
            g_game.touch_down_valid = 1u;
            g_game.touch_down_x = x;
            g_game.touch_down_y = y;
        }
        return;
    }

    if (g_game.state == GAME_STATE_SELECT) {
        if ((x < 80) && (y < 32)) {
            GameCore_EnterMenu(GAME_STATE_TITLE);
            GameAudio_Play(AUDIO_SFX_SELECT);
        } else if ((x > 240) && (y < 32)) {
            GameCore_EnterMenu(GAME_STATE_ABOUT);
            GameAudio_Play(AUDIO_SFX_SELECT);
        } else if ((x < 68) && (y >= 70) && (y <= 186)) {
            if (g_game.select_idx > 0u) {
                g_game.select_idx--;
                g_game.menu_toast_ticks = 0u;
                g_game.menu_toast_kind = 0u;
                g_game.title_dirty = 1u;
                g_game.any_dirty = 1u;
                GameAudio_Play(AUDIO_SFX_SELECT);
            }
        } else if ((x > 252) && (y >= 70) && (y <= 186)) {
            if (g_game.select_idx < 4u) {
                g_game.select_idx++;
                g_game.menu_toast_ticks = 0u;
                g_game.menu_toast_kind = 0u;
                g_game.title_dirty = 1u;
                g_game.any_dirty = 1u;
                GameAudio_Play(AUDIO_SFX_SELECT);
            }
        } else if ((x >= 68) && (x <= 252) && (y >= 32)) {
            g_game.touch_down_valid = 1u;
            g_game.touch_down_x = x;
            g_game.touch_down_y = y;
        }
        return;
    }

    if (g_game.state == GAME_STATE_STAGE_SELECT) {
        if ((x < 68) && (y < 38)) {
            g_game.select_idx = (uint8_t)(1u + (g_game.theme_id % GAME_THEME_COUNT));
            GameCore_EnterMenu(GAME_STATE_SELECT);
            GameAudio_Play(AUDIO_SFX_SELECT);
        } else {
            /* Defer taps until release so a swipe over the map never starts it. */
            g_game.touch_down_valid = 1u;
            g_game.touch_down_x = x;
            g_game.touch_down_y = y;
        }
        return;
    }

    if ((g_game.state == GAME_STATE_WIN) || (g_game.state == GAME_STATE_LOSE)) {
        if ((x < 160) && (y >= 146)) {
            if (g_game.mode == GAME_MODE_VS) {
                GameCore_EnterMenu(GAME_STATE_TITLE);
            } else {
                g_game.theme_id = s_stages[g_game.stage_id].theme_id;
                g_game.select_idx = (uint8_t)(1u + g_game.theme_id);
                GameCore_EnterMenu(GAME_STATE_STAGE_SELECT);
            }
            GameAudio_Play(AUDIO_SFX_SELECT);
        } else if ((g_game.state == GAME_STATE_WIN) && (g_game.mode == GAME_MODE_SOLO) &&
                   ((uint8_t)(g_game.stage_id + 1u) < GAME_STAGE_COUNT)) {
            StartStageWithTutorialCheck((uint8_t)(g_game.stage_id + 1u));
        } else {
            GameCore_InitStage(g_game.mode, g_game.stage_id);
            GameAudio_Play(AUDIO_SFX_SELECT);
        }
        return;
    }

    if (g_game.pause_menu) {
        if ((x >= PAUSE_BTN_X) && (x < PAUSE_BTN_X + PAUSE_BTN_W) &&
            (y >= PAUSE_BTN_Y) && (y < PAUSE_BTN_Y + (int16_t)PAUSE_CHOICES * PAUSE_BTN_STEP)) {
            int16_t dy = (int16_t)(y - PAUSE_BTN_Y);
            if (dy % PAUSE_BTN_STEP < PAUSE_BTN_H) {
                ChoosePauseAction((uint8_t)(dy / PAUSE_BTN_STEP));
            }
        } else if ((y < (int16_t)HUD_TOP_H) && (x >= HUD_PAUSE_X) && (x < HUD_SOUND_X)) {
            ChoosePauseAction(0u);
        }
        return;
    }
    if (y < (int16_t)HUD_TOP_H) {
        if (x >= HUD_SOUND_X && x < HUD_PERF_X) { GameCore_ToggleMute(); }
        else if (x >= HUD_MENU_X && x < HUD_SOUND_X) { OpenPauseMenu(); }
        else if (x >= HUD_PAUSE_X && x < HUD_MENU_X) { GameCore_TogglePause(); }
        else if (x >= HUD_SPEED_X && x < HUD_PAUSE_X) { GameCore_ToggleSpeed(); }
        return;
    }
    if (g_game.tut_step != TUT_NONE) {
        HandleTutorialTouch(x, y);
        return;
    }

    /* Check active floating popup buttons first (above grid tiles) */
    GameCore_GetPopupLayout(&pop);
    if (pop.active) {
        if (!pop.is_tower) {
            uint8_t slot = BuildButtonAt(&pop, x, y);
            if (slot < GAME_BUILD_SLOTS) {
                (void)TryBuildTower(slot);
                return;
            }
        } else {
            if (PointInRect(x, y, &pop.btn[0], 3)) {
                (void)TryUpgradeSelectedTower();
                return;
            }
            if (PointInRect(x, y, &pop.btn[1], 3)) {
                SellSelectedTower();
                return;
            }
        }
    }

    /* Playable 10x6 map grid touch (rows 0..5) */
    if (y >= (int16_t)(MAP_Y_START + GRID_ROWS * TILE_SIZE)) {
        /* Tapped decorative bottom cloud skirt -> close open popup */
        ClearSelection();
        return;
    }

    new_col = (int8_t)(x / (int16_t)TILE_SIZE);
    new_row = (int8_t)((y - (int16_t)MAP_Y_START) / (int16_t)TILE_SIZE);
    if ((new_col < 0) || (new_col >= (int8_t)GRID_COLS) ||
        (new_row < 0) || (new_row >= (int8_t)GRID_ROWS)) {
        ClearSelection();
        return;
    }

    /* Tapped a destructible obstacle -> toggle focus-fire target pin */
    oidx = g_game.obs_at[new_row][new_col];
    if (oidx >= 0) {
        ClearSelection();
        if (g_game.target_obs == oidx) {
            MarkObstacleDirty((uint8_t)oidx);
            g_game.target_obs = -1;
        } else {
            if (g_game.target_obs >= 0) {
                MarkObstacleDirty((uint8_t)g_game.target_obs);
            }
            g_game.target_obs = oidx;
            MarkObstacleDirty((uint8_t)oidx);
        }
        GameAudio_Play(AUDIO_SFX_SELECT);
        return;
    }

    /* Toggle or switch floating popup on grass/tower tiles */
    if ((g_game.sel_col == new_col) && (g_game.sel_row == new_row)) {
        ClearSelection();
        return;
    }

    ClearSelection();
    if (g_map_tiles[new_row][new_col] == TILE_GRASS) {
        g_game.gp_popup_idx = 0u;
        g_game.sel_col = new_col;
        g_game.sel_row = new_row;
        MarkSelectedTileAndRangeDirty(new_col, new_row);
        GameAudio_Play(AUDIO_SFX_SELECT);
    }
}

void GameCore_HandleTouchUp(int16_t x, int16_t y)
{
    int16_t dx;

    if (g_game.touch_down_valid == 0u) {
        return;
    }
    g_game.touch_down_valid = 0u;
    dx = (int16_t)(x - g_game.touch_down_x);

    if (g_game.state == GAME_STATE_ABOUT) {
        FlipAboutPage((uint8_t)((dx <= -26) || ((dx < 26) && (x >= 160))));
        return;
    }

    if (g_game.state == GAME_STATE_STAGE_SELECT) {
        int16_t down_x = g_game.touch_down_x;
        int16_t down_y = g_game.touch_down_y;
        int16_t dy = (int16_t)(y - down_y);
        if ((dx <= -26 || dx >= 26) && dx * dx > dy * dy) {
            FlipStage((dx < 0) ? 1 : -1);
        } else if ((dy > -20) && (dy < 20) && (dx > -20) && (dx < 20)) {
            if ((down_y >= 70) && (down_y <= 146) && (down_x < 62 || down_x >= 258)) {
                FlipStage((down_x < 62) ? -1 : 1);
            } else if (((down_x >= STAGE_MAP_X) && (down_x < STAGE_MAP_X + STAGE_MAP_W) &&
                        (down_y >= STAGE_MAP_Y) && (down_y < STAGE_MAP_Y + STAGE_MAP_H)) ||
                       ((down_x >= 100) && (down_x < 220) && (down_y >= STAGE_PLAY_Y - 3))) {
                StartStageWithTutorialCheck(GameCore_SelectedStage(&g_game));
            }
        }
        return;
    }

    if (g_game.state == GAME_STATE_SELECT) {
        if (dx <= -26) {
            if (g_game.select_idx < 4u) {
                g_game.select_idx++;
                g_game.menu_toast_ticks = 0u;
                g_game.menu_toast_kind = 0u;
                g_game.title_dirty = 1u;
                g_game.any_dirty = 1u;
                GameAudio_Play(AUDIO_SFX_SELECT);
            }
        } else if (dx >= 26) {
            if (g_game.select_idx > 0u) {
                g_game.select_idx--;
                g_game.menu_toast_ticks = 0u;
                g_game.menu_toast_kind = 0u;
                g_game.title_dirty = 1u;
                g_game.any_dirty = 1u;
                GameAudio_Play(AUDIO_SFX_SELECT);
            }
        } else {
            if (g_game.select_idx == 0u) {
                g_game.menu_toast_kind = 1u;
                g_game.menu_toast_ticks = 75u;
                g_game.title_dirty = 1u;
                g_game.any_dirty = 1u;
                GameAudio_Play(AUDIO_SFX_UPGRADE);
            } else if ((g_game.select_idx >= 1u) && (g_game.select_idx <= GAME_THEME_COUNT)) {
                g_game.theme_id = (uint8_t)(g_game.select_idx - 1u);
                g_game.stage_pick = 0u;
                GameCore_EnterMenu(GAME_STATE_STAGE_SELECT);
                GameAudio_Play(AUDIO_SFX_SELECT);
            }
        }
    }
}

void GameCore_HandleGamepad(GamepadKey_t key)
{
    int8_t old_c;
    int8_t old_r;
    int8_t oidx;
    uint8_t is_tower;
    uint8_t built;
    uint8_t count = GameCore_GetCurStage()->tower_count;

    if (g_game.state == GAME_STATE_TITLE) {
        if (key == GP_KEY_A) {
            g_game.select_idx = 1u;
            GameCore_EnterMenu(GAME_STATE_SELECT);
            GameAudio_Play(AUDIO_SFX_SELECT);
        } else if (key == GP_KEY_X) {
            g_game.settings_tab = 0u;
            GameCore_EnterMenu(GAME_STATE_SETTINGS);
            GameAudio_Play(AUDIO_SFX_SELECT);
        } else if (key == GP_KEY_Y) {
            GameCore_EnterMenu(GAME_STATE_ABOUT);
            GameAudio_Play(AUDIO_SFX_SELECT);
        }
        return;
    }

    if (g_game.state == GAME_STATE_SETTINGS) {
        if (key == GP_KEY_B) {
            GameCore_EnterMenu(GAME_STATE_TITLE);
            GameAudio_Play(AUDIO_SFX_SELECT);
        } else if ((key == GP_KEY_LEFT) || (key == GP_KEY_X)) {
            g_game.settings_tab = (g_game.settings_tab == 0u) ? 2u : (uint8_t)(g_game.settings_tab - 1u);
            g_game.title_dirty = 1u;
            g_game.any_dirty = 1u;
            GameAudio_Play(AUDIO_SFX_SELECT);
        } else if ((key == GP_KEY_RIGHT) || (key == GP_KEY_Y)) {
            g_game.settings_tab = (uint8_t)((g_game.settings_tab + 1u) % 3u);
            g_game.title_dirty = 1u;
            g_game.any_dirty = 1u;
            GameAudio_Play(AUDIO_SFX_SELECT);
        } else if ((key == GP_KEY_A) && (g_game.settings_tab == 0u)) {
            uint8_t en = GameAudio_GetSfxEnabled() ? 0u : 1u;
            GameAudio_SetSfxEnabled(en);
            g_game.title_dirty = 1u;
            g_game.any_dirty = 1u;
            if (en != 0u) {
                GameAudio_Play(AUDIO_SFX_SELECT);
            }
        } else if ((key == GP_KEY_DOWN) && (g_game.settings_tab == 0u)) {
            uint8_t en = GameAudio_GetBgmEnabled() ? 0u : 1u;
            GameAudio_SetBgmEnabled(en);
            g_game.title_dirty = 1u;
            g_game.any_dirty = 1u;
            GameAudio_Play(AUDIO_SFX_SELECT);
        }
        return;
    }

    if (g_game.state == GAME_STATE_ABOUT) {
        if (key == GP_KEY_B) {
            GameCore_EnterMenu(GAME_STATE_TITLE);
            GameAudio_Play(AUDIO_SFX_SELECT);
        } else if ((key == GP_KEY_X) || (key == GP_KEY_Y)) {
            g_game.about_tab = (uint8_t)((g_game.about_tab +
                ((key == GP_KEY_X) ? GAME_ABOUT_TABS - 1u : 1u)) % GAME_ABOUT_TABS);
            g_game.title_dirty = 1u;
            g_game.any_dirty = 1u;
            GameAudio_Play(AUDIO_SFX_SELECT);
        } else if ((key == GP_KEY_RIGHT) || (key == GP_KEY_LEFT)) {
            FlipAboutPage((uint8_t)(key == GP_KEY_RIGHT));
        }
        return;
    }

    if (g_game.state == GAME_STATE_SELECT) {
        if (key == GP_KEY_B) {
            GameCore_EnterMenu(GAME_STATE_TITLE);
            GameAudio_Play(AUDIO_SFX_SELECT);
        } else if (key == GP_KEY_LEFT) {
            if (g_game.select_idx > 0u) {
                g_game.select_idx--;
                g_game.menu_toast_ticks = 0u;
                g_game.menu_toast_kind = 0u;
                g_game.title_dirty = 1u;
                g_game.any_dirty = 1u;
                GameAudio_Play(AUDIO_SFX_SELECT);
            }
        } else if (key == GP_KEY_RIGHT) {
            if (g_game.select_idx < 4u) {
                g_game.select_idx++;
                g_game.menu_toast_ticks = 0u;
                g_game.menu_toast_kind = 0u;
                g_game.title_dirty = 1u;
                g_game.any_dirty = 1u;
                GameAudio_Play(AUDIO_SFX_SELECT);
            }
        } else if (key == GP_KEY_A) {
            if (g_game.select_idx == 0u) {
                g_game.menu_toast_kind = 1u;
                g_game.menu_toast_ticks = 75u;
                g_game.title_dirty = 1u;
                g_game.any_dirty = 1u;
                GameAudio_Play(AUDIO_SFX_UPGRADE);
            } else if ((g_game.select_idx >= 1u) && (g_game.select_idx <= GAME_THEME_COUNT)) {
                g_game.theme_id = (uint8_t)(g_game.select_idx - 1u);
                g_game.stage_pick = 0u;
                GameCore_EnterMenu(GAME_STATE_STAGE_SELECT);
                GameAudio_Play(AUDIO_SFX_SELECT);
            }
        }
        return;
    }

    if (g_game.state == GAME_STATE_STAGE_SELECT) {
        if (key == GP_KEY_B) {
            g_game.select_idx = (uint8_t)(1u + (g_game.theme_id % GAME_THEME_COUNT));
            GameCore_EnterMenu(GAME_STATE_SELECT);
            GameAudio_Play(AUDIO_SFX_SELECT);
        } else if ((key == GP_KEY_LEFT) || (key == GP_KEY_RIGHT)) {
            g_game.gp_active = 1u;
            FlipStage((key == GP_KEY_RIGHT) ? 1 : -1);
        } else if (key == GP_KEY_A) {
            StartStageWithTutorialCheck(GameCore_SelectedStage(&g_game));
            g_game.gp_active = 1u;
            g_game.gp_col = (int8_t)TUT_SPOT_COL;
            g_game.gp_row = (int8_t)TUT_SPOT_ROW;
            g_game.gp_popup_idx = 0u;
            GameCore_MarkTileDirty((uint8_t)g_game.gp_col, (uint8_t)g_game.gp_row);
        }
        return;
    }

    if ((g_game.state == GAME_STATE_WIN) || (g_game.state == GAME_STATE_LOSE)) {
        if (key == GP_KEY_B) {
            if (g_game.mode == GAME_MODE_VS) {
                GameCore_EnterMenu(GAME_STATE_TITLE);
            } else {
                g_game.theme_id = s_stages[g_game.stage_id].theme_id;
                g_game.select_idx = (uint8_t)(1u + g_game.theme_id);
                GameCore_EnterMenu(GAME_STATE_STAGE_SELECT);
            }
            GameAudio_Play(AUDIO_SFX_SELECT);
        } else if (key == GP_KEY_A) {
            if ((g_game.state == GAME_STATE_WIN) && (g_game.mode == GAME_MODE_SOLO) &&
                ((uint8_t)(g_game.stage_id + 1u) < GAME_STAGE_COUNT)) {
                StartStageWithTutorialCheck((uint8_t)(g_game.stage_id + 1u));
            } else {
                GameCore_InitStage(g_game.mode, g_game.stage_id);
            }
            g_game.gp_active = 1u;
            GameAudio_Play(AUDIO_SFX_SELECT);
        }
        return;
    }

    if (g_game.pause_menu) {
        g_game.gp_active = 1u;
        if (key == GP_KEY_A) { ChoosePauseAction(g_game.pause_choice); }
        else if (key == GP_KEY_B) { ChoosePauseAction(0u); }
        else if ((key == GP_KEY_DOWN) || (key == GP_KEY_UP)) {
            g_game.pause_choice = (uint8_t)((g_game.pause_choice +
                ((key == GP_KEY_DOWN) ? 1u : PAUSE_CHOICES - 1u)) % PAUSE_CHOICES);
            GameCore_MarkBoxDirty(PAUSE_BTN_X - 12, PAUSE_BTN_Y,
                                  PAUSE_BTN_X, PAUSE_BTN_Y + PAUSE_BTN_STEP * 4);
            GameAudio_Play(AUDIO_SFX_SELECT);
        }
        return;
    }
    if ((key == GP_KEY_B) && (g_game.state == GAME_STATE_PAUSED)) {
        OpenPauseMenu();
        return;
    }

    if (g_game.tut_step != TUT_NONE) {
        g_game.gp_active = 1u;
        g_game.gp_col = (int8_t)TUT_SPOT_COL;
        g_game.gp_row = (int8_t)TUT_SPOT_ROW;

        if (key == GP_KEY_B) {
            FinishTutorial();
            return;
        }

        if (g_game.tut_step == TUT_TAP_SPOT) {
            if (key == GP_KEY_A) {
                g_game.sel_col = (int8_t)TUT_SPOT_COL;
                g_game.sel_row = (int8_t)TUT_SPOT_ROW;
                g_game.gp_popup_idx = 0u;
                g_game.tut_step = TUT_PICK_TOWER;
                MarkSelectedTileAndRangeDirty(g_game.sel_col, g_game.sel_row);
                MarkTutorialAreaDirty();
                GameAudio_Play(AUDIO_SFX_SELECT);
            }
        } else if (g_game.tut_step == TUT_PICK_TOWER) {
            if (key == GP_KEY_LEFT) {
                g_game.gp_popup_idx = (g_game.gp_popup_idx == 0u) ? (uint8_t)(count - 1u) : (uint8_t)(g_game.gp_popup_idx - 1u);
                MarkPopupDirtyOnly();
                GameAudio_Play(AUDIO_SFX_SELECT);
            } else if (key == GP_KEY_RIGHT) {
                g_game.gp_popup_idx = (uint8_t)((g_game.gp_popup_idx + 1u) % count);
                MarkPopupDirtyOnly();
                GameAudio_Play(AUDIO_SFX_SELECT);
            } else if (key == GP_KEY_A) {
                built = TryBuildTower(g_game.gp_popup_idx);
                if (built != 0u) {
                    g_game.tut_step = TUT_TAP_TOWER;
                    MarkTutorialAreaDirty();
                }
            }
        } else if (g_game.tut_step == TUT_TAP_TOWER) {
            if (key == GP_KEY_A) {
                g_game.sel_col = (int8_t)TUT_SPOT_COL;
                g_game.sel_row = (int8_t)TUT_SPOT_ROW;
                g_game.gp_popup_idx = 0u;
                g_game.tut_step = TUT_UPGRADE;
                MarkSelectedTileAndRangeDirty(g_game.sel_col, g_game.sel_row);
                MarkTutorialAreaDirty();
                GameAudio_Play(AUDIO_SFX_SELECT);
            }
        } else if (g_game.tut_step == TUT_UPGRADE) {
            if ((key == GP_KEY_UP) || (key == GP_KEY_LEFT)) {
                g_game.gp_popup_idx = 0u;
                MarkPopupDirtyOnly();
                GameAudio_Play(AUDIO_SFX_SELECT);
            } else if ((key == GP_KEY_DOWN) || (key == GP_KEY_RIGHT)) {
                g_game.gp_popup_idx = 1u;
                MarkPopupDirtyOnly();
                GameAudio_Play(AUDIO_SFX_SELECT);
            } else if (key == GP_KEY_A) {
                if (g_game.gp_popup_idx == 0u) {
                    if (TryUpgradeSelectedTower() != 0u) {
                        FinishTutorial();
                    }
                } else {
                    SellSelectedTower();
                    FinishTutorial();
                }
            }
        }
        return;
    }

    if (g_game.gp_active == 0u) {
        g_game.gp_active = 1u;
        if ((g_game.sel_col >= 0) && (g_game.sel_row >= 0)) {
            g_game.gp_col = g_game.sel_col;
            g_game.gp_row = g_game.sel_row;
        }
        if ((g_game.gp_col >= 0) && (g_game.gp_row >= 0)) {
            GameCore_MarkTileDirty((uint8_t)g_game.gp_col, (uint8_t)g_game.gp_row);
        }
    }

    /* Popup open: route keys to floating build bar or upgrade/sell radial menu */
    if ((g_game.sel_col >= 0) && (g_game.sel_row >= 0)) {
        is_tower = (g_game.tower_at[g_game.sel_row][g_game.sel_col] >= 0) ? 1u : 0u;
        if (is_tower == 0u) {
            if (key == GP_KEY_LEFT) {
                g_game.gp_popup_idx = (g_game.gp_popup_idx == 0u) ? (uint8_t)(count - 1u) : (uint8_t)(g_game.gp_popup_idx - 1u);
                MarkPopupDirtyOnly();
                GameAudio_Play(AUDIO_SFX_SELECT);
            } else if (key == GP_KEY_RIGHT) {
                g_game.gp_popup_idx = (uint8_t)((g_game.gp_popup_idx + 1u) % count);
                MarkPopupDirtyOnly();
                GameAudio_Play(AUDIO_SFX_SELECT);
            } else if (key == GP_KEY_A) {
                (void)TryBuildTower(g_game.gp_popup_idx);
            } else if (key == GP_KEY_B) {
                ClearSelection();
                GameAudio_Play(AUDIO_SFX_SELECT);
            } else if ((key == GP_KEY_UP) || (key == GP_KEY_DOWN)) {
                ClearSelection();
                old_c = g_game.gp_col;
                old_r = g_game.gp_row;
                if ((key == GP_KEY_UP) && (g_game.gp_row > 0)) {
                    g_game.gp_row--;
                } else if ((key == GP_KEY_DOWN) && (g_game.gp_row < (int8_t)(GRID_ROWS - 1u))) {
                    g_game.gp_row++;
                }
                GameCore_MarkTileDirty((uint8_t)old_c, (uint8_t)old_r);
                GameCore_MarkTileDirty((uint8_t)g_game.gp_col, (uint8_t)g_game.gp_row);
            }
        } else {
            if ((key == GP_KEY_UP) || (key == GP_KEY_LEFT)) {
                g_game.gp_popup_idx = 0u;
                MarkPopupDirtyOnly();
                GameAudio_Play(AUDIO_SFX_SELECT);
            } else if ((key == GP_KEY_DOWN) || (key == GP_KEY_RIGHT)) {
                g_game.gp_popup_idx = 1u;
                MarkPopupDirtyOnly();
                GameAudio_Play(AUDIO_SFX_SELECT);
            } else if (key == GP_KEY_A) {
                if (g_game.gp_popup_idx == 0u) {
                    (void)TryUpgradeSelectedTower();
                } else {
                    SellSelectedTower();
                }
            } else if (key == GP_KEY_Y) {
                (void)TryUpgradeSelectedTower();
            } else if (key == GP_KEY_X) {
                SellSelectedTower();
            } else if (key == GP_KEY_B) {
                ClearSelection();
                GameAudio_Play(AUDIO_SFX_SELECT);
            }
        }
        return;
    }

    /* No popup open: move cursor across 10x6 playable grid */
    if ((key == GP_KEY_UP) || (key == GP_KEY_DOWN) || (key == GP_KEY_LEFT) || (key == GP_KEY_RIGHT)) {
        old_c = g_game.gp_col;
        old_r = g_game.gp_row;
        if ((key == GP_KEY_UP) && (g_game.gp_row > 0)) {
            g_game.gp_row--;
        } else if ((key == GP_KEY_DOWN) && (g_game.gp_row < (int8_t)(GRID_ROWS - 1u))) {
            g_game.gp_row++;
        } else if ((key == GP_KEY_LEFT) && (g_game.gp_col > 0)) {
            g_game.gp_col--;
        } else if ((key == GP_KEY_RIGHT) && (g_game.gp_col < (int8_t)(GRID_COLS - 1u))) {
            g_game.gp_col++;
        }
        GameCore_MarkTileDirty((uint8_t)old_c, (uint8_t)old_r);
        GameCore_MarkTileDirty((uint8_t)g_game.gp_col, (uint8_t)g_game.gp_row);
        return;
    }

    if (key == GP_KEY_A) {
        oidx = g_game.obs_at[g_game.gp_row][g_game.gp_col];
        if (oidx >= 0) {
            if (g_game.target_obs == oidx) {
                MarkObstacleDirty((uint8_t)oidx);
                g_game.target_obs = -1;
            } else {
                if (g_game.target_obs >= 0) {
                    MarkObstacleDirty((uint8_t)g_game.target_obs);
                }
                g_game.target_obs = oidx;
                MarkObstacleDirty((uint8_t)oidx);
            }
            GameAudio_Play(AUDIO_SFX_SELECT);
        } else if (g_map_tiles[g_game.gp_row][g_game.gp_col] == TILE_GRASS) {
            g_game.sel_col = g_game.gp_col;
            g_game.sel_row = g_game.gp_row;
            g_game.gp_popup_idx = 0u;
            MarkSelectedTileAndRangeDirty(g_game.sel_col, g_game.sel_row);
            GameAudio_Play(AUDIO_SFX_SELECT);
        } else {
            GameAudio_Play(AUDIO_SFX_FAULT);
        }
    } else if (key == GP_KEY_X) {
        if (g_game.tower_at[g_game.gp_row][g_game.gp_col] >= 0) {
            g_game.sel_col = g_game.gp_col;
            g_game.sel_row = g_game.gp_row;
            SellSelectedTower();
        } else {
            oidx = g_game.obs_at[g_game.gp_row][g_game.gp_col];
            if (oidx >= 0) {
                if (g_game.target_obs == oidx) {
                    MarkObstacleDirty((uint8_t)oidx);
                    g_game.target_obs = -1;
                } else {
                    if (g_game.target_obs >= 0) {
                        MarkObstacleDirty((uint8_t)g_game.target_obs);
                    }
                    g_game.target_obs = oidx;
                    MarkObstacleDirty((uint8_t)oidx);
                }
                GameAudio_Play(AUDIO_SFX_SELECT);
            }
        }
    } else if (key == GP_KEY_Y) {
        if (g_game.tower_at[g_game.gp_row][g_game.gp_col] >= 0) {
            g_game.sel_col = g_game.gp_col;
            g_game.sel_row = g_game.gp_row;
            if (TryUpgradeSelectedTower() == 0u) {
                ClearSelection();
            }
        }
    } else if (key == GP_KEY_B) {
        if (g_game.target_obs >= 0) {
            MarkObstacleDirty((uint8_t)g_game.target_obs);
            g_game.target_obs = -1;
            GameAudio_Play(AUDIO_SFX_SELECT);
        } else {
            GameCore_MarkTileDirty((uint8_t)g_game.gp_col, (uint8_t)g_game.gp_row);
            g_game.gp_active = 0u;
        }
    }
}

void GameCore_TogglePause(void)
{
    if (GAME_IS_MENU_STATE(g_game.state)) {
        if (g_game.state == GAME_STATE_TITLE) {
            g_game.select_idx = 1u;
            GameCore_EnterMenu(GAME_STATE_SELECT);
        } else if (g_game.state == GAME_STATE_SELECT) {
            if ((g_game.select_idx >= 1u) && (g_game.select_idx <= GAME_THEME_COUNT)) {
                g_game.theme_id = (uint8_t)(g_game.select_idx - 1u);
                g_game.stage_pick = 0u;
                GameCore_EnterMenu(GAME_STATE_STAGE_SELECT);
            } else {
                StartStageWithTutorialCheck(0u);
            }
        } else if (g_game.state == GAME_STATE_STAGE_SELECT) {
            StartStageWithTutorialCheck(GameCore_SelectedStage(&g_game));
        } else {
            GameCore_EnterMenu(GAME_STATE_TITLE);
        }
        GameAudio_Play(AUDIO_SFX_SELECT);
        return;
    }
    if (g_game.pause_menu) {
        ChoosePauseAction(0u);
        return;
    }
    if (g_game.state == GAME_STATE_RUNNING) {
        g_game.state = GAME_STATE_PAUSED;
        g_game.hud_dirty = 1u;
        g_game.any_dirty = 1u;
    } else if (g_game.state == GAME_STATE_PAUSED) {
        g_game.state = GAME_STATE_RUNNING;
        g_game.hud_dirty = 1u;
        g_game.any_dirty = 1u;
    } else {
        GameCore_InitMode(g_game.mode);
    }
    GameAudio_Play(AUDIO_SFX_SELECT);
}

void GameCore_ToggleSpeed(void)
{
    if (GAME_IS_MENU_STATE(g_game.state)) {
        return;
    }
    g_game.speed_mult = (g_game.speed_mult == 1u) ? 2u : 1u;
    g_game.hud_dirty = 1u;
    g_game.any_dirty = 1u;
}

void GameCore_ToggleMute(void)
{
    GameAudio_ToggleMute();
    if (GameAudio_IsMuted() == 0u) {
        GameAudio_Play(AUDIO_SFX_SELECT);
    }
    if (!GAME_IS_MENU_STATE(g_game.state)) {
        g_game.hud_dirty = 1u;
        g_game.any_dirty = 1u;
    }
}
