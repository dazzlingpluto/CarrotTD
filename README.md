<div align="center">

# CarrotTD

**基于 STM32F103VET6 与 uC/OS-III 的嵌入式塔防游戏，支持 I2S 数字音频与手机端（蓝牙 SPP / BLE / WiFi）双人对抗。**

![MCU](https://img.shields.io/badge/MCU-STM32F103VET6%2072MHz-03234B?style=flat-square&logo=stmicroelectronics)
![RTOS](https://img.shields.io/badge/RTOS-uC%2FOS--III-1F6FEB?style=flat-square)
![Compiler](https://img.shields.io/badge/Keil-ARMCC%20V5.06-0091BD?style=flat-square)
![Audio](https://img.shields.io/badge/Audio-MAX98357A%20I2S%20ADPCM-F97316?style=flat-square)
![Android](https://img.shields.io/badge/Android-Kotlin%20%2B%20Material-3DDC84?style=flat-square&logo=android&logoColor=white)
![Multiplayer](https://img.shields.io/badge/1v1-BT%20SPP%2FBLE%20%2B%20WiFi-8B5CF6?style=flat-square)

[特性一览](#-核心特性) · [系统架构](#-系统架构) · [硬件接线](#-硬件平台与接线) · [快速上手](#-快速上手) · [目录结构](#-仓库目录结构) · [通信协议](#-双人对抗通信协议)

<br/>

<img src="CarrotTD_Art/sky_ui_map_towers/01_sky_map/04_level1_scene_preview.png" alt="CarrotTD Sky Level Preview" width="680"/>

</div>

---

## ✨ 核心特性

- **双模式塔防玩法**：支持 **10 波单机闯关** 与 **90 秒 1v1 双人对抗**（手机端积攒上限 100 的进攻能量并实时派怪）；内置 3 种防御塔（瓶子炮 / 冰冻星 / 大炮台，上限 20 座）、3 种怪物（普通 20 / 敏捷 35 / 重甲 Boss 60 能量，上限 16 只）、5 类可清除场景障碍（小云 / 大云 / 星球 / 彩虹 / 气球），并附带可跳过的 4 步交互新手引导与 `3-2-1-GO!` 开局倒计时徽章。
- **低内存脏格渲染引擎**：在无整屏帧缓冲（64 KB SRAM）的约束下，采用 `320×240` 横屏布局（`24 px` 顶部 HUD + `10×6` 可玩 `32×32` 网格 + `24 px` 底部装饰云边），配合 **2 KB 单瓦片缓冲局部脏格刷新**、浮动式建塔/升级/拆除菜单与 `52×60` 动态血量表情萝卜，降低闪烁并保持流畅帧率。
- **I2S 数字音频 + W25Q64 外置 BGM**：基于 `MAX98357A`（`I2S2` + DMA 双缓冲，`11,025 Hz`，每半缓冲 256 立体声帧）实现混音播放；内置 **17 段 4-bit IMA-ADPCM 音效** 于片内 Flash，并将 **3 首完整 BGM**（主界面 / 战斗 / 胜利）打包存储于板载 8 MB `W25Q64` 高 4 MB 分区（`0x00400000`，IEEE CRC32 校验）。同时保留 `PA8` 有源蜂鸣器 BSP 驱动。
- **三通道手机端 / 网页端对抗**：板端触屏防守，手机端通过原生 Android APP（[`CarrotTD_Android/`](CarrotTD_Android/README.md)）接入 **蓝牙 SPP**（低延迟）、**蓝牙 BLE 5.0**（免配对）或 **WiFi 热点**（ESP8266 SoftAP）；也可免安装直接用手机浏览器访问 `http://192.168.4.1`（[`CarrotTD_Web/`](CarrotTD_Web/index.html)）。
- **零动态内存 RTOS 架构**：基于 uC/OS-III 划分 8 个静态任务，全部对象池（塔 20 / 怪 16 / 子弹 24 / 特效 8 / 障碍 8）均静态分配，并提供 1 Hz CPU 占用率与 FPS 实时监控。

<details>
<summary>展开查看炮塔与萝卜血量状态美术资源</summary>

<br/>

| 炮塔总览 | 萝卜血量状态 |
| :---: | :---: |
| <img src="CarrotTD_Art/sky_ui_map_towers/towers_overview.png" alt="Towers Overview" width="420"/> | <img src="CarrotTD_Art/carrot_hp_states/hp_states_overview.png" alt="Carrot HP States" width="420"/> |

</details>

---

## 🏗️ 系统架构

```mermaid
flowchart LR
    T_IN["Task_Input (P5)<br/>触摸 / 按键"] -->|"Q_Input"| T_GAME["Task_GameLogic (P6)<br/>30 Hz 状态机"]
    T_WIFI["Task_WiFi (P10)<br/>ESP8266 AT / HTTP"] -->|"Q_Input"| T_GAME
    T_BT["Task_BT (P11)<br/>HC-04D SPP / BLE"] -->|"Q_Input"| T_GAME
    WEB["手机浏览器<br/>CarrotTD_Web"] -.->|"WiFi SoftAP"| T_WIFI
    APP["Android App<br/>Kotlin / Material"] -.->|"SPP / BLE / WiFi"| T_BT
    APP -.->|"HTTP"| T_WIFI
    T_GAME -->|"Sem_Render + Mutex"| T_REN["Task_Render (P7)<br/>脏格局部刷新"]
    T_GAME -->|"Audio API"| T_AUD["Task_Audio (P8)<br/>I2S2 DMA / ADPCM"]
    FLASH[("W25Q64<br/>BGM Pack")] --> T_AUD
    T_MON["Task_Monitor (P9)<br/>1 Hz FPS / CPU"] -.->|"Mutex_LCD"| T_REN
```

### uC/OS-III 任务划分（`CarrotTD_F103VE/User/APP/app_cfg.h`）

| 任务 | 优先级 | 栈大小（words / bytes） | 职责说明 |
| --- | :---: | :---: | --- |
| `Task_Start` | 2 | 128 / 512 B | 上电初始化外设、创建 IPC 与任务后退出 |
| `Task_Input` | 5 | 192 / 768 B | 采集 XPT2046 触控与 KEY1 / KEY2 按键事件 |
| `Task_GameLogic` | 6 | 384 / 1536 B | `33 ms`（~30 Hz）核心状态机、寻路、索敌与结算 |
| `Task_Render` | 7 | 384 / 1536 B | 持互斥量执行脏格合成与 FSMC 局部刷屏 |
| `Task_Audio` | 8 | 192 / 768 B | ADPCM 音效与 W25Q64 BGM 混音及 I2S2 DMA 供数 |
| `Task_Monitor` | 9 | 192 / 768 B | 1 Hz 统计 FPS 与 CPU 占用率（高于无线任务防饿死） |
| `Task_WiFi` | 10 | 384 / 1536 B | 驱动 ESP8266 SoftAP、HTTP 页面与派怪接口 |
| `Task_BT` | 11 | 256 / 1024 B | 驱动 HC-04D 蓝牙串口指令解析与 800 ms 状态推送 |

> 系统任务优先级（`os_cfg_app.h`）：`Tick=3`、`Tmr=4`、`Stat=14`、`Idle=31`。

### 固件资源占用（`CarrotTD_F103VE/BuildReport.txt`）

| 编译工具链 | `Code` | `RO-data` | `RW-data` | `ZI-data` | Flash 合计 | RAM 合计 | 编译结果 |
| --- | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| Keil ARMCC V5.06 update 7 | 70,048 B | 369,584 B | 460 B | 35,868 B | ~429.8 KB / 512 KB | ~35.5 KB / 64 KB | 0 Error(s), 0 Warning(s) |

---

## 🔌 硬件平台与接线

主控板：**野火 STM32F103VET6 指南者（WildFire Zhinanzhe）** — Cortex-M3 @ 72 MHz，512 KB Flash，64 KB SRAM，板载 8 MB `W25Q64`。

| 外设模块 | 总线 / 接口 | 引脚与接线 | 备注 |
| --- | --- | --- | --- |
| **3.2" TFT-LCD（ILI9341）** | FSMC Bank1 NORSRAM1 | `CS=PD7`, `DC=PD11`, `WR=PD5`, `RD=PD4`, `RST=PE1`, `BK=PD12`, `D0~D15` | CMD `0x60000000` / DATA `0x60020000` |
| **电阻触控（XPT2046）** | 模拟 SPI | `CS=PD13`, `CLK=PE0`, `MOSI=PE2`, `MISO=PE3`, `INT=PE4` | 低有效触发，支持校准 |
| **MAX98357A 数字功放** | I2S2（`JP3`） | `PB12 → LRC (WS)`, `PB13 → BCLK (CK)`, `PB15 → DIN (SD)`, `5V → VIN`, `GND → GND` | `GAIN`/`SD` 悬空；DMA 双缓冲 |
| **HC-04D 双模蓝牙** | USART2（`JP4`/`JP5`） | `VCC → 5V`, `GND → GND`, `TXD → PA3 (RX)`, `RXD → PA2 (TX)` | 9600 bps，支持 SPP / BLE 5.0 |
| **ESP8266 WiFi（板载）** | USART3 | `PB10 (TX) ↔ URX`, `PB11 (RX) ↔ UTX` | 需短接底板跳帽，保留 AT 固件 |
| **W25Q64 Flash（板载）** | SPI1 | 板载直连 | 高 4 MB（`0x00400000`）存 BGM 包 |
| **有源蜂鸣器（板载）** | GPIO | `PA8`（高电平发声） | 可选提示音驱动 |
| **按键 / RGB LED** | GPIO | `KEY1=PA0`, `KEY2=PC13`；LED `R=PB5`, `G=PB0`, `B=PB1` | 暂停、倍速、状态指示 |
| **调试 / BGM 烧录口** | USART1 | `PA9 / PA10`（板载 CH340） | 默认 115200 8N1 |

---

## 🚀 快速上手

### 1. 编译与烧录 STM32 固件

1. 安装 **Keil MDK-ARM** 与 **ARM Compiler V5.06**（以及 `Keil.STM32F1xx_DFP` 器件包）。
2. 打开工程：`CarrotTD_F103VE/Project/RVMDK/CarrotTD_F103VE.uvprojx`。
3. 点击 **Build** 编译（参考输出见 [`CarrotTD_F103VE/BuildReport.txt`](CarrotTD_F103VE/BuildReport.txt)），通过 ST-Link / DAP-Link 下载到开发板。

### 2. 重新生成音效与烧录 W25Q64 BGM（可选）

仓库已包含生成好的音效 C 数组与 `CarrotTD_BGM.bin`。如需从 [`CarrotTD_Audio/`](CarrotTD_Audio/audio_manifest.csv) 重新生成或写入外置 Flash（Windows 环境，依赖 `numpy`、`scipy`）：

```powershell
# 1) 生成 17 段片内 Flash 4-bit IMA-ADPCM 音效 (game_sfx_data.c/h)
python CarrotTD_F103VE/Tools/gen_sfx_adpcm.py

# 2) 打包 3 首完整 BGM 到 CarrotTD_F103VE/Tools/CarrotTD_BGM.bin
python CarrotTD_F103VE/Tools/gen_bgm_pack.py

# 3) 经 USART1 (默认 COM6, 115200 8N1) 写入板载 W25Q64 高 4 MB 分区
python CarrotTD_F103VE/Tools/upload_bgm.py --port COM6
```

### 3. 手机对抗端（Android APP / 网页版）

- **Android APP（推荐）**：
  - 直接安装预构建安装包：[`CarrotTD_Android/CarrotTD_Remote_v1.3.apk`](CarrotTD_Android/CarrotTD_Remote_v1.3.apk)
  - 或使用 Android Studio 打开 `CarrotTD_Android/` 自行构建，详见 [`CarrotTD_Android/README.md`](CarrotTD_Android/README.md)。
  - 支持 **蓝牙 SPP**（配对 `HC-04`，默认 PIN `1234`）、**蓝牙 BLE**（自动扫描 `HC-04D`）与 **WiFi 热点**（连接 `CarrotTD_AP`，密码 `12345678`）。
- **零安装网页版**：
  - 手机连接板载热点 `CarrotTD_AP`（密码 `12345678`），浏览器打开 `http://192.168.4.1` 即可派怪对抗。
  - 修改 [`CarrotTD_Web/index.html`](CarrotTD_Web/index.html) 后，运行 `python CarrotTD_Web/pack_to_c.py` 可重新生成嵌入式 C 头文件 `wifi_battle_html.h`。

---

## 📁 仓库目录结构

```text
CarrotTD/
├── CarrotTD_F103VE/          # STM32F103VET6 + uC/OS-III 固件工程
│   ├── Libraries/            # STM32F10x 标准外设库
│   ├── Project/RVMDK/        # Keil uVision5 工程文件
│   ├── Tools/                # 音效 ADPCM 转换、BGM 打包与串口烧录工具
│   └── User/
│       ├── APP/              # 多任务、游戏逻辑、脏格渲染、音频、WiFi/BT 对抗
│       ├── BSP/              # ILI9341/XPT2046、I2S2、W25Q64、HC-04D、ESP8266 等驱动
│       ├── uC-CPU/           # uC-CPU 端口
│       ├── uC-LIB/           # uC-LIB 基础库
│       └── uCOS-III/         # uC/OS-III 内核源码
├── CarrotTD_Android/         # Kotlin + Material 原生 Android 对抗端（含 v1.3 APK）
├── CarrotTD_Web/             # 零安装手机网页对抗端与 C 头文件打包脚本
├── CarrotTD_Art/             # 英文路径整理的美术素材、UI 裁片与总览图
│   ├── carrot_hp_states/     # 萝卜不同血量状态图与角标
│   ├── personal_logo/        # 个人标识
│   ├── sky_sprites/          # 角色、怪物、道具透明 PNG 与原图裁片
│   └── sky_ui_map_towers/    # 天际地图、操作界面与 18 类炮塔分级图
├── CarrotTD_Audio/           # 英文路径整理的 MP3/OGG 音频资源
│   ├── MP3/                  # 01_bgm ~ 07_monster_nest
│   ├── OGG/                  # 01_bgm ~ 07_monster_nest
│   ├── audio_manifest.csv    # 音频清单索引
│   └── preview.html          # 本地网页试听工具
└── README.md
```

---

## 📡 双人对抗通信协议

蓝牙串口（`9600 bps`，换行符 `\n` 结尾）指令集：

| 方向 | 指令 / 帧 | 说明 |
| --- | --- | --- |
| 手机 → 开发板 | `M1` / `M0` | 开始 90s 双人对抗 / 切回单机模式 |
| 手机 → 开发板 | `S0` / `S1` / `S2` | 派普通怪（20 能）/ 敏捷怪（35 能）/ 重甲 Boss（60 能） |
| 手机 → 开发板 | `P` | 暂停 / 继续 |
| 手机 → 开发板 | `X` | 切换 `1×` / `2×` 倍速 |
| 手机 → 开发板 | `Q` | 立即查询当前对局状态 |
| 开发板 → 手机 | `{"m":1,"st":0,"hp":10,"t":85,"en":64,"g":218,"w":2,"sp":1,"k":5}\n` | 收到指令立即回复，并每 800 ms 自动推送一帧 |

字段含义：`m` 模式（`0` 单机 / `1` 对抗），`st` 对局状态，`hp` 萝卜血量，`t` 剩余秒数，`en` 进攻能量，`g` 防守方金币，`w` 波次，`sp` 倍速，`k` 击杀数。

---

## 📄 素材与免责声明

- 本项目中的美术与音频素材（`CarrotTD_Art/`、`CarrotTD_Audio/`）源自《保卫萝卜》初代相关资源，仅供个人学习与技术研究参考，版权归原权利人所有。
- 音频可通过浏览器打开 [`CarrotTD_Audio/preview.html`](CarrotTD_Audio/preview.html) 本地试听与检索。
