/* Same scripted moving sprites on all maps. Counts transfers, not MCU cycles. */
#include "game_core.h"
#include "game_render.h"

extern unsigned long lcd_pixels, map_bytes;
void HostLoadPack(const char *path);

int main(int argc, char **argv)
{
    unsigned int stage, i, tick;
    unsigned long all_pixels = 0, all_bytes = 0;
    if (argc > 1) { HostLoadPack(argv[1]); }
    GameCore_Init();
    for (stage = 0; stage < GAME_STAGE_COUNT; ++stage) {
        GameCore_InitStage(GAME_MODE_SOLO, (uint8_t)stage);
        g_game.countdown_ticks = 0;
        GameRender_DrawFullScreen();
        map_bytes = 0;
        lcd_pixels = 0;
        for (tick = 0; tick < 600; ++tick) {
            if (tick % 16 == 0) {
                GameCore_SpawnMonster((MonsterType_t)((tick / 16) % 3));
            }
            g_game.carrot_hp = 10;
            GameCore_Step();
            GameRender_CaptureFrame();
            GameRender_RenderFrame();
        }
        for (i = 0; i < GAME_MAX_MONSTERS; ++i) {
            if (g_game.monsters[i].active) { break; }
        }
        assert(i < GAME_MAX_MONSTERS && g_game.state == GAME_STATE_RUNNING);
        printf("Stage %u: %lu SPI bytes, %lu LCD pixels\n", stage, map_bytes, lcd_pixels);
        all_pixels += lcd_pixels;
        all_bytes += map_bytes;
    }
    printf("Total (4800 steps): %lu SPI bytes, %lu LCD pixels\n", all_bytes, all_pixels);
    return 0;
}
