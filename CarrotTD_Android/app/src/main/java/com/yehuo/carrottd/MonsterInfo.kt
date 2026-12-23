package com.yehuo.carrottd

import androidx.annotation.ColorRes
import androidx.annotation.DrawableRes

/**
 * 进攻端三大怪物完整属性表（数值与 STM32 game_core.c 源码完全一致）
 */
data class MonsterInfo(
    val id: Int,
    val command: String,
    val wifiPath: String,
    val name: String,
    val roleBadge: String,
    val subtitle: String,
    @DrawableRes val spriteRes: Int,
    @DrawableRes val avatarBgRes: Int,
    @DrawableRes val deployBgRes: Int,
    @ColorRes val accentColorRes: Int,
    @ColorRes val tintColorRes: Int,
    val energyCost: Int,
    val baseHp: Int,
    val hpPerWave: Int,
    val speedFactor: Float,
    val speedRating: Int,   // 0..100 可视化移速条
    val hpRatingBase: Int,  // 相对血量档位 0..100
    val carrotDamage: Int,
    val killGold: Int,
    val slowResist: String,
    val specialTrait: String,
    val tacticTip: String
) {
    fun hpForWave(wave: Int): Int {
        val safeWave = wave.coerceIn(1, 10)
        return baseHp + safeWave * hpPerWave
    }

    val hpFormulaText: String
        get() = "$baseHp + 波次×$hpPerWave"

    val speedText: String
        get() = String.format("%.2f×", speedFactor)

    companion object {
        val ALL = listOf(
            MonsterInfo(
                id = 0,
                command = "S0",
                wifiPath = "/s?t=0",
                name = "气泡小怪",
                roleBadge = "均衡推进",
                subtitle = "气泡护体 · 稳步压线",
                spriteRes = R.drawable.mon_normal,
                avatarBgRes = R.drawable.bg_mon_avatar_normal,
                deployBgRes = R.drawable.bg_btn_deploy_normal,
                accentColorRes = R.color.mon_normal_accent,
                tintColorRes = R.color.mon_normal_tint,
                energyCost = 20,
                baseHp = 55,
                hpPerWave = 14,
                speedFactor = 1.25f,
                speedRating = 62,
                hpRatingBase = 42,
                carrotDamage = 1,
                killGold = 15,
                slowResist = "无抗性",
                specialTrait = "低耗高频 · 性价比最高",
                tacticTip = "能耗仅 20，适合持续施压并给小蓝鸟或绿咪儿探路消耗炮塔冷却。"
            ),
            MonsterInfo(
                id = 1,
                command = "S1",
                wifiPath = "/s?t=1",
                name = "小蓝鸟",
                roleBadge = "疾速突袭",
                subtitle = "贴地飞冲 · 克制慢塔",
                spriteRes = R.drawable.mon_fast,
                avatarBgRes = R.drawable.bg_mon_avatar_fast,
                deployBgRes = R.drawable.bg_btn_deploy_fast,
                accentColorRes = R.color.mon_fast_accent,
                tintColorRes = R.color.mon_fast_tint,
                energyCost = 35,
                baseHp = 38,
                hpPerWave = 8,
                speedFactor = 1.95f,
                speedRating = 96,
                hpRatingBase = 28,
                carrotDamage = 1,
                killGold = 18,
                slowResist = "无抗性",
                specialTrait = "1.56× 疾速冲线 · 专克大炮台",
                tacticTip = "全场移速最快！在防守方刚建高伤低射速大炮台、或 Boss 吸引火力时派出一击偷血。"
            ),
            MonsterInfo(
                id = 2,
                command = "S2",
                wifiPath = "/s?t=2",
                name = "绿咪儿",
                roleBadge = "重甲 Boss",
                subtitle = "皇冠巨兽 · 抗减速坦克",
                spriteRes = R.drawable.mon_boss,
                avatarBgRes = R.drawable.bg_mon_avatar_boss,
                deployBgRes = R.drawable.bg_btn_deploy_boss,
                accentColorRes = R.color.mon_boss_accent,
                tintColorRes = R.color.mon_boss_tint,
                energyCost = 60,
                baseHp = 220,
                hpPerWave = 45,
                speedFactor = 0.85f,
                speedRating = 38,
                hpRatingBase = 100,
                carrotDamage = 3,
                killGold = 45,
                slowResist = "减免 50%",
                specialTrait = "50% 抗减速 · 啃咬扣 3 血",
                tacticTip = "超高血量且冰冻减速时间减半，一旦放过终点直接咬掉 3 点萝卜血量！搭配小蓝鸟连发威力翻倍。"
            )
        )
    }
}
