package com.yehuo.carrottd

import android.annotation.SuppressLint
import android.bluetooth.BluetoothAdapter
import android.bluetooth.BluetoothDevice
import android.bluetooth.BluetoothGatt
import android.bluetooth.BluetoothGattCallback
import android.bluetooth.BluetoothGattCharacteristic
import android.bluetooth.BluetoothGattDescriptor
import android.bluetooth.BluetoothManager
import android.bluetooth.BluetoothProfile
import android.bluetooth.BluetoothSocket
import android.bluetooth.le.ScanCallback
import android.bluetooth.le.ScanResult
import android.content.Context
import android.os.Build
import android.os.Handler
import android.os.Looper
import java.io.IOException
import java.io.InputStream
import java.io.OutputStream
import java.nio.charset.StandardCharsets
import java.util.UUID
import java.util.concurrent.Executors

/**
 * 汇承 HC-04D（SPP + BLE 5.0 双模）蓝牙串口管理类：
 * - SPP 通道：标准串口 UUID (00001101-...)，适合已配对的 HC-04 / HC-04D
 * - BLE 通道：自动识别 HC-04D 常用 FFE0/FFE1、FFF0/FFF1/FFF2 或任意可读写透传特征值
 */
class Hc04BluetoothManager(
    private val context: Context,
    private val listener: Listener
) {
    interface Listener {
        fun onConnected(deviceName: String, channel: String)
        fun onDisconnected(reason: String)
        fun onLineReceived(line: String)
        fun onLog(msg: String)
    }

    companion object {
        private val SPP_UUID: UUID = UUID.fromString("00001101-0000-1000-8000-00805F9B34FB")
        private val CCCD_UUID: UUID = UUID.fromString("00002902-0000-1000-8000-00805f9b34fb")
        private val HC_NOTIFY_HINTS = setOf("0000ffe1", "0000fff1", "6e400003")
        private val HC_WRITE_HINTS = setOf("0000ffe1", "0000ffe2", "0000fff2", "6e400002")
    }

    private val mainHandler = Handler(Looper.getMainLooper())
    private val sppReadExecutor = Executors.newSingleThreadExecutor()
    private val sppWriteExecutor = Executors.newSingleThreadExecutor()

    private val adapter: BluetoothAdapter?
        get() = (context.getSystemService(Context.BLUETOOTH_SERVICE) as? BluetoothManager)?.adapter

    // SPP state
    @Volatile private var sppSocket: BluetoothSocket? = null
    @Volatile private var sppOut: OutputStream? = null
    @Volatile private var sppRunning = false

    // BLE state
    private var bleGatt: BluetoothGatt? = null
    private var bleWriteChar: BluetoothGattCharacteristic? = null
    private var bleScanCallback: ScanCallback? = null
    private val bleRxBuf = StringBuilder()

    @Volatile var isConnected: Boolean = false
        private set

    fun isBluetoothEnabled(): Boolean = adapter?.isEnabled == true

    fun isTargetHc04Device(name: String?): Boolean {
        val n = name?.trim()?.uppercase() ?: return false
        return n == "HC-04" || n == "HC-04D" || n.startsWith("HC-04") || n.startsWith("HC04")
    }

    @SuppressLint("MissingPermission")
    fun getPairedDevicesSorted(): List<BluetoothDevice> {
        val paired = adapter?.bondedDevices?.toList().orEmpty()
        return paired
            .filter { isTargetHc04Device(it.name) }
            .sortedBy { (it.name ?: "").uppercase() }
    }

    @SuppressLint("MissingPermission")
    fun connectSpp(device: BluetoothDevice) {
        disconnect()
        val devName = device.name ?: device.address
        postLog("正在通过 SPP 连接 $devName ...")

        sppReadExecutor.execute {
            try {
                adapter?.cancelDiscovery()
                val sock = device.createRfcommSocketToServiceRecord(SPP_UUID)
                sock.connect()
                sppSocket = sock
                sppOut = sock.outputStream
                sppRunning = true
                isConnected = true
                mainHandler.post { listener.onConnected(devName, "SPP") }
                readSppLoop(sock, sock.inputStream)
            } catch (e: IOException) {
                closeSppQuietly()
                isConnected = false
                mainHandler.post {
                    listener.onDisconnected("SPP 连接失败: ${e.message ?: "请确认模块已通电且已配对"}")
                }
            }
        }
    }

    private fun readSppLoop(sock: BluetoothSocket, input: InputStream) {
        val buf = ByteArray(256)
        val lineBuf = StringBuilder()
        try {
            while (sppRunning) {
                val n = input.read(buf)
                if (n <= 0) break
                val chunk = String(buf, 0, n, StandardCharsets.UTF_8)
                for (ch in chunk) {
                    if (ch == '\n' || ch == '\r') {
                        if (lineBuf.isNotEmpty()) {
                            val line = lineBuf.toString()
                            lineBuf.setLength(0)
                            mainHandler.post { listener.onLineReceived(line) }
                        }
                    } else if (lineBuf.length < 512) {
                        lineBuf.append(ch)
                    } else {
                        lineBuf.setLength(0)
                    }
                }
            }
        } catch (_: IOException) {
            // Normal on disconnect
        } finally {
            val wasRunning = sppRunning && (sppSocket === sock)
            if (sppSocket === sock) {
                closeSppQuietly()
                isConnected = false
            } else {
                try { sock.close() } catch (_: Exception) {}
            }
            if (wasRunning) {
                mainHandler.post { listener.onDisconnected("SPP 蓝牙连接已断开") }
            }
        }
    }

    @SuppressLint("MissingPermission")
    fun startBleScan(onFound: (BluetoothDevice, Int) -> Unit) {
        stopBleScan()
        val scanner = adapter?.bluetoothLeScanner
        if (scanner == null) {
            postLog("无法启动 BLE 扫描（请确认蓝牙已打开）")
            return
        }
        val cb = object : ScanCallback() {
            override fun onScanResult(callbackType: Int, result: ScanResult) {
                val dev = result.device ?: return
                mainHandler.post { onFound(dev, result.rssi) }
            }
        }
        bleScanCallback = cb
        scanner.startScan(cb)
        postLog("正在扫描周边 BLE 设备（HC-04D）...")
    }

    @SuppressLint("MissingPermission")
    fun stopBleScan() {
        val cb = bleScanCallback ?: return
        bleScanCallback = null
        try {
            adapter?.bluetoothLeScanner?.stopScan(cb)
        } catch (_: Exception) {
        }
    }

    @SuppressLint("MissingPermission")
    fun connectBle(device: BluetoothDevice) {
        stopBleScan()
        disconnect()
        val devName = device.name ?: device.address
        postLog("正在通过 BLE 连接 $devName ...")
        bleRxBuf.setLength(0)

        bleGatt = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.M) {
            device.connectGatt(context, false, gattCallback, BluetoothDevice.TRANSPORT_LE)
        } else {
            device.connectGatt(context, false, gattCallback)
        }
    }

    private val gattCallback = object : BluetoothGattCallback() {
        @SuppressLint("MissingPermission")
        override fun onConnectionStateChange(gatt: BluetoothGatt, status: Int, newState: Int) {
            if (newState == BluetoothProfile.STATE_CONNECTED) {
                postLog("BLE 已建立连接，正在发现透传服务...")
                gatt.discoverServices()
            } else if (newState == BluetoothProfile.STATE_DISCONNECTED) {
                val wasConn = isConnected
                closeBleQuietly()
                isConnected = false
                mainHandler.post {
                    listener.onDisconnected(if (wasConn) "BLE 连接已断开" else "BLE 连接失败 (status=$status)")
                }
            }
        }

        @SuppressLint("MissingPermission")
        override fun onServicesDiscovered(gatt: BluetoothGatt, status: Int) {
            if (status != BluetoothGatt.GATT_SUCCESS) {
                disconnect()
                return
            }

            var notifyChar: BluetoothGattCharacteristic? = null
            var writeChar: BluetoothGattCharacteristic? = null

            for (service in gatt.services) {
                for (ch in service.characteristics) {
                    val uuidPrefix = ch.uuid.toString().lowercase().take(8)
                    val props = ch.properties
                    val canNotify = (props and BluetoothGattCharacteristic.PROPERTY_NOTIFY) != 0 ||
                        (props and BluetoothGattCharacteristic.PROPERTY_INDICATE) != 0
                    val canWrite = (props and BluetoothGattCharacteristic.PROPERTY_WRITE) != 0 ||
                        (props and BluetoothGattCharacteristic.PROPERTY_WRITE_NO_RESPONSE) != 0

                    if (canNotify && (notifyChar == null || uuidPrefix in HC_NOTIFY_HINTS)) {
                        notifyChar = ch
                    }
                    if (canWrite && (writeChar == null || uuidPrefix in HC_WRITE_HINTS)) {
                        writeChar = ch
                    }
                }
            }

            if (writeChar == null) {
                postLog("未找到可写透传特征值，已断开")
                disconnect()
                return
            }

            bleWriteChar = writeChar
            if (notifyChar != null) {
                enableNotification(gatt, notifyChar)
            }
            isConnected = true
            val devName = gatt.device?.name ?: gatt.device?.address ?: "BLE"
            mainHandler.post { listener.onConnected(devName, "BLE") }
        }

        @Deprecated("Deprecated in API 33")
        override fun onCharacteristicChanged(
            gatt: BluetoothGatt,
            characteristic: BluetoothGattCharacteristic
        ) {
            @Suppress("DEPRECATION")
            val bytes = characteristic.value ?: return
            handleBleIncoming(bytes)
        }

        override fun onCharacteristicChanged(
            gatt: BluetoothGatt,
            characteristic: BluetoothGattCharacteristic,
            value: ByteArray
        ) {
            handleBleIncoming(value)
        }
    }

    @SuppressLint("MissingPermission")
    @Suppress("DEPRECATION")
    private fun enableNotification(gatt: BluetoothGatt, ch: BluetoothGattCharacteristic) {
        gatt.setCharacteristicNotification(ch, true)
        val desc: BluetoothGattDescriptor? = ch.getDescriptor(CCCD_UUID)
        if (desc != null) {
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
                gatt.writeDescriptor(desc, BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE)
            } else {
                desc.value = BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE
                gatt.writeDescriptor(desc)
            }
        }
    }

    private fun handleBleIncoming(bytes: ByteArray) {
        val text = String(bytes, StandardCharsets.UTF_8)
        synchronized(bleRxBuf) {
            for (ch in text) {
                if (ch == '\n' || ch == '\r') {
                    if (bleRxBuf.isNotEmpty()) {
                        val line = bleRxBuf.toString()
                        bleRxBuf.setLength(0)
                        mainHandler.post { listener.onLineReceived(line) }
                    }
                } else if (bleRxBuf.length < 512) {
                    bleRxBuf.append(ch)
                } else {
                    bleRxBuf.setLength(0)
                }
            }
        }
    }

    @SuppressLint("MissingPermission")
    @Suppress("DEPRECATION")
    fun sendCommand(cmd: String) {
        val payload = (cmd.trim() + "\n").toByteArray(StandardCharsets.UTF_8)
        val out = sppOut
        if (sppRunning && out != null) {
            sppWriteExecutor.execute {
                try {
                    out.write(payload)
                    out.flush()
                    postLog("TX(SPP) -> ${cmd.trim()}")
                } catch (e: IOException) {
                    postLog("SPP 发送失败: ${e.message}")
                    disconnect()
                }
            }
            return
        }

        val gatt = bleGatt
        val ch = bleWriteChar
        if (gatt != null && ch != null && isConnected) {
            val writeType = if ((ch.properties and BluetoothGattCharacteristic.PROPERTY_WRITE_NO_RESPONSE) != 0) {
                BluetoothGattCharacteristic.WRITE_TYPE_NO_RESPONSE
            } else {
                BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT
            }
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
                gatt.writeCharacteristic(ch, payload, writeType)
            } else {
                ch.writeType = writeType
                ch.value = payload
                gatt.writeCharacteristic(ch)
            }
            postLog("TX(BLE) -> ${cmd.trim()}")
        }
    }

    fun disconnect() {
        stopBleScan()
        sppRunning = false
        closeSppQuietly()
        closeBleQuietly()
        isConnected = false
    }

    private fun closeSppQuietly() {
        sppRunning = false
        try { sppOut?.close() } catch (_: Exception) {}
        try { sppSocket?.close() } catch (_: Exception) {}
        sppOut = null
        sppSocket = null
    }

    @SuppressLint("MissingPermission")
    private fun closeBleQuietly() {
        try { bleGatt?.disconnect() } catch (_: Exception) {}
        try { bleGatt?.close() } catch (_: Exception) {}
        bleGatt = null
        bleWriteChar = null
    }

    private fun postLog(msg: String) {
        mainHandler.post { listener.onLog(msg) }
    }
}
