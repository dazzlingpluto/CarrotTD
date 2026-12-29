/* Compare normal dirty rendering with a clean redraw on the same state. */
#include "game_core.h"
#include "game_render.h"

extern uint16_t display[LCD_H][LCD_W];
extern unsigned long map_bytes;
extern uint8_t ui_ready;
void HostLoadPack(const char *path);

static uint16_t partial[LCD_H][LCD_W];
static unsigned long frames;
static const char *output_dir;

static void Save(const char *name, unsigned int id)
{
    char file[512];
    FILE *f;
    if (!output_dir) { return; }
    assert(strlen(output_dir) < 450);
    sprintf(file, "%s/%s%u.rgb565", output_dir, name, id);
    f = fopen(file, "wb");
    assert(f && fwrite(display, sizeof(display), 1, f) == 1);
    fclose(f);
}

static void Render(void)
{
    GameRender_CaptureFrame();
    GameRender_RenderFrame();
}

static void Compare(void)
{
    unsigned int x, y;
    Render();
    memcpy(partial, display, sizeof(partial));
    GameCore_MarkAllDirty();
    Render();
    ++frames;
    if (memcmp(partial, display, sizeof(partial)) == 0) { return; }
    for (y = 0; y < LCD_H; ++y) {
        for (x = 0; x < LCD_W; ++x) {
            if (partial[y][x] != display[y][x]) {
                fprintf(stderr, "stage=%u frame=%lu tick=%u xy=(%u,%u) dirty=%04X full=%04X\n",
                        g_game.stage_id, frames, g_game.anim_tick, x, y, partial[y][x], display[y][x]);
                exit(1);
            }
        }
    }
}

static void Menus(void)
{
    unsigned int i;
    GameCore_Init();
    GameRender_DrawFullScreen();
    Save("home", 0);
    GameCore_EnterMenu(GAME_STATE_SELECT);
    g_game.select_idx = 0;
    Render();
    Save("star", 0);
    GameCore_EnterMenu(GAME_STATE_ABOUT);
    for (i = 0; i < GAME_DEVICE_PAGES; i++) {
        Render();
        Save("device", i);
        GameCore_HandleGamepad(GP_KEY_RIGHT);
    }
    GameCore_EnterMenu(GAME_STATE_ABOUT);
    GameCore_HandleTouch(166, 20);
    for (i = 0; i < GAME_HELP_PAGES; ++i) {
        Render();
        Save("help", i);
        GameCore_HandleGamepad(GP_KEY_RIGHT);
    }
    GameCore_HandleTouch(282, 20);
    for (i = 0; i < GAME_TOWER_PAGES; ++i) {
        Render();
        Save("guide", i);
        GameCore_HandleGamepad(GP_KEY_RIGHT);
    }
    for (i = 0; i < GAME_THEME_COUNT; ++i) {
        GameCore_EnterMenu(GAME_STATE_SELECT);
        g_game.select_idx = (uint8_t)(i + 1);
        GameCore_HandleGamepad(GP_KEY_A);
        Render();
        Save("roster", i * GAME_STAGES_PER_THEME);
        memcpy(partial, display, sizeof(partial));
        GameCore_HandleTouch(288, 105);
        GameCore_HandleTouchUp(288, 105);
        Render();
        assert(memcmp(partial, display, sizeof(partial)) != 0);
        Save("roster", i * GAME_STAGES_PER_THEME + 1);
        GameCore_HandleTouch(110, 100);
        GameCore_HandleTouchUp(210, 100);
        Render();
        assert(memcmp(partial, display, sizeof(partial)) == 0);
    }
    GameCore_StartFromTitle();
    GameRender_DrawFullScreen();
    GameCore_HandleTouch(80, 136);
    Compare();
    Save("tutorial", 0);
    for (i = 0; i < 12; ++i) { GameCore_Step(); Compare(); }
    GameCore_HandleGamepad(GP_KEY_B);
    Compare();
}

static void Fallback(void)
{
    uint8_t i;
    ui_ready = 0;
    for (i = GAME_STATE_TITLE; i <= GAME_STATE_STAGE_SELECT; ++i) {
        GameCore_EnterMenu((GamePlayState_t)i);
        Render();
    }
    GameCore_EnterMenu(GAME_STATE_ABOUT);
    GameCore_HandleGamepad(GP_KEY_RIGHT);
    Render();
    GameCore_HandleTouch(282, 20);
    Render();
    GameCore_InitStage(GAME_MODE_SOLO, 7);
    GameRender_DrawFullScreen();
    GameRender_UpdatePerfHud(30, 100);
    ui_ready = 1;
}

static void Battle(uint8_t stage)
{
    const StageDef_t *st = GameCore_GetStage(stage);
    unsigned int i;
    uint8_t x, y, slot = 0;
    GameCore_InitStage(GAME_MODE_SOLO, stage);
    g_game.countdown_ticks = 0;
    g_game.gold = 900;
    GameRender_DrawFullScreen();
    Save("stage", stage);
    GameCore_HandleTouch(193, 12);
    Compare();
    Save("pause", stage);
    GameCore_HandleGamepad(GP_KEY_DOWN);
    Compare();
    GameCore_HandleGamepad(GP_KEY_B);
    Compare();
    GameCore_HandleTouch(167, 12);
    GameCore_HandleTouch(226, 12);
    Compare();
    Save("mute", stage);
    memcpy(partial, display, sizeof(partial));
    GameRender_UpdatePerfHud(30, 100);
    for (i = 0; i < HUD_TOP_H; i++) {
        assert(!memcmp(partial[i], display[i], HUD_PERF_X * sizeof(uint16_t)));
    }
    assert(memcmp(partial, display, sizeof(partial)));
    Save("perf", stage);
    GameRender_DrawFullScreen();
    GameCore_HandleTouch(226, 12);
    GameCore_HandleTouch(167, 12);
    Compare();
    for (y = 2; y < GRID_ROWS && slot < st->tower_count; ++y) {
        for (x = 2; x < GRID_COLS && slot < st->tower_count; ++x) {
            if (g_map_tiles[y][x] == TILE_GRASS && g_game.obs_at[y][x] < 0) {
                int16_t cx = (int16_t)(x * 32 + 16), cy = (int16_t)(y * 32 + 40);
                PopupLayout_t p;
                GameCore_HandleTouch(cx, cy);
                Compare();
                if (slot == 0) { Save("build", stage); }
                GameCore_GetPopupLayout(&p);
                assert(p.active && !p.is_tower);
                GameCore_HandleTouch(p.btn[slot].x + 12, p.btn[slot].y + 12);
                Compare();
                GameCore_HandleTouch(cx, cy);
                Compare();
                GameCore_GetPopupLayout(&p);
                GameCore_HandleTouch(p.btn[0].x + 12, p.btn[0].y + 12);
                Compare();
                if (slot == 0) {
                    GameCore_HandleTouch(cx, cy);
                    Compare();
                    GameCore_GetPopupLayout(&p);
                    GameCore_HandleTouch(p.btn[0].x + 12, p.btn[0].y + 12);
                    Compare();
                    assert(g_game.towers[0].level == 3);
                    GameCore_HandleTouch(cx, cy);
                    Compare();
                    Save("max", stage);
                    GameCore_HandleTouch(16, 230);
                    Compare();
                }
                slot++;
            }
        }
    }
    assert(slot == st->tower_count);
    g_game.wave = 10;
    GameCore_MarkAllDirty();
    for (i = 0; i < 260; ++i) {
        if (i % 9 == 0) { GameCore_SpawnMonster((MonsterType_t)((i / 9) % 3)); }
        if (i == 30) { GameCore_ToggleSpeed(); }
        if (i == 53) { GameCore_HandleGamepad(GP_KEY_RIGHT); }
        if (i == 65) { GameCore_HandleGamepad(GP_KEY_DOWN); }
        if (i == 75) { GameCore_HandleGamepad(GP_KEY_B); }
        if (i == 130) { GameCore_HandleTouch(st->obstacles[0].col * 32 + 16, st->obstacles[0].row * 32 + 40); }
        GameCore_Step();
        if (i % 7 == 0) { GameCore_Step(); } /* coalesced render requests */
        Compare();
        if (i == 110) { Save("combat", stage); }
    }
    /* Test game advances while the previous frame is in flight. */
    GameCore_Step();
    GameRender_CaptureFrame();
    GameCore_Step();
    GameRender_RenderFrame();
    Compare();
}

static void Saturated(void)
{
    const StageDef_t *st;
    uint8_t x, y, i = 0;
    unsigned int tick;
    GameCore_InitStage(GAME_MODE_SOLO, 7);
    st = GameCore_GetCurStage();
    g_game.countdown_ticks = 0;
    for (y = 0; y < GRID_ROWS && i < GAME_MAX_TOWERS; ++y) {
        for (x = 0; x < GRID_COLS && i < GAME_MAX_TOWERS; ++x) {
            if (g_map_tiles[y][x] == TILE_GRASS && g_game.obs_at[y][x] < 0) {
                Tower_t *t = &g_game.towers[i];
                t->active = 1;
                t->col = x;
                t->row = y;
                t->level = 3;
                t->type = st->tower_types[i % st->tower_count];
                g_game.tower_at[y][x] = (int8_t)i++;
            }
        }
    }
    assert(i == GAME_MAX_TOWERS);
    for (i = 0; i < GAME_MAX_MONSTERS; ++i) {
        Monster_t *m = &g_game.monsters[i];
        assert(GameCore_SpawnMonster((MonsterType_t)(i % 3)));
        m->hp = m->max_hp = 30000;
        m->x100 = (int16_t)((st->path_col[i] * 32 + 16) * 100);
        m->y100 = (int16_t)((st->path_row[i] * 32 + 40) * 100);
        m->wp_idx = i + 1;
    }
    assert(!GameCore_SpawnMonster(MON_BOSS));
    GameRender_DrawFullScreen();
    for (tick = 0; tick < 100; ++tick) {
        GameCore_Step();
        Compare();
    }
    puts("OK: 20 towers, 16 high-HP targets, all pools bounded");
}

int main(int argc, char **argv)
{
    uint8_t i;
    if (argc > 1) { HostLoadPack(argv[1]); }
    if (argc > 2) { output_dir = argv[2]; }
    Menus();
    for (i = 0; i < GAME_STAGE_COUNT; ++i) { Battle(i); }
    Saturated();
    Fallback();
    GameCore_InitStage(GAME_MODE_SOLO, 1);
    GameRender_DrawFullScreen();
    GameCore_MarkTileDirty(2, 3);
    Render();
    map_bytes = 0;
    GameCore_MarkTileDirty(2, 3);
    Render();
    assert(map_bytes == 0);
    printf("OK: %lu frames match clean redraws, repeated tile served from cache\n", frames);
    return 0;
}
