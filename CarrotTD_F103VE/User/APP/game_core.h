#ifndef __GAME_CORE_H__
#define __GAME_CORE_H__

#include <stdint.h>
#include "app_cfg.h"

#define GAME_MAX_TOWERS     20u
#define GAME_MAX_MONSTERS   16u
#define GAME_MAX_BULLETS    24u
#define GAME_MAX_EFFECTS    8u
#define GAME_MAX_BEAMS      12u
#define GAME_MAX_LEVEL      3u
#define GAME_HELP_PAGES     3u
#define GAME_DEVICE_PAGES   2u
typedef enum {
    ABOUT_DEVICE = 0, ABOUT_HELP, ABOUT_MONSTERS, ABOUT_TOWERS, GAME_ABOUT_TABS
} AboutTab_t;

#define ABOUT_X0 52
#define ABOUT_X1 137
#define ABOUT_X2 195
#define ABOUT_X3 253

#define STAGE_MAP_X 70
#define STAGE_MAP_Y 44
#define STAGE_MAP_W 180
#define STAGE_MAP_H 122
#define STAGE_PLAY_Y 206

/* Shared LCD coordinates for rendering and hit testing. */
#define HUD_SPEED_X         116
#define HUD_PAUSE_X         154
#define HUD_MENU_X          181
#define HUD_SOUND_X         208
#define HUD_PERF_X          254
#define PAUSE_BTN_X         106
#define PAUSE_BTN_Y         62
#define PAUSE_BTN_W         108
#define PAUSE_BTN_H         31
#define PAUSE_BTN_STEP      36
#define PAUSE_CHOICES       4u

#define GAME_BUILD_SLOTS    4u
#define GAME_MAX_OBSTACLES  8u
#define GAME_TOTAL_WAVES    10u
#define GAME_THEME_COUNT    4u
#define GAME_STAGES_PER_THEME 2u
#define GAME_STAGE_COUNT    8u
#define GAME_MAX_PATH_LEN   28u
#define GAME_PATH_LEN       18u
#define MAP_CARROT_COL      9u
#define MAP_CARROT_ROW      1u
#define GAME_VS_DURATION_S  90u
#define GAME_VS_MAX_ENERGY  100u

typedef enum {
    THEME_SKY     = 0,
    THEME_JUNGLE  = 1,
    THEME_DESERT  = 2,
    THEME_DEEPSEA = 3
} GameThemeId_t;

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

typedef enum {
    GP_KEY_UP    = 1,
    GP_KEY_DOWN  = 2,
    GP_KEY_LEFT  = 3,
    GP_KEY_RIGHT = 4,
    GP_KEY_A     = 5,
    GP_KEY_B     = 6,
    GP_KEY_X     = 7,
    GP_KEY_Y     = 8
} GamepadKey_t;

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
    UiRect_t btn[GAME_BUILD_SLOTS];
} PopupLayout_t;

typedef enum {
    GAME_MODE_SOLO = 0,
    GAME_MODE_VS = 1
} GameMode_t;

typedef enum {
    GAME_STATE_RUNNING      = 0,
    GAME_STATE_PAUSED       = 1,
    GAME_STATE_WIN          = 2,
    GAME_STATE_LOSE         = 3,
    GAME_STATE_TITLE        = 4,
    GAME_STATE_SETTINGS     = 5,
    GAME_STATE_ABOUT        = 6,
    GAME_STATE_SELECT       = 7,
    GAME_STATE_STAGE_SELECT = 8
} GamePlayState_t;

#define GAME_IS_MENU_STATE(st) ((st) >= GAME_STATE_TITLE)

typedef struct {
    uint8_t  sky_best_wave;
    uint8_t  stage_cleared[GAME_STAGE_COUNT];
    uint8_t  cleared_count;
    uint32_t total_kills;
    uint32_t total_towers;
    uint32_t total_gold;
    uint16_t vs_wins;
} GameStats_t;

typedef enum {
    TOWER_NONE = 0,
    TOWER_BOTTLE = 1,
    TOWER_ICE = 2,
    TOWER_CANNON = 3,
    TOWER_SUN,
    TOWER_FAN,
    TOWER_MAGIC,
    TOWER_FISHBONE,
    TOWER_COUNT
} TowerType_t;

#define GAME_TOWER_PAGES ((uint8_t)(TOWER_COUNT - 1u))

typedef enum {
    MON_NORMAL = 0,
    MON_FAST = 1,
    MON_BOSS = 2
} MonsterType_t;

typedef enum {
    OBS_SMCLOUD    = 0,
    OBS_BIGCLOUD   = 1,
    OBS_PLANET     = 2,
    OBS_RAINBOW    = 3,
    OBS_BALLOON    = 4,
    OBS_J_LADYBIRD = 5,
    OBS_J_VINE     = 6,
    OBS_J_TREE     = 7,
    OBS_J_STUMP    = 8,
    OBS_J_WINDMILL = 9,
    OBS_D_CACTUS   = 10,
    OBS_D_CHEST    = 11,
    OBS_D_REDBOX   = 12,
    OBS_D_SKULL    = 13,
    OBS_D_ROCKS    = 14,
    OBS_S_STARFISH = 15,
    OBS_S_YFISH    = 16,
    OBS_S_OFISH    = 17,
    OBS_S_CHEST    = 18,
    OBS_S_CORAL    = 19
} ObstacleType_t;

typedef struct {
    uint8_t  type;
    uint8_t  col;
    uint8_t  row;
    uint8_t  w_tiles;
    int16_t  hp;
    uint16_t reward;
} ObstacleDef_t;

typedef struct {
    uint8_t       theme_id;
    uint8_t       stage_in_theme;
    uint8_t       path_len;
    uint8_t       hp_scale_pct;
    uint16_t      start_gold;
    int16_t       carrot_x;
    int16_t       carrot_y;
    int16_t       hp_x;
    int16_t       hp_y;
    const char   *name_short;
    uint8_t       tower_count;
    uint8_t       tower_types[GAME_BUILD_SLOTS];
    uint8_t       path_col[GAME_MAX_PATH_LEN];
    uint8_t       path_row[GAME_MAX_PATH_LEN];
    ObstacleDef_t obstacles[GAME_MAX_OBSTACLES];
} StageDef_t;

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
    /* Hundredths of a pixel. The entire 320x240 field fits in int16_t. */
    int16_t  x100;
    int16_t  y100;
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
    int16_t  x100;
    int16_t  y100;
    int16_t  tx100;
    int16_t  ty100;
} Bullet_t;

typedef struct {
    int16_t  x0, y0, x1, y1;
    uint16_t color;
    uint8_t  ticks_left;
} Beam_t;

typedef struct {
    uint8_t x0, y0, x1, y1; /* Local pixel bounds, exclusive end. x1 == 0 means clean. */
} DirtyRect_t;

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
    uint8_t  pause_menu;
    uint8_t  pause_choice;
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
    uint8_t  gp_active;
    int8_t   gp_col;
    int8_t   gp_row;
    uint8_t  gp_popup_idx;
    uint8_t  settings_tab;
    uint8_t  about_tab;
    uint8_t  about_help_page;
    uint8_t  about_device_page;
    uint8_t  about_tower_page;
    uint8_t  select_idx;
    uint8_t  theme_id;
    uint8_t  stage_id;
    uint8_t  stage_pick;
    uint8_t  menu_toast_ticks;
    uint8_t  menu_toast_kind;
    uint8_t  touch_down_valid;
    int16_t  touch_down_x;
    int16_t  touch_down_y;
    int8_t   tower_at[GRID_ROWS][GRID_COLS];
    int8_t   obs_at[GRID_ROWS][GRID_COLS];
    DirtyRect_t dirty_tile[SCREEN_ROWS][GRID_COLS];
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
    Beam_t     beams[GAME_MAX_BEAMS];
} GameState_t;

extern GameState_t g_game;
extern GameStats_t g_stats;
extern uint8_t g_map_tiles[GRID_ROWS][GRID_COLS];

void     GameCore_Init(void);
void     GameCore_InitMode(GameMode_t mode);
void     GameCore_InitStage(GameMode_t mode, uint8_t stage_id);
const StageDef_t *GameCore_GetCurStage(void);
const StageDef_t *GameCore_GetStage(uint8_t stage_id);
void     GameCore_StartFromTitle(void);
uint8_t  GameCore_SelectedStage(const GameState_t *state);
void     GameCore_EnterMenu(GamePlayState_t menu_st);
void     GameCore_SetWifiReady(uint8_t ready);
uint8_t  GameCore_GetAttackCost(MonsterType_t type);
uint8_t  GameCore_WifiSpawn(MonsterType_t type);
void     GameCore_Step(void);
void     GameCore_OnWaveTimerTick(void);
uint8_t  GameCore_SpawnMonster(MonsterType_t type);
void     GameCore_HandleTouch(int16_t x, int16_t y);
void     GameCore_HandleTouchUp(int16_t x, int16_t y);
void     GameCore_HandleGamepad(GamepadKey_t key);
void     GameCore_TogglePause(void);
void     GameCore_ToggleSpeed(void);
void     GameCore_ToggleMute(void);

void     GameCore_MarkTileDirty(uint8_t col, uint8_t row);
void     GameCore_MarkBoxDirty(int16_t x0, int16_t y0, int16_t x1, int16_t y1);
void     GameCore_MarkRectDirty(int16_t cx, int16_t cy, int16_t r);
void     GameCore_MarkAllDirty(void);
void     GameCore_GetPopupLayout(PopupLayout_t *out);

uint16_t GameCore_GetBuildCost(TowerType_t type);
uint16_t GameCore_GetUpgradeCost(TowerType_t type, uint8_t level);
uint16_t GameCore_GetSellRefund(const Tower_t *t);
uint16_t GameCore_GetTowerRange(TowerType_t type, uint8_t level);
void     GameCore_GetObstacleCenter(const Obstacle_t *o, int16_t *cx, int16_t *cy);
uint8_t  GameCore_EffectRadius(const Effect_t *effect);
uint8_t  GameCore_TowerRecoil(const Tower_t *t);

#endif /* __GAME_CORE_H__ */
