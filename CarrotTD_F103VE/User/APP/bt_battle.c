#include "includes.h"
#include "bt_battle.h"
#include "game_audio.h"
#include "game_core.h"

#define BT_LINE_CAP     64u

static OS_TCB          s_bt_tcb;
static CPU_STK         s_bt_stk[APP_TASK_BT_STK_SIZE];
static WifiPostEventFn s_bt_post_fn = 0;
static WifiGetSnapFn   s_bt_snap_fn = 0;

static char     s_line[BT_LINE_CAP];
static uint8_t  s_line_len = 0u;
static char     s_bt_tx[128];

static void BtDelayMs(uint16_t ms)
{
    OS_ERR err;
    OSTimeDlyHMSM(0u, 0u, 0u, (CPU_INT32U)ms, OS_OPT_TIME_HMSM_STRICT, &err);
}

static char ToUpperCh(char c)
{
    if ((c >= 'a') && (c <= 'z')) {
        return (char)(c - ('a' - 'A'));
    }
    return c;
}

static void BtSendSnap(void)
{
    WifiGameSnap_t snap;

    memset(&snap, 0, sizeof(snap));
    if (s_bt_snap_fn != 0) {
        s_bt_snap_fn(&snap);
    }

    sprintf(s_bt_tx,
            "{\"m\":%u,\"st\":%u,\"hp\":%u,\"t\":%u,\"en\":%u,\"g\":%u,\"w\":%u,\"sp\":%u,\"k\":%u,\"v\":%u}\n",
            (unsigned int)snap.mode,
            (unsigned int)snap.state,
            (unsigned int)snap.hp,
            (unsigned int)snap.time_left,
            (unsigned int)snap.energy,
            (unsigned int)snap.gold,
            (unsigned int)snap.wave,
            (unsigned int)snap.speed_mult,
            (unsigned int)snap.kills,
            (unsigned int)snap.volume);

    BT_HC04_SendString(s_bt_tx);
}

static void HandleBtCommand(const char *raw)
{
    char c0;
    char c1;
    int  vol;
    uint8_t gp_key;
    uint8_t is_dir;

    while ((*raw == ' ') || (*raw == '\t')) {
        raw++;
    }
    if (*raw == '\0') {
        return;
    }

    c0 = ToUpperCh(raw[0]);
    c1 = ToUpperCh(raw[1]);

    if ((c0 == 'S') && (c1 >= '0') && (c1 <= '2')) {
        if (s_bt_post_fn != 0) {
            s_bt_post_fn(WIFI_EVT_SPAWN, (uint8_t)(c1 - '0'));
            BtDelayMs(40u);
        }
        BtSendSnap();
    } else if ((c0 == 'M') && ((c1 == '0') || (c1 == '1'))) {
        if (s_bt_post_fn != 0) {
            s_bt_post_fn(WIFI_EVT_MODE, (uint8_t)(c1 - '0'));
            BtDelayMs(40u);
        }
        BtSendSnap();
    } else if ((c0 == 'V') && (raw[1] >= '0') && (raw[1] <= '9')) {
        vol = atoi(raw + 1);
        if (vol < 0) {
            vol = 0;
        } else if (vol > 100) {
            vol = 100;
        }
        GameAudio_SetVolume((uint8_t)vol);
        return;
    } else if (c0 == 'G') {
        gp_key = 0u;
        is_dir = 0u;
        if (c1 == 'U')      { gp_key = (uint8_t)GP_KEY_UP;    is_dir = 1u; }
        else if (c1 == 'D') { gp_key = (uint8_t)GP_KEY_DOWN;  is_dir = 1u; }
        else if (c1 == 'L') { gp_key = (uint8_t)GP_KEY_LEFT;  is_dir = 1u; }
        else if (c1 == 'R') { gp_key = (uint8_t)GP_KEY_RIGHT; is_dir = 1u; }
        else if (c1 == 'A') { gp_key = (uint8_t)GP_KEY_A; }
        else if (c1 == 'B') { gp_key = (uint8_t)GP_KEY_B; }
        else if (c1 == 'X') { gp_key = (uint8_t)GP_KEY_X; }
        else if (c1 == 'Y') { gp_key = (uint8_t)GP_KEY_Y; }

        if ((gp_key != 0u) && (s_bt_post_fn != 0)) {
            s_bt_post_fn(WIFI_EVT_GAMEPAD, gp_key);
            if (is_dir != 0u) {
                return;
            }
            BtDelayMs(35u);
            BtSendSnap();
        }
    } else if (c0 == 'P') {
        if (s_bt_post_fn != 0) {
            s_bt_post_fn(WIFI_EVT_PAUSE, 0u);
            BtDelayMs(40u);
        }
        BtSendSnap();
    } else if (c0 == 'X') {
        if (s_bt_post_fn != 0) {
            s_bt_post_fn(WIFI_EVT_SPEED, 0u);
            BtDelayMs(40u);
        }
        BtSendSnap();
    } else if (c0 == 'Q') {
        BtSendSnap();
    }
}

static void ProcessBtRxBytes(void)
{
    uint8_t  buf[32];
    uint16_t n;
    uint16_t i;
    char     ch;

    for (;;) {
        n = BT_HC04_RxRead(buf, (uint16_t)sizeof(buf));
        if (n == 0u) {
            break;
        }
        for (i = 0u; i < n; i++) {
            ch = (char)buf[i];
            if ((ch == '\n') || (ch == '\r')) {
                if (s_line_len > 0u) {
                    s_line[s_line_len] = '\0';
                    HandleBtCommand(s_line);
                    s_line_len = 0u;
                }
            } else if (s_line_len < (BT_LINE_CAP - 1u)) {
                s_line[s_line_len++] = ch;
            } else {
                s_line_len = 0u;
            }
        }
    }

    /* Also accept single-packet commands sent without trailing CR/LF (e.g. from serial apps) */
    if (s_line_len > 0u) {
        s_line[s_line_len] = '\0';
        HandleBtCommand(s_line);
        s_line_len = 0u;
    }
}

static void Task_BT(void *p_arg)
{
    uint8_t push_div = 0u;

    (void)p_arg;

    BT_HC04_Init(BT_HC04_DEFAULT_BAUD);
    printf("[BT] HC-04D UART2 Ready (PA2=TX, PA3=RX, %u bps)\n",
           (unsigned int)BT_HC04_DEFAULT_BAUD);

    for (;;) {
        if (BT_HC04_WaitRx(200u)) {
            /* Brief settle so a short command finishes arriving over 9600 bps */
            BtDelayMs(8u);
            ProcessBtRxBytes();
            push_div = 0u;
        } else {
            push_div++;
            if (push_div >= 4u) {
                push_div = 0u;
                BtSendSnap();
            }
        }
    }
}

void BtBattle_Start(WifiPostEventFn post_fn, WifiGetSnapFn snap_fn)
{
    OS_ERR err;

    s_bt_post_fn = post_fn;
    s_bt_snap_fn = snap_fn;

    OSTaskCreate(&s_bt_tcb,
                 (CPU_CHAR *)"Task_BT",
                 Task_BT,
                 (void *)0,
                 APP_TASK_BT_PRIO,
                 &s_bt_stk[0],
                 APP_TASK_BT_STK_SIZE / 10u,
                 APP_TASK_BT_STK_SIZE,
                 0u,
                 0u,
                 (void *)0,
                 OS_OPT_TASK_STK_CHK | OS_OPT_TASK_STK_CLR,
                 &err);
}
