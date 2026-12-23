#ifndef __GAME_CORE_H__
#define __GAME_CORE_H__

#include <stdint.h>
#include "app_cfg.h"

#define GAME_MAX_TOWERS     20u
#define GAME_MAX_MONSTERS   16u
#define GAME_MAX_BULLETS    24u
#define GAME_MAX_EFFECTS    8u
#define GAME_MAX_OBSTACLES  8u
#define GAME_TOTAL_WAVES    10u
#define GAME_PATH_LEN       18u
#define MAP_CARROT_COL      9u
#define MAP_CARROT_ROW      1u
#define GAME_VS_DURATION_S  90u
#define GAME_VS_MAX_ENERGY  100u

/* Giant 52x60 Carrot & adjacent pink HP capsule coordinates */
#define BIG_CARROT_X        272
#define BIG_CARROT_Y        26
#define BIG_CARROT_W        52
#define BIG_CARROT_H        60
#define CARROT_HP_X         236
#define CARROT_HP_Y         55
#define CARROT_HP_W         38
#define CARROT_HP_H         16

/* Interactive tutorial target spot & hanging card layout */
#define TUT_SPOT_COL        2u
#define TUT_SPOT_ROW        3u
#define TUT_CARD_X          166
#define TUT_CARD_Y          42
#define TUT_CARD_W          146
#define TUT_CARD_H          140
#define TUT_SKIP_X          258
#define TUT_SKIP_Y          181
#define TUT_SKIP_W          48
#define TUT_SKIP_H          24

/* Pre-game 3-2-1-GO countdown medallion */
#define CD_CENTER_X         160
#define CD_CENTER_Y         126
#define CD_RADIUS           30
#define CD_TOTAL_TICKS      100u /* 3: 100..71, 2: 70..41, 1: 40..11, GO!: 10..1 */

#define TILE_GRASS          0u
#define TILE_PATH           1u
#define TILE_START          2u
#define TILE_CARROT         3u

typedef enum {
    TUT_NONE       = 0,
    TUT_TAP_SPOT   = 1,
    TUT_PICK_TOWER = 2,
    TUT_TAP_TOWER  = 3,
    TUT_UPGRADE    = 4
} TutorialStep_t;

typedef struct {
    int16_t x;
    int16_t y;
    int16_t w;
    int16_t h;
} UiRect_t;

typedef struct {
    uint8_t  active;
    uint8_t  is_tower;
    int8_t   col;
    int8_t   row;
    UiRect_t panel;
    UiRect_t bounds;
    UiRect_t btn[3];
} PopupLayout_t;

typedef enum {
    GAME_MODE_SOLO = 0,
    GAME_MODE_VS = 1
} GameMode_t;

typedef enum {
    GAME_STATE_RUNNING = 0,
    GAME_STATE_PAUSED  = 1,
    GAME_STATE_WIN     = 2,
    GAME_STATE_LOSE    = 3,
    GAME_STATE_TITLE   = 4
} GamePlayState_t;

typedef enum {
    TOWER_NONE = 0,
    TOWER_BOTTLE = 1,
    TOWER_ICE = 2,
    TOWER_CANNON = 3
} TowerType_t;

typedef enum {
    MON_NORMAL = 0,
    MON_FAST = 1,
    MON_BOSS = 2
} MonsterType_t;

typedef enum {
    OBS_SMCLOUD = 0,
    OBS_BIGCLOUD = 1,
    OBS_PLANET = 2,
    OBS_RAINBOW = 3,
    OBS_BALLOON = 4
} ObstacleType_t;

typedef struct {
    uint8_t  active;
    uint8_t  type;
    uint8_t  level;
    uint8_t  col;
    uint8_t  row;
    uint16_t spent_gold;
    uint16_t cooldown;
    int16_t  aim_dx;
    int16_t  aim_dy;
} Tower_t;

typedef struct {
    uint8_t  active;
    uint8_t  type;
    uint8_t  wp_idx;
    uint8_t  slow_ticks;
    uint8_t  face_left;
    float    x;
    float    y;
    int16_t  hp;
    int16_t  max_hp;
    uint16_t id;
} Monster_t;

typedef struct {
    uint8_t  active;
    uint8_t  type;
    uint8_t  col;
    uint8_t  row;
    uint8_t  w_tiles;
    int16_t  hp;
    int16_t  max_hp;
    uint16_t reward;
} Obstacle_t;

typedef struct {
    uint8_t  active;
    uint8_t  tower_type;
    uint8_t  level;
    uint8_t  target_idx;
    uint8_t  target_is_obs;
    uint16_t target_id;
    int16_t  damage;
    uint8_t  splash_r;
    uint8_t  slow_ticks;
    float    x;
    float    y;
    float    tx;
    float    ty;
} Bullet_t;

typedef struct {
    uint8_t  active;
    uint8_t  ticks_left;
    uint8_t  max_r;
    uint16_t color;
    int16_t  x;
    int16_t  y;
} Effect_t;

typedef struct {
    GamePlayState_t state;
    GameMode_t      mode;
    uint8_t  wifi_ready;
    uint16_t gold;
    uint8_t  carrot_hp;
    uint8_t  wave;
    uint8_t  speed_mult;
    uint8_t  vs_energy;
    uint8_t  vs_time_left;
    uint8_t  vs_sub_100ms;
    uint8_t  vs_income_sec;
    uint8_t  wave_spawning;
    uint8_t  wave_rem_norm;
    uint8_t  wave_rem_fast;
    uint8_t  wave_rem_boss;
    uint8_t  spawn_cd_100ms;
    uint8_t  wave_break_100ms;
    uint8_t  hurt_flash_ticks;
    uint8_t  countdown_ticks;
    uint8_t  tut_step;
    int8_t   sel_col;
    int8_t   sel_row;
    int8_t   target_obs;
    int8_t   tower_at[GRID_ROWS][GRID_COLS];
    int8_t   obs_at[GRID_ROWS][GRID_COLS];
    uint8_t  dirty_tile[SCREEN_ROWS][GRID_COLS];
    uint8_t  any_dirty;
    uint8_t  hud_dirty;
    uint8_t  banner_dirty;
    uint8_t  title_dirty;
    uint8_t  full_redraw;
    uint16_t next_mon_id;
    uint16_t kills;
    uint16_t anim_tick;
    Tower_t    towers[GAME_MAX_TOWERS];
    Monster_t  monsters[GAME_MAX_MONSTERS];
    Obstacle_t obstacles[GAME_MAX_OBSTACLES];
    Bullet_t   bullets[GAME_MAX_BULLETS];
    Effect_t   effects[GAME_MAX_EFFECTS];
} GameState_t;

extern GameState_t g_game;
extern const uint8_t g_map_tiles[GRID_ROWS][GRID_COLS];

void     GameCore_Init(void);
void     GameCore_InitMode(GameMode_t mode);
void     GameCore_StartFromTitle(void);
void     GameCore_SetWifiReady(uint8_t ready);
uint8_t  GameCore_GetAttackCost(MonsterType_t type);
uint8_t  GameCore_WifiSpawn(MonsterType_t type);
void     GameCore_Step(void);
void     GameCore_OnWaveTimerTick(void);
uint8_t  GameCore_SpawnMonster(MonsterType_t type);
void     GameCore_HandleTouch(int16_t x, int16_t y);
void     GameCore_TogglePause(void);
void     GameCore_ToggleSpeed(void);

void     GameCore_MarkTileDirty(uint8_t col, uint8_t row);
void     GameCore_MarkBoxDirty(int16_t x0, int16_t y0, int16_t x1, int16_t y1);
void     GameCore_MarkRectDirty(int16_t cx, int16_t cy, int16_t r);
void     GameCore_MarkAllDirty(void);
void     GameCore_GetPopupLayout(PopupLayout_t *out);

uint16_t GameCore_GetBuildCost(TowerType_t type);
uint16_t GameCore_GetUpgradeCost(TowerType_t type);
uint16_t GameCore_GetSellRefund(const Tower_t *t);
uint16_t GameCore_GetTowerRange(TowerType_t type, uint8_t level);
void     GameCore_GetObstacleCenter(uint8_t idx, float *cx, float *cy);

#endif /* __GAME_CORE_H__ */
