package com.yehuo.carrottd

import androidx.annotation.DrawableRes
import org.json.JSONObject

data class GameSnap(
    val mode: Int = 0,       // 0 = 单机, 1 = 90s 对抗
    val state: Int = 0,      // 0 = 进行中, 1 = 暂停, 2 = 防守方胜, 3 = 进攻方胜, 4 = 标题页
    val hp: Int = 10,
    val timeLeft: Int = 90,
    val energy: Int = 40,
    val gold: Int = 220,
    val wave: Int = 1,
    val speedMult: Int = 1,
    val kills: Int = 0,
    val volume: Int = -1
) {
    val isVsMode: Boolean get() = mode == 1
    val isVsActive: Boolean get() = mode == 1 && state == 0
    val isRoundOver: Boolean get() = mode == 1 && (state == 2 || state == 3)

    val stateLabel: String
        get() = when (state) {
            0 -> if (mode == 1) "激战中" else "单机中"
            1 -> "已暂停"
            2 -> "防守方胜"
            3 -> "进攻方胜"
            4 -> "标题页"
            else -> "待机"
        }

    companion object {
        @DrawableRes
        fun carrotDrawableForHp(hp: Int): Int = when {
            hp >= 10 -> R.drawable.carrot_hp10
            hp >= 8 -> R.drawable.carrot_hp8
            hp >= 6 -> R.drawable.carrot_hp6
            hp >= 4 -> R.drawable.carrot_hp4
            hp >= 2 -> R.drawable.carrot_hp2
            else -> R.drawable.carrot_hp1
        }

        fun fromJsonLine(line: String): GameSnap? {
            val start = line.indexOf('{')
            val end = line.lastIndexOf('}')
            if (start < 0 || end <= start) return null
            return try {
                val obj = JSONObject(line.substring(start, end + 1))
                GameSnap(
                    mode = obj.optInt("m", 0),
                    state = obj.optInt("st", 0),
                    hp = obj.optInt("hp", 10),
                    timeLeft = obj.optInt("t", 90),
                    energy = obj.optInt("en", 0),
                    gold = obj.optInt("g", 0),
                    wave = obj.optInt("w", 1),
                    speedMult = obj.optInt("sp", 1),
                    kills = obj.optInt("k", 0),
                    volume = if (obj.has("v")) obj.optInt("v", -1) else -1
                )
            } catch (_: Exception) {
                null
            }
        }
    }
}
