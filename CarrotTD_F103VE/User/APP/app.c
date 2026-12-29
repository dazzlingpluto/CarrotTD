#include "includes.h"
#include "game_audio.h"
#include "game_bgm_flash.h"
#include "game_core.h"
#include "game_render.h"
#include "wifi_battle.h"
#include "bt_battle.h"

/*
 * M2/M4 Input / Timer / WiFi Event Types
 */
typedef enum {
    EVT_TOUCH_DOWN = 1,
    EVT_TOUCH_UP,
    EVT_KEY1,
    EVT_KEY2_SHORT,
    EVT_KEY2_LONG,
    EVT_WAVE_TICK,
    EVT_WIFI_READY,
    EVT_WIFI_SPAWN,
    EVT_WIFI_MODE,
    EVT_SPEED,
    EVT_GAMEPAD
} InputEventType_t;

typedef struct {
    uint8_t  type;
    uint8_t  in_use;
    int16_t  x;
    int16_t  y;
} InputEvent_t;

#define INPUT_Q_CAP   24u

/*
 * Kernel Objects & Task Control Blocks
 */
static OS_TCB      s_start_tcb;
static OS_TCB      s_input_tcb;
static OS_TCB      s_logic_tcb;
static OS_TCB      s_render_tcb;
static OS_TCB      s_monitor_tcb;

static CPU_STK     s_start_stk[APP_TASK_START_STK_SIZE];
static CPU_STK     s_input_stk[APP_TASK_INPUT_STK_SIZE];
static CPU_STK     s_logic_stk[APP_TASK_GAMELOGIC_STK_SIZE];
static CPU_STK     s_render_stk[APP_TASK_RENDER_STK_SIZE];
static CPU_STK     s_monitor_stk[APP_TASK_MONITOR_STK_SIZE];

static OS_MUTEX    s_game_mutex;
static OS_MUTEX    s_lcd_mutex;
static OS_Q        s_input_q;
static OS_SEM      s_render_sem;
static OS_FLAG_GRP s_game_flags;
static OS_TMR      s_wave_tmr;

static InputEvent_t s_input_ring[INPUT_Q_CAP];
static uint8_t      s_input_ring_idx = 0u;

static volatile uint8_t  s_calib_req = 0u;
static volatile uint8_t  s_calibrating = 0u;
static volatile uint8_t  s_render_pending = 0u;
static volatile uint16_t s_frame_count = 0u;
static volatile OS_TICK s_max_draw_ticks = 0u;

/*
 * Prototypes
 */
static void AppTaskStart(void *p_arg);
static void Task_Input(void *p_arg);
static void Task_GameLogic(void *p_arg);
static void Task_Render(void *p_arg);
static void Task_Monitor(void *p_arg);
static void WaveTmrCallback(void *p_tmr, void *p_arg);

static void GameLock(void)
{
    OS_ERR err;
    CPU_TS ts;
    OSMutexPend(&s_game_mutex, 0u, OS_OPT_PEND_BLOCKING, &ts, &err);
}

static void GameUnlock(void)
{
    OS_ERR err;
    OSMutexPost(&s_game_mutex, OS_OPT_POST_NONE, &err);
}

static void LcdLock(void)
{
    OS_ERR err;
    CPU_TS ts;
    OSMutexPend(&s_lcd_mutex, 0u, OS_OPT_PEND_BLOCKING, &ts, &err);
}

static void LcdUnlock(void)
{
    OS_ERR err;
    OSMutexPost(&s_lcd_mutex, OS_OPT_POST_NONE, &err);
}

static void PostInputEvent(uint8_t type, int16_t x, int16_t y)
{
    OS_ERR err;
    InputEvent_t *p_evt = 0;
    uint8_t i;
    CPU_SR_ALLOC();

    /* The queue stores pointers. Never overwrite a queued or in-flight event
     * when producers preempt each other or a controller fills the queue. */
    CPU_CRITICAL_ENTER();
    for (i = 0u; i < INPUT_Q_CAP; i++) {
        uint8_t idx = s_input_ring_idx;
        s_input_ring_idx = (uint8_t)((idx + 1u) % INPUT_Q_CAP);
        if (!s_input_ring[idx].in_use) {
            p_evt = &s_input_ring[idx];
            p_evt->in_use = 1u;
            break;
        }
    }
    CPU_CRITICAL_EXIT();
    if (p_evt == 0) { return; }

    p_evt->type = type;
    p_evt->x = x;
    p_evt->y = y;

    OSQPost(&s_input_q,
            (void *)p_evt,
            sizeof(InputEvent_t),
            OS_OPT_POST_FIFO,
            &err);
    if (err != OS_ERR_NONE) { p_evt->in_use = 0u; }
}

static void AppWifiPostEvent(uint8_t evt_type, uint8_t param)
{
    if (evt_type == WIFI_EVT_READY) {
        PostInputEvent(EVT_WIFI_READY, (int16_t)param, 0);
    } else if (evt_type == WIFI_EVT_SPAWN) {
        PostInputEvent(EVT_WIFI_SPAWN, (int16_t)param, 0);
    } else if (evt_type == WIFI_EVT_MODE) {
        PostInputEvent(EVT_WIFI_MODE, (int16_t)param, 0);
    } else if (evt_type == WIFI_EVT_PAUSE) {
        PostInputEvent(EVT_KEY1, 0, 0);
    } else if (evt_type == WIFI_EVT_SPEED) {
        PostInputEvent(EVT_SPEED, 0, 0);
    } else if (evt_type == WIFI_EVT_GAMEPAD) {
        PostInputEvent(EVT_GAMEPAD, (int16_t)param, 0);
    }
}

static void AppWifiGetSnap(WifiGameSnap_t *out)
{
    if (out == 0) {
        return;
    }
    GameLock();
    out->mode = (uint8_t)g_game.mode;
    out->state = (uint8_t)g_game.state;
    out->hp = g_game.carrot_hp;
    out->wave = g_game.wave;
    out->time_left = g_game.vs_time_left;
    out->energy = g_game.vs_energy;
    out->speed_mult = g_game.speed_mult;
    out->volume = GameAudio_GetVolume();
    out->gold = g_game.gold;
    out->kills = g_game.kills;
    GameUnlock();
}

static void AppOnBgmUploadRequest(void)
{
    OS_ERR err;

    LcdLock();
    GameAudio_StopAll();
    OSSchedLock(&err);
    BgmFlash_RunSerialUploader();
}

static void SyncGameBgm(void)
{
    BgmTrackId_t track;
    uint8_t      paused;

    track  = BGM_TRACK_MAIN;
    paused = 0u;

    if (GAME_IS_MENU_STATE(g_game.state)) {
        track = BGM_TRACK_MAIN;
    } else if (g_game.state == GAME_STATE_RUNNING) {
        track = ((g_game.mode == GAME_MODE_VS) || (g_game.wave >= 7u))
                ? BGM_TRACK_BATTLE
                : BGM_TRACK_MAIN;
    } else if (g_game.state == GAME_STATE_PAUSED) {
        paused = 1u;
        GameAudio_SetBgmPaused(paused);
        return;
    } else if (g_game.state == GAME_STATE_WIN) {
        track = BGM_TRACK_WIN;
    } else if (g_game.state == GAME_STATE_LOSE) {
        track = BGM_TRACK_NONE;
    }

    GameAudio_SetBgm(track);
    GameAudio_SetBgmPaused(paused);
}

static void SyncGameFlags(GamePlayState_t st)
{
    OS_ERR   err;
    OS_FLAGS set_flag = APP_FLAG_GAME_RUN;
    OS_FLAGS clr_mask = APP_FLAG_GAME_RUN | APP_FLAG_GAME_PAUSE |
                        APP_FLAG_GAME_WIN | APP_FLAG_GAME_LOSE;

    if (st == GAME_STATE_PAUSED) {
        set_flag = APP_FLAG_GAME_PAUSE;
    } else if (st == GAME_STATE_WIN) {
        set_flag = APP_FLAG_GAME_WIN;
    } else if (st == GAME_STATE_LOSE) {
        set_flag = APP_FLAG_GAME_LOSE;
    }

    OSFlagPost(&s_game_flags, (OS_FLAGS)(clr_mask & (OS_FLAGS)(~set_flag)), OS_OPT_POST_FLAG_CLR, &err);
    OSFlagPost(&s_game_flags, set_flag, OS_OPT_POST_FLAG_SET, &err);
}

static void DrawCalibCrosshair(int16_t x, int16_t y, uint16_t color)
{
    int16_t x1 = x - 10;
    int16_t x2 = x + 10;
    int16_t y1 = y - 10;
    int16_t y2 = y + 10;

    if (x1 < 0) { x1 = 0; }
    if (y1 < 0) { y1 = 0; }
    if (x2 >= (int16_t)LCD_W) { x2 = (int16_t)LCD_W - 1; }
    if (y2 >= (int16_t)LCD_H) { y2 = (int16_t)LCD_H - 1; }

    LCD_SetTextColor(color);
    ILI9341_DrawLine((uint16_t)x1, (uint16_t)y, (uint16_t)x2, (uint16_t)y);
    ILI9341_DrawLine((uint16_t)x, (uint16_t)y1, (uint16_t)x, (uint16_t)y2);
    if ((x >= 4) && (y >= 4) && (x < ((int16_t)LCD_W - 4)) && (y < ((int16_t)LCD_H - 4))) {
        ILI9341_DrawCircle((uint16_t)x, (uint16_t)y, 4u, 0u);
    }
}

/* Only the calibration task drives the buzzers. Release both before
 * waiting for the user to lift the stylus, even on a held touch. */
static void CalibBeep(uint16_t ms)
{
    OS_ERR err;
    if (GameAudio_IsMuted()) { return; }
    BEEP_SetPair(1u);
    OSTimeDlyHMSM(0u, 0u, 0u, ms, OS_OPT_TIME_HMSM_STRICT, &err);
    BEEP_SetPair(0u);
}

static void RunInteractiveCalib(void)
{
    static const int16_t cal_x[4] = { 32, 288, 288, 32 };
    static const int16_t cal_y[4] = { 32, 32, 208, 208 };
    uint16_t ad_x[4];
    uint16_t ad_y[4];
    XPT2046_Calib_t new_cal;
    float max_err = 0.0f;
    OS_ERR err;
    uint8_t i;
    uint8_t ok;
    uint8_t saved;
    char buf[48];

    s_calibrating = 1u;
    GameAudio_SetBgmPaused(1u);
    OSFlagPost(&s_game_flags, APP_FLAG_CALIB, OS_OPT_POST_FLAG_SET, &err);

    for (i = 0u; i < 4u; i++) {
        uint8_t  settle_cnt = 0u;
        uint8_t  sample_cnt = 0u;
        uint32_t sum_x = 0u;
        uint32_t sum_y = 0u;
        uint16_t min_x = 0u, max_x = 0u;
        uint16_t min_y = 0u, max_y = 0u;
        uint16_t rx = 0u, ry = 0u;

        LcdLock();
        ILI9341_FillRectColor(0u, 0u, LCD_W, LCD_H, BLACK);
        LCD_SetFont(&Font8x16);
        LCD_SetColors(WHITE, BLACK);
        sprintf(buf, "Touch Calib %u/4", (unsigned int)(i + 1u));
        ILI9341_DispString_EN(100u, 104u, buf);
        ILI9341_DispString_EN(92u, 124u, "Hold yellow cross");
        DrawCalibCrosshair(cal_x[i], cal_y[i], YELLOW);
        LcdUnlock();

        while (XPT2046_IsPressed()) {
            OSTimeDlyHMSM(0u, 0u, 0u, 15u, OS_OPT_TIME_HMSM_STRICT, &err);
        }

        for (;;) {
            if (XPT2046_ReadRaw(&rx, &ry)) {
                if (settle_cnt < 2u) {
                    settle_cnt++;
                } else if (sample_cnt == 0u) {
                    min_x = rx; max_x = rx;
                    min_y = ry; max_y = ry;
                    sum_x = (uint32_t)rx;
                    sum_y = (uint32_t)ry;
                    sample_cnt = 1u;
                } else {
                    if (rx < min_x) { min_x = rx; }
                    if (rx > max_x) { max_x = rx; }
                    if (ry < min_y) { min_y = ry; }
                    if (ry > max_y) { max_y = ry; }
                    sum_x += (uint32_t)rx;
                    sum_y += (uint32_t)ry;
                    sample_cnt++;

                    if (((max_x - min_x) > 160u) || ((max_y - min_y) > 160u)) {
                        sample_cnt = 0u;
                        sum_x = 0u;
                        sum_y = 0u;
                    } else if (sample_cnt >= 8u) {
                        ad_x[i] = (uint16_t)((sum_x + 4u) / 8u);
                        ad_y[i] = (uint16_t)((sum_y + 4u) / 8u);
                        CalibBeep(45u);
                        break;
                    }
                }
            } else {
                settle_cnt = 0u;
                sample_cnt = 0u;
                sum_x = 0u;
                sum_y = 0u;
            }
            OSTimeDlyHMSM(0u, 0u, 0u, 15u, OS_OPT_TIME_HMSM_STRICT, &err);
        }

        while (XPT2046_IsPressed()) {
            OSTimeDlyHMSM(0u, 0u, 0u, 15u, OS_OPT_TIME_HMSM_STRICT, &err);
        }
        OSTimeDlyHMSM(0u, 0u, 0u, 150u, OS_OPT_TIME_HMSM_STRICT, &err);
    }

    ok = XPT2046_SolveCalib4Pt(cal_x, cal_y, ad_x, ad_y, &new_cal, &max_err);
    if (ok) {
        XPT2046_SetCalib(&new_cal);
        saved = XPT2046_SaveCalibToFlash(LCD_SCAN_MODE, lcdid, &new_cal);
        printf("[M2] Calib OK (err=%.1fpx, saved=%u): dX=(%.6f, %.6f, %.2f) dY=(%.6f, %.6f, %.2f)\n",
               max_err, (unsigned int)saved,
               new_cal.dX_X, new_cal.dX_Y, new_cal.dX,
               new_cal.dY_X, new_cal.dY_Y, new_cal.dY);

        LcdLock();
        ILI9341_FillRectColor(0u, 0u, LCD_W, LCD_H, BLACK);
        LCD_SetFont(&Font8x16);
        if (saved) {
            LCD_SetColors(GREEN, BLACK);
            ILI9341_DispString_EN(92u, 104u, "Calib OK & Saved!");
        } else {
            LCD_SetColors(YELLOW, BLACK);
            ILI9341_DispString_EN(84u, 104u, "Calib OK (RAM only)");
        }
        LCD_SetColors(WHITE, BLACK);
        sprintf(buf, "Max Err: %.1f px", max_err);
        ILI9341_DispString_EN(96u, 124u, buf);
        LcdUnlock();

        CalibBeep(70u);
        OSTimeDlyHMSM(0u, 0u, 0u, 80u, OS_OPT_TIME_HMSM_STRICT, &err);
        CalibBeep(100u);
        OSTimeDlyHMSM(0u, 0u, 0u, 900u, OS_OPT_TIME_HMSM_STRICT, &err);
    } else {
        printf("[M2] Calib failed (err=%.1fpx)\n", max_err);

        LcdLock();
        ILI9341_FillRectColor(0u, 0u, LCD_W, LCD_H, BLACK);
        LCD_SetFont(&Font8x16);
        LCD_SetColors(RED, BLACK);
        ILI9341_DispString_EN(84u, 104u, "Calib Failed! Retry");
        LCD_SetColors(WHITE, BLACK);
        ILI9341_DispString_EN(76u, 124u, "Long-press KEY2 again");
        LcdUnlock();

        CalibBeep(300u);
        OSTimeDlyHMSM(0u, 0u, 1u, 100u, OS_OPT_TIME_HMSM_STRICT, &err);
    }

    OSFlagPost(&s_game_flags, APP_FLAG_CALIB, OS_OPT_POST_FLAG_CLR, &err);
    s_calibrating = 0u;
    s_frame_count = 0u;

    GameLock();
    LcdLock();
    GameRender_DrawFullScreen();
    LcdUnlock();
    SyncGameBgm();
    GameUnlock();
}

int main(void)
{
    OS_ERR err;

    OSInit(&err);

    OSTaskCreate(&s_start_tcb,
                 (CPU_CHAR *)"Task_Start",
                 AppTaskStart,
                 (void *)0,
                 APP_TASK_START_PRIO,
                 &s_start_stk[0],
                 APP_TASK_START_STK_SIZE / 10u,
                 APP_TASK_START_STK_SIZE,
                 0u,
                 0u,
                 (void *)0,
                 OS_OPT_TASK_STK_CHK | OS_OPT_TASK_STK_CLR,
                 &err);

    OSStart(&err);
    return 0;
}

static void RunBootSplashFrames(uint8_t is_reset, uint8_t *p_frame,
                                uint8_t pct_from, uint8_t pct_to,
                                uint8_t steps, const char *txt)
{
    OS_ERR  err;
    uint8_t s;
    uint8_t pct;

    for (s = 1u; s <= steps; s++) {
        (*p_frame)++;
        pct = (uint8_t)(pct_from + (((uint16_t)(pct_to - pct_from) * (uint16_t)s) / (uint16_t)steps));
        GameRender_DrawBootSplash(is_reset, 0u, pct, *p_frame, txt);
        OSTimeDlyHMSM(0u, 0u, 0u, 45u, OS_OPT_TIME_HMSM_STRICT, &err);
    }
}

static void AppTaskStart(void *p_arg)
{
    CPU_INT32U cpu_clk_freq;
    CPU_INT32U cnts;
    OS_ERR     err;
    uint8_t    is_reset_boot;
    uint8_t    splash_frame;

    (void)p_arg;

    is_reset_boot = (RCC_GetFlagStatus(RCC_FLAG_PORRST) == RESET) ? 1u : 0u;
    RCC_ClearFlag();
    splash_frame = 0u;

    BSP_Init();
    CPU_Init();

    cpu_clk_freq = BSP_CPU_ClkFreq();
    cnts = cpu_clk_freq / (CPU_INT32U)OSCfg_TickRate_Hz;
    OS_CPU_SysTickInit(cnts);

    Mem_Init();
    BgmFlash_InitLock();

    /* Light up straight onto the Boot/Reset splash screen (zero snow) */
    GameRender_DrawBootSplash(is_reset_boot, 1u, 8u, splash_frame,
                              is_reset_boot ? "RESETTING..." : "SYSTEM INIT");
    ILI9341_BackLed_Control(ENABLE);

#if OS_CFG_STAT_TASK_EN > 0u
    OSStatTaskCPUUsageInit(&err);
#endif
    CPU_IntDisMeasMaxCurReset();

    OSMutexCreate(&s_game_mutex, (CPU_CHAR *)"Game Mutex", &err);
    OSMutexCreate(&s_lcd_mutex,  (CPU_CHAR *)"LCD Mutex",  &err);
    OSQCreate(&s_input_q,        (CPU_CHAR *)"Input Queue", INPUT_Q_CAP, &err);
    OSSemCreate(&s_render_sem,   (CPU_CHAR *)"Render Sem",  0u, &err);
    OSFlagCreate(&s_game_flags,  (CPU_CHAR *)"Game Flags",  APP_FLAG_GAME_RUN, &err);

    OSTmrCreate(&s_wave_tmr,
                (CPU_CHAR *)"Tmr_WaveSpawn",
                1u,
                1u,
                OS_OPT_TMR_PERIODIC,
                WaveTmrCallback,
                (void *)0,
                &err);

    GameCore_Init();
    RunBootSplashFrames(is_reset_boot, &splash_frame, 12u, 35u, 3u,
                        is_reset_boot ? "RELOAD SYSTEM" : "CORE READY");

    (void)UiFlash_InitAndVerify();
    RunBootSplashFrames(is_reset_boot, &splash_frame, 35u, 65u, 4u,
                        "LOAD UI & MAPS");

    GameAudio_SetUploadCallback(AppOnBgmUploadRequest);
    GameAudio_Init();
    WifiBattle_Start(AppWifiPostEvent, AppWifiGetSnap);
    BtBattle_Start(AppWifiPostEvent, AppWifiGetSnap);
    RunBootSplashFrames(is_reset_boot, &splash_frame, 65u, 95u, 4u,
                        "AUDIO / WIFI / BT");

    RunBootSplashFrames(is_reset_boot, &splash_frame, 95u, 100u, 3u,
                        "READY!");
    OSTimeDlyHMSM(0u, 0u, 0u, 120u, OS_OPT_TIME_HMSM_STRICT, &err);

    GameRender_DrawFullScreen();

    OSTaskCreate(&s_input_tcb,
                 (CPU_CHAR *)"Task_Input",
                 Task_Input,
                 (void *)0,
                 APP_TASK_INPUT_PRIO,
                 &s_input_stk[0],
                 APP_TASK_INPUT_STK_SIZE / 10u,
                 APP_TASK_INPUT_STK_SIZE,
                 0u,
                 0u,
                 (void *)0,
                 OS_OPT_TASK_STK_CHK | OS_OPT_TASK_STK_CLR,
                 &err);

    OSTaskCreate(&s_logic_tcb,
                 (CPU_CHAR *)"Task_GameLogic",
                 Task_GameLogic,
                 (void *)0,
                 APP_TASK_GAMELOGIC_PRIO,
                 &s_logic_stk[0],
                 APP_TASK_GAMELOGIC_STK_SIZE / 10u,
                 APP_TASK_GAMELOGIC_STK_SIZE,
                 0u,
                 0u,
                 (void *)0,
                 OS_OPT_TASK_STK_CHK | OS_OPT_TASK_STK_CLR,
                 &err);

    OSTaskCreate(&s_render_tcb,
                 (CPU_CHAR *)"Task_Render",
                 Task_Render,
                 (void *)0,
                 APP_TASK_RENDER_PRIO,
                 &s_render_stk[0],
                 APP_TASK_RENDER_STK_SIZE / 10u,
                 APP_TASK_RENDER_STK_SIZE,
                 0u,
                 0u,
                 (void *)0,
                 OS_OPT_TASK_STK_CHK | OS_OPT_TASK_STK_CLR,
                 &err);

    OSTaskCreate(&s_monitor_tcb,
                 (CPU_CHAR *)"Task_Monitor",
                 Task_Monitor,
                 (void *)0,
                 APP_TASK_MONITOR_PRIO,
                 &s_monitor_stk[0],
                 APP_TASK_MONITOR_STK_SIZE / 10u,
                 APP_TASK_MONITOR_STK_SIZE,
                 0u,
                 0u,
                 (void *)0,
                 OS_OPT_TASK_STK_CHK | OS_OPT_TASK_STK_CLR,
                 &err);

    (void)OSTmrStart(&s_wave_tmr, &err);

    printf("\n[M2] CarrotTD %s. LCD=0x%04X Scan=%u Calib=%s\n",
           is_reset_boot ? "Reset" : "Booted",
           (unsigned int)lcdid, (unsigned int)LCD_SCAN_MODE,
           XPT2046_HasFlashCalib() ? "FLASH" : "DEFAULT");

    OSTaskDel((OS_TCB *)0, &err);
}

static void WaveTmrCallback(void *p_tmr, void *p_arg)
{
    (void)p_tmr;
    (void)p_arg;
    if (!s_calibrating) {
        PostInputEvent(EVT_WAVE_TICK, 0, 0);
    }
}

static void Task_Input(void *p_arg)
{
    OS_ERR          err;
    XPT2046_Point_t pt;
    uint8_t         touch_down_cnt = 0u;
    uint8_t         touch_up_cnt = 0u;
    uint8_t         touch_latched = 0u;
    int16_t         last_x = 0;
    int16_t         last_y = 0;
    uint8_t         k1_cnt = 0u, k1_latched = 0u;
    uint16_t        k2_hold_cnt = 0u;
    uint8_t         k2_long_sent = 0u;

    (void)p_arg;

    for (;;) {
        if (!s_calibrating) {
            if (XPT2046_ReadPoint(&pt)) {
                last_x = pt.x;
                last_y = pt.y;
                touch_up_cnt = 0u;
                if (!touch_latched) {
                    touch_down_cnt++;
                    if (touch_down_cnt >= 2u) {
                        touch_latched = 1u;
                        PostInputEvent(EVT_TOUCH_DOWN, pt.x, pt.y);
                    }
                }
            } else {
                touch_down_cnt = 0u;
                if (touch_latched) {
                    touch_up_cnt++;
                    if (touch_up_cnt >= 2u) {
                        touch_latched = 0u;
                        PostInputEvent(EVT_TOUCH_UP, last_x, last_y);
                    }
                }
            }

            if (Key_ReadRaw(KEY_ID_1) == KEY_ON) {
                if (!k1_latched) {
                    k1_cnt++;
                    if (k1_cnt >= 2u) {
                        k1_latched = 1u;
                        PostInputEvent(EVT_KEY1, 0, 0);
                    }
                }
            } else {
                k1_cnt = 0u;
                k1_latched = 0u;
            }

            if (Key_ReadRaw(KEY_ID_2) == KEY_ON) {
                k2_hold_cnt++;
                if ((k2_hold_cnt >= 60u) && !k2_long_sent) {
                    k2_long_sent = 1u;
                    PostInputEvent(EVT_KEY2_LONG, 0, 0);
                }
            } else {
                if ((k2_hold_cnt >= 2u) && !k2_long_sent) {
                    PostInputEvent(EVT_KEY2_SHORT, 0, 0);
                }
                k2_hold_cnt = 0u;
                k2_long_sent = 0u;
            }
        } else {
            touch_down_cnt = 0u;
            touch_latched = 0u;
            k2_hold_cnt = 0u;
            k2_long_sent = 0u;
        }

        OSTimeDlyHMSM(0u, 0u, 0u, 20u, OS_OPT_TIME_HMSM_STRICT, &err);
    }
}

static void Task_GameLogic(void *p_arg)
{
    OS_ERR        err;
    OS_MSG_SIZE   msg_size;
    CPU_TS        ts;
    InputEvent_t *p_evt;
    GamePlayState_t prev_st;
    uint8_t need_post;

    (void)p_arg;

    GameLock();
    SyncGameBgm();
    GameUnlock();

    for (;;) {
        OSTimeDlyHMSM(0u, 0u, 0u, APP_GAME_TICK_MS, OS_OPT_TIME_HMSM_STRICT, &err);

        if (s_calibrating) {
            continue;
        }

        GameLock();
        prev_st = g_game.state;

        for (;;) {
            p_evt = (InputEvent_t *)OSQPend(&s_input_q,
                                            0u,
                                            OS_OPT_PEND_NON_BLOCKING,
                                            &msg_size,
                                            &ts,
                                            &err);
            if ((err != OS_ERR_NONE) || (p_evt == 0)) {
                break;
            }

            if (p_evt->type == EVT_TOUCH_DOWN) {
                GameCore_HandleTouch(p_evt->x, p_evt->y);
            } else if (p_evt->type == EVT_TOUCH_UP) {
                GameCore_HandleTouchUp(p_evt->x, p_evt->y);
            } else if (p_evt->type == EVT_KEY1) {
                GameCore_TogglePause();
            } else if (p_evt->type == EVT_SPEED) {
                GameCore_ToggleSpeed();
            } else if (p_evt->type == EVT_KEY2_SHORT) {
                GameCore_ToggleMute();
            } else if (p_evt->type == EVT_KEY2_LONG) {
                if (g_game.state == GAME_STATE_RUNNING) {
                    g_game.state = GAME_STATE_PAUSED;
                    g_game.hud_dirty = 1u;
                    g_game.any_dirty = 1u;
                }
                s_calib_req = 1u;
            } else if (p_evt->type == EVT_WAVE_TICK) {
                GameCore_OnWaveTimerTick();
            } else if (p_evt->type == EVT_WIFI_READY) {
                GameCore_SetWifiReady((uint8_t)p_evt->x);
                if (p_evt->x != 0) {
                    OSFlagPost(&s_game_flags, APP_FLAG_WIFI_READY, OS_OPT_POST_FLAG_SET, &err);
                } else {
                    OSFlagPost(&s_game_flags, APP_FLAG_WIFI_READY, OS_OPT_POST_FLAG_CLR, &err);
                }
            } else if (p_evt->type == EVT_WIFI_MODE) {
                GameCore_InitMode((p_evt->x != 0) ? GAME_MODE_VS : GAME_MODE_SOLO);
                GameAudio_Play(AUDIO_SFX_UPGRADE);
            } else if (p_evt->type == EVT_WIFI_SPAWN) {
                (void)GameCore_WifiSpawn((MonsterType_t)p_evt->x);
            } else if (p_evt->type == EVT_GAMEPAD) {
                GameCore_HandleGamepad((GamepadKey_t)p_evt->x);
            }
            p_evt->in_use = 0u;
        }

        GameCore_Step();
        if (g_game.state != prev_st) {
            SyncGameFlags(g_game.state);
        }
        SyncGameBgm();
        /* Only this task posts. The renderer consumes the pending flag under
         * the same mutex, keeping at most one request while it is drawing. */
        need_post = (uint8_t)(!s_render_pending && (s_calib_req || g_game.any_dirty ||
                              g_game.full_redraw || g_game.hud_dirty ||
                              g_game.banner_dirty || g_game.title_dirty));
        if (need_post) { s_render_pending = 1u; }
        GameUnlock();
        if (need_post) { OSSemPost(&s_render_sem, OS_OPT_POST_1, &err); }
    }
}

static void Task_Render(void *p_arg)
{
    OS_ERR  err;
    CPU_TS  ts;
    OS_TICK start, elapsed;

    (void)p_arg;

    for (;;) {
        OSSemPend(&s_render_sem, 0u, OS_OPT_PEND_BLOCKING, &ts, &err);
        if (err != OS_ERR_NONE) { continue; }

        GameLock();
        s_render_pending = 0u;
        if (s_calib_req) {
            s_calib_req = 0u;
            GameUnlock();
            RunInteractiveCalib();
            continue;
        }

        LcdLock();
        GameRender_CaptureFrame();
        GameUnlock();
        start = OSTimeGet(&err);
        GameRender_RenderFrame();
        elapsed = OSTimeGet(&err) - start;
        LcdUnlock();
        s_frame_count++;
        if (elapsed > s_max_draw_ticks) { s_max_draw_ticks = elapsed; }

        /* Reserve headroom on sustained heavy frames. A 31 ms render can
         * saturate the CPU even before the next 33 ms request is pending. */
#if OS_CFG_STAT_TASK_EN > 0u
        if ((elapsed >= 25u) && (OSStatTaskCPUUsage >= 8000u)) {
            OS_TICK rest = elapsed / 3u;
            OSTimeDly((rest > 12u) ? 12u : rest, OS_OPT_TIME_DLY, &err);
            continue;
        }
#endif
        if (s_render_pending && (elapsed >= APP_GAME_TICK_MS)) {
            OSTimeDly(6u, OS_OPT_TIME_DLY, &err);
        }
    }
}

static void Task_Monitor(void *p_arg)
{
    OS_ERR   err;
    uint16_t frames;
    OS_TICK max_draw;
    uint16_t fps;
    uint16_t cpu_pct;
    uint16_t gold;
    uint8_t  wave;
    uint8_t  hp;
    uint8_t  hurt;
    uint32_t last_tick;
    uint32_t now_tick;
    uint32_t dt_ms;
    CPU_SR_ALLOC();

    (void)p_arg;
    last_tick = (uint32_t)OSTimeGet(&err);

    for (;;) {
        OSTimeDlyHMSM(0u, 0u, 1u, 0u, OS_OPT_TIME_HMSM_STRICT, &err);
        macLED2_TOGGLE();

        now_tick = (uint32_t)OSTimeGet(&err);
        dt_ms = (uint32_t)(now_tick - last_tick);
        last_tick = now_tick;
        if (dt_ms < 100u) {
            dt_ms = 1000u;
        }

        CPU_CRITICAL_ENTER();
        max_draw = s_max_draw_ticks;
        s_max_draw_ticks = 0u;
        frames = s_frame_count;
        s_frame_count = 0u;
        CPU_CRITICAL_EXIT();

        fps = (uint16_t)(((uint32_t)frames * 1000u + (dt_ms / 2u)) / dt_ms);

#if OS_CFG_STAT_TASK_EN > 0u
        cpu_pct = (uint16_t)(OSStatTaskCPUUsage / 100u);
#else
        cpu_pct = 0u;
#endif

        GameLock();
        gold = g_game.gold;
        wave = g_game.wave;
        hp = g_game.carrot_hp;
        hurt = g_game.hurt_flash_ticks;
        GameUnlock();

        if (hurt > 0u) {
            macLED1_ON();
        } else {
            macLED1_OFF();
        }

        if (!s_calibrating) {
            LcdLock();
            GameRender_UpdatePerfHud(fps, cpu_pct);
            LcdUnlock();
        }

        printf("[M2] W=%u/%u HP=%u G=%u FPS=%u CPU=%u%% DrawMax=%lums\n",
               (unsigned int)wave, (unsigned int)GAME_TOTAL_WAVES,
               (unsigned int)hp, (unsigned int)gold,
               (unsigned int)fps, (unsigned int)cpu_pct, (unsigned long)max_draw);
    }
}
