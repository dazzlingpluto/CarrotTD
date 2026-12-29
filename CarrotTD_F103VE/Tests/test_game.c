/* Host regression tests. Drive the same public functions as Task_GameLogic. */
#include "game_core.h"
#include "game_audio.h"

static void TapButton(uint8_t slot)
{
    PopupLayout_t p;
    UiRect_t *r;
    GameCore_GetPopupLayout(&p);
    assert(p.active);
    r = &p.btn[slot];
    assert(r->x >= 0 && r->x + r->w <= (int16_t)LCD_W && r->y + r->h <= (int16_t)LCD_H);
    GameCore_HandleTouch((int16_t)(r->x + r->w / 2), (int16_t)(r->y + r->h / 2));
}

static void CheckInputs(void)
{
    uint8_t s, i, j, x, y;
    unsigned int cases = 0;
    for (s = 0; s < GAME_STAGE_COUNT; ++s) {
        const StageDef_t *st = GameCore_GetStage(s);
        uint32_t mask = 0;
        assert(st->tower_count && st->tower_count <= GAME_BUILD_SLOTS);
        for (i = 1; i < st->path_len; ++i) {
            assert(abs(st->path_col[i] - st->path_col[i - 1]) +
                   abs(st->path_row[i] - st->path_row[i - 1]) == 1);
        }
        for (i = 0; i < st->tower_count; ++i) {
            TowerType_t type = (TowerType_t)st->tower_types[i];
            int cost = GameCore_GetBuildCost(type);
            int up = GameCore_GetUpgradeCost(type, 1);
            int last = GameCore_GetUpgradeCost(type, 2);
            assert(last > up && !GameCore_GetUpgradeCost(type, 3));
            assert(GameCore_GetTowerRange(type, 3) > GameCore_GetTowerRange(type, 2));
            assert(type > TOWER_NONE && type < TOWER_COUNT && !(mask & (1u << type)));
            mask |= 1u << type;
            assert(cost > 0 && up > 0 && cost + up <= st->start_gold);
            for (y = 0; y < GRID_ROWS; ++y) {
                for (x = 0; x < GRID_COLS; ++x) {
                    int16_t cx = (int16_t)(x * 32 + 16), cy = (int16_t)(y * 32 + 40);
                    GameCore_InitStage(GAME_MODE_SOLO, s);
                    if (g_map_tiles[y][x] != TILE_GRASS || g_game.obs_at[y][x] >= 0) { continue; }
                    GameCore_HandleTouch(cx, cy);
                    g_game.gold = (uint16_t)(cost - 1);
                    TapButton(i);
                    assert(g_game.gold == cost - 1 && g_game.tower_at[y][x] == -1);
                    g_game.gold = st->start_gold;
                    TapButton(i);
                    assert(g_game.tower_at[y][x] == 0 && g_game.towers[0].type == type);
                    assert(g_game.gold == st->start_gold - cost);
                    GameCore_HandleTouch(cx, cy);
                    TapButton(0);
                    assert(g_game.towers[0].level == 2 && g_game.gold == st->start_gold - cost - up);
                    GameCore_HandleTouch(cx, cy);
                    g_game.gold = (uint16_t)(last - 1);
                    TapButton(0);
                    assert(g_game.towers[0].level == 2 && g_game.gold == last - 1);
                    g_game.gold = (uint16_t)(last + 500);
                    TapButton(0);
                    assert(g_game.towers[0].level == 3 && g_game.gold == 500);
                    GameCore_HandleTouch(cx, cy);
                    TapButton(0);
                    assert(g_game.towers[0].level == 3 && g_game.gold == 500);
                    TapButton(1);
                    assert(g_game.tower_at[y][x] == -1);
                    assert(g_game.gold == 500 + (cost + up + last) * 7 / 10);
                    GameCore_InitStage(GAME_MODE_SOLO, s);
                    g_game.gp_col = x;
                    g_game.gp_row = y;
                    GameCore_HandleGamepad(GP_KEY_A);
                    GameCore_HandleGamepad(GP_KEY_LEFT);
                    assert(g_game.gp_popup_idx == st->tower_count - 1);
                    for (j = 0; j <= i; j++) { GameCore_HandleGamepad(GP_KEY_RIGHT); }
                    GameCore_HandleGamepad(GP_KEY_A);
                    assert(g_game.tower_at[y][x] == 0 && g_game.towers[0].type == type);
                    g_game.gold = (uint16_t)(up + last);
                    GameCore_HandleGamepad(GP_KEY_Y);
                    GameCore_HandleGamepad(GP_KEY_Y);
                    assert(g_game.towers[0].level == 3 && g_game.gold == 0);
                    cases++;
                }
            }
        }
        assert(mask & ((1u << TOWER_SUN) | (1u << TOWER_CANNON) |
                       (1u << TOWER_FAN) | (1u << TOWER_MAGIC)));
    }
    printf("OK: %u buildable cell/slot pairs on touch and gamepad\n", cases);
}

/* Countdown pins test targets in place while towers continue firing. */
static void SetTower(TowerType_t type, uint8_t level)
{
    Tower_t *t;
    GameCore_InitStage(GAME_MODE_SOLO, 0);
    t = &g_game.towers[0];
    t->active = 1;
    t->type = type;
    t->level = level;
    t->col = 4;
    t->row = 2;
}

static Monster_t *Target(int16_t dx, int16_t dy, MonsterType_t type)
{
    unsigned int i;
    for (i = 0; i < GAME_MAX_MONSTERS; ++i) {
        Monster_t *m = &g_game.monsters[i];
        if (m->active) { continue; }
        assert(GameCore_SpawnMonster(type));
        m->x100 = (int16_t)((144 + dx) * 100);
        m->y100 = (int16_t)((104 + dy) * 100);
        m->hp = m->max_hp = 500;
        return m;
    }
    abort();
}

static void FirstHit(void)
{
    unsigned int guard = 32;
    while (g_game.monsters[0].hp == 500 && guard) {
        GameCore_Step();
        guard--;
    }
    assert(guard);
}

static void Combat(void)
{
    static const int damage[] = {0,15,10,35,20,18,24,42};
    Monster_t *a, *b, *c, *d;
    uint8_t lv, i;
    for (lv = 1; lv <= GAME_MAX_LEVEL; ++lv) {
        int r = lv == 1 ? 48 : lv == 2 ? 60 : 70;
        SetTower(TOWER_CANNON, lv);
        a = Target(32, 0, MON_NORMAL);
        b = Target(32, r, MON_FAST);
        c = Target(32, (int16_t)(r + 1), MON_NORMAL);
        FirstHit();
        assert(a->hp == 500 - (lv == 1 ? 35 : lv == 2 ? 55 : 80) && b->hp == a->hp && c->hp == 500);
        SetTower(TOWER_ICE, lv);
        a = Target(32, 0, MON_NORMAL);
        b = Target(32, 24 + lv * 8, MON_BOSS);
        c = Target(32, 25 + lv * 8, MON_FAST);
        FirstHit();
        assert(a->hp == b->hp && a->slow_ticks == (45 + lv * 15));
        assert(b->slow_ticks == a->slow_ticks / 2 && !c->slow_ticks && c->hp == 500);
        SetTower(TOWER_SUN, lv);
        r = GameCore_GetTowerRange(TOWER_SUN, lv);
        a = Target(0, (int16_t)-r, MON_NORMAL);
        b = Target((int16_t)-r, 0, MON_FAST);
        c = Target(0, (int16_t)(r + 1), MON_FAST);
        FirstHit();
        assert(a->hp == b->hp && c->hp == 500);
        SetTower(TOWER_FAN, lv);
        a = Target(35, 0, MON_NORMAL);
        b = Target(66, 13, MON_FAST);
        c = Target(66, 14, MON_BOSS);
        d = Target(-35, 0, MON_NORMAL);
        FirstHit();
        assert(a->hp == b->hp && c->hp == 500 && d->hp == 500);
        SetTower(TOWER_MAGIC, lv);
        a = Target(30, 0, MON_NORMAL);
        b = Target(30, 0, MON_NORMAL);
        c = Target(86, 0, MON_NORMAL);
        d = Target(142, 0, MON_NORMAL);
        Target(160, 0, MON_NORMAL);
        Target(168, 0, MON_NORMAL);
        FirstHit();
        assert(a->hp == 500 - (lv == 1 ? 24 : lv == 2 ? 36 : 50) && b->hp == a->hp && c->hp == a->hp);
        assert(d->hp == (lv == 1 ? 500 : a->hp));
        assert(g_game.monsters[4].hp == (lv == 3 ? a->hp : 500));
        assert(g_game.monsters[5].hp == 500);
        SetTower(TOWER_FISHBONE, lv);
        a = Target(40, 0, MON_BOSS);
        b = Target(40, 0, MON_FAST);
        FirstHit();
        assert(a->hp == 500 - (lv == 1 ? 84 : lv == 2 ? 132 : 188) && b->hp == 500);
    }
    SetTower(TOWER_BOTTLE, 3);
    a = Target(40, 0, MON_NORMAL);
    FirstHit();
    assert(a->hp == 465);
    SetTower(TOWER_BOTTLE, 1);
    a = Target(40, 0, MON_NORMAL);
    b = Target(40, 0, MON_FAST);
    FirstHit();
    assert(a->hp == 485 && b->hp == 500);

    SetTower(TOWER_BOTTLE, 1);
    a = Target(40, 0, MON_NORMAL);
    GameCore_Step();
    a->active = 0;
    b = Target(40, 0, MON_NORMAL);
    for (i = 0; i < 8; ++i) { GameCore_Step(); }
    assert(b->hp == 500); /* slot was reused while bullet was in the air */

    SetTower(TOWER_SUN, 1);
    for (i = 0; i < GAME_MAX_MONSTERS; ++i) { Target(20, 0, MON_NORMAL)->hp = 1; }
    GameCore_Step();
    assert(g_game.kills == GAME_MAX_MONSTERS && g_game.gold == 220 + 15 * GAME_MAX_MONSTERS);
    for (i = TOWER_BOTTLE; i < TOWER_COUNT; i++) {
        uint8_t n;
        SetTower((TowerType_t)i, 1);
        g_game.target_obs = 4; /* adjacent planet */
        for (n = 0; n < 16; ++n) { GameCore_Step(); }
        assert(g_game.obstacles[4].hp == 140 - damage[i]);
    }
    puts("OK: splash boundaries, piercing, chains, slows, boss bonus, focus, rewards and slot reuse");
}

/* Play through with ordinary starting gold. Rotate through the stage's slots
 * and prefer clear cells covering the most waypoints near the entrance. */
static void AutoBuild(const StageDef_t *st, uint8_t *count)
{
    uint8_t x, y, i;
    uint8_t slot = *count % st->tower_count;
    TowerType_t type = (TowerType_t)st->tower_types[slot];
    int range = GameCore_GetTowerRange(type, 2);
    int best = 0, bx = -1, by = -1;
    if (*count >= 12 || g_game.gold < GameCore_GetBuildCost(type) + GameCore_GetUpgradeCost(type, 1)) { return; }
    for (y = 0; y < GRID_ROWS; y++) {
        for (x = 0; x < GRID_COLS; x++) {
            int score = 0;
            if (g_map_tiles[y][x] != TILE_GRASS || g_game.obs_at[y][x] >= 0 ||
                g_game.tower_at[y][x] >= 0) { continue; }
            for (i = 0; i < st->path_len; i++) {
                int dx = (st->path_col[i] - x) * 32;
                int dy = (st->path_row[i] - y) * 32;
                if (dx * dx + dy * dy <= range * range) { score += st->path_len - i; }
            }
            if (score > best) { best = score; bx = x; by = y; }
        }
    }
    if (!best) { return; }
    GameCore_HandleTouch(bx * 32 + 16, by * 32 + 40);
    TapButton(slot);
    GameCore_HandleTouch(bx * 32 + 16, by * 32 + 40);
    TapButton(0);
    ++*count;
}

static void Campaign(void)
{
    uint8_t s;
    GameCore_Init();
    for (s = 0; s < GAME_STAGE_COUNT; ++s) {
        uint8_t count = 0;
        unsigned int step;
        const StageDef_t *st = GameCore_GetStage(s);
        GameCore_InitStage(GAME_MODE_SOLO, s);
        if (s & 1) { GameCore_ToggleSpeed(); }
        for (step = 0; step < 12000 && g_game.state == GAME_STATE_RUNNING; ++step) {
            if (step % 3 == 0) { GameCore_OnWaveTimerTick(); }
            if (step % 30 == 0 && g_game.state == GAME_STATE_RUNNING) { AutoBuild(st, &count); }
            GameCore_Step();
        }
        printf("%s %ux: wave=%u hp=%u kills=%u towers=%u\n",
               st->name_short, g_game.speed_mult, g_game.wave, g_game.carrot_hp, g_game.kills, count);
        assert(g_game.state == GAME_STATE_WIN && g_stats.stage_cleared[s]);
    }
    assert(g_stats.cleared_count == GAME_STAGE_COUNT);
    GameCore_InitMode(GAME_MODE_VS);
    assert(g_game.stage_id == 0 && !GameCore_WifiSpawn(MON_NORMAL));
    g_game.countdown_ticks = 0;
    assert(GameCore_WifiSpawn(MON_NORMAL) && g_game.vs_energy == 20);
    GameCore_TogglePause();
    GameCore_OnWaveTimerTick();
    assert(g_game.vs_energy == 20 && !GameCore_WifiSpawn(MON_NORMAL));
}

static void Menus(void)
{
    uint8_t i;
    GameCore_EnterMenu(GAME_STATE_TITLE);
    GameCore_HandleTouch(260, 156);
    assert(g_game.state == GAME_STATE_ABOUT && g_game.about_tab == ABOUT_DEVICE);
    assert(GAME_DEVICE_PAGES == 2);
    for (i = 0; i < GAME_DEVICE_PAGES; i++) {
        assert(g_game.about_device_page == i);
        GameCore_HandleTouch(250, 160);
        GameCore_HandleTouchUp(160, 160);
    }
    assert(!g_game.about_device_page);
    GameCore_HandleGamepad(GP_KEY_LEFT);
    assert(g_game.about_device_page == 1);
    GameCore_HandleGamepad(GP_KEY_Y);
    assert(g_game.about_tab == ABOUT_HELP);
    for (i = 0; i < GAME_HELP_PAGES; i++) {
        assert(g_game.about_help_page == i);
        GameCore_HandleGamepad(GP_KEY_RIGHT);
    }
    assert(!g_game.about_help_page);
    GameCore_HandleTouch(224, 20);
    assert(g_game.about_tab == ABOUT_MONSTERS);
    GameCore_HandleTouch(282, 20);
    assert(g_game.about_tab == ABOUT_TOWERS);
    GameCore_HandleGamepad(GP_KEY_Y);
    assert(g_game.about_tab == ABOUT_DEVICE);
    GameCore_HandleGamepad(GP_KEY_X);
    assert(g_game.about_tab == ABOUT_TOWERS);
    GameCore_HandleTouch(94, 20);
    assert(g_game.about_tab == ABOUT_DEVICE);
    GameCore_HandleTouch(166, 20);
    assert(g_game.about_tab == ABOUT_HELP);
    GameCore_EnterMenu(GAME_STATE_ABOUT);
    assert(g_game.about_tab == ABOUT_DEVICE && !g_game.about_device_page);
    GameCore_InitStage(GAME_MODE_SOLO, 5);
    GameCore_HandleTouch(130, 12);
    assert(g_game.speed_mult == 2);
    GameCore_HandleTouch(230, 12);
    assert(!GameAudio_IsMuted());
    GameCore_HandleTouch(166, 12);
    assert(g_game.state == GAME_STATE_PAUSED && !g_game.pause_menu);
    GameCore_HandleTouch(193, 12);
    assert(g_game.state == GAME_STATE_PAUSED && g_game.pause_menu);
    GameCore_HandleTouch(80, 136);
    assert(g_game.sel_col == -1 && g_game.pause_menu);
    GameCore_HandleTouch(160, 76);
    assert(g_game.state == GAME_STATE_RUNNING && !g_game.pause_menu);
    GameCore_HandleTouch(193, 12);
    GameCore_HandleGamepad(GP_KEY_DOWN);
    GameCore_HandleGamepad(GP_KEY_A);
    assert(g_game.state == GAME_STATE_RUNNING && g_game.stage_id == 5 && g_game.speed_mult == 1);
    GameCore_HandleTouch(193, 12);
    GameCore_HandleTouch(160, 148);
    assert(g_game.state == GAME_STATE_STAGE_SELECT && g_game.theme_id == 2 && !g_game.pause_menu);
    assert(GameCore_SelectedStage(&g_game) == 5);
    GameCore_InitStage(GAME_MODE_SOLO, 5);
    GameCore_HandleTouch(193, 12);
    GameCore_HandleTouch(160, 183);
    assert(g_game.state == GAME_STATE_SELECT && g_game.select_idx == 3);
    GameCore_InitMode(GAME_MODE_VS);
    GameCore_HandleTouch(193, 12);
    GameCore_HandleTouch(160, 148);
    assert(g_game.state == GAME_STATE_TITLE);
    puts("OK: 3 help pages, 2 device pages, touch HUD, pause menu and controller");
}

static void StagePicker(void)
{
    uint8_t theme, first;
    for (theme = 0; theme < GAME_THEME_COUNT; ++theme) {
        first = (uint8_t)(theme * GAME_STAGES_PER_THEME);
        GameCore_EnterMenu(GAME_STATE_SELECT);
        g_game.select_idx = (uint8_t)(theme + 1u);
        GameCore_HandleGamepad(GP_KEY_A);
        assert(g_game.state == GAME_STATE_STAGE_SELECT && GameCore_SelectedStage(&g_game) == first);
        GameCore_HandleGamepad(GP_KEY_LEFT);
        assert(g_game.stage_pick == 0);
        GameCore_HandleTouch(288, 105);
        GameCore_HandleTouchUp(288, 105);
        assert(GameCore_SelectedStage(&g_game) == first + 1);
        GameCore_HandleGamepad(GP_KEY_RIGHT);
        assert(g_game.stage_pick == 1);
        GameCore_HandleTouch(32, 105);
        GameCore_HandleTouchUp(32, 105);
        assert(g_game.stage_pick == 0);
        GameCore_HandleTouch(210, 112);
        GameCore_HandleTouchUp(100, 110);
        assert(g_game.state == GAME_STATE_STAGE_SELECT && g_game.stage_pick == 1);
        GameCore_HandleTouch(110, 95);
        GameCore_HandleTouchUp(210, 98);
        assert(g_game.state == GAME_STATE_STAGE_SELECT && g_game.stage_pick == 0);
        GameCore_HandleTouch(160, 80);
        GameCore_HandleTouchUp(162, 130);
        assert(g_game.state == GAME_STATE_STAGE_SELECT && g_game.stage_pick == 0);
        GameCore_HandleTouch(160, 100);
        GameCore_HandleTouchUp(161, 100);
        assert(g_game.state == GAME_STATE_RUNNING && g_game.stage_id == first);
        GameCore_EnterMenu(GAME_STATE_STAGE_SELECT);
        GameCore_HandleGamepad(GP_KEY_RIGHT);
        GameCore_HandleTouch(160, 220);
        GameCore_HandleTouchUp(160, 220);
        assert(g_game.state == GAME_STATE_RUNNING && g_game.stage_id == first + 1);
        GameCore_EnterMenu(GAME_STATE_STAGE_SELECT);
        GameCore_HandleGamepad(GP_KEY_LEFT);
        GameCore_HandleGamepad(GP_KEY_A);
        assert(g_game.state == GAME_STATE_RUNNING && g_game.stage_id == first);
        GameCore_EnterMenu(GAME_STATE_STAGE_SELECT);
        GameCore_HandleGamepad(GP_KEY_RIGHT);
        GameCore_TogglePause();
        assert(g_game.state == GAME_STATE_RUNNING && g_game.stage_id == first + 1);
    }
    puts("OK: 8 single-map pages, arrows, swipes, boundaries, preview, PLAY, gamepad and K1");
}

int main(void)
{
    uint8_t i;
    GameCore_Init();
    GameCore_StartFromTitle();
    assert(g_game.tut_step == TUT_TAP_SPOT);
    GameCore_HandleTouch(80, 136);
    TapButton(2);
    GameCore_HandleTouch(80, 136);
    TapButton(0);
    assert(!g_game.tut_step && g_game.countdown_ticks && g_game.towers[0].level == 2);
    GameCore_ToggleSpeed();
    assert(g_game.speed_mult == 2 && !GameAudio_IsMuted());
    GameCore_ToggleMute();
    assert(g_game.speed_mult == 2 && GameAudio_IsMuted());
    GameCore_ToggleSpeed();
    assert(g_game.speed_mult == 1);
    GameCore_EnterMenu(GAME_STATE_ABOUT);
    GameCore_HandleTouch(282, 20);
    for (i = 0; i < GAME_TOWER_PAGES; ++i) {
        assert(g_game.about_tower_page == i);
        GameCore_HandleTouch(200, 150);
        GameCore_HandleTouchUp(200, 150);
    }
    assert(!g_game.about_tower_page);
    GameCore_HandleGamepad(GP_KEY_LEFT);
    assert(g_game.about_tower_page == GAME_TOWER_PAGES - 1);
    Menus();
    StagePicker();
    CheckInputs();
    Combat();
    Campaign();
    return 0;
}
