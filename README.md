<div align="center">

# CarrotTD

**基于 STM32F103VE 与 μC/OS-III 的嵌入式塔防游戏，支持 I2S 数字音频与手机端（蓝牙 SPP / BLE / WiFi）双人对抗。**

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

- **4 个主题，共 8 关**。天际、丛林、沙漠和深海各有两关，单机每关 10 波，对抗模式限时 90 秒。7 种炮塔均可升至三级，按关卡搭配，每场最多建造 20 座，同时容纳 16 只怪物。支持清除场景障碍、记录通关进度、`NEXT` 跳关和跳过新手引导。
- **局部刷新与启动动画**。320×240 横屏包含 24 像素顶部 HUD、10×6 个 32×32 可玩格和 24 像素底部装饰。固件使用 2 KiB 合成缓冲和 20 KiB 背景缓存，只向 LCD 发送变化区域。冷启动和 RESET 显示不同动画，首帧绘制完成后再点亮背光。
- **I2S 数字音频 + W25Q64 外置 BGM / UI 地图包**：基于 `MAX98357A`（`I2S2` + DMA 双缓冲，`11,025 Hz`）混音播放片内 **17 段 IMA-ADPCM 音效** 与板载 `W25Q64` 高 4 MB 分区的 **3 首 BGM**（`0x00400000`）；UI 与 8 张地图背景打包为 **UI Pack v2**（`0x00580000`，含原生 `320×240` 高清放大重绘的选项/帮助界面），启动采用快速校验（`< 2 ms`）。按 K2 或点顶栏喇叭可切换全局静音。长按 K2 约 1.2 秒进入四点校准，双蜂鸣器同步提示。
- **WiFi 和蓝牙开机同时启动**。进入单人主界面后，手机可通过 [Android APP](CarrotTD_Android/README.md) 选择 HC-04D 蓝牙 SPP、BLE 或 ESP8266 热点直连，也可连接热点后打开[网页版](CarrotTD_Web/index.html)。蓝牙和 WiFi 各自运行，WiFi 初始化重试期间仍可使用蓝牙手柄翻页选关。
- **零动态内存 RTOS 架构**：基于 uC/OS-III 静态任务与对象池设计，每秒显示 CPU 占用率与实际刷新帧率。串口同时输出最近一秒最长绘制耗时 `DrawMax`。

<details>
<summary>展开查看美术素材库与萝卜血量状态（素材库有 18 类炮塔，固件可建 7 类）</summary>

<br/>

| 炮塔总览 | 萝卜血量状态 |
| :---: | :---: |
| <img src="CarrotTD_Art/sky_ui_map_towers/towers_overview.png" alt="Towers Overview" width="420"/> | <img src="CarrotTD_Art/carrot_hp_states/hp_states_overview.png" alt="Carrot HP States" width="420"/> |

</details>

---

## 关卡与炮塔

选好主题后，每页显示一张地图。点左右箭头、横滑或按手柄左右键切换本主题的两关。点地图或 PLAY、按手柄 A 或板载 K1 都能开始。左上角返回主题选择。暂停菜单选 QUIT 会回到刚玩的那一关。

地图下方的炮塔顺序和战斗建造栏一致。点空地建塔，点已有炮塔升级或出售。手柄用左右键切换，A 确认，B 取消。图鉴可在「关于 → 炮塔」中左右翻页。双人模式使用天际 1-1 的阵容。

| 关卡 | 初始金币 | 建造栏从左到右 | 布置建议 |
| --- | ---: | --- | --- |
| 天际 1-1 | 220 | 瓶子炮、冰冻星、大炮台 | 冰冻星聚怪，大炮台在转角轰击 |
| 天际 1-2 | 240 | 瓶子炮、冰冻星、太阳、大炮台 | 太阳放在两段平行路中间 |
| 丛林 2-1 | 240 | 瓶子炮、冰冻星、风扇、太阳 | 风扇沿上方长直路穿透 |
| 丛林 2-2 | 250 | 瓶子炮、风扇、魔法球、大炮台 | 用连锁闪电打转弯后分散的怪 |
| 沙漠 3-1 | 250 | 瓶子炮、冰冻星、太阳、魔法球 | 在回弯处减速，配合太阳 |
| 沙漠 3-2 | 260 | 瓶子炮、风扇、太阳、大炮台 | 直路用风扇，折返处用太阳 |
| 深海 4-1 | 260 | 瓶子炮、冰冻星、魔法球、鱼骨 | 魔法球清群怪，鱼骨打巨怪 |
| 深海 4-2 | 270 | 冰冻星、风扇、大炮台、鱼骨 | 开局先用风扇和冰冻星，后补鱼骨 |

![八关选关页的固件渲染结果](CarrotTD_F103VE/Doc/tower_roster.png)

| 炮塔 | 建造 / 升二级 / 升三级金币 | 各级射程（像素） | 攻击效果 |
| --- | ---: | ---: | --- |
| 瓶子炮 | 50 / 60 / 90 | 76 → 90 → 104 | 单体速射 |
| 冰冻星 | 70 / 80 / 120 | 72 → 84 → 96 | 落点半径 32 → 40 → 48 像素内群伤，移速降至 60%，巨怪减速时间减半 |
| 大炮台 | 100 / 110 / 165 | 92 → 105 → 120 | 落点半径 48 → 60 → 70 像素内群伤，同时炸伤障碍物 |
| 太阳 | 90 / 100 / 150 | 54 → 66 → 78 | 以塔为中心，每次攻击命中射程内全部敌人 |
| 风扇 | 80 / 90 / 135 | 96 → 112 → 128 | 沿目标方向穿透，命中射程内直线两侧各 13 像素内的敌人 |
| 魔法球 | 105 / 115 / 175 | 84 → 96 → 108 | 每次在 56 像素内找下一个目标，最多命中 3 → 4 → 5 只不同的敌人 |
| 鱼骨 | 95 / 105 / 160 | 112 → 128 → 144 | 远程单体，对巨怪造成双倍伤害 |

每塔从一级开始，最多升级两次，三级显示 MAX。出售返还累计花费的 70%，向下取整。点击障碍物可让射程内的塔优先清除它。阵容与数值分别集中在 [game_core.c](CarrotTD_F103VE/User/APP/game_core.c) 的 `s_stages` 和 `s_specs`。

[查看七塔三级图鉴](CarrotTD_F103VE/Doc/tower_guide.png) · [代码审查、性能对照与复测方法](CarrotTD_F103VE/Tests/README.md)

---

## 屏幕操作

- 顶栏从左到右显示金币、波次、倍速、暂停、菜单、声音和性能窗口。点闪电切换 1× / 2×。喇叭控制全局静音，设置页可分别开关音乐和音效。
- 点列表打开暂停菜单。RESUME 继续，RESTART 重开，QUIT 返回本主题选关（对抗模式返回主页），PLAY MORE 返回主题选择。手柄在暂停时按 B 打开菜单，上下选择，A 确认，B 继续。
- 「关于」默认打开第一个标签“本机指南”，只保留“按键与触屏”和“声音与状态”两页。后面依次为帮助、怪物、炮塔。点页面左右两侧或横滑翻页。手柄 X / Y 切换标签，左右键翻页。
- [固件界面预览](CarrotTD_F103VE/Doc/board_ui.png) · [八关地图](CarrotTD_F103VE/Doc/stage_preview.png) · [本机指南两页](CarrotTD_F103VE/Doc/device_guide.png)。性能窗口在首个采样到来前显示横线，随后每秒刷新。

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
| `Task_Start` | 2 | 256 / 1024 B | 上电初始化外设、创建 IPC 与任务后退出 |
| `Task_Input` | 5 | 192 / 768 B | 采集 XPT2046 触控与 KEY1 / KEY2 按键事件 |
| `Task_GameLogic` | 6 | 384 / 1536 B | `33 ms`（~30 Hz）核心状态机、寻路、索敌与结算 |
| `Task_Render` | 7 | 384 / 1536 B | 复制游戏状态后释放游戏锁，通过 SPI1 DMA 读取背景并局部刷屏 |
| `Task_Audio` | 8 | 192 / 768 B | ADPCM 音效与 W25Q64 BGM 混音及 I2S2 DMA 供数 |
| `Task_Monitor` | 9 | 192 / 768 B | 1 Hz 统计 FPS 与 CPU 占用率（高于无线任务防饿死） |
| `Task_WiFi` | 10 | 384 / 1536 B | 驱动 ESP8266 SoftAP、HTTP 页面与派怪接口 |
| `Task_BT` | 11 | 256 / 1024 B | 驱动 HC-04D 蓝牙串口指令解析与 800 ms 状态推送 |

> 系统任务优先级（`os_cfg_app.h`）：`Tick=3`、`Tmr=4`、`Stat=14`、`Idle=31`。

### 固件资源占用（`CarrotTD_F103VE/Project/RVMDK/BuildReport.txt`）

| 编译工具链 | `Code` | `RO-data` | `RW-data` | `ZI-data` | Flash 合计 | RAM 合计 | 编译结果 |
| --- | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| Keil ARMCC V5.06 update 7 | 87,808 B | 430,056 B | 504 B | 61,928 B | 505.8 KiB / 510 KiB | 61.0 KiB / 64 KiB | 0 Error(s), 0 Warning(s) |

Flash 按链接器压缩后的实际镜像统计。片内 512 KiB 的最后 2 KiB 从 `0x0807F800` 起留给触摸校准。

---

## 🔌 硬件平台与接线

主控板：**野火 STM32F103VET6 指南者（WildFire Zhinanzhe）** — Cortex-M3 @ 72 MHz，512 KB Flash，64 KB SRAM，板载 8 MB `W25Q64`。

| 外设模块 | 总线 / 接口 | 引脚与接线 | 备注 |
| --- | --- | --- | --- |
| **3.2" TFT-LCD（ILI9341）** | FSMC Bank1 NORSRAM1 | `CS=PD7`, `DC=PD11`, `WR=PD5`, `RD=PD4`, `RST=PE1`, `BK=PD12`, `D0~D15` | CMD `0x60000000` / DATA `0x60020000` |
| **电阻触控（XPT2046）** | 模拟 SPI | `CS=PD13`, `CLK=PE0`, `MOSI=PE2`, `MISO=PE3`, `INT=PE4` | 低有效触发，支持校准 |
| **MAX98357A 数字功放** | I2S2（`JP3`） | `PB12 → LRC (WS)`, `PB13 → BCLK (CK)`, `PB15 → DIN (SD)`, `5V → VIN`, `GND → GND` | `GAIN`/`SD` 悬空；DMA 双缓冲 |
| **HC-04D 双模蓝牙** | USART2（`JP4`/`JP5`） | `VCC → 5V`, `GND → GND`, `TXD → PA3 (RX)`, `RXD → PA2 (TX)` | 9600 bps，支持 SPP / BLE 5.0 |
| **ESP8266 WiFi（板载）** | USART3 | `PB10 (TX) ↔ URX`, `PB11 (RX) ↔ UTX`，`PB8` 使能，`PB9` 复位 | 确认 JP5 两组跳帽接通，保留 AT 固件，115200 bps |
| **W25Q64 Flash（板载）** | SPI1 | 板载直连 | `0x00400000` 存 BGM 包；`0x00580000` 存 UI+地图包 v2 |
| **有源蜂鸣器（板载）** | GPIO | `PA8`（高电平发声） | 校准时每点短响，成功双响，失败长响 |
| **有源蜂鸣器（外接 MH-FMD）** | GPIO | JP2 的 C6（PC6），低电平发声，VCC 接 3V3，GND 接地 | 与 PA8 同步，静音时不响 |
| **按键 / RGB LED** | GPIO | `KEY1=PA0`, `KEY2=PC13`；LED `R=PB5`, `G=PB0`, `B=PB1` | `KEY1` 暂停；`KEY2` 短按静音/恢复、长按触摸校准 |
| **调试 / 资源烧录口** | USART1 | `PA9 / PA10`（板载 CH340） | 默认 115200 8N1（`mcuisp` / BGM / UI 上传） |

---

## 🚀 快速上手

### 1. 编译与烧录 STM32 固件

1. 安装 **Keil MDK-ARM** 与 **ARM Compiler V5.06**（以及 `Keil.STM32F1xx_DFP` 器件包）。
2. 打开工程：`CarrotTD_F103VE/Project/RVMDK/CarrotTD_F103VE.uvprojx`。
3. 点击 **Build** 编译（参考输出见 [`CarrotTD_F103VE/BuildReport.txt`](CarrotTD_F103VE/BuildReport.txt)），通过 mcuisp、ST-Link 或 DAP-Link 下载到开发板。

**已装上一版界面包（CRC32 为 0x2697EEFE）的开发板只需更新 HEX。** 将 [Windows 离线烧录包](Deliverables/CarrotTD_Windows.zip) 拷到开发板所在电脑并解压。

1. 用 mcuisp 烧录包内的 CarrotTD_F103VE.hex，关闭串口软件，等游戏进入主菜单。
2. 新板或缺少本机指南的旧板需要打开 CarrotTD_W25Q64.exe，选 CH340 串口和“界面和 8 关地图”，点“写入并校验”。已有音乐会保留。
3. 重启后进入「关于」，确认默认是“本机指南”第 1/2 页。如触摸有偏移，长按 K2 约 1.2 秒重新校准。详见[使用说明](CarrotTD_F103VE/Tools/W25Q64/ReadMe.txt)。编译或资源更新后，运行 [build.ps1](CarrotTD_F103VE/Tools/W25Q64/build.ps1) 同步生成 ZIP 和独立 EXE。

### 2. 重新生成音效、精灵和地图包（可选）

仓库已包含生成好的音效、精灵、`CarrotTD_BGM.bin` 与 `CarrotTD_UI.bin`（`UI Pack v2`，`CRC32=0xE25EBDC5`）。如需重新生成或写入外置 Flash（Windows 环境，详见上下文交接文档 [`HANDOFF_README.md`](HANDOFF_README.md)）：

```powershell
# 1) 生成 17 段片内 Flash 4-bit IMA-ADPCM 音效 (game_sfx_data.c/h)
& "D:\ProgramData\anaconda3\python.exe" CarrotTD_F103VE/Tools/gen_sfx_adpcm.py

# 2) 打包 3 首完整 BGM 到 CarrotTD_F103VE/Tools/CarrotTD_BGM.bin
& "D:\ProgramData\anaconda3\python.exe" CarrotTD_F103VE/Tools/gen_bgm_pack.py

# 3) 生成 19 个主题障碍/怪物精灵到 game_assets.c/h
& "D:\ProgramData\anaconda3\python.exe" CarrotTD_F103VE/Tools/gen_theme_sprites.py

# 修改炮塔素材或图鉴文字后，重新生成片内 game_towers.inc
& "D:\ProgramData\anaconda3\python.exe" CarrotTD_F103VE/Tools/gen_tower_assets.py

# 编译顶栏、数字和暂停面板到 game_battle_ui.inc
& "D:\ProgramData\anaconda3\python.exe" CarrotTD_F103VE/Tools/gen_battle_ui.py

# 4) 打包 UI 与 8 张地图背景到 CarrotTD_F103VE/Tools/CarrotTD_UI.bin
& "D:\ProgramData\anaconda3\python.exe" CarrotTD_F103VE/Tools/gen_ui_pack.py

# 5) 经 USART1 (115200 8N1) 分别写入 W25Q64（按实际串口号调整）
& "D:\ProgramData\anaconda3\python.exe" CarrotTD_F103VE/Tools/upload_bgm.py --port COM5
& "D:\ProgramData\anaconda3\python.exe" CarrotTD_F103VE/Tools/upload_ui.py --port COM5
```

### 3. 手机对抗端（Android APP / 网页版）

- **Android APP（推荐）**：
  - 直接安装 [CarrotTD Remote v1.6](CarrotTD_Android/CarrotTD_Remote_v1.6.apk)
  - 或使用 Android Studio 打开 `CarrotTD_Android/` 自行构建，详见 [`CarrotTD_Android/README.md`](CarrotTD_Android/README.md)。
  - 支持 **蓝牙 SPP**（配对 `HC-04`，默认 PIN `1234`）、**蓝牙 BLE**（自动扫描 `HC-04D`）与 **WiFi 热点**（连接 `CarrotTD_AP`，密码 `12345678`）。
- **零安装网页版**：
  - 手机连接板载热点 `CarrotTD_AP`（密码 `12345678`），浏览器打开 `http://192.168.4.1` 即可派怪对抗。
  - 修改 [`CarrotTD_Web/index.html`](CarrotTD_Web/index.html) 后，运行 `& "D:\ProgramData\anaconda3\python.exe" CarrotTD_Web/pack_to_c.py` 可重新生成嵌入式 C 头文件 `wifi_battle_html.h`。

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
├── CarrotTD_Android/         # Kotlin + Material 原生 Android 对抗端（含 v1.6 APK）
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
