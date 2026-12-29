# CarrotTD 上下文交接文档（HANDOFF_README）

> 更新时间：2026-12-29<br>
> 用途：供下一个上下文窗口快速接手，包含当前板端状态、已完成改动、W25Q64 分区布局、硬件引脚表、构建/烧录命令与待办事项。<br>
> 面向用户的项目总览见 [README.md](README.md)。

---

## 1. 当前构建与板端状态

| 项目 | 路径 / 参数 | 状态 |
| --- | --- | --- |
| **STM32 固件** | `CarrotTD_F103VE/Project/RVMDK/Objects/CarrotTD_F103VE.hex` | WiFi 和蓝牙同时启动版已全量编译，`0 Error(s), 0 Warning(s)`。主机回归和模拟串口测试通过。本版尚未烧录，之前 COM5 的实机记录对应仅启动蓝牙的版本。 |
| **编译统计** | `CarrotTD_F103VE/Project/RVMDK/BuildReport.txt` | `Code=87808`, `RO-data=430056`, `RW-data=504`, `ZI-data=61928`。链接后 Flash 镜像 `517,988 B`（应用区剩 `4,252 B`），静态 SRAM `62,432 B`（剩 `3,104 B`） |
| **W25Q64 UI+地图包** | `CarrotTD_F103VE/Tools/CarrotTD_UI.bin` | UI Pack v2，`2,026,496 B`（`1,979 KiB`），`32` 项，`CRC32=0xE25EBDC5`。已通过模拟串口写入校验。板上保留 0x2697EEFE，八关预览与新版逐像素一致 |
| **W25Q64 BGM 包** | `CarrotTD_F103VE/Tools/CarrotTD_BGM.bin` | 位于 `0x00400000`（`838,144 B`），上传 UI 包时**完整保留，未动过** |

> [!IMPORTANT]
> 已装 0x2697EEFE 界面包只需更新 HEX。新板和缺少本机指南的旧板还需用同包 EXE 选择“界面和 8 关地图”，点击“写入并校验”。原有音乐可保留。新版见 [Windows 烧录包](Deliverables/CarrotTD_Windows.zip)。

---

## 2. 固件功能与关键文件

### 七塔版与 CPU 优化

- [八关配置表](README.md#关卡与炮塔)对应 `User/APP/game_core.c` 的 `s_stages`。首关和对抗模式三种塔，后七关各四种。手机和板上触摸使用同一套建造逻辑。新增太阳、风扇、魔法球和鱼骨，冰冻星改为群伤减速，大炮台扩大溅射范围。
- Tools/gen_tower_assets.py 生成七塔三级贴图，建造浮窗只显示图标和金币。Tools/gen_battle_ui.py 生成顶栏和暂停面板，面板按每 8 行一组调色板压缩到每像素 4 位。每个主题内一页一张地图，按箭头、横滑或手柄左右切换。点地图或 PLAY 启动，也可按手柄 A 或板载 K1。菜单显示对应关卡的炮塔、波数和初始金币。
- 逻辑使用百分之一像素定点数。渲染取快照后释放游戏锁，按变化矩形合成，使用 20 KiB 背景缓存和 SPI1 DMA1 通道 2、3 读取 UI。启动栈已增至 256 words。内核统计按实际间隔换算空闲比例，HUD 支持 100%，串口增加 `DrawMax`。
- [审查与测试记录](CarrotTD_F103VE/Tests/README.md)包含复测命令。多怪物主机测试中 SPI 地图读取量下降 83.1%，LCD 写入像素下降 57.2%。板端 CPU 降幅待实测。

### 2.1 四主题 × 两关 = 8 关完整可玩
- **关卡结构**：天际（Sky 1-1 / 1-2）、丛林（Jungle 2-1 / 2-2）、沙漠（Desert 3-1 / 3-2）、深海（DeepSea 4-1 / 4-2），共 8 关。
- **美术精灵**：新增 `CarrotTD_F103VE/Tools/gen_theme_sprites.py`，向 `User/APP/game_assets.c` 与 `game_assets.h` 的 `/* === THEME_SPRITES_BEGIN === */` ~ `/* === THEME_SPRITES_END === */` 写入 19 个 RGB565 精灵（丛林/沙漠/深海各 5 个障碍物 + 4 个主题怪：`pirate`、`mummy`、`horns`、`crab`）。
- **核心逻辑与 UI**（`User/APP/game_core.h/.c`、`User/APP/game_render.c`）：
  - `s_stages[8]` 关卡表、选关状态 `GAME_STATE_STAGE_SELECT`、20 种障碍物、每关独立萝卜与血量标坐标。
  - 单人模式胜利记录各关通关进度并支持 `NEXT` 跳到下一关；暂停菜单支持返回主菜单。
  - 已通关的地图会显示星星和 CLEAR 标记。章节选择红书签实时叠加 `X/2` 通关数。
  - 全部 8 张地图的路线已对齐中心。

### 2.2 开机 / RESET 双样式动画 + 消除开机花屏
- `User/BSP/lcd/bsp_ili9341_lcd.c`：`ILI9341_Init()` 保持背光 `DISABLE`，避免上电初始化期间显示花屏。
- `User/APP/app.c`：
  - `AppTaskStart()` 开头读取 `RCC_GetFlagStatus(RCC_FLAG_PORRST)` 并调用 `RCC_ClearFlag()` 区分冷开机与按 RESET 复位，串口日志打印 `[M2] CarrotTD Booted.` 或 `[M2] CarrotTD Reset.`。
  - 初始化完成后先渲染首帧启动动画再 `ILI9341_BackLed_Control(ENABLE)`。进度依次为 `SYSTEM INIT/RESETTING...` → `CORE READY/RELOAD SYSTEM` → `LOAD UI & MAPS` → `AUDIO / WIFI / BT` → `READY!`。ESP8266 在后台配置热点，可能稍晚于主菜单就绪。
  - 移除 `Task_Render()` 开头重复的 `GameRender_DrawFullScreen()`，避免切入主界面时闪烁。
- `User/APP/game_render.h/.c`：
  - 新增 `GameRender_DrawBootSplash(uint8_t is_reset, uint8_t init_bg, uint8_t pct, uint8_t anim_frame, const char *status_txt)`。
  - 复用 `32×32` `s_tile_buf`（**SRAM 增量 0 字节**），每帧仅局部刷新萝卜、省略号、进度条与状态文本。
  - 内置 6 个 `20×20` 雅黑粗体 1-bit 字模 `s_splash_cn20[6][60]`（`正 在 开 机 重 置`，`msyhbd.ttc` 19 px，阈值 120）。
  - 冷开机：天蓝渐变 + 草地山丘 + 白色 **`正在开机...`** + 翠绿斜纹进度条；RESET：深青蓝渐变 + 金黄 **`正在重置...`** + 琥珀橙斜纹进度条。
- `User/APP/game_bgm_flash.c`：正常启动改为快速校验（头部 + 首尾 256 B 非 `0xFF` 抽查，`< 2 ms`），完整 IEEE CRC32 校验保留在 `BgmFlash_VerifyFullCrc()` / `UiFlash_VerifyFullCrc()` 供烧录工具命令使用。

### 2.3 单按钮主界面与 WiFi、蓝牙同时启动
- `User/APP/app.c` 在启动阶段调用 `WifiBattle_Start()` 与 `BtBattle_Start()`。两路使用独立的串口和任务，共享游戏输入队列与状态快照。热点配置失败时 WiFi 任务独立重试，不回退到无密码热点。
- `User/BSP/font/fonts.c` 将可选字库单独分段。链接器跳过未用的 16×24 和 24×32 字库，为 WiFi 和内嵌网页腾出 13,680 字节。Keil 的 IROM1 应用区上限为 `0x7F800`，保留末页用于触摸校准。
- `Tools/gen_ui_pack.py`、`User/APP/game_assets.c`、`User/APP/game_core.c`：主界面改为居中单个 **“开始游戏”** 按钮，右下角恢复 dp 标识，同步更新片内 `g_title_bg_pal/idx` 与 W25Q64 `UI_SCR_MAIN_MENU`。

### 2.4 天际 1-1 路线对齐修复
- `Tools/gen_ui_pack.py`：Stage 0（`UI_SCR_MAP_SKY_1`）直接从对齐后的片内 `g_bg_sky_pal/idx` 重建。
- `User/APP/game_render.c`：`stage_id == 0` 直接读片内 `g_bg_sky_pal/idx`，其余 7 关从 W25Q64 按 tile-major 排列，用 `UiFlash_ReadMapRows()` 读取未缓存的行。

### 2.5 K2 短按全局静音 / 恢复（替换原 2× 倍速）
- `User/APP/game_audio.h/.c`：新增 `GameAudio_SetMuted()`、`GameAudio_IsMuted()`、`GameAudio_ToggleMute()`。
- `User/APP/game_core.h/.c`、`User/APP/app.c`：`EVT_KEY2_SHORT` 调用 `GameCore_ToggleMute()`；K2 长按（~1.2 s）仍触发 4 点触摸屏校准 `RunInteractiveCalib()`。
- `User/APP/game_render.c`：顶部依次为金币、波次、闪电倍速、暂停、四项列表、声音开关和 FPS / CPU 窗口。列表暂停游戏，可继续、重开、退出或返回主题选择。

### 2.6 选项与帮助界面原生 320×240 放大重绘
- `Tools/gen_ui_pack.py`：`01..13、15`（选项/数据统计/制作方/帮助/怪物/炮塔/本机指南/Star）全部按原生 `320×240` 无抖动（`dither=NONE`）+ 13–18 px `msyhbd.ttc` 粗体放大重绘。
- `User/APP/game_core.c`：「关于」默认打开左起第一项“本机指南”。之后依次为帮助、怪物和炮塔。触控和手柄都按该顺序切换。
- `User/APP/game_render.c`：数据统计页实时数字改为 `2×`（14 px）缩放绘制，对齐放大后的面板。

---

## 3. W25Q64 分区布局与 UI Pack v2 索引

板载 8 MB `W25Q64`（高 4 MB 分区，定义见 `User/APP/game_bgm_flash.h`）：

| 分区 | 绝对地址 | 相对偏移 | 上限 | 当前占用 |
| --- | --- | --- | --- | --- |
| **BGM Pack v1** (`BGM1`) | `0x00400000` | `0x000000` | `0x00180000` (预留 1.5 MB) | `838,144 B`（`818.5 KB`） |
| **UI + Maps Pack v2** (`UI01`) | `0x00580000` | `0x180000` | `0x00270000` (`2,496 KB`) | `2,026,496 B`（`1,979 KiB`，余量 `529,408 B`） |

> [!CAUTION]
> **切勿擦写或覆盖 `W25Q64_BGM_BASE`（`0x00400000`）或改动 `CarrotTD_BGM.bin`**，除非用户明确要求重新烧录 BGM。

**UI Pack v2 头部**：`UI_PACK_MAGIC=0x31304955`（`"UI01"`），`UI_PACK_VERSION=2`，`UI_PACK_HEADER_SIZE=512`，`UI_MAX_SCREENS=40`，当前共 `32` 项：
- `0`：`UI_SCR_MAIN_MENU`（单按钮主菜单）
- `1..4`：`UI_SCR_SETTINGS_OPT_11 / 01 / 10 / 00`
- `5..6`：`UI_SCR_SETTINGS_STATS / CREDITS`
- 7..9 对应三页玩法帮助。10、13 对应本机指南的按键与触屏、声音与状态。保留项 14 复用 10 的地址。固件覆盖绘制标签和页码以兼容旧资源。
- 11 对应怪物，12 为七塔共用的图鉴底图。
- `15..19`：`UI_SCR_SELECT_GITHUB / SKY / JUNGLE / DESERT / DEEPSEA`
- `20..23` 为保留项，复用 16..19 的地址。选关时用战斗地图分块缩放为 180×122，天际 1-1 读取片内底图。
- `24..31`：`UI_SCR_MAP_SKY_1..2 / JUNGLE_1..2 / DESERT_1..2 / DEEPSEA_1..2`（tile-major `320×216`，每张 `69,632 B`）

---

## 4. 硬件引脚占用表与可用空闲 GPIO

主控：**野火 STM32F103VET6 指南者**（72 MHz，512 KB Flash，64 KB SRAM）。

| 外设 | 已占用引脚 | 备注 |
| --- | --- | --- |
| ILI9341 LCD (FSMC) | `PD0,1,4,5,7,8,9,10,11,12,14,15`，`PE1,7..15` | `BK=PD12` 低电平点亮 |
| XPT2046 触摸 | `PD13`，`PE0,2,3,4` | 模拟 SPI |
| MAX98357A (I2S2) | `PB12,13,15` | DMA 双缓冲音频 |
| W25Q64 (SPI1) | `PA5,6,7`，`PC0` | 板载 8 MB Flash |
| USART1 (CH340) | `PA9,10` | 调试 / `mcuisp` / UI&BGM 烧录（`115200 bps`） |
| USART2 (HC-04D 蓝牙) | `PA2,3` | `9600 bps`，SPP / BLE 5.0 |
| USART3 (ESP8266) | `PB10,11`，使能 `PB8`，复位 `PB9` | `115200 bps`，JP5 接通 PB10 ↔ URX、PB11 ↔ UTX，开机启动 `CarrotTD_AP` |
| 板载有源蜂鸣器 | **`PA8`** | `User/BSP/beep/bsp_beep.h`：**高电平发声**（`ON=1`, `OFF=0`） |
| 外接 MH-FMD | JP2 的 C6（PC6） | 低电平触发，四点校准时与板载蜂鸣器同步。照片判读，待实机核对 |
| 按键 | `PA0`（KEY1 暂停），`PC13`（KEY2 短按静音/长按校准） | 轮询消抖 |
| RGB LED | `PB0,1,5` | 状态指示 |
| SWD 调试口 | `PA13,14` | 下载/调试 |

- **可安全外接模块（如外接有源蜂鸣器）的常用空闲脚**：`PA4`、`PC4`、`PC5`、`PB6`、`PB7`、`PC7`、`PE5`、`PE6`、`PA1`。

---

## 5. 开发工具链与硬性约定（Windows PowerShell 5.1）

1. **严格 C89**：所有变量声明放在作用域顶部、只用 `/* */` 注释、空指针写 `0`、无符号常量加 `u` 后缀，确保 Keil `0 Warning(s)`。
2. **Python 环境**：必须使用 `D:\ProgramData\anaconda3\python.exe`（已装 Pillow 与 NumPy）；不要直接调用裸 `python`（会命中 Windows Store 占位程序）。
3. **Keil 同步编译**（务必用 `Start-Process -Wait -PassThru`，直接 `& UV4.exe` 会异步返回导致读到旧报告）：
   ```powershell
   $report = "d:\CarrotTD\CarrotTD_F103VE\Project\RVMDK\BuildReport.txt"
   if (Test-Path $report) { Remove-Item $report -Force }
   $p = Start-Process -WindowStyle Hidden -FilePath "D:\Keil_v5\UV4\UV4.exe" `
     -ArgumentList '-b "d:\CarrotTD\CarrotTD_F103VE\Project\RVMDK\CarrotTD_F103VE.uvprojx" -j0 -o "d:\CarrotTD\CarrotTD_F103VE\Project\RVMDK\BuildReport.txt"' `
     -Wait -PassThru
   Write-Host "UV4 ExitCode: $($p.ExitCode)"
   Get-Content $report
   ```
4. **重新生成主题精灵 / UI 包 / 烧录到 W25Q64**：
   ```powershell
   # 生成 19 个主题障碍/怪物精灵到 game_assets.c/.h（通常无需重跑）
   & "D:\ProgramData\anaconda3\python.exe" "d:\CarrotTD\CarrotTD_F103VE\Tools\gen_theme_sprites.py"

   # 生成顶栏、暂停面板与三级炮塔
   & "D:\ProgramData\anaconda3\python.exe" "d:\CarrotTD\CarrotTD_F103VE\Tools\gen_battle_ui.py"
   & "D:\ProgramData\anaconda3\python.exe" "d:\CarrotTD\CarrotTD_F103VE\Tools\gen_tower_assets.py"

   # 重新生成 CarrotTD_UI.bin (UI Pack v2) 与片内主界面数组
   & "D:\ProgramData\anaconda3\python.exe" "d:\CarrotTD\CarrotTD_F103VE\Tools\gen_ui_pack.py"

   # 在 mcuisp 烧完 .hex 并释放 COM5 后，自动上传 UI+地图包到 W25Q64（约 4 分钟，115200 bps）
   & "D:\ProgramData\anaconda3\python.exe" -u "d:\CarrotTD\CarrotTD_F103VE\Tools\upload_ui.py" --port COM5
   ```
5. **串口与烧录习惯**：用户通过 `mcuisp`（`COM5`）烧录 `CarrotTD_F103VE.hex`；如果改动涉及 `CarrotTD_UI.bin`，烧完 `.hex` 后再运行 `upload_ui.py --port COM5`（注意不要让 `mcuisp` 占用 `COM5`）。

---

## 6. 待办事项 / 下一窗口衔接点

1. 上板检查「关于」默认是本机指南 1/2，向左滑到 2/2。每个主题只能同时看到一张地图，切换预览后点 PLAY 进入对应关卡，退出后应保留原关卡。
2. 解除静音后长按 K2 约 1.2 秒。核对棕色 I/O 线在 JP2 的 C6，校准每点短响，成功双响，失败长响。主机仅验证 GPIO 电平和静音逻辑。
3. 对比天际 1-1 与深海 4-2 的 CPU、FPS 和 DrawMax，检查三级塔、四项菜单和手柄。主机验证见 [测试记录](CarrotTD_F103VE/Tests/README.md)。
