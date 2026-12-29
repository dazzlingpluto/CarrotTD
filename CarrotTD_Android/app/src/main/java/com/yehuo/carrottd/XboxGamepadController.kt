package com.yehuo.carrottd

import android.content.Context
import android.hardware.input.InputManager
import android.os.Handler
import android.os.Looper
import android.os.SystemClock
import android.view.InputDevice
import android.view.KeyEvent
import android.view.MotionEvent
import kotlin.math.abs

/**
 * Xbox / 标准蓝牙 HID 游戏手柄控制器：
 * - 监听物理手柄插拔状态（InputManager.InputDeviceListener）
 * - 统一处理 DPAD 按键、AXIS_HAT 十字键、左摇杆（AXIS_X/AXIS_Y）连发
 * - 拦截已映射的按键与摇杆事件，防止系统控件抢占焦点或误触返回键
 */
class XboxGamepadController(
    context: Context,
    private val onAction: (Action) -> Unit,
    private val onConnectionChanged: (connected: Boolean, deviceName: String?) -> Unit
) {
    enum class Direction { NEUTRAL, UP, DOWN, LEFT, RIGHT }

    enum class Action {
        UP, DOWN, LEFT, RIGHT,
        A, B, X, Y,
        PAUSE, SPEED
    }

    companion object {
        private const val HAT_THRESHOLD = 0.5f
        private const val STICK_DEADZONE = 0.55f
        private const val DEDUP_WINDOW_MS = 45L
        private const val REPEAT_INITIAL_DELAY_MS = 260L
        private const val REPEAT_INTERVAL_MS = 150L
    }

    private val inputManager = context.getSystemService(Context.INPUT_SERVICE) as InputManager
    private val handler = Handler(Looper.getMainLooper())
    private val connectedIds = LinkedHashSet<Int>()

    private var started = false
    private var activeMotionDir = Direction.NEUTRAL
    private var lastFiredDir = Direction.NEUTRAL
    private var lastDirFireMs = 0L
    private var lastDirFromKey = false

    private val repeatRunnable = object : Runnable {
        override fun run() {
            if (!started || activeMotionDir == Direction.NEUTRAL) return
            emitDirection(activeMotionDir, fromKey = false)
            handler.postDelayed(this, REPEAT_INTERVAL_MS)
        }
    }

    private val deviceListener = object : InputManager.InputDeviceListener {
        override fun onInputDeviceAdded(deviceId: Int) {
            refreshDevices()
        }

        override fun onInputDeviceRemoved(deviceId: Int) {
            refreshDevices()
        }

        override fun onInputDeviceChanged(deviceId: Int) {
            refreshDevices()
        }
    }

    fun start() {
        if (started) return
        started = true
        inputManager.registerInputDeviceListener(deviceListener, handler)
        refreshDevices()
    }

    fun stop() {
        if (!started) return
        started = false
        handler.removeCallbacks(repeatRunnable)
        activeMotionDir = Direction.NEUTRAL
        try {
            inputManager.unregisterInputDeviceListener(deviceListener)
        } catch (_: Exception) {
        }
    }

    private fun refreshDevices() {
        connectedIds.clear()
        var firstName: String? = null
        for (id in inputManager.inputDeviceIds) {
            val dev = inputManager.getInputDevice(id) ?: continue
            if (isGamepadDevice(dev)) {
                connectedIds.add(id)
                if (firstName == null) {
                    firstName = dev.name
                }
            }
        }
        onConnectionChanged(connectedIds.isNotEmpty(), firstName)
    }

    private fun isGamepadDevice(dev: InputDevice): Boolean {
        if (dev.id <= 0) return false
        val src = dev.sources
        val hasGamepad = (src and InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD
        val hasJoystick = (src and InputDevice.SOURCE_JOYSTICK) == InputDevice.SOURCE_JOYSTICK
        return hasGamepad || hasJoystick
    }

    private fun isGamepadEvent(source: Int, deviceId: Int): Boolean {
        val isGpSource = (source and InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD ||
            (source and InputDevice.SOURCE_JOYSTICK) == InputDevice.SOURCE_JOYSTICK
        if (isGpSource) return true
        val isDpad = (source and InputDevice.SOURCE_DPAD) == InputDevice.SOURCE_DPAD
        return isDpad && connectedIds.contains(deviceId)
    }

    fun handleKeyEvent(event: KeyEvent): Boolean {
        if (!isGamepadEvent(event.source, event.deviceId)) return false

        val mappedDir = when (event.keyCode) {
            KeyEvent.KEYCODE_DPAD_UP -> Direction.UP
            KeyEvent.KEYCODE_DPAD_DOWN -> Direction.DOWN
            KeyEvent.KEYCODE_DPAD_LEFT -> Direction.LEFT
            KeyEvent.KEYCODE_DPAD_RIGHT -> Direction.RIGHT
            else -> null
        }

        if (mappedDir != null) {
            if (event.action == KeyEvent.ACTION_DOWN) {
                val now = SystemClock.uptimeMillis()
                val isDupFromHat = !lastDirFromKey &&
                    lastFiredDir == mappedDir &&
                    (now - lastDirFireMs) < DEDUP_WINDOW_MS
                val isTooFastRepeat = event.repeatCount > 0 &&
                    (now - lastDirFireMs) < REPEAT_INTERVAL_MS
                if (!isDupFromHat && !isTooFastRepeat) {
                    emitDirection(mappedDir, fromKey = true)
                }
            } else if (event.action == KeyEvent.ACTION_UP && activeMotionDir == mappedDir) {
                handler.removeCallbacks(repeatRunnable)
                activeMotionDir = Direction.NEUTRAL
            }
            return true
        }

        val mappedAction = when (event.keyCode) {
            KeyEvent.KEYCODE_BUTTON_A -> Action.A
            KeyEvent.KEYCODE_BUTTON_B -> Action.B
            KeyEvent.KEYCODE_BUTTON_X -> Action.X
            KeyEvent.KEYCODE_BUTTON_Y -> Action.Y
            KeyEvent.KEYCODE_BUTTON_START -> Action.PAUSE
            KeyEvent.KEYCODE_BUTTON_SELECT,
            KeyEvent.KEYCODE_BUTTON_L1,
            KeyEvent.KEYCODE_BUTTON_R1 -> Action.SPEED
            else -> null
        } ?: return false

        if (event.action == KeyEvent.ACTION_DOWN && event.repeatCount == 0) {
            onAction(mappedAction)
        }
        return true
    }

    fun handleMotionEvent(event: MotionEvent): Boolean {
        val isJoy = (event.source and InputDevice.SOURCE_JOYSTICK) == InputDevice.SOURCE_JOYSTICK ||
            (event.source and InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD
        if (!isJoy || event.action != MotionEvent.ACTION_MOVE) return false

        val hatX = event.getAxisValue(MotionEvent.AXIS_HAT_X)
        val hatY = event.getAxisValue(MotionEvent.AXIS_HAT_Y)
        val hatDir = axisToDirection(hatX, hatY, HAT_THRESHOLD)

        val newDir = if (hatDir != Direction.NEUTRAL) {
            hatDir
        } else {
            val stickX = event.getAxisValue(MotionEvent.AXIS_X)
            val stickY = event.getAxisValue(MotionEvent.AXIS_Y)
            axisToDirection(stickX, stickY, STICK_DEADZONE)
        }

        if (newDir == activeMotionDir) return true

        handler.removeCallbacks(repeatRunnable)
        activeMotionDir = newDir

        if (newDir != Direction.NEUTRAL) {
            val now = SystemClock.uptimeMillis()
            val isDupFromKey = lastDirFromKey &&
                lastFiredDir == newDir &&
                (now - lastDirFireMs) < DEDUP_WINDOW_MS
            if (!isDupFromKey) {
                emitDirection(newDir, fromKey = false)
            }
            handler.postDelayed(repeatRunnable, REPEAT_INITIAL_DELAY_MS)
        }
        return true
    }

    private fun axisToDirection(x: Float, y: Float, threshold: Float): Direction {
        val ax = abs(x)
        val ay = abs(y)
        if (ax < threshold && ay < threshold) return Direction.NEUTRAL
        return if (ax >= ay) {
            if (x < 0f) Direction.LEFT else Direction.RIGHT
        } else {
            if (y < 0f) Direction.UP else Direction.DOWN
        }
    }

    private fun emitDirection(dir: Direction, fromKey: Boolean) {
        val action = when (dir) {
            Direction.UP -> Action.UP
            Direction.DOWN -> Action.DOWN
            Direction.LEFT -> Action.LEFT
            Direction.RIGHT -> Action.RIGHT
            Direction.NEUTRAL -> return
        }
        lastFiredDir = dir
        lastDirFireMs = SystemClock.uptimeMillis()
        lastDirFromKey = fromKey
        onAction(action)
    }
}
