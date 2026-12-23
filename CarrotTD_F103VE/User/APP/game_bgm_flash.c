#include "includes.h"
#include "game_bgm_flash.h"
#include "game_sfx_data.h"
#include "./flash/bsp_spi_flash.h"
#include "./usart/bsp_usart1.h"

#define BGM_RX_BUF_SIZE         4096u
#define BGM_VFY_BUF_SIZE        256u
#define BGM_UART_CMD_TIMEOUT    4000000u
#define BGM_UART_DATA_TIMEOUT   2000000u

static BgmPackHeader_t s_bgm_hdr;
static uint8_t         s_bgm_ready = 0u;
static uint8_t         s_rx_buf[BGM_RX_BUF_SIZE];
static uint8_t         s_vfy_buf[BGM_VFY_BUF_SIZE];

static uint32_t Crc32Update(uint32_t crc, const uint8_t *data, uint32_t len)
{
    uint32_t i;
    uint8_t  bit;

    for (i = 0u; i < len; i++) {
        crc ^= (uint32_t)data[i];
        for (bit = 0u; bit < 8u; bit++) {
            if ((crc & 1u) != 0u) {
                crc = (crc >> 1u) ^ 0xEDB88320u;
            } else {
                crc >>= 1u;
            }
        }
    }
    return crc;
}

static uint32_t ReadU32Le(const uint8_t *p)
{
    return ((uint32_t)p[0]) |
           ((uint32_t)p[1] << 8u) |
           ((uint32_t)p[2] << 16u) |
           ((uint32_t)p[3] << 24u);
}

static uint16_t ReadU16Le(const uint8_t *p)
{
    return (uint16_t)(((uint16_t)p[0]) | ((uint16_t)p[1] << 8u));
}

static uint8_t RecvExact(uint8_t *dst, uint32_t len, uint32_t timeout_loops)
{
    uint32_t i;
    for (i = 0u; i < len; i++) {
        if (USART1_RecvByteTimeout(&dst[i], timeout_loops) == 0u) {
            return 0u;
        }
    }
    return 1u;
}

static void DrawProgressBar(uint16_t pct)
{
    uint16_t fill_w;

    if (pct > 100u) {
        pct = 100u;
    }
    fill_w = (uint16_t)(((uint32_t)pct * 260u) / 100u);
    ILI9341_FillRectColor(30u, 150u, 260u, 18u, 0x2104u);
    if (fill_w > 0u) {
        ILI9341_FillRectColor(30u, 150u, fill_w, 18u, GREEN);
    }
}

static void BusyDelay(uint32_t loops)
{
    volatile uint32_t cnt;
    cnt = loops;
    while (cnt > 0u) {
        cnt--;
    }
}

uint8_t BgmFlash_InitAndVerify(void)
{
    uint32_t jedec_id;
    uint32_t crc;
    uint32_t rem;
    uint32_t addr;
    uint32_t chunk;
    uint8_t  i;

    s_bgm_ready = 0u;
    jedec_id = SPI_Flash_ReadJedecId();
    if ((jedec_id == 0x000000u) || (jedec_id == 0xFFFFFFu)) {
        printf("[BGM] No valid BGM pack in W25Q64 (ID=0x%06X SR1=0x%02X); run Tools/upload_bgm.py\n",
               (unsigned int)jedec_id, (unsigned int)SPI_Flash_ReadStatus1());
        return 0u;
    }

    SPI_Flash_ReadBuffer(W25Q64_BGM_BASE, (uint8_t *)&s_bgm_hdr, (uint32_t)sizeof(s_bgm_hdr));
    if ((s_bgm_hdr.magic != BGM_PACK_MAGIC) ||
        (s_bgm_hdr.version != BGM_PACK_VERSION) ||
        (s_bgm_hdr.sample_rate != GAME_SFX_SAMPLE_RATE) ||
        (s_bgm_hdr.track_count == 0u) ||
        (s_bgm_hdr.track_count > BGM_MAX_TRACKS) ||
        (s_bgm_hdr.total_size <= BGM_PACK_HEADER_SIZE) ||
        (s_bgm_hdr.total_size > W25Q64_BGM_MAX_SIZE)) {
        printf("[BGM] No valid BGM pack in W25Q64 (ID=0x%06X SR1=0x%02X); run Tools/upload_bgm.py\n",
               (unsigned int)jedec_id, (unsigned int)SPI_Flash_ReadStatus1());
        return 0u;
    }

    for (i = 0u; i < (uint8_t)s_bgm_hdr.track_count; i++) {
        uint32_t off = s_bgm_hdr.tracks[i].offset;
        uint32_t blen = s_bgm_hdr.tracks[i].byte_len;
        if ((off < BGM_PACK_HEADER_SIZE) ||
            (blen == 0u) ||
            (off >= s_bgm_hdr.total_size) ||
            (blen > (s_bgm_hdr.total_size - off))) {
            printf("[BGM] Corrupt track table (ID=0x%06X); run Tools/upload_bgm.py\n",
                   (unsigned int)jedec_id);
            return 0u;
        }
    }

    crc = 0xFFFFFFFFu;
    addr = W25Q64_BGM_BASE + BGM_PACK_HEADER_SIZE;
    rem = s_bgm_hdr.total_size - BGM_PACK_HEADER_SIZE;
    while (rem > 0u) {
        chunk = (rem > 512u) ? 512u : rem;
        SPI_Flash_ReadBuffer(addr, s_rx_buf, chunk);
        crc = Crc32Update(crc, s_rx_buf, chunk);
        addr += chunk;
        rem  -= chunk;
    }
    crc ^= 0xFFFFFFFFu;

    if (crc != s_bgm_hdr.payload_crc32) {
        printf("[BGM] CRC mismatch in W25Q64 (got=0x%08X exp=0x%08X); run Tools/upload_bgm.py\n",
               (unsigned int)crc, (unsigned int)s_bgm_hdr.payload_crc32);
        return 0u;
    }

    s_bgm_ready = 1u;
    printf("[BGM] Ready: %u tracks (%u KB)\n",
           (unsigned int)s_bgm_hdr.track_count,
           (unsigned int)((s_bgm_hdr.total_size + 1023u) / 1024u));
    return 1u;
}

uint8_t BgmFlash_IsReady(void)
{
    return s_bgm_ready;
}

uint8_t BgmFlash_GetTrack(uint8_t track_idx, BgmTrackEntry_t *out)
{
    if ((s_bgm_ready == 0u) || (out == 0) || (track_idx >= (uint8_t)s_bgm_hdr.track_count)) {
        return 0u;
    }
    *out = s_bgm_hdr.tracks[track_idx];
    return 1u;
}

void BgmFlash_ReadTrackBytes(uint32_t rel_offset, uint8_t *dst, uint32_t len)
{
    if ((dst == 0) || (len == 0u)) {
        return;
    }
    SPI_Flash_ReadBuffer(W25Q64_BGM_BASE + rel_offset, dst, len);
}

void BgmFlash_RunSerialUploader(void)
{
    uint8_t  cmd;
    uint8_t  sync_b;
    uint8_t  sync_state;
    uint8_t  hdr_buf[10];
    uint32_t rel_addr;
    uint32_t erase_len;
    uint32_t total_erased;
    uint32_t abs_addr;
    uint32_t rem;
    uint32_t expected_crc;
    uint32_t calc_crc;
    uint32_t offset;
    uint32_t chunk;
    uint32_t i;
    uint16_t write_len;
    uint16_t pct;
    uint16_t last_pct;
    uint8_t  verify_ok;
    char     msg[40];

    /* Stop all IRQs that could preempt blocking UART byte polling */
    NVIC_DisableIRQ(DMA1_Channel5_IRQn);
    NVIC_DisableIRQ(USART2_IRQn);
    NVIC_DisableIRQ(USART3_IRQn);
    SysTick->CTRL &= ~SysTick_CTRL_TICKINT_Msk;

    USART1_DisableRxIT();
    USART1_FlushRx();

    ILI9341_FillRectColor(0u, 0u, LCD_W, LCD_H, 0x0010u);
    LCD_SetFont(&Font8x16);
    LCD_SetColors(YELLOW, 0x0010u);
    ILI9341_DispString_EN(84u, 60u, "BGM W25Q64 UPLOADER");
    LCD_SetColors(WHITE, 0x0010u);
    ILI9341_DispString_EN(88u, 102u, "Waiting PC data...");
    DrawProgressBar(0u);

    USART1_SendString("READY\n");
    total_erased = 1u;
    last_pct = 0xFFFFu;
    sync_state = 0u;

    for (;;) {
        /* Require 0xAA 0x55 sync prefix before every command byte */
        if (USART1_RecvByteTimeout(&sync_b, BGM_UART_CMD_TIMEOUT) == 0u) {
            continue;
        }
        if (sync_state == 0u) {
            if (sync_b == 0xAAu) {
                sync_state = 1u;
            }
            continue;
        } else if (sync_state == 1u) {
            if (sync_b == 0x55u) {
                sync_state = 2u;
            } else if (sync_b != 0xAAu) {
                sync_state = 0u;
            }
            continue;
        }

        sync_state = 0u;
        cmd = sync_b;

        if (cmd == (uint8_t)'E') {
            if (RecvExact(hdr_buf, 8u, BGM_UART_DATA_TIMEOUT) == 0u) {
                USART1_DrainIdle(200000u);
                USART1_SendByte((uint8_t)'R');
                continue;
            }
            rel_addr  = ReadU32Le(&hdr_buf[0]);
            erase_len = ReadU32Le(&hdr_buf[4]);
            if ((rel_addr >= W25Q64_BGM_MAX_SIZE) ||
                (erase_len == 0u) ||
                (erase_len > (W25Q64_BGM_MAX_SIZE - rel_addr))) {
                USART1_DrainIdle(200000u);
                USART1_SendByte((uint8_t)'R');
                continue;
            }

            LCD_SetColors(WHITE, 0x0010u);
            ILI9341_DispString_EN(88u, 102u, "Erasing Flash...  ");
            DrawProgressBar(0u);

            SPI_Flash_ClearBlockProtect();

            abs_addr = W25Q64_BGM_BASE + rel_addr;
            rem = (erase_len + SPI_FLASH_SECTOR_SIZE - 1u) & ~(SPI_FLASH_SECTOR_SIZE - 1u);
            total_erased = erase_len;
            last_pct = 0xFFFFu;

            while (rem > 0u) {
                if (((abs_addr & (SPI_FLASH_BLOCK_SIZE - 1u)) == 0u) && (rem >= SPI_FLASH_BLOCK_SIZE)) {
                    SPI_Flash_EraseBlock64K(abs_addr);
                    abs_addr += SPI_FLASH_BLOCK_SIZE;
                    rem      -= SPI_FLASH_BLOCK_SIZE;
                } else {
                    SPI_Flash_EraseSector4K(abs_addr);
                    abs_addr += SPI_FLASH_SECTOR_SIZE;
                    rem = (rem > SPI_FLASH_SECTOR_SIZE) ? (rem - SPI_FLASH_SECTOR_SIZE) : 0u;
                }
            }

            ILI9341_DispString_EN(88u, 102u, "Uploading BGM...  ");
            USART1_SendByte((uint8_t)'K');
        } else if (cmd == (uint8_t)'W') {
            if (RecvExact(hdr_buf, 10u, BGM_UART_DATA_TIMEOUT) == 0u) {
                USART1_DrainIdle(200000u);
                USART1_SendByte((uint8_t)'1');
                continue;
            }
            rel_addr     = ReadU32Le(&hdr_buf[0]);
            write_len    = ReadU16Le(&hdr_buf[4]);
            expected_crc = ReadU32Le(&hdr_buf[6]);

            if ((write_len == 0u) ||
                (write_len > BGM_RX_BUF_SIZE) ||
                (rel_addr >= W25Q64_BGM_MAX_SIZE) ||
                ((uint32_t)write_len > (W25Q64_BGM_MAX_SIZE - rel_addr))) {
                USART1_DrainIdle(200000u);
                USART1_SendByte((uint8_t)'2');
                continue;
            }

            if (RecvExact(s_rx_buf, (uint32_t)write_len, BGM_UART_DATA_TIMEOUT) == 0u) {
                USART1_DrainIdle(200000u);
                USART1_SendByte((uint8_t)'3');
                continue;
            }

            calc_crc = Crc32Update(0xFFFFFFFFu, s_rx_buf, (uint32_t)write_len) ^ 0xFFFFFFFFu;
            if (calc_crc != expected_crc) {
                USART1_DrainIdle(200000u);
                USART1_SendByte((uint8_t)'4');
                continue;
            }

            SPI_Flash_WriteBuffer(W25Q64_BGM_BASE + rel_addr, s_rx_buf, (uint32_t)write_len);

            verify_ok = 1u;
            offset = 0u;
            while (offset < (uint32_t)write_len) {
                chunk = (uint32_t)write_len - offset;
                if (chunk > BGM_VFY_BUF_SIZE) {
                    chunk = BGM_VFY_BUF_SIZE;
                }
                SPI_Flash_ReadBuffer(W25Q64_BGM_BASE + rel_addr + offset, s_vfy_buf, chunk);
                for (i = 0u; i < chunk; i++) {
                    if (s_vfy_buf[i] != s_rx_buf[offset + i]) {
                        verify_ok = 0u;
                        break;
                    }
                }
                if (verify_ok == 0u) {
                    break;
                }
                offset += chunk;
            }

            if (verify_ok == 0u) {
                USART1_DrainIdle(200000u);
                USART1_SendByte((uint8_t)'5');
                continue;
            }

            pct = (uint16_t)((((rel_addr + (uint32_t)write_len) * 100u) / total_erased));
            if (pct > 100u) {
                pct = 100u;
            }
            if (pct != last_pct) {
                last_pct = pct;
                DrawProgressBar(pct);
                sprintf(msg, "Progress: %3u%%    ", (unsigned int)pct);
                LCD_SetColors(WHITE, 0x0010u);
                ILI9341_DispString_EN(96u, 180u, msg);
            }

            USART1_SendByte((uint8_t)'K');
        } else if (cmd == (uint8_t)'V') {
            if (BgmFlash_InitAndVerify() != 0u) {
                LCD_SetColors(GREEN, 0x0010u);
                ILI9341_DispString_EN(76u, 102u, "BGM OK! Rebooting...");
                DrawProgressBar(100u);
                USART1_SendString("OK\n");
                BusyDelay(1500000u);
                NVIC_SystemReset();
            } else {
                LCD_SetColors(RED, 0x0010u);
                ILI9341_DispString_EN(108u, 102u, "CRC ERROR!        ");
                USART1_SendString("ERR\n");
            }
        } else if (cmd == (uint8_t)'Q') {
            USART1_SendString("BYE\n");
            BusyDelay(500000u);
            NVIC_SystemReset();
        }
    }
}
