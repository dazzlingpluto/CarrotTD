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

uint8_t BgmFlash_InitAndVerify(void);
uint8_t BgmFlash_IsReady(void);
uint8_t BgmFlash_GetTrack(uint8_t track_idx, BgmTrackEntry_t *out);
void    BgmFlash_ReadTrackBytes(uint32_t rel_offset, uint8_t *dst, uint32_t len);
void    BgmFlash_RunSerialUploader(void);

#endif /* __GAME_BGM_FLASH_H__ */
