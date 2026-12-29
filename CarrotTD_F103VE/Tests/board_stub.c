/* Deterministic headless LCD, optional real UI pack and silent audio. */
#include "game_core.h"
#include "game_audio.h"
#include "game_bgm_flash.h"

uint16_t display[LCD_H][LCD_W];
unsigned long lcd_pixels;
unsigned long map_bytes;
uint8_t ui_ready = 1;
static FILE *pack;
static UiPackHeader_t header;
static uint8_t muted;
static uint8_t bgm, sfx;

void GameAudio_Play(AudioSfxId_t id) { (void)id; }
void GameAudio_ToggleMute(void) { muted = !muted; }
uint8_t GameAudio_IsMuted(void) { return muted; }
void GameAudio_SetSfxEnabled(uint8_t en) { sfx = en; }
uint8_t GameAudio_GetSfxEnabled(void) { return sfx; }
void GameAudio_SetBgmEnabled(uint8_t en) { bgm = en; }
uint8_t GameAudio_GetBgmEnabled(void) { return bgm; }

void ILI9341_BlitRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, const uint16_t *p)
{
    uint16_t i;
    assert(w && h && x + w <= LCD_W && y + h <= LCD_H && w * h <= TILE_SIZE * TILE_SIZE);
    lcd_pixels += w * h;
    for (i = 0; i < h; ++i) {
        memcpy(&display[y + i][x], p + i * w, w * sizeof(*p));
    }
}

void HostLoadPack(const char *path)
{
    pack = fopen(path, "rb");
    assert(pack && fread(&header, sizeof(header), 1, pack) == 1);
    assert(header.magic == UI_PACK_MAGIC && header.version == UI_PACK_VERSION);
}

uint8_t UiFlash_IsReady(void) { return ui_ready; }

static uint8_t ReadUi(uint8_t id, uint32_t off, void *dst, uint32_t n)
{
    assert(id < UI_SCR_COUNT);
    assert(ui_ready);
    if (pack) {
        assert(id < header.screen_count && off + n <= 512u + header.screens[id].w * header.screens[id].h);
        assert(fseek(pack, header.screens[id].offset + off, SEEK_SET) == 0);
        assert(fread(dst, 1, n, pack) == n);
    } else {
        uint32_t i;
        for (i = 0; i < n; ++i) {
            ((uint8_t *)dst)[i] = (uint8_t)((off + i) * 13u + ((off + i) >> 8) + id * 7u);
        }
    }
    return 1;
}

uint8_t UiFlash_ReadScreenPalette(uint8_t id, uint16_t *dst)
{
    return ReadUi(id, 0, dst, 512);
}

uint8_t UiFlash_ReadScreenPixels(uint8_t id, uint32_t pos, uint8_t *dst, uint32_t n)
{
    return ReadUi(id, 512u + pos, dst, n);
}

uint8_t UiFlash_ReadMapRows(uint8_t id, uint8_t c, uint8_t r, uint8_t y, uint8_t *dst, uint16_t n)
{
    unsigned int size = TILE_SIZE * (r < GRID_ROWS ? TILE_SIZE : SKIRT_TILE_H);
    assert(c < GRID_COLS && r < SCREEN_ROWS && y * TILE_SIZE + n <= size);
    map_bytes += n;
    return ReadUi(id, 512u + r * GRID_COLS * TILE_SIZE * TILE_SIZE + c * size + y * TILE_SIZE, dst, n);
}
