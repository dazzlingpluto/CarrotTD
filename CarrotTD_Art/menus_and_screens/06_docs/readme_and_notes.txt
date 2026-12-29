保卫萝卜 · 主菜单、设置、关于与选关界面  |  素材说明与使用指南

目录结构（menus_and_screens/）

menus_overview.png
- 总览预览图（1920 × 2160），展示 12 张高清中文界面、5 张章节封面与 13 张独立透明 UI 组件。

01_screens_cn/（12 张，统一 1536 × 1024，3:2 比例）
- 01_main_menu_cn.png          图1 主菜单：左侧设置（齿轮）、右侧关于（问号）、底部「冒险模式」「双人对抗」
- 02_settings_options_cn.png   图2 设置 · 选项：仅保留「音效」「背景音乐」两个独立开关（无 CADPA/客服/兑换码/重置）
- 03_settings_stats_cn.png     图2 设置 · 数据统计：关卡进度、击杀、建造、金币、双人对抗胜场
- 04_settings_credits_cn.png   图2 设置 · 制作方：dazzlingpluto 标识、CarrotTD、STM32F103VET6/uC/OS-III/MAX98357A 与 GitHub 地址
- 05_about_help_cn.png         图3 关于 · 帮助（1/4）：四折页图文说明「轻触炮塔，你可以将它升级或者出售！」
- 06_about_monsters_cn.png     图4 关于 · 怪物：天际主题示例（小喽喽 / 飞行怪 / 巨怪）及速度、血量对比条
- 07_about_towers_cn.png       图5 关于 · 炮塔（1/18）：瓶子炮 1级 -> 2级 -> 顶级 图鉴卡
- 08_select_sky_cn.png         图6 选关默认页：天际线（含 6/12 粉色进度书签）
- 09_select_github_star_cn.png 图7 左滑定制页：GitHub 仓库求 Star 木箱（dazzlingpluto/CarrotTD）
- 10_select_jungle_cn.png      图8 右滑第 1 章：丛林（含萝卜金锁）
- 11_select_desert_cn.png      图9 右滑第 2 章：沙漠（含萝卜金锁）
- 12_select_deepsea_cn.png     图10 右滑第 3 章：深海（含萝卜金锁）

02_screens_blank/（7 张无文字底板，便于后续适配 STM32 / 网页 / Android 自行叠字）
- 01_main_menu_blank.png       1536 × 1024 RGB  无按钮、无标题主菜单底图
- 02_settings_bg_blank.png     1536 × 1024 RGB  无文字云朵栏与空白吊挂木板
- 03_about_grass_bg_blank.png  1536 × 1024 RGB  草地背景与空白木质顶栏
- 04_about_help_fold_blank.png RGBA 透明        空白四折页纸张
- 05_about_monster_board_blank.png RGBA 透明    空白泥土怪物板（带草边、木栅栏与石头）
- 06_about_tower_card_blank.png RGBA 透明       空白炮塔图鉴卡片框
- 07_select_bg_blank.png       1536 × 1024 RGB  暗色放射纹选关背景（无「选择关卡」文字）

03_ui_components/（13 张独立 RGBA 透明 PNG）
- 01_btn_settings_gear.png     设置齿轮按钮
- 02_btn_about_question.png    关于问号按钮
- 03_btn_green_pill_blank.png  空白绿色胶囊按钮
- 04_lock_carrot.png           萝卜金锁
- 05_btn_home_blue.png         蓝色主页按钮
- 06_btn_home_cloud.png        云朵绿色主页按钮
- 07_toggle_sfx_on.png         音效开关 · 开启
- 08_toggle_sfx_off.png        音效开关 · 关闭
- 09_toggle_bgm_on.png         背景音乐开关 · 开启
- 10_toggle_bgm_off.png        背景音乐开关 · 关闭
- 11_arrow_left_blue.png       选关左箭头按钮
- 12_arrow_right_blue.png      选关右箭头按钮
- 13_bookmark_ribbon.png       空白红色进度书签

04_chapter_cards/（10 张独立 RGBA 透明 PNG，各含中文成品版 _cn 与无字底板 _blank）
- 01_card_github_star_{cn,blank}.png
- 02_card_sky_{cn,blank}.png
- 03_card_jungle_{cn,blank}.png
- 04_card_desert_{cn,blank}.png
- 05_card_deepsea_{cn,blank}.png

05_raw_refs/
- 原始手机版保卫萝卜 1 参考截图存档（ref_01 ~ ref_10）。

选关轮播顺序
[0] GitHub 求 Star  ←(左滑)—  [1] 天际线（默认）  —(右滑)→  [2] 丛林  →  [3] 沙漠  →  [4] 深海

制作方式与免责声明
- 本包结合内置图像生成工具生成的风格化底图/透明图集与高清参考截图局部修复（天际线、沙漠封面与 GitHub 木箱底板），并复用本仓库已有的 sky_sprites、sky_ui_map_towers 及 personal_logo 素材合成中文高清界面。
- 全部素材仅供个人学习与嵌入式技术研究参考，版权归原权利人所有，未读取游戏安装包。
- 丛林 / 沙漠 / 深海三章的「关卡内地图背景、道路、障碍物与怪物图集」因本次生成配额上限（约 5 小时重置）暂未生成，待配额恢复后可按同一目录规范补齐。
