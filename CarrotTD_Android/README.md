# 保卫萝卜（CarrotTD）安卓手机端 APP

专为 **野火 STM32F103VET6 指南者开发板 + 汇承 HC-04D 双模蓝牙 + 板载 ESP8266 WiFi** 打造的原生 Android 进攻端遥控 APP（Kotlin + Material UI）。

## 支持的三种连接方式
1. **蓝牙 SPP（推荐，延迟最低）**：先在手机「设置 → 蓝牙」配对 `HC-04`（默认密码 `1234`），打开 APP 选 **蓝牙 SPP** → 点击设备秒连。
2. **蓝牙 BLE（无需系统配对）**：打开 APP 选 **蓝牙 BLE** → 自动扫描周边 `HC-04D` 蓝牙 5.0 透传通道直连。
3. **WiFi 热点直连**：手机连上开发板热点 `CarrotTD_AP`（密码 `12345678`），APP 选 **WiFi 热点** 即可直接与 `http://192.168.4.1` 通信。

## 如何编译安装 APK
1. 用 **Android Studio**（推荐 Iguana / Jellyfish 及以上，内置 JDK 17）直接打开本目录 `CarrotTD_Android`。
2. 等待 Gradle Sync 完成（已在 `settings.gradle` 和 `gradle-wrapper.properties` 中配置阿里云/腾讯云镜像源，国内下载更快）。
3. 数据线连接安卓手机（开启 USB 调试）点击 **Run ▶**，或在顶部菜单选 **Build → Build Bundle(s) / APK(s) → Build APK(s)** 生成安装包传到手机安装。

## HC-04D 硬件接线（指南者开发板 USART2）
- `HC-04D VCC` → 开发板 `5V`（右侧 `JP4` 最底行）
- `HC-04D GND` → 开发板 `GND`（右侧 `JP4` 倒数第 2 行）
- `HC-04D TXD` → 开发板 `A3`（`PA3 / USART2_RX`，右侧 `JP5`）
- `HC-04D RXD` → 开发板 `A2`（`PA2 / USART2_TX`，右侧 `JP5`）

## 串口通信协议（9600 bps，换行符 `\n` 结尾）
- **手机 → 开发板**：
  - `M1` / `M0`：开始 90s 双人对抗 / 切回单机模式
  - `S0` / `S1` / `S2`：派普通怪（20 能）/ 敏捷怪（35 能）/ 重甲 Boss（60 能）
  - `P`：暂停 / 继续
  - `X`：切换 1× / 2× 倍速
  - `Q`：立即查询状态
- **开发板 → 手机**（收到指令立刻返回，且每 800ms 自动推送一帧）：
  - `{"m":1,"st":0,"hp":10,"t":85,"en":64,"g":218,"w":2,"sp":1,"k":5}\n`
