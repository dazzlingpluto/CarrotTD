package com.yehuo.carrottd

import android.Manifest
import android.animation.ObjectAnimator
import android.animation.ValueAnimator
import android.annotation.SuppressLint
import android.bluetooth.BluetoothDevice
import android.content.Intent
import android.content.pm.PackageManager
import android.content.res.ColorStateList
import android.os.Build
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.os.SystemClock
import android.provider.Settings
import android.view.HapticFeedbackConstants
import android.view.KeyEvent
import android.view.MotionEvent
import android.view.View
import android.view.animation.AccelerateDecelerateInterpolator
import android.view.animation.OvershootInterpolator
import android.widget.ArrayAdapter
import android.widget.SeekBar
import android.widget.Toast
import androidx.activity.OnBackPressedCallback
import androidx.activity.result.contract.ActivityResultContracts
import androidx.appcompat.app.AlertDialog
import androidx.appcompat.app.AppCompatActivity
import androidx.core.content.ContextCompat
import com.google.android.material.bottomsheet.BottomSheetDialog
import com.yehuo.carrottd.databinding.ActivityMainBinding
import com.yehuo.carrottd.databinding.DialogLogSheetBinding
import com.yehuo.carrottd.databinding.DialogMonsterDetailBinding
import com.yehuo.carrottd.databinding.ItemMonsterCardBinding
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale

class MainActivity : AppCompatActivity() {

    private enum class TransportMode { SPP, BLE, WIFI }
    private enum class Screen { CONNECT, HOME, BATTLE }

    private lateinit var binding: ActivityMainBinding
    private lateinit var btManager: Hc04BluetoothManager
    private lateinit var wifiClient: WifiBattleClient
    private lateinit var gamepadController: XboxGamepadController

    private var transportMode = TransportMode.SPP
    private var pendingMode: TransportMode? = null
    private var currentScreen = Screen.CONNECT
    private var connectedLabel = "未连接"
    private var wifiOnline = false
    companion object {
        private const val VOLUME_SYNC_LOCK_MS = 1600L
        private const val VOLUME_DRAG_THROTTLE_MS = 200L
    }

    private var isDraggingVolume = false
    private var lastVolumeSendMs = 0L
    private var volumeLockUntilMs = 0L
    private var lastNonZeroVolume = 45
    private var isGamepadConnected = false
    private var gamepadDeviceName: String? = null
    private var lastSnap = GameSnap()
    private var prevHp = 10
    private var lastWaveRendered = -1

    private val logLines = ArrayDeque<String>()
    private val timeFmt = SimpleDateFormat("HH:mm:ss", Locale.getDefault())
    private val uiHandler = Handler(Looper.getMainLooper())
    private var floatAnimator: ObjectAnimator? = null
    private var activeLogSheetBinding: DialogLogSheetBinding? = null
    private var monsterCards: List<ItemMonsterCardBinding> = emptyList()

    private val permLauncher = registerForActivityResult(
        ActivityResultContracts.RequestMultiplePermissions()
    ) { result ->
        val allGranted = result.values.all { it }
        val mode = pendingMode
        pendingMode = null
        if (allGranted && mode != null) {
            beginConnect(mode)
        } else if (!allGranted) {
            toast("请授予蓝牙权限后再连接 HC-04D")
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        binding = ActivityMainBinding.inflate(layoutInflater)
        setContentView(binding.root)

        monsterCards = listOf(
            binding.screenBattle.monCard0,
            binding.screenBattle.monCard1,
            binding.screenBattle.monCard2
        )

        initTransports()
        initGamepad()
        setupConnectScreen()
        setupHomeScreen()
        setupBattleScreen()
        setupBackNavigation()

        startCarrotFloatAnim()
        bindMonsterCardsStatic()
        renderSnap(lastSnap)
        showScreen(Screen.CONNECT, animate = false)
    }

    override fun onResume() {
        super.onResume()
        gamepadController.start()
    }

    override fun onPause() {
        super.onPause()
        gamepadController.stop()
    }

    override fun onDestroy() {
        super.onDestroy()
        floatAnimator?.cancel()
        gamepadController.stop()
        btManager.disconnect()
        wifiClient.stop()
    }

    override fun dispatchKeyEvent(event: KeyEvent): Boolean {
        if (currentScreen != Screen.CONNECT && isTransportReady() &&
            gamepadController.handleKeyEvent(event)
        ) {
            return true
        }
        return super.dispatchKeyEvent(event)
    }

    override fun dispatchGenericMotionEvent(event: MotionEvent): Boolean {
        if (currentScreen != Screen.CONNECT && isTransportReady() &&
            gamepadController.handleMotionEvent(event)
        ) {
            return true
        }
        return super.dispatchGenericMotionEvent(event)
    }

    private fun initGamepad() {
        gamepadController = XboxGamepadController(
            context = this,
            onAction = { action -> onGamepadAction(action) },
            onConnectionChanged = { connected, name ->
                isGamepadConnected = connected
                gamepadDeviceName = name
                updateGamepadBadges()
            }
        )
        updateGamepadBadges()
    }

    private fun updateGamepadBadges() {
        if (isGamepadConnected) {
            binding.screenHome.pillGamepadStatus.text = "🎮 Xbox 已连"
            binding.screenHome.pillGamepadStatus.alpha = 1.0f
            binding.screenConnect.pillConnectGamepad.text =
                "🎮 已连接手柄：${gamepadDeviceName ?: "Xbox"}"
        } else {
            binding.screenHome.pillGamepadStatus.text = "🎮 连接手柄"
            binding.screenHome.pillGamepadStatus.alpha = 0.88f
            binding.screenConnect.pillConnectGamepad.text =
                "🎮 Xbox 手柄怎么连？点击查看"
        }
    }

    private fun onGamepadAction(action: XboxGamepadController.Action) {
        when (currentScreen) {
            Screen.HOME -> {
                when (action) {
                    XboxGamepadController.Action.UP -> sendSilentCommand("GU", "/g?k=U")
                    XboxGamepadController.Action.DOWN -> sendSilentCommand("GD", "/g?k=D")
                    XboxGamepadController.Action.LEFT -> sendSilentCommand("GL", "/g?k=L")
                    XboxGamepadController.Action.RIGHT -> sendSilentCommand("GR", "/g?k=R")
                    XboxGamepadController.Action.A -> sendSilentCommand("GA", "/g?k=A")
                    XboxGamepadController.Action.B -> sendSilentCommand("GB", "/g?k=B")
                    XboxGamepadController.Action.X -> sendSilentCommand("GX", "/g?k=X")
                    XboxGamepadController.Action.Y -> sendSilentCommand("GY", "/g?k=Y")
                    XboxGamepadController.Action.PAUSE -> sendAction("P", "/p", "已切换暂停 / 继续")
                    XboxGamepadController.Action.SPEED -> sendAction("X", "/x", "已切换 1× / 2× 倍速")
                }
            }
            Screen.BATTLE -> {
                if (lastSnap.isRoundOver && action == XboxGamepadController.Action.A) {
                    sendAction("M1", "/m?v=1", "新一局对抗开始！")
                    return
                }
                when (action) {
                    XboxGamepadController.Action.A ->
                        deployMonster(MonsterInfo.ALL[0], monsterCards[0].ivMonSprite, monsterCards[0].btnDeploy)
                    XboxGamepadController.Action.X ->
                        deployMonster(MonsterInfo.ALL[1], monsterCards[1].ivMonSprite, monsterCards[1].btnDeploy)
                    XboxGamepadController.Action.Y ->
                        deployMonster(MonsterInfo.ALL[2], monsterCards[2].ivMonSprite, monsterCards[2].btnDeploy)
                    XboxGamepadController.Action.PAUSE -> sendAction("P", "/p", "已切换暂停 / 继续")
                    XboxGamepadController.Action.SPEED -> sendAction("X", "/x", "已切换 1× / 2× 倍速")
                    XboxGamepadController.Action.B -> showScreen(Screen.HOME, animate = true)
                    else -> Unit
                }
            }
            Screen.CONNECT -> Unit
        }
    }

    private fun initTransports() {
        btManager = Hc04BluetoothManager(this, object : Hc04BluetoothManager.Listener {
            override fun onConnected(deviceName: String, channel: String) {
                connectedLabel = "$channel · $deviceName"
                setConnectingUi(false)
                appendLog("已连接 $deviceName ($channel)")
                updateConnectionBadges()
                btManager.sendCommand("Q")
                if (currentScreen == Screen.CONNECT) {
                    showScreen(Screen.HOME, animate = true)
                }
            }

            override fun onDisconnected(reason: String) {
                setConnectingUi(false)
                appendLog(reason)
                if (transportMode != TransportMode.WIFI) {
                    connectedLabel = "未连接"
                    updateConnectionBadges()
                    if (currentScreen != Screen.CONNECT) {
                        toast(reason)
                        showScreen(Screen.CONNECT, animate = true)
                    } else {
                        toast(reason)
                    }
                }
            }

            override fun onLineReceived(line: String) {
                val snap = GameSnap.fromJsonLine(line)
                if (snap != null) {
                    renderSnap(snap)
                } else {
                    appendLog("RX <- $line")
                }
            }

            override fun onLog(msg: String) {
                appendLog(msg)
            }
        })

        wifiClient = WifiBattleClient(object : WifiBattleClient.Listener {
            override fun onWifiState(online: Boolean, snap: GameSnap?) {
                if (transportMode != TransportMode.WIFI) return
                val wasOnline = wifiOnline
                wifiOnline = online
                if (online) {
                    connectedLabel = "WiFi · 192.168.4.1"
                    setConnectingUi(false)
                    updateConnectionBadges()
                    if (!wasOnline && currentScreen == Screen.CONNECT) {
                        showScreen(Screen.HOME, animate = true)
                    }
                } else {
                    if (currentScreen == Screen.CONNECT) {
                        binding.screenConnect.tvConnectingMsg.text =
                            "正在等待 CarrotTD_AP (192.168.4.1)..."
                    }
                    connectedLabel = "等待热点"
                    updateConnectionBadges()
                }
                if (snap != null) renderSnap(snap)
            }

            override fun onWifiLog(msg: String) {
                appendLog(msg)
            }
        })
    }

    private fun setupConnectScreen() = with(binding.screenConnect) {
        ivConnectCarrot.setOnClickListener { bounceView(it) }

        cardConnectSpp.setOnClickListener {
            bounceView(it, 0.96f)
            beginConnect(TransportMode.SPP)
        }
        cardConnectBle.setOnClickListener {
            bounceView(it, 0.96f)
            beginConnect(TransportMode.BLE)
        }
        cardConnectWifi.setOnClickListener {
            bounceView(it, 0.96f)
            beginConnect(TransportMode.WIFI)
        }
        btnCancelConnect.setOnClickListener {
            disconnectAll()
            setConnectingUi(false)
            appendLog("已取消连接")
        }
        pillConnectGamepad.setOnClickListener {
            showGamepadDialog()
        }
    }

    private fun setupHomeScreen() = with(binding.screenHome) {
        pillConnStatus.setOnClickListener {
            if (isTransportReady()) {
                AlertDialog.Builder(this@MainActivity)
                    .setTitle("切换连接方式")
                    .setMessage("当前已连接：$connectedLabel\n确定断开并返回连接选择页吗？")
                    .setPositiveButton("断开并切换") { _, _ ->
                        disconnectAll()
                        showScreen(Screen.CONNECT, animate = true)
                    }
                    .setNegativeButton("取消", null)
                    .show()
            } else {
                showScreen(Screen.CONNECT, animate = true)
            }
        }

        ivHomeCarrot.setOnClickListener {
            it.performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY)
            bounceView(it, 1.15f)
        }

        cardEnterVs.setOnClickListener {
            bounceView(it, 0.96f)
            if (isTransportReady() && !lastSnap.isVsActive) {
                sendAction("M1", "/m?v=1", "已开启 90s 联机对抗！")
            }
            showScreen(Screen.BATTLE, animate = true)
        }

        btnHomeSolo.setOnClickListener {
            sendAction("M0", "/m?v=0", "已切回单机模式")
        }
        btnHomePause.setOnClickListener {
            sendAction("P", "/p", "已切换暂停 / 继续")
        }
        btnHomeSpeed.setOnClickListener {
            sendAction("X", "/x", "已切换 1× / 2× 倍速")
        }

        pillGamepadStatus.setOnClickListener {
            showGamepadDialog()
        }

        tvHomeVolIcon.setOnClickListener {
            if (!isTransportReady()) {
                toast("请先连接开发板")
                return@setOnClickListener
            }
            val target = if (sbHomeVolume.progress > 0) 0 else lastNonZeroVolume.coerceIn(10, 100)
            volumeLockUntilMs = SystemClock.uptimeMillis() + VOLUME_SYNC_LOCK_MS
            sbHomeVolume.progress = target
            updateVolumeUi(target)
            sendSilentCommand("V$target", "/v?p=$target")
        }

        sbHomeVolume.setOnSeekBarChangeListener(object : SeekBar.OnSeekBarChangeListener {
            override fun onProgressChanged(seekBar: SeekBar?, progress: Int, fromUser: Boolean) {
                updateVolumeUi(progress)
                if (progress > 0) {
                    lastNonZeroVolume = progress
                }
                if (fromUser) {
                    val now = SystemClock.uptimeMillis()
                    volumeLockUntilMs = now + VOLUME_SYNC_LOCK_MS
                    if (isTransportReady() && now - lastVolumeSendMs >= VOLUME_DRAG_THROTTLE_MS) {
                        lastVolumeSendMs = now
                        sendSilentCommand("V$progress", "/v?p=$progress")
                    }
                }
            }

            override fun onStartTrackingTouch(seekBar: SeekBar?) {
                isDraggingVolume = true
                volumeLockUntilMs = SystemClock.uptimeMillis() + VOLUME_SYNC_LOCK_MS
            }

            override fun onStopTrackingTouch(seekBar: SeekBar?) {
                isDraggingVolume = false
                val vol = seekBar?.progress ?: return
                val now = SystemClock.uptimeMillis()
                volumeLockUntilMs = now + VOLUME_SYNC_LOCK_MS
                if (!isTransportReady()) {
                    toast("请先连接开发板")
                    return
                }
                lastVolumeSendMs = now
                sendSilentCommand("V$vol", "/v?p=$vol")
            }
        })
    }

    private fun updateVolumeUi(vol: Int) {
        val safeVol = vol.coerceIn(0, 100)
        binding.screenHome.tvHomeVolPct.text = "$safeVol%"
        binding.screenHome.tvHomeVolIcon.text = if (safeVol == 0) "🔇" else "🔊"
    }

    private fun openBluetoothSettings() {
        try {
            startActivity(Intent(Settings.ACTION_BLUETOOTH_SETTINGS))
        } catch (_: Exception) {
            toast("请手动打开手机「设置 → 蓝牙」配对 Xbox 手柄")
        }
    }

    private fun showGamepadDialog() {
        if (isGamepadConnected) {
            showGamepadHelpDialog()
            return
        }
        val guide = buildString {
            append("Xbox 手柄是在「手机系统蓝牙」里配对，不会出现在 HC-04 列表里：\n\n")
            append("1. 按住 Xbox 手柄顶部配对键 3 秒，直到西瓜灯快速闪烁；\n")
            append("2. 点下方「打开系统蓝牙设置」，点击 Xbox Wireless Controller 配对（老款无蓝牙手柄可用 USB-C OTG 线直插手机）；\n")
            append("3. 配对成功后切回本 APP，顶部会自动变成「🎮 Xbox 已连」，无需在 APP 内再次配对（手机蓝牙可同时连手柄和 HC-04）。")
        }
        AlertDialog.Builder(this)
            .setTitle("连接 Xbox 手柄")
            .setMessage(guide)
            .setPositiveButton("打开系统蓝牙设置") { _, _ -> openBluetoothSettings() }
            .setNeutralButton("查看键位") { _, _ -> showGamepadHelpDialog() }
            .setNegativeButton("关闭", null)
            .show()
    }

    private fun showGamepadHelpDialog() {
        val msg = buildString {
            if (isGamepadConnected) {
                append("已连接：${gamepadDeviceName ?: "Xbox 手柄"}\n\n")
            }
            append("【单机防守模式（主页）】\n")
            append("• 左摇杆 / 十字键：移动屏幕光标 / 切换菜单按钮\n")
            append("• A：确认（开局 / 选格建塔 / 升级 / 锁障碍）\n")
            append("• B：取消 / 关闭弹窗 / 隐藏光标\n")
            append("• X：拆塔 / 切换障碍集火\n")
            append("• Y：快速升级光标处炮塔\n")
            append("• Menu (☰)：暂停/继续 · View/LB/RB：倍速\n\n")
            append("【90s 双人对抗模式（战场页）】\n")
            append("• A：派普通怪（20⚡） / 结算时再来一局\n")
            append("• X：派敏捷怪（35⚡）\n")
            append("• Y：派重甲 Boss（60⚡）\n")
            append("• B：返回主页 · Menu：暂停 · View/LB/RB：倍速")
        }
        AlertDialog.Builder(this)
            .setTitle("Xbox 手柄键位说明")
            .setMessage(msg)
            .setPositiveButton("知道了", null)
            .setNeutralButton("系统蓝牙设置") { _, _ -> openBluetoothSettings() }
            .show()
    }

    private fun setupBattleScreen() = with(binding.screenBattle) {
        btnBattleBack.setOnClickListener { showScreen(Screen.HOME, animate = true) }
        btnBattlePause.setOnClickListener { sendAction("P", "/p", "已切换暂停 / 继续") }
        btnBattleSpeed.setOnClickListener { sendAction("X", "/x", "已切换 1× / 2× 倍速") }
        btnBattleRestart.setOnClickListener {
            sendAction("M1", "/m?v=1", "已重新开始 90s 对抗")
        }
        btnResultReplay.setOnClickListener {
            sendAction("M1", "/m?v=1", "新一局对抗开始！")
        }
        barBattleTicker.setOnClickListener { showLogBottomSheet() }
        ivBattleCarrot.setOnClickListener { bounceView(it, 1.12f) }
    }

    private fun setupBackNavigation() {
        onBackPressedDispatcher.addCallback(this, object : OnBackPressedCallback(true) {
            override fun handleOnBackPressed() {
                when (currentScreen) {
                    Screen.BATTLE -> showScreen(Screen.HOME, animate = true)
                    Screen.HOME -> {
                        if (isTransportReady()) {
                            binding.screenHome.pillConnStatus.performClick()
                        } else {
                            showScreen(Screen.CONNECT, animate = true)
                        }
                    }
                    Screen.CONNECT -> finish()
                }
            }
        })
    }

    private fun bindMonsterCardsStatic() {
        MonsterInfo.ALL.forEachIndexed { idx, info ->
            val card = monsterCards[idx]
            val accent = ContextCompat.getColor(this, info.accentColorRes)

            card.boxAvatar.setBackgroundResource(info.avatarBgRes)
            card.ivMonSprite.setImageResource(info.spriteRes)
            card.tvMonName.text = info.name
            card.tvMonRole.text = info.roleBadge
            card.tvMonRole.setTextColor(accent)
            card.tvMonRole.backgroundTintList =
                ColorStateList.valueOf(ContextCompat.getColor(this, info.tintColorRes))
            card.pbStatSpd.progress = info.speedRating
            card.tvStatSpdVal.text = info.speedText
            card.tvStatMeta.text = "咬-${info.carrotDamage}血 · 赏+${info.killGold}金"
            card.tvStatTrait.text = info.specialTrait
            card.tvDeployCost.text = "⚡${info.energyCost}"

            card.areaInfo.setOnClickListener {
                bounceView(card.ivMonSprite, 1.14f)
                showMonsterDetailSheet(info)
            }
            card.btnDeploy.setOnClickListener {
                deployMonster(info, card.ivMonSprite, card.btnDeploy)
            }
        }
    }

    private fun beginConnect(mode: TransportMode) {
        transportMode = mode
        if (mode == TransportMode.WIFI) {
            btManager.disconnect()
            setConnectingUi(true, "正在连接 CarrotTD_AP (192.168.4.1)...")
            wifiClient.start()
            return
        }

        if (!ensureBluetoothPermissions(mode)) return
        if (!btManager.isBluetoothEnabled()) {
            toast("请先打开手机蓝牙开关")
            return
        }

        if (mode == TransportMode.SPP) {
            showPairedDeviceDialog()
        } else {
            showBleScanDialog()
        }
    }

    private fun disconnectAll() {
        btManager.disconnect()
        wifiClient.stop()
        wifiOnline = false
        connectedLabel = "未连接"
        updateConnectionBadges()
    }

    private fun isTransportReady(): Boolean {
        return when (transportMode) {
            TransportMode.WIFI -> wifiOnline
            TransportMode.SPP, TransportMode.BLE -> btManager.isConnected
        }
    }

    private fun sendSilentCommand(btCmd: String, wifiPath: String) {
        if (!isTransportReady()) return
        if (transportMode == TransportMode.WIFI) {
            wifiClient.request(wifiPath, silent = true)
        } else {
            btManager.sendCommand(btCmd)
        }
    }

    private fun sendAction(btCmd: String, wifiPath: String, okTip: String) {
        if (!isTransportReady()) {
            toast("请先连接开发板")
            return
        }
        if (transportMode == TransportMode.WIFI) {
            wifiClient.request(wifiPath, silent = false)
        } else {
            btManager.sendCommand(btCmd)
        }
        binding.screenBattle.tvBattleTicker.text = "已发送：$okTip"
        toast(okTip)
    }

    private fun deployMonster(info: MonsterInfo, spriteView: View?, btnView: View?) {
        if (!isTransportReady()) {
            toast("请先连接开发板")
            return
        }
        if (!lastSnap.isVsMode) {
            toast("正在开启 90s 对抗模式，请稍候再派兵")
            sendAction("M1", "/m?v=1", "开启 90s 联机对抗")
            return
        }
        if (lastSnap.state != 0) {
            toast("当前非对战进行状态（${lastSnap.stateLabel}）")
            return
        }
        if (lastSnap.energy < info.energyCost) {
            val need = info.energyCost - lastSnap.energy
            toast("进攻能量不足，还差 $need ⚡")
            return
        }

        spriteView?.let { bounceView(it, 1.24f) }
        btnView?.let {
            it.performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY)
            bounceView(it, 0.90f)
        }

        if (transportMode == TransportMode.WIFI) {
            wifiClient.request(info.wifiPath, silent = false)
        } else {
            btManager.sendCommand(info.command)
        }
        binding.screenBattle.tvBattleTicker.text = "已派出 ${info.name}（-${info.energyCost}⚡）"
    }

    private fun showScreen(target: Screen, animate: Boolean) {
        if (currentScreen == target && animate) return
        val views = mapOf(
            Screen.CONNECT to binding.screenConnect.root,
            Screen.HOME to binding.screenHome.root,
            Screen.BATTLE to binding.screenBattle.root
        )
        val oldView = views[currentScreen]
        val newView = views[target] ?: return
        val forward = target.ordinal >= currentScreen.ordinal
        currentScreen = target

        if (!animate || oldView == null || oldView === newView) {
            views.forEach { (s, v) ->
                v.alpha = 1f
                v.translationX = 0f
                v.visibility = if (s == target) View.VISIBLE else View.GONE
            }
            return
        }

        val shift = (resources.displayMetrics.density * 32f) * (if (forward) 1f else -1f)
        newView.alpha = 0f
        newView.translationX = shift
        newView.visibility = View.VISIBLE
        newView.animate()
            .alpha(1f)
            .translationX(0f)
            .setDuration(240L)
            .setInterpolator(AccelerateDecelerateInterpolator())
            .start()

        oldView.animate()
            .alpha(0f)
            .translationX(-shift * 0.5f)
            .setDuration(180L)
            .withEndAction {
                if (currentScreen != views.entries.firstOrNull { it.value === oldView }?.key) {
                    oldView.visibility = View.GONE
                    oldView.alpha = 1f
                    oldView.translationX = 0f
                }
            }
            .start()
    }

    private fun setConnectingUi(show: Boolean, msg: String = "正在连接开发板...") {
        binding.screenConnect.layoutConnecting.visibility = if (show) View.VISIBLE else View.GONE
        binding.screenConnect.tvConnectingMsg.text = msg
    }

    private fun updateConnectionBadges() {
        val dotRes = if (isTransportReady()) R.drawable.bg_dot_on else R.drawable.bg_dot_off
        binding.screenHome.viewHomeDot.setBackgroundResource(dotRes)
        binding.screenHome.tvHomeConnLabel.text = connectedLabel
        binding.screenBattle.viewBattleDot.setBackgroundResource(dotRes)
    }

    private fun renderSnap(d: GameSnap) {
        val hpDropped = d.hp < prevHp
        prevHp = d.hp
        lastSnap = d

        val carrotRes = GameSnap.carrotDrawableForHp(d.hp)
        val safeHp = d.hp.coerceIn(0, 10)
        val safeWave = d.wave.coerceIn(1, 10)

        // Home screen updates
        with(binding.screenHome) {
            ivHomeCarrot.setImageResource(carrotRes)
            tvHomeStateBadge.text = d.stateLabel
            tvHomeHp.text = "$safeHp / 10"
            pbHomeHp.progress = safeHp
            tvHomeGold.text = d.gold.toString()
            tvHomeWave.text = "第 $safeWave 波"
            tvHomeKills.text = d.kills.toString()
            btnHomeSpeed.text = "${d.speedMult}× 倍速"
            tvVsEntryTag.text = if (d.isVsActive) "激战中 · 返回 ›" else "进入战场 ›"
            if (d.volume in 0..100 && !isDraggingVolume &&
                SystemClock.uptimeMillis() >= volumeLockUntilMs
            ) {
                if (sbHomeVolume.progress != d.volume) {
                    sbHomeVolume.progress = d.volume
                }
                updateVolumeUi(d.volume)
                if (d.volume > 0) {
                    lastNonZeroVolume = d.volume
                }
            }
        }

        // Battle screen updates
        with(binding.screenBattle) {
            ivBattleCarrot.setImageResource(carrotRes)
            if (hpDropped && currentScreen == Screen.BATTLE) {
                shakeView(ivBattleCarrot)
            }
            tvBattleHp.text = "萝卜 $safeHp/10"
            pbBattleHp.progress = safeHp
            tvBattleState.text = d.stateLabel
            tvBattleGold.text = d.gold.toString()
            tvBattleKills.text = "击杀 ${d.kills}"
            tvBattleTime.text = if (d.isVsMode) "${d.timeLeft}s" else "${safeWave}/10"
            tvBattleWave.text = "第 $safeWave 波"
            btnBattleSpeed.text = "${d.speedMult}×"
            btnBattlePause.text = if (d.state == 1) "继续" else "暂停"

            tvBattleEnergy.text = "${d.energy} / 100"
            animateProgress(pbBattleEnergy, d.energy.coerceIn(0, 100))

            if (d.isRoundOver) {
                bannerResult.visibility = View.VISIBLE
                tvResultMsg.text = if (d.state == 3) "进攻胜利！萝卜已被啃光" else "时间到，防守方守住了萝卜！"
            } else {
                bannerResult.visibility = View.GONE
            }

            tvWaveScaleTip.text = "血量按第${safeWave}波计算"
        }

        // Update monster cards wave HP & deploy availability
        val canFight = d.isVsActive
        MonsterInfo.ALL.forEachIndexed { idx, info ->
            val card = monsterCards[idx]
            if (safeWave != lastWaveRendered) {
                val hpNow = info.hpForWave(safeWave)
                val bossMax = MonsterInfo.ALL[2].hpForWave(safeWave).coerceAtLeast(1)
                card.tvStatHpVal.text = "$hpNow HP"
                card.pbStatHp.progress = ((hpNow * 100) / bossMax).coerceIn(18, 100)
            }

            val enoughEnergy = d.energy >= info.energyCost
            val enabled = canFight && enoughEnergy
            if (enabled) {
                card.btnDeploy.setBackgroundResource(info.deployBgRes)
                card.tvDeployCost.setTextColor(0xFFFFFFFF.toInt())
                card.tvDeployLabel.setTextColor(0xFFFFFFFF.toInt())
                card.tvDeployLabel.text = "派兵"
                card.cardRoot.alpha = 1.0f
            } else {
                card.btnDeploy.setBackgroundResource(R.drawable.bg_btn_deploy_disabled)
                val muted = ContextCompat.getColor(this, R.color.btn_disabled_text)
                card.tvDeployCost.setTextColor(muted)
                card.tvDeployLabel.setTextColor(muted)
                card.tvDeployLabel.text = when {
                    !d.isVsMode -> "待开战"
                    d.state != 0 -> d.stateLabel
                    else -> "差${info.energyCost - d.energy}⚡"
                }
                card.cardRoot.alpha = if (d.isVsActive) 0.90f else 0.78f
            }
        }
        lastWaveRendered = safeWave
    }

    private fun showMonsterDetailSheet(info: MonsterInfo) {
        val dialog = BottomSheetDialog(this, R.style.Theme_CarrotTD_BottomSheet)
        val sheet = DialogMonsterDetailBinding.inflate(layoutInflater)
        dialog.setContentView(sheet.root)

        val safeWave = lastSnap.wave.coerceIn(1, 10)
        val hpNow = info.hpForWave(safeWave)
        val hpMax = info.hpForWave(10)
        val accent = ContextCompat.getColor(this, info.accentColorRes)

        sheet.boxDetailAvatar.setBackgroundResource(info.avatarBgRes)
        sheet.ivDetailSprite.setImageResource(info.spriteRes)
        sheet.tvDetailRole.text = info.roleBadge
        sheet.tvDetailRole.setTextColor(accent)
        sheet.tvDetailRole.backgroundTintList =
            ColorStateList.valueOf(ContextCompat.getColor(this, info.tintColorRes))
        sheet.tvDetailName.text = info.name
        sheet.tvDetailSubtitle.text = info.subtitle
        sheet.tvDetailEnergy.text = "${info.energyCost} ⚡"
        sheet.tvDetailHp.text = "$hpNow HP"
        sheet.tvDetailHpLabel.text = "第${safeWave}波血量"
        sheet.tvDetailSpeed.text = info.speedText
        sheet.tvDetailDmg.text = "-${info.carrotDamage} HP"
        sheet.tvDetailGold.text = "+${info.killGold} 金"
        sheet.tvDetailResist.text = info.slowResist
        sheet.tvDetailFormula.text = "成长公式：${info.hpFormulaText}（第10波 ${hpMax} HP）"
        sheet.tvDetailTactic.text = info.tacticTip

        val canAfford = isTransportReady() && lastSnap.isVsActive && lastSnap.energy >= info.energyCost
        sheet.btnDetailDeploy.text = if (canAfford) {
            "立即派出 · ${info.name}（${info.energyCost}⚡）"
        } else {
            when {
                !isTransportReady() -> "请先连接开发板"
                !lastSnap.isVsMode -> "请先开始 90s 对抗模式"
                lastSnap.state != 0 -> "当前${lastSnap.stateLabel}"
                else -> "能量不足（差 ${info.energyCost - lastSnap.energy}⚡）"
            }
        }
        sheet.btnDetailDeploy.backgroundTintList = ColorStateList.valueOf(
            if (canAfford) accent else ContextCompat.getColor(this, R.color.btn_disabled_bg)
        )
        sheet.btnDetailDeploy.setTextColor(
            if (canAfford) 0xFFFFFFFF.toInt() else ContextCompat.getColor(this, R.color.btn_disabled_text)
        )

        sheet.btnDetailDeploy.setOnClickListener {
            dialog.dismiss()
            deployMonster(info, null, null)
        }

        dialog.show()
    }

    private fun showLogBottomSheet() {
        val dialog = BottomSheetDialog(this, R.style.Theme_CarrotTD_BottomSheet)
        val sheet = DialogLogSheetBinding.inflate(layoutInflater)
        activeLogSheetBinding = sheet
        dialog.setContentView(sheet.root)
        sheet.tvSheetLog.text = if (logLines.isEmpty()) "暂无日志" else logLines.joinToString("\n")
        sheet.btnSheetClearLog.setOnClickListener {
            logLines.clear()
            sheet.tvSheetLog.text = "已清空"
        }
        dialog.setOnDismissListener { activeLogSheetBinding = null }
        dialog.show()
    }

    @SuppressLint("MissingPermission")
    private fun showPairedDeviceDialog() {
        val devices = btManager.getPairedDevicesSorted()
        val labels = devices.map { "${it.name ?: "未命名设备"}\n${it.address}" }.toTypedArray()
        AlertDialog.Builder(this)
            .setTitle("选择已配对设备（SPP）")
            .setItems(labels) { _, which ->
                val dev = devices[which]
                setConnectingUi(true, "正在连接 ${dev.name ?: dev.address} (SPP)...")
                btManager.connectSpp(dev)
            }
            .setNegativeButton("取消", null)
            .show()
    }

    @SuppressLint("MissingPermission")
    private fun showBleScanDialog() {
        val foundDevices = mutableListOf<BluetoothDevice>()
        val foundLabels = mutableListOf<String>()
        val seenAddr = hashSetOf<String>()
        val listAdapter = ArrayAdapter(this, android.R.layout.simple_list_item_1, foundLabels)

        val dialog = AlertDialog.Builder(this)
            .setTitle("扫描 BLE 设备（点击连接）")
            .setAdapter(listAdapter) { d, which ->
                btManager.stopBleScan()
                d.dismiss()
                if (which in foundDevices.indices) {
                    val dev = foundDevices[which]
                    setConnectingUi(true, "正在连接 ${dev.name ?: dev.address} (BLE)...")
                    btManager.connectBle(dev)
                }
            }
            .setNegativeButton("停止扫描") { _, _ -> btManager.stopBleScan() }
            .setOnDismissListener { btManager.stopBleScan() }
            .create()

        dialog.show()

        btManager.startBleScan { dev, rssi ->
            val name = dev.name
            if (name.isNullOrBlank() || !btManager.isTargetHc04Device(name)) return@startBleScan
            if (seenAddr.add(dev.address)) {
                foundDevices.add(dev)
                foundLabels.add("$name  (${rssi}dBm)\n${dev.address}")
                listAdapter.notifyDataSetChanged()
            }
        }

        uiHandler.postDelayed({ btManager.stopBleScan() }, 10000L)
    }

    private fun ensureBluetoothPermissions(mode: TransportMode): Boolean {
        val needed = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
            arrayOf(
                Manifest.permission.BLUETOOTH_SCAN,
                Manifest.permission.BLUETOOTH_CONNECT
            )
        } else {
            arrayOf(Manifest.permission.ACCESS_FINE_LOCATION)
        }
        val missing = needed.filter {
            ContextCompat.checkSelfPermission(this, it) != PackageManager.PERMISSION_GRANTED
        }
        if (missing.isNotEmpty()) {
            pendingMode = mode
            permLauncher.launch(missing.toTypedArray())
            return false
        }
        return true
    }

    private fun startCarrotFloatAnim() {
        val dpShift = resources.displayMetrics.density * 7f
        floatAnimator = ObjectAnimator.ofFloat(
            binding.screenConnect.ivConnectCarrot, "translationY", -dpShift, dpShift
        ).apply {
            duration = 1700L
            repeatMode = ValueAnimator.REVERSE
            repeatCount = ValueAnimator.INFINITE
            interpolator = AccelerateDecelerateInterpolator()
            start()
        }
    }

    private fun bounceView(view: View, peak: Float = 1.10f) {
        view.animate().cancel()
        view.animate()
            .scaleX(peak)
            .scaleY(peak)
            .setDuration(90L)
            .withEndAction {
                view.animate()
                    .scaleX(1f)
                    .scaleY(1f)
                    .setDuration(180L)
                    .setInterpolator(OvershootInterpolator(2.2f))
                    .start()
            }
            .start()
    }

    private fun shakeView(view: View) {
        val dx = resources.displayMetrics.density * 7f
        ObjectAnimator.ofFloat(view, "translationX", 0f, -dx, dx, -dx * 0.6f, dx * 0.6f, 0f).apply {
            duration = 320L
            start()
        }
    }

    private fun animateProgress(bar: android.widget.ProgressBar, target: Int) {
        val current = bar.progress
        if (current == target) return
        ObjectAnimator.ofInt(bar, "progress", current, target).apply {
            duration = 220L
            interpolator = AccelerateDecelerateInterpolator()
            start()
        }
    }

    private fun appendLog(msg: String) {
        val stamp = timeFmt.format(Date())
        logLines.addLast("[$stamp] $msg")
        while (logLines.size > 40) {
            logLines.removeFirst()
        }
        activeLogSheetBinding?.tvSheetLog?.text = logLines.joinToString("\n")
        if (currentScreen == Screen.BATTLE && !msg.startsWith("TX")) {
            binding.screenBattle.tvBattleTicker.text = msg
        }
    }

    private fun toast(msg: String) {
        Toast.makeText(this, msg, Toast.LENGTH_SHORT).show()
    }
}
