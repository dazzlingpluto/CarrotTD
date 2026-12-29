#ifndef __WIFI_BATTLE_H__
#define __WIFI_BATTLE_H__

#include <stdint.h>

#define WIFI_EVT_READY   1u
#define WIFI_EVT_SPAWN   2u
#define WIFI_EVT_MODE    3u
#define WIFI_EVT_PAUSE   4u
#define WIFI_EVT_SPEED   5u
#define WIFI_EVT_GAMEPAD 6u

typedef struct {
    uint8_t  mode;
    uint8_t  state;
    uint8_t  hp;
    uint8_t  wave;
    uint8_t  time_left;
    uint8_t  energy;
    uint8_t  speed_mult;
    uint8_t  volume;
    uint16_t gold;
    uint16_t kills;
} WifiGameSnap_t;

typedef void (*WifiPostEventFn)(uint8_t evt_type, uint8_t param);
typedef void (*WifiGetSnapFn)(WifiGameSnap_t *out);

void WifiBattle_Start(WifiPostEventFn post_fn, WifiGetSnapFn snap_fn);

#endif /* __WIFI_BATTLE_H__ */
