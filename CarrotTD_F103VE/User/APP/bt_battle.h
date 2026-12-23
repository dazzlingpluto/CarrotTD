#ifndef __BT_BATTLE_H__
#define __BT_BATTLE_H__

#include "wifi_battle.h"

/*
 * HC-04D / HC-05 Bluetooth Battle Protocol (UART2 @ 9600 bps, newline-terminated)
 *
 * Phone -> Board commands:
 *   S0 / S1 / S2   : Spawn Normal (20 En) / Fast (35 En) / BOSS (60 En)
 *   M1 / M0        : Start 90s VS Mode / Switch to Solo Mode
 *   P              : Toggle Pause / Resume
 *   X              : Toggle 1x / 2x Speed
 *   Q              : Query latest JSON game snapshot immediately
 *
 * Board -> Phone push (on command & periodically every ~800 ms):
 *   {"m":1,"st":0,"hp":10,"t":85,"en":64,"g":218,"w":2,"sp":1,"k":5}\n
 */
void BtBattle_Start(WifiPostEventFn post_fn, WifiGetSnapFn snap_fn);

#endif /* __BT_BATTLE_H__ */
