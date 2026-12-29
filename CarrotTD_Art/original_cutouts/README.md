# 手机版截图 · 原图分层与裁片

[天际第 1 关 PSD](sky_ui_map_towers/01_sky_map/sky_level1_layered.psd)　·　[原始截图](sky_ui_map_towers/04_raw_crops/sky_level1_original.png)　·　[四个主题的实战截图索引](../mobile_original_refs.md)

这套文件只使用项目原有的第 1 关截图、怪物图鉴和选关封面。透明图只改变选区和透明度，保留可见像素的原色与分辨率。被其他图形遮住的地方留空。项目原有的 AI 重绘版本仍在原目录。

## 天际第 1 关

每张图均为 1080 × 720 像素。PSD 中可单独开关背景、云路、8 个障碍物和其他画面元素，共 11 层。按原位叠放下表中的 4 张 PNG，也能逐像素还原原始截图。

| [背景](sky_ui_map_towers/01_sky_map/01_sky_bg.png) | [道路](sky_ui_map_towers/01_sky_map/02_cloud_path.png) |
| --- | --- |
| <img width="360" alt="可见背景" src="sky_ui_map_towers/01_sky_map/01_sky_bg.png"> | <img width="360" alt="可见云路" src="sky_ui_map_towers/01_sky_map/02_cloud_path.png"> |
| [障碍物](sky_ui_map_towers/01_sky_map/04_obstacles.png) | [界面、角色和剩余像素](sky_ui_map_towers/01_sky_map/05_remainder.png) |
| <img width="360" alt="八个障碍物" src="sky_ui_map_towers/01_sky_map/04_obstacles.png"> | <img width="360" alt="剩余像素" src="sky_ui_map_towers/01_sky_map/05_remainder.png"> |

[背景与道路合并预览](sky_ui_map_towers/01_sky_map/03_bg_and_path.png) 仅供查看。[分层说明](sky_ui_map_towers/05_docs/readme_and_sources.txt) 记录了叠放顺序和透明区域的含义。

## 透明物件与怪物

共 24 组。每个主题沿用 `raw_crops`、`transparent_png` 和 `docs` 目录。点击物件名称打开透明 PNG，点击“裁片”查看相同位置的矩形原图。[来源清单](sources.json) 中的 `rect` 依次记录左、上、宽、高。来源路径以 `CarrotTD_Art` 为根目录。

### 天际 · 关卡障碍物

[第 1 关实战截图](sky_ui_map_towers/04_raw_crops/sky_level1_original.png)　·　[透明图目录](sky_sprites/transparent_png/)　·　[裁片说明](sky_sprites/docs/sprite_sources_and_notes.txt)

| 透明 PNG | 原图 | 图幅（像素） | 说明 |
| --- | --- | --- | --- |
| [气球篮](sky_sprites/transparent_png/04_balloon_basket.png) | [裁片](sky_sprites/raw_crops/04_balloon_basket.png) | 174 × 187 | 第 1 关 |
| [左侧星球](sky_sprites/transparent_png/05_ringed_planet.png) | [裁片](sky_sprites/raw_crops/05_ringed_planet.png) | 99 × 77 | 第 1 关 |
| [右侧星球](sky_sprites/transparent_png/05b_ringed_planet_right.png) | [裁片](sky_sprites/raw_crops/05b_ringed_planet_right.png) | 99 × 77 | 第 1 关 |
| [彩虹](sky_sprites/transparent_png/06_rainbow_bridge.png) | [裁片](sky_sprites/raw_crops/06_rainbow_bridge.png) | 163 × 89 | 第 1 关 |
| [左侧大云](sky_sprites/transparent_png/07_big_cloud.png) | [裁片](sky_sprites/raw_crops/07_big_cloud.png) | 177 × 126 | 第 1 关 |
| [右侧大云](sky_sprites/transparent_png/07b_big_cloud_right.png) | [裁片](sky_sprites/raw_crops/07b_big_cloud_right.png) | 177 × 126 | 第 1 关 |
| [左侧小云](sky_sprites/transparent_png/08_small_cloud.png) | [裁片](sky_sprites/raw_crops/08_small_cloud.png) | 92 × 71 | 第 1 关 |
| [右侧小云](sky_sprites/transparent_png/08b_small_cloud_right.png) | [裁片](sky_sprites/raw_crops/08b_small_cloud_right.png) | 92 × 71 | 第 1 关 |

### 天际 · 怪物图鉴

[手机版帮助页](../menus_and_screens/05_raw_refs/ref_04_about_monsters.jpg)　·　[透明图目录](sky_sprites/transparent_png/)　·　[裁片说明](sky_sprites/docs/sprite_sources_and_notes.txt)

| 透明 PNG | 原图 | 图幅（像素） | 说明 |
| --- | --- | --- | --- |
| [紫色独眼星](sky_sprites/transparent_png/16_purple_cyclops_star.png) | [裁片](sky_sprites/raw_crops/16_purple_cyclops_star.png) | 174 × 186 | 怪物图鉴 |
| [气泡小怪](sky_sprites/transparent_png/17_bubble_monster.png) | [裁片](sky_sprites/raw_crops/17_bubble_monster.png) | 190 × 207 | 左侧及右下被其他怪物遮挡，泡罩内仍是图鉴的原始底色。 |
| [小手怪](sky_sprites/transparent_png/18_little_hand_monster.png) | [裁片](sky_sprites/raw_crops/18_little_hand_monster.png) | 187 × 170 | 怪物图鉴 |
| [黄色飞行怪](sky_sprites/transparent_png/19_yellow_rascal_monster.png) | [裁片](sky_sprites/raw_crops/19_yellow_rascal_monster.png) | 281 × 165 | 下方被蓝色飞行怪遮挡。 |
| [蓝色飞行怪](sky_sprites/transparent_png/20_blue_bird_monster.png) | [裁片](sky_sprites/raw_crops/20_blue_bird_monster.png) | 204 × 154 | 怪物图鉴 |
| [绿色巨怪](sky_sprites/transparent_png/21_green_cat_monster.png) | [裁片](sky_sprites/raw_crops/21_green_cat_monster.png) | 383 × 313 | 怪物图鉴 |

### 丛林 · 选关封面

[丛林封面](../menus_and_screens/05_raw_refs/ref_08_select_jungle.jpg)　·　[透明图目录](jungle_sprites/transparent_png/)　·　[裁片说明](jungle_sprites/docs/sprite_sources_and_notes.txt)

| 透明 PNG | 原图 | 图幅（像素） | 说明 |
| --- | --- | --- | --- |
| [七星瓢虫](jungle_sprites/transparent_png/cover_01_ladybird.png) | [裁片](jungle_sprites/raw_crops/cover_01_ladybird.png) | 77 × 80 | 选关封面 |
| [卷藤](jungle_sprites/transparent_png/cover_02_vine.png) | [裁片](jungle_sprites/raw_crops/cover_02_vine.png) | 138 × 96 | 选关封面 |
| [独眼海盗怪](jungle_sprites/transparent_png/cover_03_pirate.png) | [裁片](jungle_sprites/raw_crops/cover_03_pirate.png) | 251 × 205 | 前景木藤遮住了下边缘的一部分。 |

### 沙漠 · 选关封面

[沙漠封面](../menus_and_screens/05_raw_refs/ref_09_select_desert.jpg)　·　[透明图目录](desert_sprites/transparent_png/)　·　[裁片说明](desert_sprites/docs/sprite_sources_and_notes.txt)

| 透明 PNG | 原图 | 图幅（像素） | 说明 |
| --- | --- | --- | --- |
| [开花仙人掌](desert_sprites/transparent_png/cover_01_cactus.png) | [裁片](desert_sprites/raw_crops/cover_01_cactus.png) | 130 × 108 | 底部在书签缝线前截断。 |
| [木乃伊怪](desert_sprites/transparent_png/cover_02_mummy.png) | [裁片](desert_sprites/raw_crops/cover_02_mummy.png) | 229 × 196 | 保留木乃伊被仙人掌及台阶遮住后的可见区域。 |
| [红角小黑怪](desert_sprites/transparent_png/cover_03_horns.png) | [裁片](desert_sprites/raw_crops/cover_03_horns.png) | 65 × 65 | 选关封面 |

### 深海 · 选关封面

[深海封面](../menus_and_screens/05_raw_refs/ref_10_select_deepsea.jpg)　·　[透明图目录](deepsea_sprites/transparent_png/)　·　[裁片说明](deepsea_sprites/docs/sprite_sources_and_notes.txt)

| 透明 PNG | 原图 | 图幅（像素） | 说明 |
| --- | --- | --- | --- |
| [海星](deepsea_sprites/transparent_png/cover_01_starfish.png) | [裁片](deepsea_sprites/raw_crops/cover_01_starfish.png) | 111 × 109 | 选关封面 |
| [黄色小鱼](deepsea_sprites/transparent_png/cover_02_yellow_fish.png) | [裁片](deepsea_sprites/raw_crops/cover_02_yellow_fish.png) | 91 × 65 | 选关封面 |
| [橙色小鱼](deepsea_sprites/transparent_png/cover_03_orange_fish.png) | [裁片](deepsea_sprites/raw_crops/cover_03_orange_fish.png) | 62 × 43 | 选关封面 |
| [粉壳寄居蟹怪](deepsea_sprites/transparent_png/cover_04_hermit_crab.png) | [裁片](deepsea_sprites/raw_crops/cover_04_hermit_crab.png) | 300 × 236 | 下边缘受到贝壳和珊瑚遮挡。 |

## 收录范围

天际 2–12 关与丛林、沙漠、深海的关内实战画面保留为[完整截图](../mobile_screenshots/)。后面三组 `cover_` 文件来自选关封面，不代表实战中的尺寸和造型。
