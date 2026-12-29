#ifndef __GAME_BGM_FLASH_H__
#define __GAME_BGM_FLASH_H__

#include <stdint.h>

/* Upper 4 MB partition of onboard 8 MB W25Q64 (preserves lower 4 MB factory assets) */
#define W25Q64_BGM_BASE         0x00400000u
#define W25Q64_BGM_MAX_SIZE     0x003F0000u
#define BGM_PACK_MAGIC          0x42474D31u /* "BGM1" */
#define BGM_PACK_VERSION        1u
#define BGM_PACK_HEADER_SIZE    256u
#define BGM_MAX_TRACKS          8u

/* UI pack lives above BGM inside upper W25Q64 partition (BGM ~838 KB < 1.5 MB) */
#define W25Q64_UI_REL_OFFSET    0x00180000u
#define W25Q64_UI_BASE          (W25Q64_BGM_BASE + W25Q64_UI_REL_OFFSET)
#define W25Q64_UI_MAX_SIZE      0x00270000u
#define UI_PACK_MAGIC           0x31304955u /* "UI01" */
#define UI_PACK_VERSION         2u
#define UI_PACK_HEADER_SIZE     512u
#define UI_MAX_SCREENS          40u

typedef enum {
    UI_SCR_MAIN_MENU = 0,
    UI_SCR_SETTINGS_OPT_11,
    UI_SCR_SETTINGS_OPT_01,
    UI_SCR_SETTINGS_OPT_10,
    UI_SCR_SETTINGS_OPT_00,
    UI_SCR_SETTINGS_STATS,
    UI_SCR_SETTINGS_CREDITS,
    UI_SCR_ABOUT_HELP_1,
    UI_SCR_ABOUT_HELP_2,
    UI_SCR_ABOUT_HELP_3,
    UI_SCR_ABOUT_DEVICE_1,
    UI_SCR_ABOUT_MONSTERS,
    UI_SCR_ABOUT_TOWER_1,
    UI_SCR_ABOUT_DEVICE_2,
    UI_SCR_RESERVED_14,
    UI_SCR_SELECT_GITHUB,
    UI_SCR_SELECT_SKY,
    UI_SCR_SELECT_JUNGLE,
    UI_SCR_SELECT_DESERT,
    UI_SCR_SELECT_DEEPSEA,
    UI_SCR_RESERVED_20,
    UI_SCR_RESERVED_21,
    UI_SCR_RESERVED_22,
    UI_SCR_RESERVED_23,
    UI_SCR_MAP_SKY_1,
    UI_SCR_MAP_SKY_2,
    UI_SCR_MAP_JUNGLE_1,
    UI_SCR_MAP_JUNGLE_2,
    UI_SCR_MAP_DESERT_1,
    UI_SCR_MAP_DESERT_2,
    UI_SCR_MAP_DEEPSEA_1,
    UI_SCR_MAP_DEEPSEA_2,
    UI_SCR_COUNT
} UiScreenId_t;

typedef struct {
    uint32_t offset;       /* Relative to W25Q64_BGM_BASE */
    uint32_t byte_len;     /* Compressed IMA-ADPCM byte count */
    uint32_t sample_count; /* Decoded PCM sample count */
    uint16_t gain_q8;      /* Per-track playback gain (256 = 1.0x) */
    uint16_t flags;        /* Bit 0 = loop */
} BgmTrackEntry_t;

typedef struct {
    uint32_t        magic;
    uint32_t        version;
    uint32_t        sample_rate;
    uint32_t        track_count;
    uint32_t        total_size;
    uint32_t        payload_crc32;
    BgmTrackEntry_t tracks[BGM_MAX_TRACKS];
} BgmPackHeader_t;

typedef struct {
    uint32_t offset;       /* Relative to W25Q64_UI_BASE */
    uint16_t w;
    uint16_t h;
} UiScreenEntry_t;

typedef struct {
    uint32_t        magic;
    uint32_t        version;
    uint32_t        screen_count;
    uint32_t        total_size;
    uint32_t        payload_crc32;
    UiScreenEntry_t screens[UI_MAX_SCREENS];
} UiPackHeader_t;

void    BgmFlash_InitLock(void);
uint8_t BgmFlash_InitAndVerify(void);
uint8_t BgmFlash_VerifyFullCrc(void);
uint8_t BgmFlash_IsReady(void);
uint8_t BgmFlash_GetTrack(uint8_t track_idx, BgmTrackEntry_t *out);
void    BgmFlash_ReadTrackBytes(uint32_t rel_offset, uint8_t *dst, uint32_t len);
void    BgmFlash_RunSerialUploader(void);

uint8_t UiFlash_InitAndVerify(void);
uint8_t UiFlash_VerifyFullCrc(void);
uint8_t UiFlash_IsReady(void);
uint8_t UiFlash_ReadScreenPalette(uint8_t scr_id, uint16_t *pal256);
uint8_t UiFlash_ReadScreenPixels(uint8_t scr_id, uint32_t px_offset, uint8_t *dst, uint32_t len);
uint8_t UiFlash_ReadMapRows(uint8_t scr_id, uint8_t col, uint8_t row, uint8_t first_y, uint8_t *dst, uint16_t len);

#endif /* __GAME_BGM_FLASH_H__ */
