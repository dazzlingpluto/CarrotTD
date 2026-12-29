#ifndef __GAME_ASSETS_H__
#define __GAME_ASSETS_H__

#include <stdint.h>

#define SPR_KEY_TRANS   0x0001u
#define SPR_KEY_SHADOW  0x0002u

typedef struct {
    uint8_t         w;
    uint8_t         h;
    const uint16_t *pixels;
} Sprite_t;

extern const uint8_t  g_font5x7[95][5];
extern const uint16_t g_title_bg_pal[256];
extern const uint8_t  g_title_bg_idx[320u * 240u];
extern const uint16_t g_bg_sky_pal[256];
extern const uint8_t  g_bg_sky_idx[320u * 216u];

extern const Sprite_t g_spr_carrot_hp10_0;
extern const Sprite_t g_spr_carrot_hp10_1;
extern const Sprite_t g_spr_carrot_hp8;
extern const Sprite_t g_spr_carrot_hp6;
extern const Sprite_t g_spr_carrot_hp4;
extern const Sprite_t g_spr_carrot_hp2;
extern const Sprite_t g_spr_carrot_hp1;
extern const Sprite_t g_spr_sign_start;
extern const Sprite_t g_spr_obs_balloon;
extern const Sprite_t g_spr_obs_planet;
extern const Sprite_t g_spr_obs_rainbow;
extern const Sprite_t g_spr_obs_bigcloud;
extern const Sprite_t g_spr_obs_smcloud;
extern const Sprite_t g_spr_ico_target;
extern const Sprite_t g_spr_ico_dp;
extern const Sprite_t g_spr_bottle_lv1;
extern const Sprite_t g_spr_bottle_lv2;
extern const Sprite_t g_spr_ice_lv1;
extern const Sprite_t g_spr_ice_lv2;
extern const Sprite_t g_spr_cannon_lv1;
extern const Sprite_t g_spr_cannon_lv2;
extern const Sprite_t g_spr_mon_norm0;
extern const Sprite_t g_spr_mon_norm1;
extern const Sprite_t g_spr_mon_hand0;
extern const Sprite_t g_spr_mon_hand1;
extern const Sprite_t g_spr_mon_fast0;
extern const Sprite_t g_spr_mon_fast1;
extern const Sprite_t g_spr_mon_boss0;
extern const Sprite_t g_spr_mon_boss1;
extern const Sprite_t g_spr_build_slot;
extern const Sprite_t g_spr_ico_coin;
extern const Sprite_t g_spr_ico_heart;
extern const Sprite_t g_spr_ico_bottle;
extern const Sprite_t g_spr_ico_ice;
extern const Sprite_t g_spr_ico_cannon;
extern const Sprite_t g_spr_ico_up;
extern const Sprite_t g_spr_ico_sell;
extern const Sprite_t g_spr_ico_back;
extern const Sprite_t g_spr_ico_pause;
extern const Sprite_t g_spr_ico_play;
extern const Sprite_t g_spr_ico_bolt;
extern const Sprite_t g_spr_ico_star;
extern const Sprite_t g_spr_ico_star9;
extern const Sprite_t g_spr_ico_hand;


/* === THEME_SPRITES_BEGIN === */
extern const Sprite_t g_spr_obs_j_ladybird;
extern const Sprite_t g_spr_obs_j_vine;
extern const Sprite_t g_spr_obs_j_tree;
extern const Sprite_t g_spr_obs_j_stump;
extern const Sprite_t g_spr_obs_j_windmill;
extern const Sprite_t g_spr_obs_d_cactus;
extern const Sprite_t g_spr_obs_d_chest;
extern const Sprite_t g_spr_obs_d_redbox;
extern const Sprite_t g_spr_obs_d_skull;
extern const Sprite_t g_spr_obs_d_rocks;
extern const Sprite_t g_spr_obs_s_starfish;
extern const Sprite_t g_spr_obs_s_yfish;
extern const Sprite_t g_spr_obs_s_ofish;
extern const Sprite_t g_spr_obs_s_chest;
extern const Sprite_t g_spr_obs_s_coral;
extern const Sprite_t g_spr_mon_j_pirate;
extern const Sprite_t g_spr_mon_d_mummy;
extern const Sprite_t g_spr_mon_d_horns;
extern const Sprite_t g_spr_mon_s_crab;
/* === THEME_SPRITES_END === */

#endif /* __GAME_ASSETS_H__ */
