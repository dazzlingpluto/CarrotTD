#include "includes.h"
#include "game_audio.h"
#include "game_sfx_data.h"
#include "game_bgm_flash.h"
#include "./audio/bsp_i2s_audio.h"
#include "./usart/bsp_usart1.h"

#define AUDIO_MAX_VOICES        4u
#define AUDIO_CMD_RING_SIZE     16u
#define AUDIO_DEFAULT_VOL_PCT   45u
#define BGM_DEFAULT_VOL_PCT     42u
#define BGM_RING_SIZE           2048u
#define BGM_RING_MASK           (BGM_RING_SIZE - 1u)
#define BGM_CHUNK_SIZE          512u
#define BGM_PREFILL_BYTES       1536u

typedef struct {
    const uint8_t *data;
    uint32_t       total_samples;
    uint32_t       sample_pos;
    int32_t        pred;
    int8_t         step_idx;
    uint8_t        active;
    uint8_t        priority;
    uint8_t        gain_q8;
    uint8_t        sfx_id;
    uint32_t       age;
} AudioVoice_t;

static const int8_t s_ima_index_table[16] = {
    -1, -1, -1, -1, 2, 4, 6, 8,
    -1, -1, -1, -1, 2, 4, 6, 8
};

static const int16_t s_ima_step_table[89] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17,
    19, 21, 23, 25, 28, 31, 34, 37, 41, 45,
    50, 55, 60, 66, 73, 80, 88, 97, 107, 118,
    130, 143, 157, 173, 190, 209, 230, 253, 279, 307,
    337, 371, 408, 449, 494, 544, 598, 658, 724, 796,
    876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066,
    2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358,
    5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899,
    15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767
};

static OS_TCB            s_bgm_tcb;
static CPU_STK           s_bgm_stk[APP_TASK_AUDIO_STK_SIZE];

static AudioVoice_t      s_voices[AUDIO_MAX_VOICES];
static volatile uint8_t  s_cmd_ring[AUDIO_CMD_RING_SIZE];
static volatile uint8_t  s_cmd_head = 0u;
static volatile uint8_t  s_cmd_tail = 0u;
static volatile uint16_t s_master_vol_q8 = 115u;
static volatile uint8_t  s_master_vol_pct = AUDIO_DEFAULT_VOL_PCT;
static volatile uint8_t  s_sfx_enabled = 1u;
static volatile uint8_t  s_bgm_enabled = 1u;
static volatile uint8_t  s_muted = 0u;
static volatile uint8_t  s_stop_all_req = 0u;
static uint32_t          s_audio_ms = 0u;
static uint32_t          s_audio_ms_rem = 0u;
static uint32_t          s_voice_seq = 0u;
static uint32_t          s_last_play_ms[AUDIO_SFX_COUNT];
static uint8_t           s_sfx_played[AUDIO_SFX_COUNT];

/* BGM streaming ring & decoder state */
static uint8_t                 s_bgm_ring[BGM_RING_SIZE];
static uint8_t                 s_bgm_chunk[BGM_CHUNK_SIZE];
static volatile uint16_t       s_bgm_head = 0u;
static volatile uint16_t       s_bgm_tail = 0u;
static volatile uint8_t        s_bgm_playing = 0u;
static volatile uint8_t        s_bgm_paused = 0u;
static volatile uint8_t        s_bgm_loop = 0u;
static volatile uint16_t       s_bgm_vol_q8 = 107u;
static uint8_t                 s_bgm_cur_byte = 0u;
static uint32_t                s_bgm_sample_pos = 0u;
static uint32_t                s_bgm_total_samples = 0u;
static int32_t                 s_bgm_pred = 0;
static int8_t                  s_bgm_step_idx = 0;
static uint16_t                s_bgm_gain_q8 = 105u;
static volatile uint8_t        s_bgm_req_track = (uint8_t)BGM_TRACK_NONE;
static uint8_t                 s_bgm_cur_track = (uint8_t)BGM_TRACK_NONE;
static uint8_t                 s_bgm_eof_reached = 0u;
static BgmTrackEntry_t         s_bgm_track_info;
static uint32_t                s_bgm_read_offset = 0u;
static GameAudioUploadReqCb_t  s_upload_cb = 0;

/* The decoder and mixer run inside the DMA interrupt, including in
 * debug builds. Keep this hot path optimized on the Cortex-M3. */
#pragma push
#pragma O2
static int16_t ImaAdpcmStep(uint8_t nibble, int32_t *pred_p, int8_t *step_idx_p)
{
    int32_t step;
    int32_t vpdiff;
    int32_t pred;
    int32_t idx;

    step = (int32_t)s_ima_step_table[(uint8_t)(*step_idx_p)];
    vpdiff = step >> 3;
    if ((nibble & 4u) != 0u) {
        vpdiff += step;
    }
    if ((nibble & 2u) != 0u) {
        vpdiff += step >> 1;
    }
    if ((nibble & 1u) != 0u) {
        vpdiff += step >> 2;
    }

    pred = *pred_p;
    if ((nibble & 8u) != 0u) {
        pred -= vpdiff;
    } else {
        pred += vpdiff;
    }

    if (pred > 32767) {
        pred = 32767;
    } else if (pred < -32768) {
        pred = -32768;
    }
    *pred_p = pred;

    idx = (int32_t)(*step_idx_p) + (int32_t)s_ima_index_table[nibble];
    if (idx < 0) {
        idx = 0;
    } else if (idx > 88) {
        idx = 88;
    }
    *step_idx_p = (int8_t)idx;

    return (int16_t)pred;
}

static int16_t ImaAdpcmDecodeSample(AudioVoice_t *v)
{
    uint8_t byte_val;
    uint8_t nibble;

    byte_val = v->data[v->sample_pos >> 1u];
    nibble = ((v->sample_pos & 1u) == 0u) ? (uint8_t)(byte_val & 0x0Fu)
                                          : (uint8_t)((byte_val >> 4u) & 0x0Fu);
    v->sample_pos++;
    return ImaAdpcmStep(nibble, &v->pred, &v->step_idx);
}

static int16_t BgmDecodeSample(void)
{
    uint16_t tail;
    uint8_t  nibble;

    if (s_bgm_sample_pos >= s_bgm_total_samples) {
        if (s_bgm_loop != 0u) {
            s_bgm_sample_pos = 0u;
            s_bgm_pred       = 0;
            s_bgm_step_idx   = 0;
        } else {
            s_bgm_playing = 0u;
            return 0;
        }
    }

    if ((s_bgm_sample_pos & 1u) == 0u) {
        tail = s_bgm_tail;
        if (tail == s_bgm_head) {
            /* Ring underrun: emit silence without advancing sample position */
            return 0;
        }
        s_bgm_cur_byte = s_bgm_ring[tail];
        s_bgm_tail = (uint16_t)((tail + 1u) & BGM_RING_MASK);
        nibble = (uint8_t)(s_bgm_cur_byte & 0x0Fu);
    } else {
        nibble = (uint8_t)((s_bgm_cur_byte >> 4u) & 0x0Fu);
    }

    s_bgm_sample_pos++;
    return ImaAdpcmStep(nibble, &s_bgm_pred, &s_bgm_step_idx);
}

static void StopAllVoicesInternal(void)
{
    uint8_t i;
    for (i = 0u; i < AUDIO_MAX_VOICES; i++) {
        s_voices[i].active = 0u;
    }
}

static void StartSfxVoice(uint8_t sfx_id)
{
    const GameSfxClip_t *clip;
    uint8_t i;
    int8_t  slot;
    uint8_t min_prio;
    uint32_t oldest_age;

    if (sfx_id >= (uint8_t)AUDIO_SFX_COUNT) {
        return;
    }

    clip = &g_game_sfx_clips[sfx_id];
    if ((clip->data == 0) || (clip->sample_count == 0u)) {
        return;
    }

    /* Per-SFX throttle to avoid rapid re-triggering spam */
    if ((s_sfx_played[sfx_id] != 0u) &&
        ((uint32_t)(s_audio_ms - s_last_play_ms[sfx_id]) < (uint32_t)clip->min_interval_ms)) {
        return;
    }

    /* Victory / defeat jingles clear lower-priority battle voices */
    if ((sfx_id == (uint8_t)AUDIO_SFX_WIN) || (sfx_id == (uint8_t)AUDIO_SFX_LOSE)) {
        for (i = 0u; i < AUDIO_MAX_VOICES; i++) {
            if ((s_voices[i].active != 0u) && (s_voices[i].priority < clip->priority)) {
                s_voices[i].active = 0u;
            }
        }
    }

    slot = -1;
    for (i = 0u; i < AUDIO_MAX_VOICES; i++) {
        if (s_voices[i].active == 0u) {
            slot = (int8_t)i;
            break;
        }
    }

    if (slot < 0) {
        min_prio = 255u;
        oldest_age = 0xFFFFFFFFu;
        for (i = 0u; i < AUDIO_MAX_VOICES; i++) {
            if ((s_voices[i].priority < min_prio) ||
                ((s_voices[i].priority == min_prio) && (s_voices[i].age < oldest_age))) {
                min_prio = s_voices[i].priority;
                oldest_age = s_voices[i].age;
                slot = (int8_t)i;
            }
        }
        if ((slot < 0) || (clip->priority < min_prio)) {
            return;
        }
    }

    s_voice_seq++;
    s_voices[slot].data          = clip->data;
    s_voices[slot].total_samples = clip->sample_count;
    s_voices[slot].sample_pos    = 0u;
    s_voices[slot].pred          = 0;
    s_voices[slot].step_idx      = 0;
    s_voices[slot].active        = 1u;
    s_voices[slot].priority      = clip->priority;
    s_voices[slot].gain_q8       = clip->gain_q8;
    s_voices[slot].sfx_id        = sfx_id;
    s_voices[slot].age           = s_voice_seq;

    s_last_play_ms[sfx_id] = s_audio_ms;
    s_sfx_played[sfx_id]   = 1u;
}

static void AudioDmaFillCallback(int16_t *stereo_buf, uint16_t frame_count)
{
    AudioVoice_t *active[AUDIO_MAX_VOICES];
    uint8_t  active_count = 0u;
    int32_t  bgm_gain;
    uint8_t  bgm_on;
    uint8_t  v_idx;
    uint8_t  tail;
    uint8_t  head;
    uint8_t  sfx_id;
    uint16_t i;
    uint16_t vol_q8;
    int32_t  mix;
    int32_t  sample;
    int32_t  bgm_s;
    int16_t  out_s;

    if (s_stop_all_req != 0u) {
        s_stop_all_req = 0u;
        StopAllVoicesInternal();
    }

    /* Drain lock-free command ring */
    tail = s_cmd_tail;
    head = s_cmd_head;
    while (tail != head) {
        sfx_id = s_cmd_ring[tail];
        tail = (uint8_t)((tail + 1u) & (AUDIO_CMD_RING_SIZE - 1u));
        StartSfxVoice(sfx_id);
    }
    s_cmd_tail = tail;

    bgm_on = (uint8_t)((s_muted == 0u) && (s_bgm_playing != 0u) && (s_bgm_paused == 0u) && (s_bgm_enabled != 0u));
    /* The ISR is the sole voice consumer. Select active channels once per
     * half-buffer instead of scanning four slots for every stereo sample. */
    if ((s_muted == 0u) && (s_sfx_enabled != 0u)) {
        for (v_idx = 0u; v_idx < AUDIO_MAX_VOICES; v_idx++) {
            if (s_voices[v_idx].active) { active[active_count++] = &s_voices[v_idx]; }
        }
    }

    if (!bgm_on && !active_count) {
        memset(stereo_buf, 0, frame_count * 2u * sizeof(*stereo_buf));
    } else {
        vol_q8 = s_master_vol_q8;
        bgm_gain = (int32_t)s_bgm_gain_q8 * (int32_t)s_bgm_vol_q8;
        for (i = 0u; i < frame_count; i++) {
            mix = 0;
            v_idx = 0u;
            while (v_idx < active_count) {
                AudioVoice_t *v = active[v_idx];
                if (v->sample_pos < v->total_samples) {
                    sample = (int32_t)ImaAdpcmDecodeSample(v);
                    mix += (sample * (int32_t)v->gain_q8) >> 8;
                }
                if (v->sample_pos >= v->total_samples) {
                    v->active = 0u;
                    active[v_idx] = active[--active_count];
                } else {
                    v_idx++;
                }
            }

            if (bgm_on != 0u) {
                bgm_s = (int32_t)BgmDecodeSample();
                bgm_s = (bgm_s * bgm_gain) >> 16;
                mix += bgm_s;
            }

            mix = (mix * (int32_t)vol_q8) >> 8;
            if (mix > 32767) {
                mix = 32767;
            } else if (mix < -32767) {
                mix = -32767;
            }
            out_s = (int16_t)mix;
            stereo_buf[(uint32_t)i * 2u]      = out_s;
            stereo_buf[(uint32_t)i * 2u + 1u] = out_s;
        }
    }

    /* Advance audio millisecond clock without overflow */
    s_audio_ms_rem += (uint32_t)frame_count * 1000u;
    s_audio_ms += s_audio_ms_rem / GAME_SFX_SAMPLE_RATE;
    s_audio_ms_rem %= GAME_SFX_SAMPLE_RATE;
}

#pragma pop

static uint16_t BgmRingFreeBytes(void)
{
    uint16_t head;
    uint16_t tail;

    head = s_bgm_head;
    tail = s_bgm_tail;
    return (uint16_t)((tail - head - 1u) & BGM_RING_MASK);
}

static void BgmPushChunkFromFlash(uint16_t req_len)
{
    uint16_t head;
    uint16_t i;
    uint32_t rem_track;
    uint32_t read_now;
    uint32_t filled;

    if ((req_len == 0u) || (s_bgm_eof_reached != 0u)) {
        return;
    }
    if (req_len > BGM_CHUNK_SIZE) {
        req_len = BGM_CHUNK_SIZE;
    }

    filled = 0u;
    while (filled < (uint32_t)req_len) {
        if (s_bgm_read_offset >= s_bgm_track_info.byte_len) {
            if ((s_bgm_track_info.flags & 1u) != 0u) {
                s_bgm_read_offset = 0u;
            } else {
                s_bgm_eof_reached = 1u;
                break;
            }
        }
        rem_track = s_bgm_track_info.byte_len - s_bgm_read_offset;
        read_now = (uint32_t)req_len - filled;
        if (read_now > rem_track) {
            read_now = rem_track;
        }
        BgmFlash_ReadTrackBytes(s_bgm_track_info.offset + s_bgm_read_offset,
                                &s_bgm_chunk[filled], read_now);
        s_bgm_read_offset += read_now;
        filled += read_now;
    }

    if (filled > 0u) {
        head = s_bgm_head;
        for (i = 0u; i < (uint16_t)filled; i++) {
            s_bgm_ring[head] = s_bgm_chunk[i];
            head = (uint16_t)((head + 1u) & BGM_RING_MASK);
        }
        s_bgm_head = head;
    }
}

static void Task_Bgm(void *p_arg)
{
    OS_ERR          err;
    uint8_t         req;
    uint16_t        prefill;
    BgmTrackEntry_t info;
    CPU_SR_ALLOC();

    (void)p_arg;

    (void)BgmFlash_InitAndVerify();
    USART1_EnableBgmRxTrigger();

    for (;;) {
        if (USART1_IsBgmUploadRequested() != 0u) {
            USART1_ClearBgmUploadRequest();
            CPU_CRITICAL_ENTER();
            s_bgm_playing = 0u;
            CPU_CRITICAL_EXIT();
            GameAudio_StopAll();
            if (s_upload_cb != 0) {
                s_upload_cb();
            }
        }

        req = s_bgm_req_track;
        if (req != s_bgm_cur_track) {
            CPU_CRITICAL_ENTER();
            s_bgm_playing = 0u;
            CPU_CRITICAL_EXIT();

            if ((req == (uint8_t)BGM_TRACK_NONE) ||
                (BgmFlash_IsReady() == 0u) ||
                (BgmFlash_GetTrack((uint8_t)(req - 1u), &info) == 0u)) {
                s_bgm_cur_track   = (uint8_t)BGM_TRACK_NONE;
                s_bgm_eof_reached = 1u;
            } else {
                s_bgm_track_info    = info;
                s_bgm_read_offset   = 0u;
                s_bgm_eof_reached   = 0u;
                s_bgm_head          = 0u;
                s_bgm_tail          = 0u;
                s_bgm_cur_byte      = 0u;
                s_bgm_sample_pos    = 0u;
                s_bgm_total_samples = info.sample_count;
                s_bgm_pred          = 0;
                s_bgm_step_idx      = 0;
                s_bgm_gain_q8       = info.gain_q8;
                s_bgm_loop          = (uint8_t)(info.flags & 1u);

                prefill = 0u;
                while ((prefill < BGM_PREFILL_BYTES) && (s_bgm_eof_reached == 0u)) {
                    BgmPushChunkFromFlash(BGM_CHUNK_SIZE);
                    prefill += BGM_CHUNK_SIZE;
                }

                s_bgm_cur_track = req;
                CPU_CRITICAL_ENTER();
                s_bgm_playing = 1u;
                CPU_CRITICAL_EXIT();
            }
        }

        if ((s_bgm_playing != 0u) && (s_bgm_paused == 0u) && (s_bgm_enabled != 0u) && (s_bgm_eof_reached == 0u)) {
            while ((BgmRingFreeBytes() >= BGM_CHUNK_SIZE) && (s_bgm_eof_reached == 0u)) {
                BgmPushChunkFromFlash(BGM_CHUNK_SIZE);
            }
        }

        OSTimeDlyHMSM(0u, 0u, 0u, 25u, OS_OPT_TIME_HMSM_STRICT, &err);
    }
}

void GameAudio_Init(void)
{
    uint8_t i;
    OS_ERR  err;

    for (i = 0u; i < AUDIO_MAX_VOICES; i++) {
        s_voices[i].data          = 0;
        s_voices[i].total_samples = 0u;
        s_voices[i].sample_pos    = 0u;
        s_voices[i].pred          = 0;
        s_voices[i].step_idx      = 0;
        s_voices[i].active        = 0u;
        s_voices[i].priority      = 0u;
        s_voices[i].gain_q8       = 0u;
        s_voices[i].sfx_id        = 0u;
        s_voices[i].age           = 0u;
    }

    for (i = 0u; i < (uint8_t)AUDIO_SFX_COUNT; i++) {
        s_last_play_ms[i] = 0u;
        s_sfx_played[i]   = 0u;
    }

    for (i = 0u; i < AUDIO_CMD_RING_SIZE; i++) {
        s_cmd_ring[i] = 0u;
    }

    s_cmd_head        = 0u;
    s_cmd_tail        = 0u;
    s_sfx_enabled     = 1u;
    s_bgm_enabled     = 1u;
    s_muted           = 0u;
    s_stop_all_req    = 0u;
    s_audio_ms        = 0u;
    s_audio_ms_rem    = 0u;
    s_voice_seq       = 0u;
    s_bgm_head        = 0u;
    s_bgm_tail        = 0u;
    s_bgm_playing     = 0u;
    s_bgm_paused      = 0u;
    s_bgm_req_track   = (uint8_t)BGM_TRACK_NONE;
    s_bgm_cur_track   = (uint8_t)BGM_TRACK_NONE;
    s_bgm_eof_reached = 1u;

    GameAudio_SetVolume(AUDIO_DEFAULT_VOL_PCT);
    GameAudio_SetBgmVolume(BGM_DEFAULT_VOL_PCT);
    BEEP(OFF);
    I2S_Audio_Init(GAME_SFX_SAMPLE_RATE, AudioDmaFillCallback);

    OSTaskCreate(&s_bgm_tcb,
                 (CPU_CHAR *)"Task_Bgm",
                 Task_Bgm,
                 (void *)0,
                 APP_TASK_AUDIO_PRIO,
                 &s_bgm_stk[0],
                 APP_TASK_AUDIO_STK_SIZE / 10u,
                 APP_TASK_AUDIO_STK_SIZE,
                 0u,
                 0u,
                 (void *)0,
                 OS_OPT_TASK_STK_CHK | OS_OPT_TASK_STK_CLR,
                 &err);

    /* Audible boot check on MAX98357A speaker */
    GameAudio_Play(AUDIO_SFX_BUILD);
}

void GameAudio_Play(AudioSfxId_t sfx)
{
    uint8_t next_head;
    CPU_SR_ALLOC();

    if ((sfx >= AUDIO_SFX_COUNT) || (s_sfx_enabled == 0u) || (s_muted != 0u)) {
        return;
    }

    CPU_CRITICAL_ENTER();
    next_head = (uint8_t)((s_cmd_head + 1u) & (AUDIO_CMD_RING_SIZE - 1u));
    if (next_head != s_cmd_tail) {
        s_cmd_ring[s_cmd_head] = (uint8_t)sfx;
        s_cmd_head = next_head;
    }
    CPU_CRITICAL_EXIT();
}

void GameAudio_SetVolume(uint8_t pct)
{
    if (pct > 100u) {
        pct = 100u;
    }
    s_master_vol_pct = pct;
    s_master_vol_q8 = (uint16_t)(((uint32_t)pct * 255u + 50u) / 100u);
}

uint8_t GameAudio_GetVolume(void)
{
    return s_master_vol_pct;
}

void GameAudio_SetSfxEnabled(uint8_t en)
{
    CPU_SR_ALLOC();

    s_sfx_enabled = (en != 0u) ? 1u : 0u;
    if (s_sfx_enabled == 0u) {
        CPU_CRITICAL_ENTER();
        s_cmd_head = 0u;
        s_cmd_tail = 0u;
        s_stop_all_req = 1u;
        CPU_CRITICAL_EXIT();
    }
}

uint8_t GameAudio_GetSfxEnabled(void)
{
    return s_sfx_enabled;
}

void GameAudio_SetBgmEnabled(uint8_t en)
{
    s_bgm_enabled = (en != 0u) ? 1u : 0u;
}

uint8_t GameAudio_GetBgmEnabled(void)
{
    return s_bgm_enabled;
}

void GameAudio_SetMuted(uint8_t muted)
{
    CPU_SR_ALLOC();

    s_muted = (muted != 0u) ? 1u : 0u;
    if (s_muted != 0u) {
        CPU_CRITICAL_ENTER();
        s_cmd_head = 0u;
        s_cmd_tail = 0u;
        s_stop_all_req = 1u;
        CPU_CRITICAL_EXIT();
    }
}

uint8_t GameAudio_IsMuted(void)
{
    return s_muted;
}

void GameAudio_ToggleMute(void)
{
    GameAudio_SetMuted((s_muted == 0u) ? 1u : 0u);
}

void GameAudio_SetBgmVolume(uint8_t pct)
{
    if (pct > 100u) {
        pct = 100u;
    }
    s_bgm_vol_q8 = (uint16_t)(((uint32_t)pct * 255u + 50u) / 100u);
}

void GameAudio_SetUploadCallback(GameAudioUploadReqCb_t cb)
{
    s_upload_cb = cb;
}

void GameAudio_SetBgm(BgmTrackId_t track)
{
    if ((uint8_t)track <= (uint8_t)BGM_TRACK_WIN) {
        s_bgm_req_track = (uint8_t)track;
    }
}

void GameAudio_SetBgmPaused(uint8_t paused)
{
    s_bgm_paused = (paused != 0u) ? 1u : 0u;
}

void GameAudio_StopAll(void)
{
    CPU_SR_ALLOC();

    CPU_CRITICAL_ENTER();
    s_cmd_head = 0u;
    s_cmd_tail = 0u;
    s_stop_all_req = 1u;
    CPU_CRITICAL_EXIT();
}

const char *GameAudio_GetName(AudioSfxId_t sfx)
{
    switch (sfx) {
    case AUDIO_SFX_BUILD:        return "BUILD";
    case AUDIO_SFX_UPGRADE:      return "UPGRADE";
    case AUDIO_SFX_SELL:         return "SELL";
    case AUDIO_SFX_SELECT:       return "SELECT";
    case AUDIO_SFX_FAULT:        return "FAULT";
    case AUDIO_SFX_SHOOT_BOTTLE: return "SHOOT_BOTTLE";
    case AUDIO_SFX_SHOOT_ICE:    return "SHOOT_ICE";
    case AUDIO_SFX_SHOOT_CANNON: return "SHOOT_CANNON";
    case AUDIO_SFX_KILL:         return "KILL";
    case AUDIO_SFX_KILL_BOSS:    return "KILL_BOSS";
    case AUDIO_SFX_OBJ_CLEAR:    return "OBJ_CLEAR";
    case AUDIO_SFX_HURT:         return "HURT";
    case AUDIO_SFX_COUNTDOWN:    return "COUNTDOWN";
    case AUDIO_SFX_GO:           return "GO";
    case AUDIO_SFX_FINAL_WAVE:   return "FINAL_WAVE";
    case AUDIO_SFX_WIN:          return "WIN";
    case AUDIO_SFX_LOSE:         return "LOSE";
    default:                     return "NONE";
    }
}
