package com.yehuo.carrottd

import android.os.Handler
import android.os.Looper
import java.io.BufferedReader
import java.io.InputStreamReader
import java.net.HttpURLConnection
import java.net.URL
import java.nio.charset.StandardCharsets
import java.util.concurrent.Executors

/**
 * ESP8266 SoftAP HTTP 客户端（默认连接 http://192.168.4.1）
 * 无需第三方网络库，直接与 STM32 wifi_battle.c 提供的接口对接。
 */
class WifiBattleClient(
    private val listener: Listener,
    private val baseUrl: String = "http://192.168.4.1"
) {
    interface Listener {
        fun onWifiState(online: Boolean, snap: GameSnap?)
        fun onWifiLog(msg: String)
    }

    private val mainHandler = Handler(Looper.getMainLooper())
    private val executor = Executors.newSingleThreadExecutor()
    @Volatile private var active = false

    private val pollTask = object : Runnable {
        override fun run() {
            if (!active) return
            request("/q", silent = true)
            mainHandler.postDelayed(this, 1000L)
        }
    }

    fun start() {
        if (active) return
        active = true
        mainHandler.post { listener.onWifiLog("启动 WiFi 轮询 ($baseUrl)...") }
        request("/q", silent = false)
        mainHandler.postDelayed(pollTask, 1000L)
    }

    fun stop() {
        active = false
        mainHandler.removeCallbacks(pollTask)
    }

    fun request(path: String, silent: Boolean = false) {
        executor.execute {
            var conn: HttpURLConnection? = null
            try {
                val url = URL(baseUrl + path)
                conn = (url.openConnection() as HttpURLConnection).apply {
                    requestMethod = "GET"
                    connectTimeout = 2000
                    readTimeout = 2000
                }
                val code = conn.responseCode
                if (code == 200) {
                    val body = BufferedReader(
                        InputStreamReader(conn.inputStream, StandardCharsets.UTF_8)
                    ).use { it.readText() }
                    val snap = GameSnap.fromJsonLine(body)
                    mainHandler.post {
                        if (!silent) listener.onWifiLog("WiFi GET $path -> OK")
                        listener.onWifiState(true, snap)
                    }
                } else {
                    mainHandler.post {
                        if (!silent) listener.onWifiLog("WiFi HTTP $code")
                        listener.onWifiState(false, null)
                    }
                }
            } catch (e: Exception) {
                mainHandler.post {
                    if (!silent) listener.onWifiLog("WiFi 请求失败: ${e.message}")
                    listener.onWifiState(false, null)
                }
            } finally {
                conn?.disconnect()
            }
        }
    }
}
