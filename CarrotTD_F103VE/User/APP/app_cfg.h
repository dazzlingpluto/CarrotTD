#ifndef __APP_CFG_H__
#define __APP_CFG_H__

/*
 * Task priorities (system tasks in os_cfg_app.h: Tick=3, Tmr=4, Stat=14, Idle=31)
 */
#define APP_TASK_START_PRIO         2u
#define APP_TASK_INPUT_PRIO         5u
#define APP_TASK_GAMELOGIC_PRIO     6u
#define APP_TASK_RENDER_PRIO        7u
#define APP_TASK_AUDIO_PRIO         8u
#define APP_TASK_MONITOR_PRIO       9u  /* Above WiFi/BT so 1Hz FPS/CPU monitor is never starved */
#define APP_TASK_WIFI_PRIO          10u
#define APP_TASK_BT_PRIO            11u

/*
 * Task stack sizes (# of CPU_STK entries, 4 bytes each on Cortex-M3)
 */
#define APP_TASK_START_STK_SIZE     128u
#define APP_TASK_INPUT_STK_SIZE     192u
#define APP_TASK_WIFI_STK_SIZE      384u
#define APP_TASK_GAMELOGIC_STK_SIZE 384u
#define APP_TASK_RENDER_STK_SIZE    384u
#define APP_TASK_AUDIO_STK_SIZE     192u
#define APP_TASK_BT_STK_SIZE        256u
#define APP_TASK_MONITOR_STK_SIZE   192u

/*
 * Game timing & OS event flags
 */
#define APP_GAME_TICK_MS            33u /* ~30 Hz logic simulation */
#define APP_FLAG_GAME_RUN           ((OS_FLAGS)0x01u)
#define APP_FLAG_GAME_PAUSE         ((OS_FLAGS)0x02u)
#define APP_FLAG_GAME_WIN           ((OS_FLAGS)0x04u)
#define APP_FLAG_GAME_LOSE          ((OS_FLAGS)0x08u)
#define APP_FLAG_CALIB              ((OS_FLAGS)0x10u)
#define APP_FLAG_WIFI_READY         ((OS_FLAGS)0x20u)

/*
 * Screen & grid geometry (320x240 landscape, full-screen sky map without bottom bar)
 */
#define LCD_W                       320u
#define LCD_H                       240u
#define HUD_TOP_H                   24u
#define HUD_BOT_H                   0u
#define MAP_Y_START                 HUD_TOP_H
#define MAP_H                       (LCD_H - HUD_TOP_H) /* 216 px */
#define TILE_SIZE                   32u
#define GRID_COLS                   10u
#define GRID_ROWS                   6u
#define SCREEN_ROWS                 7u  /* 6 playable 32px rows + 1 decorative 24px bottom cloud skirt */
#define SKIRT_TILE_H                (MAP_H - GRID_ROWS * TILE_SIZE) /* 24 px */

/*
 * BSP configuration
 */
#define BSP_CFG_TS_TMR_SEL          2

#endif /* __APP_CFG_H__ */
