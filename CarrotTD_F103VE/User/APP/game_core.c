#pragma O2
#include "includes.h"
#include "game_core.h"
#include "game_audio.h"

GameState_t g_game;

static uint8_t s_tut_completed = 0u;

/* Authentic Carrot Fantasy 1 Sky Stage 1 10x6 Map */
const uint8_t g_map_tiles[GRID_ROWS][GRID_COLS] = {
    { TILE_GRASS, TILE_GRASS, TILE_GRASS, TILE_GRASS, TILE_GRASS, TILE_GRASS, TILE_GRASS, TILE_GRASS, TILE_GRASS, TILE_GRASS },
    { TILE_START, TILE_GRASS, TILE_GRASS, TILE_GRASS, TILE_GRASS, TILE_GRASS, TILE_GRASS, TILE_GRASS, TILE_GRASS, TILE_CARROT },
    { TILE_PATH,  TILE_GRASS, TILE_GRASS, TILE_GRASS, TILE_GRASS, TILE_GRASS, TILE_GRASS, TILE_GRASS, TILE_GRASS, TILE_PATH  },
    { TILE_PATH,  TILE_GRASS, TILE_GRASS, TILE_PATH,  TILE_PATH,  TILE_PATH,  TILE_PATH,  TILE_GRASS, TILE_GRASS, TILE_PATH  },
    { TILE_PATH,  TILE_PATH,  TILE_PATH,  TILE_PATH,  TILE_GRASS, TILE_GRASS, TILE_PATH,  TILE_PATH,  TILE_PATH,  TILE_PATH  },
    { TILE_GRASS, TILE_GRASS, TILE_GRASS, TILE_GRASS, TILE_GRASS, TILE_GRASS, TILE_GRASS, TILE_GRASS, TILE_GRASS, TILE_GRASS }
};

static const uint8_t s_path_col[GAME_PATH_LEN] = {
    0u, 0u, 0u, 0u, 1u, 2u, 3u, 3u, 4u, 5u, 6u, 6u, 7u, 8u, 9u, 9u, 9u, 9u
};

static const uint8_t s_path_row[GAME_PATH_LEN] = {
    1u, 2u, 3u, 4u, 4u, 4u, 4u, 3u, 3u, 3u, 3u, 4u, 4u, 4u, 4u, 3u, 2u, 1u
};

typedef struct {
    uint8_t  type;
    uint8_t  col;
    uint8_t  row;
    uint8_t  w_tiles;
    int16_t  hp;
    uint16_t reward;
} ObstacleDef_t;

static const ObstacleDef_t s_sky_obstacles[GAME_MAX_OBSTACLES] = {
    { OBS_BIGCLOUD, 2u, 0u, 1u, 120,  75u },
    { OBS_BALLOON,  4u, 0u, 2u, 220, 150u },
    { OBS_BIGCLOUD, 7u, 0u, 1u, 120,  75u },
    { OBS_SMCLOUD,  1u, 2u, 1u,  70,  50u },
    { OBS_PLANET,   3u, 2u, 1u, 140,  85u },
    { OBS_PLANET,   6u, 2u, 1u, 140,  85u },
    { OBS_SMCLOUD,  8u, 2u, 1u,  70,  50u },
    { OBS_RAINBOW,  4u, 4u, 2u, 180, 120u }
};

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

static float FastDistF(float dx, float dy)
{
    float ax = (dx < 0.0f) ? -dx : dx;
    float ay = (dy < 0.0f) ? -dy : dy;
    float d2;
    uint32_t scaled;

    if (ax < 0.001f) {
        return ay;
    }
    if (ay < 0.001f) {
        return ax;
    }
    d2 = dx * dx + dy * dy;
    if (d2 < 65536.0f) {
        scaled = (uint32_t)(d2 * 256.0f);
        return (float)FastISqrt32(scaled) * 0.0625f;
    }
    return (float)FastISqrt32((uint32_t)d2);
}

static uint8_t PointInRect(int16_t x, int16_t y, const UiRect_t *r, int16_t pad)
{
    return ((x >= (r->x - pad)) && (x < (r->x + r->w + pad)) &&
            (y >= (r->y - pad)) && (y < (r->y + r->h + pad))) ? 1u : 0u;
}

static void TileCenter(uint8_t col, uint8_t row, float *cx, float *cy)
{
    *cx = (float)((uint16_t)col * TILE_SIZE + (TILE_SIZE / 2u));
    *cy = (float)((uint16_t)MAP_Y_START + (uint16_t)row * TILE_SIZE + (TILE_SIZE / 2u));
}

static int16_t MonsterDirtyRadius(uint8_t type)
{
    return (type == MON_BOSS) ? 28 : 21;
}

static void MarkCarrotAreaDirty(void)
{
    /* Covers Giant 52x60 Carrot AND adjacent pink HP capsule */
    GameCore_MarkBoxDirty(CARROT_HP_X - 2,
                          BIG_CARROT_Y - 2,
                          BIG_CARROT_X + BIG_CARROT_W + 2,
                          BIG_CARROT_Y + BIG_CARROT_H + 2);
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

void GameCore_GetObstacleCenter(uint8_t idx, float *cx, float *cy)
{
    const Obstacle_t *o;
    if ((idx >= GAME_MAX_OBSTACLES) || (cx == 0) || (cy == 0)) {
        return;
    }
    o = &g_game.obstacles[idx];
    *cx = (float)((uint16_t)o->col * TILE_SIZE + ((uint16_t)o->w_tiles * TILE_SIZE) / 2u);
    *cy = (float)((uint16_t)MAP_Y_START + (uint16_t)o->row * TILE_SIZE + (TILE_SIZE / 2u));
}

static void MarkObstacleDirty(uint8_t idx)
{
    float cx, cy;
    int16_t rad;
    if (idx >= GAME_MAX_OBSTACLES) {
        return;
    }
    GameCore_GetObstacleCenter(idx, &cx, &cy);
    rad = (g_game.obstacles[idx].w_tiles >= 2u) ? 32 : 24;
    GameCore_MarkRectDirty((int16_t)cx, (int16_t)cy - 4, rad);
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
        /* Floating 3-tower build bar right above (or below if top rows) the clicked tile */
        int16_t pw = 122;
        int16_t ph = 42;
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

        out->btn[0].x = (int16_t)(px + 3);  out->btn[0].y = (int16_t)(py + 3); out->btn[0].w = 36; out->btn[0].h = 36;
        out->btn[1].x = (int16_t)(px + 43); out->btn[1].y = (int16_t)(py + 3); out->btn[1].w = 36; out->btn[1].h = 36;
        out->btn[2].x = (int16_t)(px + 83); out->btn[2].y = (int16_t)(py + 3); out->btn[2].w = 36; out->btn[2].h = 36;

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

static void InitSkyObstacles(void)
{
    uint8_t i, k;
    for (i = 0u; i < GAME_MAX_OBSTACLES; i++) {
        const ObstacleDef_t *def = &s_sky_obstacles[i];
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
            GameCore_MarkRectDirty(x, y, (int16_t)max_r + 2);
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

    GameCore_MarkRectDirty((int16_t)m->x, (int16_t)m->y, MonsterDirtyRadius(m->type));

    if (m->hp <= 0) {
        m->active = 0u;
        g_game.gold = (uint16_t)(g_game.gold + MonsterRewardGold(m->type));
        g_game.kills++;
        g_game.hud_dirty = 1u;
        g_game.any_dirty = 1u;
        MarkPopupDirtyOnly();
        SpawnEffect((int16_t)m->x, (int16_t)m->y, (m->type == MON_BOSS) ? 20u : 12u, 0xFFE0u);
        GameAudio_Play((m->type == MON_BOSS) ? AUDIO_SFX_KILL_BOSS : AUDIO_SFX_KILL);
    }
}

static void DamageObstacle(uint8_t idx, int16_t dmg)
{
    Obstacle_t *o;
    uint8_t k;
    float cx, cy;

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
        GameCore_GetObstacleCenter(idx, &cx, &cy);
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
        g_game.hud_dirty = 1u;
        g_game.any_dirty = 1u;
        MarkPopupDirtyOnly();
        SpawnEffect((int16_t)cx, (int16_t)cy, 18u, 0xFFE0u);
        GameAudio_Play(AUDIO_SFX_OBJ_CLEAR);
    }
}

static uint16_t TowerCooldownTicks(TowerType_t type, uint8_t level)
{
    if (type == TOWER_BOTTLE) { return (level >= 2u) ? 9u : 12u; }
    if (type == TOWER_ICE)    { return (level >= 2u) ? 20u : 25u; }
    if (type == TOWER_CANNON) { return (level >= 2u) ? 30u : 38u; }
    return 15u;
}

static int16_t TowerDamage(TowerType_t type, uint8_t level)
{
    if (type == TOWER_BOTTLE) { return (level >= 2u) ? 24 : 15; }
    if (type == TOWER_ICE)    { return (level >= 2u) ? 16 : 10; }
    if (type == TOWER_CANNON) { return (level >= 2u) ? 55 : 35; }
    return 10;
}

static uint8_t TryBuildTower(TowerType_t type)
{
    uint16_t cost;
    uint8_t i;
    int8_t slot = -1;
    int8_t sc = g_game.sel_col;
    int8_t sr = g_game.sel_row;

    if ((sc < 0) || (sr < 0)) {
        return 0u;
    }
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
    if (t->level >= 2u) {
        return 0u;
    }

    cost = GameCore_GetUpgradeCost((TowerType_t)t->type);
    if ((cost == 0u) || (g_game.gold < cost)) {
        GameAudio_Play(AUDIO_SFX_FAULT);
        return 0u;
    }

    /* Erase old range + popup, apply upgrade, close popup cleanly */
    MarkSelectedTileAndRangeDirty(sc, sr);
    g_game.gold = (uint16_t)(g_game.gold - cost);
    t->level = 2u;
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
        g_game.dirty_tile[row][col] = 1u;
        g_game.any_dirty = 1u;
    }
}

void GameCore_MarkBoxDirty(int16_t x0, int16_t y0, int16_t x1, int16_t y1)
{
    int16_t c0, c1, r0, r1;
    int16_t c, row;

    if (x1 < 0) { return; }
    if (y1 < (int16_t)MAP_Y_START) { return; }
    if (x0 >= (int16_t)LCD_W) { return; }
    if (y0 >= (int16_t)LCD_H) { return; }

    if (x0 < 0) { x0 = 0; }
    if (y0 < (int16_t)MAP_Y_START) { y0 = (int16_t)MAP_Y_START; }
    if (x1 >= (int16_t)LCD_W) { x1 = (int16_t)LCD_W - 1; }
    if (y1 >= (int16_t)LCD_H) { y1 = (int16_t)LCD_H - 1; }

    c0 = x0 / (int16_t)TILE_SIZE;
    c1 = x1 / (int16_t)TILE_SIZE;
    r0 = (y0 - (int16_t)MAP_Y_START) / (int16_t)TILE_SIZE;
    r1 = (y1 - (int16_t)MAP_Y_START) / (int16_t)TILE_SIZE;

    if (r0 < 0) { r0 = 0; }
    if (r1 >= (int16_t)SCREEN_ROWS) { r1 = (int16_t)SCREEN_ROWS - 1; }

    for (row = r0; row <= r1; row++) {
        for (c = c0; c <= c1; c++) {
            GameCore_MarkTileDirty((uint8_t)c, (uint8_t)row);
        }
    }
}

void GameCore_MarkRectDirty(int16_t cx, int16_t cy, int16_t r)
{
    GameCore_MarkBoxDirty((int16_t)(cx - r), (int16_t)(cy - r),
                          (int16_t)(cx + r), (int16_t)(cy + r));
}

void GameCore_MarkAllDirty(void)
{
    uint8_t r, c;
    if (g_game.state == GAME_STATE_TITLE) {
        g_game.title_dirty = 1u;
        g_game.any_dirty = 1u;
        return;
    }
    for (r = 0u; r < SCREEN_ROWS; r++) {
        for (c = 0u; c < GRID_COLS; c++) {
            g_game.dirty_tile[r][c] = 1u;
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
    if (type == TOWER_BOTTLE) { return 50u; }
    if (type == TOWER_ICE)    { return 70u; }
    if (type == TOWER_CANNON) { return 100u; }
    return 0u;
}

uint16_t GameCore_GetUpgradeCost(TowerType_t type)
{
    if (type == TOWER_BOTTLE) { return 60u; }
    if (type == TOWER_ICE)    { return 80u; }
    if (type == TOWER_CANNON) { return 110u; }
    return 0u;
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
    if (type == TOWER_BOTTLE) { return (level >= 2u) ? 90u : 76u; }
    if (type == TOWER_ICE)    { return (level >= 2u) ? 84u : 72u; }
    if (type == TOWER_CANNON) { return (level >= 2u) ? 105u : 92u; }
    return 70u;
}

void GameCore_InitMode(GameMode_t mode)
{
    uint8_t r, c;
    uint8_t wifi_keep = g_game.wifi_ready;

    memset(&g_game, 0, sizeof(g_game));
    g_game.wifi_ready = wifi_keep;
    g_game.mode = mode;
    g_game.state = GAME_STATE_RUNNING;
    g_game.carrot_hp = 10u;
    g_game.wave = 1u;
    g_game.speed_mult = 1u;
    g_game.sel_col = -1;
    g_game.sel_row = -1;
    g_game.target_obs = -1;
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

    InitSkyObstacles();

    if (mode == GAME_MODE_VS) {
        g_game.gold = 220u;
        g_game.vs_energy = 40u;
        g_game.vs_time_left = GAME_VS_DURATION_S;
        g_game.vs_sub_100ms = 0u;
        g_game.vs_income_sec = 0u;
    } else {
        g_game.gold = 220u;
        g_game.wave_break_100ms = 3u;
        LoadWave(1u);
    }

    GameCore_MarkAllDirty();
}

void GameCore_Init(void)
{
    GameCore_InitMode(GAME_MODE_SOLO);
    g_game.state = GAME_STATE_TITLE;
    g_game.title_dirty = 1u;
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
    GameAudio_Play(AUDIO_SFX_SELECT);
}

void GameCore_SetWifiReady(uint8_t ready)
{
    g_game.wifi_ready = ready ? 1u : 0u;
    if (g_game.state != GAME_STATE_TITLE) {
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
    float sx, sy;

    for (i = 0u; i < GAME_MAX_MONSTERS; i++) {
        if (!g_game.monsters[i].active) {
            if (type == MON_BOSS) {
                base_hp = (int16_t)(220 + (int16_t)g_game.wave * 45);
            } else if (type == MON_FAST) {
                base_hp = (int16_t)(38 + (int16_t)g_game.wave * 8);
            } else {
                base_hp = (int16_t)(55 + (int16_t)g_game.wave * 14);
            }

            TileCenter(s_path_col[0], s_path_row[0], &sx, &sy);

            g_game.monsters[i].active = 1u;
            g_game.monsters[i].type = (uint8_t)type;
            g_game.monsters[i].wp_idx = 1u;
            g_game.monsters[i].slow_ticks = 0u;
            g_game.monsters[i].face_left = 0u;
            g_game.monsters[i].x = sx;
            g_game.monsters[i].y = sy;
            g_game.monsters[i].hp = base_hp;
            g_game.monsters[i].max_hp = base_hp;
            g_game.monsters[i].id = g_game.next_mon_id++;
            if (g_game.next_mon_id == 0u) {
                g_game.next_mon_id = 1u;
            }

            GameCore_MarkRectDirty((int16_t)sx, (int16_t)sy, MonsterDirtyRadius((uint8_t)type));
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
                    g_game.state = GAME_STATE_WIN;
                    ClearSelection();
                    g_game.hud_dirty = 1u;
                    g_game.banner_dirty = 1u;
                    g_game.any_dirty = 1u;
                    GameAudio_Play(AUDIO_SFX_WIN);
                    return;
                } else {
                    g_game.wave++;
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
    float tx, ty, dx, dy, dist, spd;
    uint8_t dmg;
    int16_t dr;

    for (i = 0u; i < GAME_MAX_MONSTERS; i++) {
        m = &g_game.monsters[i];
        if (!m->active) {
            continue;
        }

        dr = MonsterDirtyRadius(m->type);
        GameCore_MarkRectDirty((int16_t)m->x, (int16_t)m->y, dr);

        if (m->type == MON_FAST) {
            spd = 1.95f;
        } else if (m->type == MON_BOSS) {
            spd = 0.85f;
        } else {
            spd = 1.25f;
        }

        if (m->slow_ticks > 0u) {
            m->slow_ticks--;
            spd *= 0.60f;
        }

        if (m->wp_idx >= GAME_PATH_LEN) {
            m->active = 0u;
            continue;
        }

        TileCenter(s_path_col[m->wp_idx], s_path_row[m->wp_idx], &tx, &ty);
        dx = tx - m->x;
        dy = ty - m->y;
        if (dx < -0.1f) {
            m->face_left = 1u;
        } else if (dx > 0.1f) {
            m->face_left = 0u;
        }
        dist = FastDistF(dx, dy);

        if (dist <= spd) {
            m->x = tx;
            m->y = ty;
            m->wp_idx++;
            if (m->wp_idx >= GAME_PATH_LEN) {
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
        } else if (dist > 0.001f) {
            float inv = spd / dist;
            m->x += dx * inv;
            m->y += dy * inv;
        }

        GameCore_MarkRectDirty((int16_t)m->x, (int16_t)m->y, dr);
    }
}

static void FireBullet(Tower_t *t, float cx, float cy, float tx, float ty,
                       uint8_t is_obs, uint8_t target_idx, uint16_t target_id)
{
    uint8_t b;
    t->aim_dx = (int16_t)(tx - cx);
    t->aim_dy = (int16_t)(ty - cy);
    GameCore_MarkTileDirty(t->col, t->row);

    for (b = 0u; b < GAME_MAX_BULLETS; b++) {
        if (!g_game.bullets[b].active) {
            Bullet_t *bl = &g_game.bullets[b];
            bl->active = 1u;
            bl->tower_type = t->type;
            bl->level = t->level;
            bl->target_idx = target_idx;
            bl->target_is_obs = is_obs;
            bl->target_id = target_id;
            bl->damage = TowerDamage((TowerType_t)t->type, t->level);
            bl->splash_r = (t->type == TOWER_CANNON) ? ((t->level >= 2u) ? 34u : 26u) : 0u;
            bl->slow_ticks = (t->type == TOWER_ICE) ? ((t->level >= 2u) ? 75u : 60u) : 0u;
            bl->x = cx;
            bl->y = cy;
            bl->tx = tx;
            bl->ty = ty;
            t->cooldown = TowerCooldownTicks((TowerType_t)t->type, t->level);
            if (t->type == TOWER_ICE) {
                GameAudio_Play(AUDIO_SFX_SHOOT_ICE);
            } else if (t->type == TOWER_CANNON) {
                GameAudio_Play(AUDIO_SFX_SHOOT_CANNON);
            } else {
                GameAudio_Play(AUDIO_SFX_SHOOT_BOTTLE);
            }
            return;
        }
    }
}

static void StepTowers(void)
{
    uint8_t i, j;
    Tower_t *t;
    float cx, cy, range_sq, dx, dy, d_sq;
    int8_t best_idx;
    uint8_t best_wp;

    for (i = 0u; i < GAME_MAX_TOWERS; i++) {
        t = &g_game.towers[i];
        if (!t->active) {
            continue;
        }

        if (t->cooldown > 0u) {
            uint16_t max_cd = TowerCooldownTicks((TowerType_t)t->type, t->level);
            t->cooldown--;
            if (t->cooldown + 3u >= max_cd) {
                GameCore_MarkTileDirty(t->col, t->row);
            }
            continue;
        }

        TileCenter(t->col, t->row, &cx, &cy);
        range_sq = (float)GameCore_GetTowerRange((TowerType_t)t->type, t->level);
        range_sq = range_sq * range_sq;

        /* Priority 1: Focus-fire on player-targeted obstacle if in range */
        if ((g_game.target_obs >= 0) &&
            (g_game.target_obs < (int8_t)GAME_MAX_OBSTACLES) &&
            g_game.obstacles[g_game.target_obs].active) {
            float ocx, ocy;
            GameCore_GetObstacleCenter((uint8_t)g_game.target_obs, &ocx, &ocy);
            dx = ocx - cx;
            dy = ocy - cy;
            if ((dx * dx + dy * dy) <= range_sq) {
                FireBullet(t, cx, cy, ocx, ocy, 1u, (uint8_t)g_game.target_obs, 0u);
                continue;
            }
        }

        /* Priority 2: Closest-to-carrot monster in range */
        best_idx = -1;
        best_wp = 0u;
        for (j = 0u; j < GAME_MAX_MONSTERS; j++) {
            if (!g_game.monsters[j].active) {
                continue;
            }
            dx = g_game.monsters[j].x - cx;
            dy = g_game.monsters[j].y - cy;
            d_sq = dx * dx + dy * dy;
            if (d_sq <= range_sq) {
                if ((best_idx < 0) || (g_game.monsters[j].wp_idx > best_wp)) {
                    best_idx = (int8_t)j;
                    best_wp = g_game.monsters[j].wp_idx;
                }
            }
        }

        if (best_idx >= 0) {
            FireBullet(t, cx, cy,
                       g_game.monsters[best_idx].x, g_game.monsters[best_idx].y,
                       0u, (uint8_t)best_idx, g_game.monsters[best_idx].id);
        }
    }
}

static void StepBullets(void)
{
    uint8_t i, j;
    Bullet_t *bl;
    float dx, dy, d_sq, dist, spd;

    for (i = 0u; i < GAME_MAX_BULLETS; i++) {
        bl = &g_game.bullets[i];
        if (!bl->active) {
            continue;
        }

        GameCore_MarkRectDirty((int16_t)bl->x, (int16_t)bl->y, 6);

        if (!bl->target_is_obs) {
            if ((bl->target_idx < GAME_MAX_MONSTERS) &&
                g_game.monsters[bl->target_idx].active &&
                (g_game.monsters[bl->target_idx].id == bl->target_id)) {
                bl->tx = g_game.monsters[bl->target_idx].x;
                bl->ty = g_game.monsters[bl->target_idx].y;
            }
        }

        spd = (bl->tower_type == TOWER_CANNON) ? 4.8f : 6.2f;
        dx = bl->tx - bl->x;
        dy = bl->ty - bl->y;
        d_sq = dx * dx + dy * dy;

        if (d_sq <= (spd * spd)) {
            bl->active = 0u;
            if (bl->splash_r > 0u) {
                float sr_sq = (float)bl->splash_r * (float)bl->splash_r;
                SpawnEffect((int16_t)bl->tx, (int16_t)bl->ty, bl->splash_r, 0xFC00u);
                for (j = 0u; j < GAME_MAX_MONSTERS; j++) {
                    if (g_game.monsters[j].active) {
                        float mx = g_game.monsters[j].x - bl->tx;
                        float my = g_game.monsters[j].y - bl->ty;
                        if ((mx * mx + my * my) <= sr_sq) {
                            DamageMonster(j, bl->damage, 0u);
                        }
                    }
                }
                for (j = 0u; j < GAME_MAX_OBSTACLES; j++) {
                    if (g_game.obstacles[j].active) {
                        float ocx, ocy, ox, oy;
                        GameCore_GetObstacleCenter(j, &ocx, &ocy);
                        ox = ocx - bl->tx;
                        oy = ocy - bl->ty;
                        if ((ox * ox + oy * oy) <= sr_sq) {
                            DamageObstacle(j, bl->damage);
                        }
                    }
                }
            } else if (bl->target_is_obs) {
                DamageObstacle(bl->target_idx, bl->damage);
            } else if ((bl->target_idx < GAME_MAX_MONSTERS) &&
                       g_game.monsters[bl->target_idx].active &&
                       (g_game.monsters[bl->target_idx].id == bl->target_id)) {
                DamageMonster(bl->target_idx, bl->damage, bl->slow_ticks);
            }
        } else {
            dist = FastDistF(dx, dy);
            if (dist > 0.001f) {
                float inv = spd / dist;
                bl->x += dx * inv;
                bl->y += dy * inv;
                GameCore_MarkRectDirty((int16_t)bl->x, (int16_t)bl->y, 6);
            }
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
        GameCore_MarkRectDirty(ef->x, ef->y, (int16_t)ef->max_r + 2);
        if (ef->ticks_left > 1u) {
            ef->ticks_left--;
        } else {
            ef->active = 0u;
        }
    }
}

void GameCore_Step(void)
{
    uint8_t s;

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
        if ((g_game.anim_tick % 14u) == 0u) {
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
        if ((g_game.anim_tick % 14u) == 0u) {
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
            g_game.tut_step = TUT_PICK_TOWER;
            MarkSelectedTileAndRangeDirty(g_game.sel_col, g_game.sel_row);
            MarkTutorialAreaDirty();
            GameAudio_Play(AUDIO_SFX_SELECT);
        }
    } else if (g_game.tut_step == TUT_PICK_TOWER) {
        GameCore_GetPopupLayout(&pop);
        if (pop.active) {
            uint8_t built = 0u;
            if (PointInRect(x, y, &pop.btn[0], 3)) {
                built = TryBuildTower(TOWER_BOTTLE);
            } else if (PointInRect(x, y, &pop.btn[1], 3)) {
                built = TryBuildTower(TOWER_ICE);
            } else if (PointInRect(x, y, &pop.btn[2], 3)) {
                built = TryBuildTower(TOWER_CANNON);
            }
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

void GameCore_HandleTouch(int16_t x, int16_t y)
{
    int8_t new_col, new_row;
    int8_t oidx;
    PopupLayout_t pop;

    if (g_game.state == GAME_STATE_TITLE) {
        GameCore_StartFromTitle();
        return;
    }

    if ((g_game.state == GAME_STATE_WIN) || (g_game.state == GAME_STATE_LOSE)) {
        GameCore_InitMode(g_game.mode);
        GameAudio_Play(AUDIO_SFX_SELECT);
        return;
    }

    /* Interactive tutorial intercepts taps until completed or SKIPped */
    if (g_game.tut_step != TUT_NONE) {
        HandleTutorialTouch(x, y);
        return;
    }

    /* Top HUD clickable controls: 1X/2X speed & Pause/Play */
    if (y < (int16_t)HUD_TOP_H) {
        if ((x >= 124) && (x < 174)) {
            GameCore_ToggleSpeed();
        } else if ((x >= 174) && (x < 212)) {
            GameCore_TogglePause();
        }
        return;
    }

    /* Check active floating popup buttons first (above grid tiles) */
    GameCore_GetPopupLayout(&pop);
    if (pop.active) {
        if (!pop.is_tower) {
            if (PointInRect(x, y, &pop.btn[0], 2)) {
                (void)TryBuildTower(TOWER_BOTTLE);
                return;
            }
            if (PointInRect(x, y, &pop.btn[1], 2)) {
                (void)TryBuildTower(TOWER_ICE);
                return;
            }
            if (PointInRect(x, y, &pop.btn[2], 2)) {
                (void)TryBuildTower(TOWER_CANNON);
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
        g_game.sel_col = new_col;
        g_game.sel_row = new_row;
        MarkSelectedTileAndRangeDirty(new_col, new_row);
        GameAudio_Play(AUDIO_SFX_SELECT);
    }
}

void GameCore_TogglePause(void)
{
    if (g_game.state == GAME_STATE_TITLE) {
        GameCore_StartFromTitle();
        return;
    }
    if (g_game.tut_step != TUT_NONE) {
        FinishTutorial();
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
    if (g_game.state == GAME_STATE_TITLE) {
        return;
    }
    if (g_game.mode == GAME_MODE_VS) {
        g_game.speed_mult = 1u;
        return;
    }
    g_game.speed_mult = (g_game.speed_mult == 1u) ? 2u : 1u;
    g_game.hud_dirty = 1u;
    g_game.any_dirty = 1u;
    GameAudio_Play(AUDIO_SFX_SELECT);
}
