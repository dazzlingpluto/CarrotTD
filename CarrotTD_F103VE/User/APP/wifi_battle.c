#include "includes.h"
#include "wifi_battle.h"
#include "wifi_battle_html.h"
#include "game_audio.h"
#include "game_core.h"

#define WIFI_STREAM_CAP     1024u
#define WIFI_SEND_CHUNK     1460u

static OS_TCB          s_wifi_tcb;
static CPU_STK         s_wifi_stk[APP_TASK_WIFI_STK_SIZE];
static WifiPostEventFn s_post_fn = 0;
static WifiGetSnapFn   s_snap_fn = 0;

static char s_stream[WIFI_STREAM_CAP];
static uint16_t s_stream_len = 0u;
static char s_tx_buf[256];

static void WifiDelayMs(uint16_t ms)
{
    OS_ERR err;
    OSTimeDlyHMSM(0u, 0u, 0u, (CPU_INT32U)ms, OS_OPT_TIME_HMSM_STRICT, &err);
}

static void StreamAppendFromUart(void)
{
    uint16_t free_space;
    uint16_t n;

    if (s_stream_len >= WIFI_STREAM_CAP - 1u) {
        s_stream_len = 0u;
    }
    free_space = (uint16_t)(WIFI_STREAM_CAP - 1u - s_stream_len);
    if (free_space == 0u) {
        return;
    }

    n = ESP8266_RxRead((uint8_t *)&s_stream[s_stream_len], free_space);
    if (n > 0u) {
        s_stream_len = (uint16_t)(s_stream_len + n);
        s_stream[s_stream_len] = '\0';
    }
}

static void StreamConsume(uint16_t count)
{
    if (count == 0u) {
        return;
    }
    if (count >= s_stream_len) {
        s_stream_len = 0u;
        s_stream[0] = '\0';
        return;
    }
    memmove(&s_stream[0], &s_stream[count], (size_t)(s_stream_len - count));
    s_stream_len = (uint16_t)(s_stream_len - count);
    s_stream[s_stream_len] = '\0';
}

static uint32_t WifiNowMs(void)
{
    OS_ERR err;
    return (uint32_t)OSTimeGet(&err);
}

static void DrainUartQuiet(uint16_t quiet_ms, uint16_t max_ms)
{
    uint32_t start = WifiNowMs();
    uint32_t last_rx = start;
    uint8_t  dump[64];
    uint16_t n;

    while ((uint32_t)(WifiNowMs() - start) < (uint32_t)max_ms) {
        n = ESP8266_RxRead(dump, (uint16_t)sizeof(dump));
        if (n > 0u) {
            last_rx = WifiNowMs();
        } else {
            if ((uint32_t)(WifiNowMs() - last_rx) >= (uint32_t)quiet_ms) {
                break;
            }
            (void)ESP8266_WaitRx(10u);
        }
    }
    ESP8266_RxFlush();
    s_stream_len = 0u;
    s_stream[0] = '\0';
}

static uint8_t WaitStreamToken(const char *tok1, const char *tok2, uint32_t timeout_ms)
{
    uint32_t start = WifiNowMs();
    uint32_t elapsed;
    uint32_t remain;

    for (;;) {
        StreamAppendFromUart();
        if ((tok1 != 0) && (strstr(s_stream, tok1) != 0)) {
            return 1u;
        }
        if ((tok2 != 0) && (strstr(s_stream, tok2) != 0)) {
            return 2u;
        }
        if ((strstr(s_stream, "ERROR") != 0) ||
            (strstr(s_stream, "SEND FAIL") != 0) ||
            (strstr(s_stream, "link is not") != 0)) {
            return 0u;
        }

        elapsed = (uint32_t)(WifiNowMs() - start);
        if (elapsed >= timeout_ms) {
            return 0u;
        }
        remain = timeout_ms - elapsed;
        if (remain > 25u) {
            remain = 25u;
        }
        if (!ESP8266_WaitRx(remain)) {
            /* No new bytes during this slice; loop will re-check elapsed */
        } else {
            /* Yield 1 tick if bytes are streaming continuously */
            WifiDelayMs(2u);
        }
    }
}

static uint8_t SendAtCmd(const char *cmd, const char *ack1, const char *ack2, uint32_t timeout_ms)
{
    uint8_t res;

    s_stream_len = 0u;
    s_stream[0] = '\0';
    ESP8266_RxFlush();

    ESP8266_SendString(cmd);
    ESP8266_SendString("\r\n");

    res = WaitStreamToken(ack1, ack2, timeout_ms);
    return (res != 0u) ? 1u : 0u;
}

static uint8_t SetupSoftAP(void)
{
    ESP8266_HwReset();

    if (!SendAtCmd("AT", "OK", 0, 1000u)) {
        return 0u;
    }
    (void)SendAtCmd("ATE0", "OK", 0, 600u);

    if (!SendAtCmd("AT+CWMODE=2", "OK", "no change", 1500u)) {
        return 0u;
    }
    if (!SendAtCmd("AT+CWSAP=\"CarrotTD_AP\",\"12345678\",6,3", "OK", 0, 2500u)) {
        /* Retry in Task_WiFi instead of exposing the controls on an open AP. */
        return 0u;
    }
    if (!SendAtCmd("AT+CIPMUX=1", "OK", 0, 1000u)) {
        return 0u;
    }
    if (!SendAtCmd("AT+CIPSERVER=1,80", "OK", "no change", 1000u)) {
        return 0u;
    }
    (void)SendAtCmd("AT+CIPSTO=15", "OK", 0, 800u);

    s_stream_len = 0u;
    s_stream[0] = '\0';
    ESP8266_RxFlush();
    return 1u;
}

static uint8_t SendOneChunk(uint8_t link_id,
                            const uint8_t *part1, uint16_t len1,
                            const uint8_t *part2, uint16_t len2)
{
    char     cmd_buf[32];
    uint16_t total = (uint16_t)(len1 + len2);
    uint8_t  ok;

    if (total == 0u) {
        return 1u;
    }

    ESP8266_RxFlush();
    s_stream_len = 0u;
    s_stream[0] = '\0';

    sprintf(cmd_buf, "AT+CIPSEND=%u,%u\r\n", (unsigned int)link_id, (unsigned int)total);
    ESP8266_SendString(cmd_buf);

    if (WaitStreamToken(">", 0, 1500u) != 1u) {
        printf("[WIFI] CIPSEND prompt fail (link=%u len=%u)\n",
               (unsigned int)link_id, (unsigned int)total);
        return 0u;
    }

    /* Clear prompt bytes before waiting for SEND OK */
    ESP8266_RxFlush();
    s_stream_len = 0u;
    s_stream[0] = '\0';

    if ((part1 != 0) && (len1 > 0u)) {
        ESP8266_SendBytes(part1, len1);
    }
    if ((part2 != 0) && (len2 > 0u)) {
        ESP8266_SendBytes(part2, len2);
    }

    ok = WaitStreamToken("SEND OK", "ERROR", 2500u);
    if (ok != 1u) {
        printf("[WIFI] CIPSEND data fail (link=%u len=%u)\n",
               (unsigned int)link_id, (unsigned int)total);
        return 0u;
    }
    return 1u;
}

static void SendHttpResponse(uint8_t link_id, const char *hdr, const uint8_t *body, uint16_t body_len)
{
    uint16_t hdr_len;
    uint16_t first_body;
    uint16_t offset;
    uint16_t chunk;
    char     cmd_buf[32];

    hdr_len = (uint16_t)strlen(hdr);
    first_body = 0u;
    if ((body != 0) && (body_len > 0u) && (hdr_len < WIFI_SEND_CHUNK)) {
        first_body = (uint16_t)(WIFI_SEND_CHUNK - hdr_len);
        if (first_body > body_len) {
            first_body = body_len;
        }
    }

    if (SendOneChunk(link_id, (const uint8_t *)hdr, hdr_len, body, first_body)) {
        offset = first_body;
        while ((body != 0) && (offset < body_len)) {
            chunk = (uint16_t)(body_len - offset);
            if (chunk > WIFI_SEND_CHUNK) {
                chunk = WIFI_SEND_CHUNK;
            }
            if (!SendOneChunk(link_id, &body[offset], chunk, (const uint8_t *)0, 0u)) {
                break;
            }
            offset = (uint16_t)(offset + chunk);
        }
    }

    WifiDelayMs(15u);
    ESP8266_RxFlush();
    s_stream_len = 0u;
    s_stream[0] = '\0';

    sprintf(cmd_buf, "AT+CIPCLOSE=%u\r\n", (unsigned int)link_id);
    ESP8266_SendString(cmd_buf);
    (void)WaitStreamToken("OK", "CLOSED", 400u);

    s_stream_len = 0u;
    s_stream[0] = '\0';
}

static void SendJsonSnap(uint8_t link_id)
{
    WifiGameSnap_t snap;
    char body[128];
    uint16_t blen;

    memset(&snap, 0, sizeof(snap));
    if (s_snap_fn != 0) {
        s_snap_fn(&snap);
    }

    sprintf(body,
            "{\"m\":%u,\"st\":%u,\"hp\":%u,\"t\":%u,\"en\":%u,\"g\":%u,\"w\":%u,\"sp\":%u,\"k\":%u,\"v\":%u}",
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
    blen = (uint16_t)strlen(body);

    sprintf(s_tx_buf,
            "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nAccess-Control-Allow-Origin: *\r\nContent-Length: %u\r\nConnection: close\r\n\r\n",
            (unsigned int)blen);

    SendHttpResponse(link_id, s_tx_buf, (const uint8_t *)body, blen);
}

static void SendHtmlPage(uint8_t link_id)
{
    uint16_t html_len = (uint16_t)WIFI_HTML_PAGE_LEN;

    sprintf(s_tx_buf,
            "HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\nContent-Length: %u\r\nConnection: close\r\n\r\n",
            (unsigned int)html_len);

    SendHttpResponse(link_id, s_tx_buf, s_html_page, html_len);
}

static void ProcessOneIpd(void)
{
    char *ipd;
    char *comma;
    char *colon;
    int   link_id;
    char *req;
    char *eol;
    uint8_t param;

    ipd = strstr(s_stream, "+IPD,");
    if (ipd == 0) {
        if (s_stream_len > 700u) {
            StreamConsume((uint16_t)(s_stream_len - 32u));
        }
        return;
    }

    if (ipd > s_stream) {
        StreamConsume((uint16_t)(ipd - s_stream));
        ipd = s_stream;
    }

    comma = strchr(ipd + 5, ',');
    if (comma == 0) {
        return;
    }
    colon = strchr(comma + 1, ':');
    if (colon == 0) {
        return;
    }

    link_id = atoi(ipd + 5);
    if ((link_id < 0) || (link_id > 4)) {
        StreamConsume((uint16_t)(colon - s_stream + 1));
        return;
    }

    req = colon + 1;
    eol = strstr(req, "\r\n");
    if ((eol == 0) && (strlen(req) < 28u)) {
        /* Wait briefly for the rest of the HTTP request line */
        return;
    }

    /* Copy request line before draining trailing HTTP headers from UART */
    {
        char req_line[32];
        uint8_t k;
        for (k = 0u; (k < (sizeof(req_line) - 1u)) && (req[k] != '\0') && (req[k] != '\r') && (req[k] != '\n'); k++) {
            req_line[k] = req[k];
        }
        req_line[k] = '\0';

        DrainUartQuiet(30u, 120u);

        if (strncmp(req_line, "GET /s?t=", 9) == 0) {
            param = (uint8_t)atoi(req_line + 9);
            if ((param <= 2u) && (s_post_fn != 0)) {
                s_post_fn(WIFI_EVT_SPAWN, param);
                WifiDelayMs(40u);
            }
            SendJsonSnap((uint8_t)link_id);
        } else if (strncmp(req_line, "GET /m?v=", 9) == 0) {
            param = (uint8_t)((atoi(req_line + 9) != 0) ? 1u : 0u);
            if (s_post_fn != 0) {
                s_post_fn(WIFI_EVT_MODE, param);
                WifiDelayMs(40u);
            }
            SendJsonSnap((uint8_t)link_id);
        } else if (strncmp(req_line, "GET /v?p=", 9) == 0) {
            int vol = atoi(req_line + 9);
            if (vol < 0) {
                vol = 0;
            } else if (vol > 100) {
                vol = 100;
            }
            GameAudio_SetVolume((uint8_t)vol);
            SendJsonSnap((uint8_t)link_id);
        } else if (strncmp(req_line, "GET /g?k=", 9) == 0) {
            char gk = req_line[9];
            uint8_t gp_key = 0u;
            if ((gk >= 'a') && (gk <= 'z')) {
                gk = (char)(gk - ('a' - 'A'));
            }
            if (gk == 'U')      { gp_key = (uint8_t)GP_KEY_UP; }
            else if (gk == 'D') { gp_key = (uint8_t)GP_KEY_DOWN; }
            else if (gk == 'L') { gp_key = (uint8_t)GP_KEY_LEFT; }
            else if (gk == 'R') { gp_key = (uint8_t)GP_KEY_RIGHT; }
            else if (gk == 'A') { gp_key = (uint8_t)GP_KEY_A; }
            else if (gk == 'B') { gp_key = (uint8_t)GP_KEY_B; }
            else if (gk == 'X') { gp_key = (uint8_t)GP_KEY_X; }
            else if (gk == 'Y') { gp_key = (uint8_t)GP_KEY_Y; }
            if ((gp_key != 0u) && (s_post_fn != 0)) {
                s_post_fn(WIFI_EVT_GAMEPAD, gp_key);
                WifiDelayMs(25u);
            }
            SendJsonSnap((uint8_t)link_id);
        } else if (strncmp(req_line, "GET /p", 6) == 0) {
            if (s_post_fn != 0) {
                s_post_fn(WIFI_EVT_PAUSE, 0u);
                WifiDelayMs(40u);
            }
            SendJsonSnap((uint8_t)link_id);
        } else if (strncmp(req_line, "GET /x", 6) == 0) {
            if (s_post_fn != 0) {
                s_post_fn(WIFI_EVT_SPEED, 0u);
                WifiDelayMs(40u);
            }
            SendJsonSnap((uint8_t)link_id);
        } else if (strncmp(req_line, "GET /q", 6) == 0) {
            SendJsonSnap((uint8_t)link_id);
        } else if (strncmp(req_line, "GET /favicon.ico", 16) == 0) {
            SendHttpResponse((uint8_t)link_id,
                             "HTTP/1.1 204 No Content\r\nConnection: close\r\n\r\n",
                             (const uint8_t *)0, 0u);
        } else {
            SendHtmlPage((uint8_t)link_id);
        }
    }
}

static void Task_WiFi(void *p_arg)
{
    OS_ERR err;
    uint8_t retry;

    (void)p_arg;

    ESP8266_Init(115200u);

    for (;;) {
        for (retry = 0u; retry < 3u; retry++) {
            if (SetupSoftAP()) {
                break;
            }
            printf("[WIFI] ESP8266 init retry %u...\n", (unsigned int)(retry + 1u));
            OSTimeDlyHMSM(0u, 0u, 2u, 0u, OS_OPT_TIME_HMSM_STRICT, &err);
        }

        if (retry < 3u) {
            break;
        }

        printf("[WIFI] ESP8266 setup failed (check JP5 PB10/PB11 and AT firmware), retry in 5s\n");
        macLED3_OFF();
        if (s_post_fn != 0) {
            s_post_fn(WIFI_EVT_READY, 0u);
        }
        OSTimeDlyHMSM(0u, 0u, 5u, 0u, OS_OPT_TIME_HMSM_STRICT, &err);
    }

    macLED3_ON();
    if (s_post_fn != 0) {
        s_post_fn(WIFI_EVT_READY, 1u);
    }
    printf("[WIFI] SoftAP Ready! SSID=CarrotTD_AP URL=http://192.168.4.1/\n");

    for (;;) {
        (void)ESP8266_WaitRx(200u);
        StreamAppendFromUart();
        if (s_stream_len > 0u) {
            ProcessOneIpd();
        }
    }
}

void WifiBattle_Start(WifiPostEventFn post_fn, WifiGetSnapFn snap_fn)
{
    OS_ERR err;

    s_post_fn = post_fn;
    s_snap_fn = snap_fn;

    OSTaskCreate(&s_wifi_tcb,
                 (CPU_CHAR *)"Task_WiFi",
                 Task_WiFi,
                 (void *)0,
                 APP_TASK_WIFI_PRIO,
                 &s_wifi_stk[0],
                 APP_TASK_WIFI_STK_SIZE / 10u,
                 APP_TASK_WIFI_STK_SIZE,
                 0u,
                 0u,
                 (void *)0,
                 OS_OPT_TASK_STK_CHK | OS_OPT_TASK_STK_CLR,
                 &err);
}
