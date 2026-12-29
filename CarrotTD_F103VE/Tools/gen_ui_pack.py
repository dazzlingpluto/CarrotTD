#!/usr/bin/env python3
"""
Pack 32 RGB565 indexed UI/map assets into Tools/CarrotTD_UI.bin (UI Pack v2) for
the upper W25Q64 partition (W25Q64_UI_BASE = 0x00580000, rel = 0x00180000):
  - 0..19:  20 menu screens (320x240, row-major), with 16..19 rebuilt UNLOCKED
  - 14 and 20..23: reserved aliases in the v2 index. Firmware draws single-map previews.
  - 24..31: 8 level map backgrounds (320x216, TILE-MAJOR: 60x1024 B + 10x768 B)

Also updates g_title_bg_pal / g_title_bg_idx in User/APP/game_assets.c from
01_main_menu_cn.png (+0 B internal Flash), and saves preview contact sheets.
"""

import math
import os
import random
import re
import struct
import zlib
import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter, ImageChops

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
REPO_ROOT = os.path.abspath(os.path.join(SCRIPT_DIR, "..", ".."))
ART_ROOT = os.path.join(REPO_ROOT, "CarrotTD_Art")
MENUS = os.path.join(ART_ROOT, "menus_and_screens")
CN_DIR = os.path.join(MENUS, "01_screens_cn")
BLK_DIR = os.path.join(MENUS, "02_screens_blank")
UI_DIR = os.path.join(MENUS, "03_ui_components")
CARD_DIR = os.path.join(MENUS, "04_chapter_cards")
SPR_DIR = os.path.join(ART_ROOT, "sky_sprites", "transparent_png")
TWR_DIR = os.path.join(ART_ROOT, "sky_ui_map_towers", "03_towers")
SUI_DIR = os.path.join(ART_ROOT, "sky_ui_map_towers", "02_ui")
SKY_MAP_DIR = os.path.join(ART_ROOT, "sky_ui_map_towers", "01_sky_map")

OUT_BIN = os.path.join(SCRIPT_DIR, "CarrotTD_UI.bin")
ASSETS_C = os.path.join(REPO_ROOT, "CarrotTD_F103VE", "User", "APP", "game_assets.c")
SCRATCH_DIR = os.environ.get("CARROTTD_PREVIEWS", os.path.join(SCRIPT_DIR, "previews"))
PREVIEW_MENUS_PNG = os.path.join(SCRATCH_DIR, "ui_pack_v2_menus.png")
PREVIEW_MAPS_PNG = os.path.join(SCRATCH_DIR, "ui_pack_v2_maps.png")

FONT_BOLD = r"C:\Windows\Fonts\msyhbd.ttc"
FONT_REG = r"C:\Windows\Fonts\msyh.ttc"

UI_PACK_MAGIC = 0x31304955  # "UI01" (kept identical for upload_ui.py compatibility)
UI_PACK_VERSION = 2
UI_PACK_HEADER_SIZE = 512
UI_MAX_SCREENS = 40
UI_MAX_SIZE = 0x00270000
ALIGN_BYTES = 256

LCD_W, LCD_H = 320, 240
MAP_W, MAP_H = 320, 216
TILE_SIZE = 32
GRID_COLS, GRID_ROWS = 10, 6
SKIRT_H = 24

# Exact 8 stage definitions (must match User/APP/game_core.c verbatim!)
STAGES = [
    {
        "id": 0, "theme": "sky", "title": "天际 1-1", "gold": 220,
        "path": [
            (0,1),(0,2),(0,3),(0,4),(1,4),(2,4),(3,4),(3,3),(4,3),(5,3),
            (6,3),(6,4),(7,4),(8,4),(9,4),(9,3),(9,2),(9,1),
        ],
        "carrot": (9,1),
        "obs": [(2,0,1),(4,0,2),(7,0,1),(1,2,1),(3,2,1),(6,2,1),(8,2,1),(4,4,2)],
    },
    {
        "id": 1, "theme": "sky", "title": "天际 1-2", "gold": 240,
        "path": [
            (3,1),(4,1),(5,1),(6,1),(7,1),(8,1),(8,2),(8,3),(7,3),(6,3),
            (5,3),(4,3),(3,3),(2,3),(1,3),(1,4),(1,5),(2,5),(3,5),(4,5),(5,5),(6,5),
        ],
        "carrot": (6,5),
        "obs": [(1,1,1),(8,0,2),(3,2,1),(5,2,1),(6,2,1),(4,4,1),(7,4,2),(0,4,1)],
    },
    {
        "id": 2, "theme": "jungle", "title": "丛林 2-1", "gold": 240,
        "path": [
            (0,1),(1,1),(2,1),(3,1),(4,1),(5,1),(6,1),(7,1),(8,1),(8,2),
            (8,3),(7,3),(6,3),(5,3),(4,3),(3,3),(2,3),(1,3),(1,4),(1,5),
            (2,5),(3,5),(4,5),(5,5),(6,5),(7,5),
        ],
        "carrot": (7,5),
        "obs": [(2,0,1),(4,0,2),(6,0,1),(8,0,1),(4,2,1),(6,2,1),(2,4,1),(9,3,1)],
    },
    {
        "id": 3, "theme": "jungle", "title": "丛林 2-2", "gold": 250,
        "path": [
            (1,4),(1,3),(1,2),(1,1),(2,1),(3,1),(4,1),(4,2),(4,3),(4,4),
            (4,5),(5,5),(6,5),(6,4),(6,3),(6,2),(7,2),(8,2),(9,2),(9,1),
        ],
        "carrot": (9,1),
        "obs": [(2,2,2),(3,0,1),(6,0,1),(5,1,1),(7,3,2),(0,1,1),(2,4,1),(5,3,1)],
    },
    {
        "id": 4, "theme": "desert", "title": "沙漠 3-1", "gold": 250,
        "path": [
            (0,2),(1,2),(1,3),(1,4),(1,5),(2,5),(3,5),(3,4),(3,3),(4,3),
            (5,3),(6,3),(6,4),(6,5),(7,5),(8,5),(9,5),(9,4),(9,3),(9,2),(9,1),
        ],
        "carrot": (9,1),
        "obs": [(4,4,2),(4,0,2),(2,1,1),(6,1,1),(2,4,1),(7,4,1),(0,4,1),(4,2,1)],
    },
    {
        "id": 5, "theme": "desert", "title": "沙漠 3-2", "gold": 260,
        "path": [
            (7,1),(6,1),(5,1),(4,1),(3,1),(2,1),(2,2),(3,2),(3,3),(3,4),
            (4,4),(5,4),(6,4),(7,4),(8,4),(8,5),(7,5),(6,5),(5,5),(4,5),
            (3,5),(2,5),(1,5),(1,4),
        ],
        "carrot": (1,4),
        "obs": [(5,2,2),(4,0,1),(2,0,1),(7,0,1),(7,2,2),(0,2,1),(9,2,1),(5,3,1)],
    },
    {
        "id": 6, "theme": "deepsea", "title": "深海 4-1", "gold": 260,
        "path": [
            (1,1),(1,2),(1,3),(1,4),(1,5),(2,5),(3,5),(4,5),(5,5),(6,5),
            (7,5),(8,5),(8,4),(8,3),(7,3),(6,3),(5,3),(4,3),(3,3),(3,2),(3,1),
        ],
        "carrot": (3,1),
        "obs": [(6,1,2),(2,2,1),(5,2,1),(9,1,1),(9,2,1),(0,4,1),(4,4,1),(6,4,1)],
    },
    {
        "id": 7, "theme": "deepsea", "title": "深海 4-2", "gold": 270,
        "path": [
            (6,2),(5,2),(4,2),(3,2),(3,1),(2,1),(1,1),(1,2),(1,3),(1,4),
            (2,4),(3,4),(4,4),(5,4),(6,4),(7,4),(8,4),(8,3),(8,2),(9,2),(9,1),
        ],
        "carrot": (9,1),
        "obs": [(4,0,2),(4,5,2),(1,0,1),(2,2,1),(4,3,1),(6,3,1),(2,5,1),(8,5,1)],
    },
]


def validate_stages():
    for st in STAGES:
        p = st["path"]
        assert len(p) == len(set(p)), f"Duplicate tile in stage {st['id']}"
        assert p[-1] == st["carrot"], f"Carrot mismatch in stage {st['id']}"
        for i in range(len(p)):
            c, r = p[i]
            assert 0 <= c < GRID_COLS and 0 <= r < GRID_ROWS, f"Out of bounds in stage {st['id']}: {(c,r)}"
            if i > 0:
                pc, pr = p[i - 1]
                assert abs(c - pc) + abs(r - pr) == 1, f"Non-adjacent path step in stage {st['id']}: {(pc,pr)}->{(c,r)}"
        pset = set(p)
        oset = set()
        for oc, orow, ow in st["obs"]:
            for k in range(ow):
                cell = (oc + k, orow)
                assert 0 <= cell[0] < GRID_COLS and 0 <= cell[1] < GRID_ROWS
                assert cell not in pset, f"Obstacle on path in stage {st['id']}: {cell}"
                assert cell not in oset, f"Obstacle overlap in stage {st['id']}: {cell}"
                oset.add(cell)


def font(size: int, bold: bool = True) -> ImageFont.FreeTypeFont:
    return ImageFont.truetype(FONT_BOLD if bold else FONT_REG, size)


def load_rgba(path: str) -> Image.Image:
    return Image.open(path).convert("RGBA")


def fit_box(im: Image.Image, max_w: int, max_h: int) -> Image.Image:
    w, h = im.size
    s = min(max_w / w, max_h / h)
    return im.resize((max(1, int(round(w * s))), max(1, int(round(h * s)))), Image.LANCZOS)


def draw_shadow_text(base, xy, text, fnt, fill, shadow=(0, 0, 0, 140), offset=(0, 3), anchor="mm"):
    d = ImageDraw.Draw(base)
    if shadow is not None and shadow[3] > 0:
        d.text((xy[0] + offset[0], xy[1] + offset[1]), text, font=fnt, fill=shadow, anchor=anchor)
    d.text(xy, text, font=fnt, fill=fill, anchor=anchor)


def draw_pill(base: Image.Image, box, fill, outline=None, width=0, highlight=None):
    ov = Image.new("RGBA", base.size, (0, 0, 0, 0))
    d = ImageDraw.Draw(ov)
    x0, y0, x1, y1 = box
    r = max(2, (y1 - y0) // 2)
    d.rounded_rectangle(box, radius=r, fill=fill, outline=outline, width=width)
    base.alpha_composite(ov)
    if highlight is not None:
        ov2 = Image.new("RGBA", base.size, (0, 0, 0, 0))
        d2 = ImageDraw.Draw(ov2)
        d2.rounded_rectangle((x0 + 6, y0 + 4, x1 - 6, y0 + (y1 - y0) // 2), radius=max(2, r // 2), fill=highlight)
        base.alpha_composite(ov2)


def add_drop_shadow(im: Image.Image, offset=(0, 12), radius=14, color=(20, 72, 14, 130)) -> Image.Image:
    pad = radius * 2 + max(abs(offset[0]), abs(offset[1]))
    w, h = im.size
    canvas = Image.new("RGBA", (w + 2 * pad, h + 2 * pad), (0, 0, 0, 0))
    alpha = im.split()[3]
    shad = Image.new("RGBA", (w, h), color)
    shad.putalpha(alpha.point(lambda p: int(p * (color[3] / 255.0))))
    canvas.paste(shad, (pad + offset[0], pad + offset[1]), shad)
    canvas = canvas.filter(ImageFilter.GaussianBlur(radius))
    canvas.alpha_composite(im, (pad, pad))
    return canvas


def _draw_outlined_text_320(base: Image.Image, xy, text, fnt, fill, outline=(0, 0, 0, 180), anchor="mm", offset=(1, 1)):
    d = ImageDraw.Draw(base)
    if outline is not None and outline[3] > 0:
        d.text((xy[0] + offset[0], xy[1] + offset[1]), text, font=fnt, fill=outline, anchor=anchor)
    d.text(xy, text, font=fnt, fill=fill, anchor=anchor)


def _settings_base_320(active_idx: int) -> Image.Image:
    raw = load_rgba(os.path.join(BLK_DIR, "02_settings_bg_blank.png"))
    im = raw.resize((LCD_W, LCD_H), Image.LANCZOS)

    # Top white glossy pill bar (x=54..310, y=5..33)
    draw_pill(
        im, (54, 5, 310, 33),
        fill=(242, 250, 255, 245), outline=(156, 204, 236, 230), width=1,
        highlight=(255, 255, 255, 180),
    )
    labels = ["选项", "数据统计", "制作方"]
    centers_x = [97, 182, 267]
    cy = 19
    ax = centers_x[active_idx]
    draw_pill(
        im, (ax - 40, 7, ax + 40, 31),
        fill=(28, 122, 206, 255), outline=(16, 82, 148, 240), width=1,
        highlight=(92, 174, 242, 120),
    )
    f_tab = font(14, True)
    for i, (cx, txt) in enumerate(zip(centers_x, labels)):
        if i == active_idx:
            _draw_outlined_text_320(im, (cx, cy), txt, f_tab, (255, 255, 255, 255), outline=(12, 54, 104, 210), offset=(0, 1))
        else:
            _draw_outlined_text_320(im, (cx, cy), txt, f_tab, (22, 86, 142, 255), outline=(255, 255, 255, 180), offset=(0, 1))

    # Enlarged wooden board (276x180 at x=22..298, y=48..228) covering small old board
    wood_tex = raw.crop((450, 320, 1080, 760)).resize((276, 180), Image.LANCZOS)
    mask = Image.new("L", (276, 180), 0)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, 275, 179), radius=14, fill=255)
    sh = Image.new("RGBA", (LCD_W, LCD_H), (0, 0, 0, 0))
    ImageDraw.Draw(sh).rounded_rectangle((24, 51, 300, 231), radius=14, fill=(8, 42, 86, 120))
    sh = sh.filter(ImageFilter.GaussianBlur(3))
    im.alpha_composite(sh)
    im.paste(wood_tex, (22, 48), mask)
    bd = Image.new("RGBA", (LCD_W, LCD_H), (0, 0, 0, 0))
    ImageDraw.Draw(bd).rounded_rectangle((22, 48, 297, 227), radius=14, outline=(138, 84, 28, 255), width=3)
    ImageDraw.Draw(bd).rounded_rectangle((25, 51, 294, 224), radius=11, outline=(255, 236, 178, 120), width=1)
    # Two hanging nails at top corners
    for nx in (38, 282):
        ImageDraw.Draw(bd).ellipse((nx - 4, 56, nx + 4, 64), fill=(92, 54, 20, 255), outline=(238, 198, 126, 255), width=1)
    im.alpha_composite(bd)
    return im


def make_settings_options(sfx_on: bool, bgm_on: bool) -> Image.Image:
    im = _settings_base_320(0)
    sfx_im = fit_box(load_rgba(os.path.join(UI_DIR, "07_toggle_sfx_on.png" if sfx_on else "08_toggle_sfx_off.png")), 104, 58)
    bgm_im = fit_box(load_rgba(os.path.join(UI_DIR, "09_toggle_bgm_on.png" if bgm_on else "10_toggle_bgm_off.png")), 104, 58)

    f_lbl = font(18, True)
    f_st = font(15, True)
    _draw_outlined_text_320(im, (96, 82), "音效", f_lbl, (92, 48, 14, 255), outline=(255, 244, 204, 200), offset=(0, 1))
    _draw_outlined_text_320(im, (224, 82), "背景音乐", f_lbl, (92, 48, 14, 255), outline=(255, 244, 204, 200), offset=(0, 1))

    im.alpha_composite(sfx_im, (96 - sfx_im.width // 2, 134 - sfx_im.height // 2))
    _draw_outlined_text_320(
        im, (96 + (-17 if sfx_on else 17), 134),
        "开启" if sfx_on else "关闭", f_st,
        (255, 255, 255, 255),
        outline=(146, 62, 10, 220) if sfx_on else (46, 54, 66, 220),
        offset=(0, 1),
    )

    im.alpha_composite(bgm_im, (224 - bgm_im.width // 2, 134 - bgm_im.height // 2))
    _draw_outlined_text_320(
        im, (224 + (-17 if bgm_on else 17), 134),
        "开启" if bgm_on else "关闭", f_st,
        (255, 255, 255, 255),
        outline=(146, 62, 10, 220) if bgm_on else (46, 54, 66, 220),
        offset=(0, 1),
    )

    d = ImageDraw.Draw(im)
    d.line((40, 178, 280, 178), fill=(168, 114, 52, 180), width=1)
    _draw_outlined_text_320(im, (160, 202), "轻触开关切换 · K2短按静音", font(13, True), (104, 58, 20, 255), outline=(255, 244, 204, 150), offset=(0, 1))
    return im.convert("RGB")


def make_settings_stats_base() -> Image.Image:
    """Native 320x240 enlarged stats panel; right side left clean for live 2x STM32 values."""
    im = _settings_base_320(1)
    labels = ["已通关关卡", "累计击杀", "累计建塔", "累计金币", "对抗胜场"]
    y0_list = [58, 90, 122, 154, 186]
    f_rk = font(14, True)
    for y0, k in zip(y0_list, labels):
        draw_pill(
            im, (34, y0, 286, y0 + 26),
            fill=(138, 86, 38, 236), outline=(88, 50, 16, 240), width=1,
            highlight=(255, 232, 180, 38),
        )
        _draw_outlined_text_320(im, (44, y0 + 13), k, f_rk, (255, 248, 228, 255), outline=(66, 32, 8, 210), anchor="lm", offset=(0, 1))
    return im.convert("RGB")


def make_settings_credits() -> Image.Image:
    im = _settings_base_320(2)
    logo = fit_box(load_rgba(os.path.join(ART_ROOT, "personal_logo", "dazzlingpluto-sky-dp.png")), 44, 44)
    im.alpha_composite(logo, (160 - logo.width // 2, 76 - logo.height // 2))

    _draw_outlined_text_320(im, (160, 114), "CarrotTD", font(18, True), (18, 92, 168, 255), outline=(255, 255, 255, 220), offset=(0, 1))
    _draw_outlined_text_320(im, (160, 138), "作者：dazzlingpluto", font(14, True), (96, 52, 18, 255), outline=(255, 244, 204, 180), offset=(0, 1))
    _draw_outlined_text_320(im, (160, 160), "STM32F103VE · uC/OS-III", font(13, True), (118, 66, 24, 255), outline=(255, 244, 204, 150), offset=(0, 1))

    draw_pill(im, (44, 178, 276, 206), fill=(26, 48, 82, 245), outline=(14, 28, 52, 255), width=1, highlight=(78, 118, 172, 70))
    _draw_outlined_text_320(im, (160, 192), "github.com/dazzlingpluto", font(13, True), (255, 255, 255, 255), outline=(0, 0, 0, 160), offset=(0, 1))
    return im.convert("RGB")


def _about_base_320(active_idx: int) -> Image.Image:
    raw = load_rgba(os.path.join(BLK_DIR, "03_about_grass_bg_blank.png"))
    im = raw.resize((LCD_W, LCD_H), Image.LANCZOS)

    # Use the same boundaries as GameCore_HandleTouch.
    wood_bar = raw.crop((450, 44, 1080, 128)).resize((259, 30), Image.LANCZOS)
    mask = Image.new("L", (259, 30), 0)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, 258, 29), radius=10, fill=255)
    im.paste(wood_bar, (52, 6), mask)
    ImageDraw.Draw(im).rounded_rectangle((52, 6, 310, 35), radius=10, outline=(112, 58, 18, 255), width=2)
    labels = ["本机指南", "帮助", "怪物", "炮塔"]
    centers_x = [94, 166, 224, 282]
    cy = 21
    ax = centers_x[active_idx]
    half = 39 if active_idx == 0 else 25
    draw_pill(
        im, (ax - half, 9, ax + half, 33),
        fill=(114, 58, 22, 255), outline=(72, 34, 10, 240), width=1,
        highlight=(158, 96, 48, 100),
    )
    f_tab = font(15, True)
    for i, (cx, txt) in enumerate(zip(centers_x, labels)):
        if i == active_idx:
            _draw_outlined_text_320(im, (cx, cy), txt, f_tab, (255, 248, 232, 255), outline=(52, 22, 6, 220), offset=(0, 1))
        else:
            _draw_outlined_text_320(im, (cx, cy), txt, f_tab, (78, 36, 12, 255), outline=(255, 236, 186, 160), offset=(0, 1))
    return im


def _help_canvas_320(page_str: str, caption: str):
    im = _about_base_320(1)
    fold = load_rgba(os.path.join(BLK_DIR, "04_about_help_fold_blank.png")).resize((294, 130), Image.LANCZOS)
    sh = Image.new("RGBA", (LCD_W, LCD_H), (0, 0, 0, 0))
    ImageDraw.Draw(sh).rounded_rectangle((15, 48, 308, 176), radius=6, fill=(14, 62, 10, 115))
    sh = sh.filter(ImageFilter.GaussianBlur(3))
    im.alpha_composite(sh)
    im.alpha_composite(fold, (13, 44))

    _draw_outlined_text_320(im, (160, 193), caption, font(15, True), (255, 255, 255, 255), outline=(14, 72, 8, 235), offset=(0, 1))
    draw_pill(im, (126, 210, 194, 232), fill=(22, 88, 14, 235), outline=(58, 152, 34, 210), width=1)
    _draw_outlined_text_320(im, (160, 221), page_str, font(14, True), (242, 255, 232, 255), outline=(0, 0, 0, 160), offset=(0, 1))
    return im


def make_about_help_1() -> Image.Image:
    im = _help_canvas_320("1/3", "点炮塔升级或出售，最高三级")
    t1 = fit_box(load_rgba(os.path.join(TWR_DIR, "01_bottle_lv1.png")), 46, 46)
    t2 = fit_box(load_rgba(os.path.join(TWR_DIR, "01_bottle_lvmax.png")), 46, 46)
    coin = fit_box(load_rgba(os.path.join(SPR_DIR, "09_carrot_coin.png")), 28, 28)

    xs = [62, 160, 258]
    im.alpha_composite(t1, (xs[0] - t1.width // 2, 92 - t1.height // 2))
    im.alpha_composite(t2, (xs[1] - t2.width // 2, 92 - t2.height // 2))
    im.alpha_composite(coin, (xs[2] - 20, 80))
    im.alpha_composite(coin, (xs[2] - 6, 86))
    im.alpha_composite(coin, (xs[2] - 13, 66))

    pills = [("炮塔", (46, 174, 68, 255)), ("升级", (28, 146, 224, 255)), ("出售", (232, 82, 68, 255))]
    f_p = font(13, True)
    for x, (lbl, col) in zip(xs, pills):
        draw_pill(im, (x - 32, 134, x + 32, 158), fill=col, outline=(255, 255, 255, 220), width=1)
        _draw_outlined_text_320(im, (x, 146), lbl, f_p, (255, 255, 255, 255), outline=(0, 0, 0, 170), offset=(0, 1))
    return im.convert("RGB")


def make_about_help_2() -> Image.Image:
    im = _help_canvas_320("2/3", "轻触空地选择炮塔建造！")
    t1 = fit_box(load_rgba(os.path.join(TWR_DIR, "01_bottle_lv1.png")), 46, 46)
    t2 = fit_box(load_rgba(os.path.join(TWR_DIR, "07_ice_star_lv1.png")), 46, 46)
    t3 = fit_box(load_rgba(os.path.join(TWR_DIR, "09_rocket_lv1.png")), 46, 46)

    xs = [62, 160, 258]
    info = [
        (t1, "50", (42, 174, 68, 255)),
        (t2, "70", (26, 152, 224, 255)),
        (t3, "100", (232, 92, 34, 255)),
    ]
    f_p = font(13, True)
    for x, (sp, lbl, col) in zip(xs, info):
        im.alpha_composite(sp, (x - sp.width // 2, 94 - sp.height // 2))
        draw_pill(im, (x - 38, 134, x + 38, 158), fill=col, outline=(255, 255, 255, 220), width=1)
        _draw_outlined_text_320(im, (x, 146), lbl, f_p, (255, 255, 255, 255), outline=(0, 0, 0, 170), offset=(0, 1))
    return im.convert("RGB")


def make_about_help_3() -> Image.Image:
    im = _help_canvas_320("3/3", "轻触障碍集火清除得金币！")
    bal = fit_box(load_rgba(os.path.join(SPR_DIR, "04_balloon_basket.png")), 48, 52)
    pl = fit_box(load_rgba(os.path.join(SPR_DIR, "05_ringed_planet.png")), 48, 48)
    pin = fit_box(load_rgba(os.path.join(SUI_DIR, "16_focus_target.png")), 24, 24)
    coin = fit_box(load_rgba(os.path.join(SPR_DIR, "09_carrot_coin.png")), 28, 28)

    xs = [62, 160, 258]
    im.alpha_composite(bal, (xs[0] - bal.width // 2, 92 - bal.height // 2))
    im.alpha_composite(pl, (xs[1] - pl.width // 2, 98 - pl.height // 2))
    im.alpha_composite(pin, (xs[1] - pin.width // 2, 62))
    im.alpha_composite(coin, (xs[2] - 20, 82))
    im.alpha_composite(coin, (xs[2] - 4, 86))
    im.alpha_composite(coin, (xs[2] - 12, 66))

    pills = [("障碍物", (234, 86, 56, 255)), ("集火", (24, 138, 224, 255)), ("+金币", (228, 152, 22, 255))]
    f_p = font(13, True)
    for x, (lbl, col) in zip(xs, pills):
        draw_pill(im, (x - 36, 134, x + 36, 158), fill=col, outline=(255, 255, 255, 220), width=1)
        _draw_outlined_text_320(im, (x, 146), lbl, f_p, (255, 255, 255, 255), outline=(0, 0, 0, 170), offset=(0, 1))
    return im.convert("RGB")


def make_device_guide(page):
    pages = [
        ("按键与触屏", [
            ("K1", "战斗中按一下暂停，再按继续"),
            ("K2", "短按切换静音，长按约 1.2 秒校准"),
            ("校准", "依次按住十字中心，采样后松手"),
            ("提示音", "每点短响，成功双响，失败长响"),
        ]),
        ("声音与状态", [
            ("喇叭", "顶栏开关控制全机静音"),
            ("声音", "设置里可分别开关音乐和音效"),
            ("FPS", "每秒绘制的画面数，静止时会降低"),
            ("CPU", "处理器占用率，每秒更新一次"),
        ]),
    ]
    title, lines = pages[page]
    im = _about_base_320(0)
    d = ImageDraw.Draw(im)
    d.rounded_rectangle((9, 46, 310, 204), radius=14, fill="#fff7e1", outline="#884924", width=2)
    d.text((160, 66), title, font=font(17), fill="#743916", anchor="mm")
    for i, (label, desc) in enumerate(lines):
        y = 95 + i * 29
        draw_pill(im, (18, y-11, 73, y+11), fill=(15, 112, 140, 255), highlight=(140, 232, 242, 70))
        d.text((46, y), label, font=font(13), fill="white", anchor="mm")
        f = font(14, False)
        assert d.textlength(desc, font=f) <= 225, desc
        d.text((80, y), desc, font=f, fill="#492a1d", anchor="lm")
    draw_pill(im, (116, 210, 204, 232), fill=(13, 86, 33, 255))
    d.text((160, 221), f"<  {page+1}/{len(pages)}  >", font=font(14), fill="white", anchor="mm")
    return im.convert("RGB")


def make_about_monsters() -> Image.Image:
    im = _about_base_320(2)
    board = load_rgba(os.path.join(BLK_DIR, "05_about_monster_board_blank.png")).resize((296, 186), Image.LANCZOS)
    im.alpha_composite(board, (12, 44))

    m1 = fit_box(load_rgba(os.path.join(SPR_DIR, "16_purple_cyclops_star.png")), 56, 56)
    m2 = fit_box(load_rgba(os.path.join(SPR_DIR, "19_yellow_rascal_monster.png")), 62, 48)
    m3 = fit_box(load_rgba(os.path.join(SPR_DIR, "21_green_cat_monster.png")), 68, 56)

    cols = [
        (68,  m1, "小喽喽", 0.55, 0.45),
        (160, m2, "飞行怪", 0.90, 0.35),
        (252, m3, "巨怪",   0.35, 0.95),
    ]
    d = ImageDraw.Draw(im)
    f_name = font(15, True)
    f_stat = font(12, True)
    for cx, spr, name, spd, hp in cols:
        im.alpha_composite(spr, (cx - spr.width // 2, 96 - spr.height // 2))
        _draw_outlined_text_320(im, (cx, 138), name, f_name, (255, 255, 255, 255), outline=(62, 30, 8, 240), offset=(1, 1))

        for label, by, frac, bar_col in (("速度", 162, spd, (252, 184, 38, 255)), ("血量", 184, hp, (84, 218, 72, 255))):
            _draw_outlined_text_320(im, (cx - 26, by), label, f_stat, (255, 244, 212, 255), outline=(58, 28, 6, 230), offset=(0, 1))
            bx0, bx1 = cx - 9, cx + 37
            d.rounded_rectangle((bx0, by - 5, bx1, by + 5), radius=4, fill=(48, 28, 12, 220), outline=(238, 212, 168, 180), width=1)
            fw = max(6, int(round((bx1 - bx0 - 2) * frac)))
            d.rounded_rectangle((bx0 + 1, by - 4, bx0 + 1 + fw, by + 4), radius=3, fill=bar_col)
    return im.convert("RGB")


def make_tower_backdrop():
    im = _about_base_320(3)

    # Wide horizontal cream card (276x158 at x=22..298, y=46..204)
    sh = Image.new("RGBA", (LCD_W, LCD_H), (0, 0, 0, 0))
    ImageDraw.Draw(sh).rounded_rectangle((24, 49, 300, 207), radius=14, fill=(14, 62, 10, 120))
    sh = sh.filter(ImageFilter.GaussianBlur(3))
    im.alpha_composite(sh)

    ov = Image.new("RGBA", (LCD_W, LCD_H), (0, 0, 0, 0))
    od = ImageDraw.Draw(ov)
    od.rounded_rectangle((22, 46, 297, 203), radius=14, fill=(255, 248, 228, 255), outline=(148, 96, 42, 255), width=3)
    od.rounded_rectangle((27, 51, 292, 198), radius=10, outline=(222, 196, 146, 210), width=1)
    im.alpha_composite(ov)
    return im.convert("RGB")


def dp_logo(size):
    logo = load_rgba(os.path.join(ART_ROOT, "personal_logo", "dazzlingpluto-sky-dp.png"))
    return fit_box(logo.crop(logo.getbbox()), size, size)


def make_star_screen():
    bg = load_rgba(os.path.join(BLK_DIR, "07_select_bg_blank.png"))
    draw_select_top_bar(bg, "选择关卡")
    im = bg.resize((320, 240), Image.LANCZOS)
    card = load_rgba(os.path.join(CARD_DIR, "01_card_github_star_blank.png")).resize((240, 182), Image.LANCZOS)
    im.alpha_composite(card, (40, 25))
    arrow = fit_box(load_rgba(os.path.join(UI_DIR, "12_arrow_right_blue.png")), 32, 32)
    im.alpha_composite(arrow, (281, 102))
    d = ImageDraw.Draw(im)
    # Rasterize at display size. Keep the repo name legible without the toast.
    d.rounded_rectangle((56, 96, 264, 159), radius=12, fill="#182937", outline="#ffda58", width=2)
    im.alpha_composite(dp_logo(28), (73, 105))
    d.text((178, 116), "GitHub ★ Star", font=font(18), anchor="mm", fill="#ffe16c")
    d.text((160, 142), "dazzlingpluto/CarrotTD", font=font(15), anchor="mm", fill="white")
    d.text((160, 181), "喜欢这个项目？请点个 Star", font=font(15), fill="#562711", anchor="mm")
    for i in range(5):
        x, r = 132 + i * 14, 4 if i == 0 else 3
        d.ellipse((x-r, 222-r, x+r, 222+r), fill="white" if i == 0 else "#86acba")
    return im.convert("RGB")


# -------------------------------------------------------------------------
# Unlocked Chapter Select Carousel Screens (16..19)
# -------------------------------------------------------------------------
def draw_select_top_bar(im: Image.Image, title: str, show_help: bool = True):
    # Subtle glossy dark teal header matching 08_select_sky_cn.png
    ov = Image.new("RGBA", im.size, (0, 0, 0, 0))
    d = ImageDraw.Draw(ov)
    d.rectangle((0, 0, 1536, 94), fill=(26, 78, 104, 175))
    d.rectangle((0, 0, 1536, 14), fill=(96, 168, 198, 70))
    d.line((0, 94, 1536, 94), fill=(12, 44, 62, 210), width=4)
    im.alpha_composite(ov)

    home = fit_box(load_rgba(os.path.join(UI_DIR, "05_btn_home_blue.png")), 72, 72)
    if show_help:
        # Match existing 08_select_sky_cn.png positions
        im.alpha_composite(home, (285 - home.width // 2, 47 - home.height // 2))
        qbtn = fit_box(load_rgba(os.path.join(UI_DIR, "02_btn_about_question.png")), 70, 70)
        im.alpha_composite(qbtn, (1251 - qbtn.width // 2, 47 - qbtn.height // 2))
    else:
        im.alpha_composite(home, (134 - home.width // 2, 47 - home.height // 2))

    draw_shadow_text(im, (768, 47), title, font(44, True), (255, 255, 255, 255), shadow=(10, 34, 52, 210), offset=(0, 3))


def make_unlocked_chapter_select(active_dot: int, card_file: str, badge_box, badge_rgb, badge_outline) -> Image.Image:
    im = load_rgba(os.path.join(BLK_DIR, "07_select_bg_blank.png"))
    draw_select_top_bar(im, "选择关卡", show_help=True)

    # Load chapter card and overwrite "9+3 / 9+9 张地图" pill with "2 张地图"
    card = load_rgba(os.path.join(CARD_DIR, card_file))
    draw_pill(card, badge_box, fill=badge_rgb, outline=badge_outline, width=3, highlight=(255, 255, 255, 48))
    cx = (badge_box[0] + badge_box[2]) // 2
    cy = (badge_box[1] + badge_box[3]) // 2
    draw_shadow_text(card, (cx, cy - 1), "2 张地图", font(30, True), (255, 255, 255, 255), shadow=(0, 0, 0, 120), offset=(0, 2))

    card_fit = fit_box(card, 780, 636)
    card_sh = add_drop_shadow(card_fit, offset=(0, 14), radius=16, color=(0, 0, 0, 140))
    im.alpha_composite(card_sh, (768 - card_sh.width // 2, 514 - card_sh.height // 2))

    # Red bookmark ribbon at bottom-right; center sits at (1018, 854) -> (212, 200) on 320x240
    # Leave ribbon interior clean for live STM32 "X/2" progress overlay!
    rib = fit_box(load_rgba(os.path.join(UI_DIR, "13_bookmark_ribbon.png")), 136, 180)
    im.alpha_composite(rib, (1018 - rib.width // 2, 858 - rib.height // 2))

    # Left & Right blue carousel arrows (match existing hit zones)
    arr_l = fit_box(load_rgba(os.path.join(UI_DIR, "11_arrow_left_blue.png")), 122, 122)
    arr_r = fit_box(load_rgba(os.path.join(UI_DIR, "12_arrow_right_blue.png")), 122, 122)
    im.alpha_composite(arr_l, (175 - arr_l.width // 2, 514 - arr_l.height // 2))
    im.alpha_composite(arr_r, (1361 - arr_r.width // 2, 514 - arr_r.height // 2))

    # 5 pagination dots at bottom
    d = ImageDraw.Draw(im)
    for i in range(5):
        dx = 768 + (i - 2) * 44
        dy = 962
        r = 12 if i == active_dot else 8
        col = (255, 255, 255, 255) if i == active_dot else (142, 168, 184, 190)
        d.ellipse((dx - r, dy - r, dx + r, dy + r), fill=col)

    return im.convert("RGB")


# -------------------------------------------------------------------------
# 3x Supersampled Level Map Renderer (960x648 -> 320x216)
# -------------------------------------------------------------------------
def _tile_center(c, r, s=3):
    return (c * TILE_SIZE * s + TILE_SIZE * s // 2, r * TILE_SIZE * s + TILE_SIZE * s // 2)


def _draw_swirl_pattern(im: Image.Image, color_rgba, spacing=120, seed=1):
    ov = Image.new("RGBA", im.size, (0, 0, 0, 0))
    d = ImageDraw.Draw(ov)
    rng = random.Random(seed)
    w, h = im.size
    for gy in range(-spacing // 2, h + spacing, spacing):
        for gx in range(-spacing // 2, w + spacing, spacing):
            ox = gx + rng.randint(-12, 12) + ((gy // spacing) & 1) * (spacing // 2)
            oy = gy + rng.randint(-12, 12)
            pts = []
            for t in range(18):
                ang = t * 0.55
                rad = 5 + t * 2.1
                pts.append((ox + math.cos(ang) * rad, oy + math.sin(ang) * rad))
            d.line(pts, fill=color_rgba, width=4)
    im.alpha_composite(ov)


def _make_path_mask(size, path_tiles, radius_px):
    mask = Image.new("L", size, 0)
    d = ImageDraw.Draw(mask)
    s = 3
    for i, (c, r) in enumerate(path_tiles):
        cx, cy = _tile_center(c, r, s)
        d.ellipse((cx - radius_px, cy - radius_px, cx + radius_px, cy + radius_px), fill=255)
        if i > 0:
            pc, pr = path_tiles[i - 1]
            px, py = _tile_center(pc, pr, s)
            # Stop the stroke at the center of each round cap.
            d.line((px, py, cx, cy), fill=255, width=2 * radius_px + 1)
    return mask


def load_aligned_sky1_from_game_assets_c() -> Image.Image:
    """Reconstruct exact pre-aligned 320x216 Sky 1-1 map from User/APP/game_assets.c."""
    with open(ASSETS_C, "r", encoding="utf-8") as f:
        src = f.read()
    m_pal = re.search(r"const uint16_t g_bg_sky_pal\[256\]\s*=\s*\{([^}]*)\};", src)
    m_idx = re.search(r"const uint8_t g_bg_sky_idx\[69120\]\s*=\s*\{([^}]*)\};", src)
    if not m_pal or not m_idx:
        raise RuntimeError("Could not find g_bg_sky_pal/g_bg_sky_idx in game_assets.c")
    pal_vals = [int(x.strip().rstrip("u"), 16) for x in m_pal.group(1).split(",") if x.strip()]
    idx_vals = [int(x.strip().rstrip("u"), 16) for x in m_idx.group(1).split(",") if x.strip()]
    if len(pal_vals) != 256 or len(idx_vals) != MAP_W * MAP_H:
        raise RuntimeError(f"Unexpected g_bg_sky sizes: pal={len(pal_vals)}, idx={len(idx_vals)}")
    lut = np.zeros((256, 3), dtype=np.uint8)
    for i, c in enumerate(pal_vals):
        lut[i, 0] = ((c >> 11) & 0x1F) << 3
        lut[i, 1] = ((c >> 5) & 0x3F) << 2
        lut[i, 2] = (c & 0x1F) << 3
    idx_arr = np.array(idx_vals, dtype=np.uint8).reshape((MAP_H, MAP_W))
    return Image.fromarray(lut[idx_arr], mode="RGB")


def make_main_menu_single_btn() -> Image.Image:
    """Main menu with clean ocean bottom and a single centered '开始游戏' button."""
    cn = load_rgba(os.path.join(CN_DIR, "01_main_menu_cn.png"))
    blank = load_rgba(os.path.join(BLK_DIR, "01_main_menu_blank.png"))
    w, h = cn.size

    # Keep logo/characters/icons from cn (y=0..771), feather over 24 px into blank ocean waves
    mask_arr = np.zeros((h, w), dtype=np.uint8)
    mask_arr[:772, :] = 255
    for y in range(772, 796):
        mask_arr[y, :] = int(round(255.0 * (795 - y) / 23.0))
    out = blank.copy()
    cn_masked = cn.copy()
    cn_masked.putalpha(Image.fromarray(mask_arr, mode="L"))
    out.alpha_composite(cn_masked)

    # Single centered glossy green pill button (480x150 @ center 768, 892)
    pill = load_rgba(os.path.join(UI_DIR, "03_btn_green_pill_blank.png"))
    pa = np.array(pill)[:, :, 3]
    ys, xs = np.where(pa > 40)
    if len(xs) > 0 and len(ys) > 0:
        pill = pill.crop((int(xs.min()), int(ys.min()), int(xs.max()) + 1, int(ys.max()) + 1))
    pill = pill.resize((480, 150), Image.LANCZOS)
    out.alpha_composite(pill, (768 - pill.width // 2, 892 - pill.height // 2))

    draw_shadow_text(
        out, (768, 890), "开始游戏", font(62, True),
        (255, 255, 255, 255), shadow=(18, 92, 26, 220), offset=(0, 4), anchor="mm",
    )
    out = out.resize((LCD_W, LCD_H), Image.LANCZOS)
    logo = dp_logo(33)
    # Thin white keyline makes the cyan mark readable against the ocean.
    pos = (LCD_W - 8 - logo.width, LCD_H - 7 - logo.height)
    alpha = Image.new("L", (LCD_W, LCD_H))
    alpha.paste(logo.getchannel("A"), pos)
    rim = Image.new("RGBA", out.size, (255, 255, 255, 255))
    rim.putalpha(alpha.filter(ImageFilter.MaxFilter(3)))
    out.alpha_composite(rim)
    out.alpha_composite(logo, pos)
    return out.convert("RGB")


def render_sky_map(st) -> Image.Image:
    if st["id"] == 0:
        return load_aligned_sky1_from_game_assets_c()

    # Sky 1-2: authentic sky backdrop + bottom cloud skirt + fluffy cloud road
    w, h = 960, 648
    bg = Image.open(os.path.join(SKY_MAP_DIR, "01_sky_bg.png")).convert("RGBA").resize((w, h), Image.LANCZOS)
    orig = Image.open(os.path.join(SKY_MAP_DIR, "03_bg_and_path.png")).convert("RGBA").resize((w, h), Image.LANCZOS)

    # Draw fluffy cloud path along Sky 1-2 waypoints with generous scalloped puffs
    s = 3
    ov_sh = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    ov_edge = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    ov_mid = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    ov_hi = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    d_sh, d_ed, d_md, d_hi = ImageDraw.Draw(ov_sh), ImageDraw.Draw(ov_edge), ImageDraw.Draw(ov_mid), ImageDraw.Draw(ov_hi)

    rng = random.Random(202 + st["id"])
    for i in range(len(st["path"])):
        c, r = st["path"][i]
        cx, cy = _tile_center(c, r, s)
        d_sh.ellipse((cx - 46, cy - 36, cx + 46, cy + 54), fill=(18, 92, 162, 105))
        d_ed.ellipse((cx - 44, cy - 44, cx + 44, cy + 44), fill=(192, 232, 252, 255))
        d_md.ellipse((cx - 38, cy - 38, cx + 38, cy + 38), fill=(230, 246, 255, 255))
        d_hi.ellipse((cx - 30, cy - 32, cx + 30, cy + 28), fill=(252, 254, 255, 255))
        # Extra scallops around corners/endpoints for authentic puffy silhouette
        for ang_deg in range(0, 360, 45):
            ang = math.radians(ang_deg + rng.randint(-10, 10))
            dist_p = rng.randint(24, 31)
            px_p = int(cx + math.cos(ang) * dist_p)
            py_p = int(cy + math.sin(ang) * dist_p)
            rad = rng.randint(15, 22)
            d_ed.ellipse((px_p - rad, py_p - rad, px_p + rad, py_p + rad), fill=(188, 230, 252, 255))
            d_md.ellipse((px_p - rad + 4, py_p - rad + 4, px_p + rad - 4, py_p + rad - 4), fill=(234, 248, 255, 255))
            d_hi.ellipse((px_p - rad + 8, py_p - rad + 6, px_p + rad - 8, py_p + rad - 8), fill=(255, 255, 255, 255))
        if i > 0:
            pc, pr = st["path"][i - 1]
            px, py = _tile_center(pc, pr, s)
            d_sh.line((px, py+9, cx, cy+9), width=81, fill=(18, 92, 162, 105))
            d_ed.line((px, py, cx, cy), width=69, fill=(192, 232, 252, 255))
            d_md.line((px, py, cx, cy), width=57, fill=(230, 246, 255, 255))
            d_hi.line((px, py-2, cx, cy-2), width=45, fill=(252, 254, 255, 255))
            steps = 4
            for k in range(steps + 1):
                mx = int(px + (cx - px) * (k / steps))
                my = int(py + (cy - py) * (k / steps))
                for side in (-1, 1):
                    if pc == c:
                        ox, oy = side * rng.randint(24, 30), rng.randint(-8, 8)
                    else:
                        ox, oy = rng.randint(-8, 8), side * rng.randint(24, 30)
                    rad = rng.randint(15, 22)
                    d_ed.ellipse((mx + ox - rad, my + oy - rad, mx + ox + rad, my + oy + rad), fill=(188, 230, 252, 255))
                    d_md.ellipse((mx + ox - rad + 4, my + oy - rad + 4, mx + ox + rad - 4, my + oy + rad - 4), fill=(234, 248, 255, 255))
                    d_hi.ellipse((mx + ox - rad + 8, my + oy - rad + 6, mx + ox + rad - 8, my + oy + rad - 8), fill=(255, 255, 255, 255))

    ov_sh = ov_sh.filter(ImageFilter.GaussianBlur(6))
    bg.alpha_composite(ov_sh)
    bg.alpha_composite(ov_edge)
    bg.alpha_composite(ov_mid)
    bg.alpha_composite(ov_hi)

    # Blend decorative cloud skirt cleanly below playable row 5
    skirt = orig.crop((0, 588, w, h))
    sa = np.array(skirt)
    for y in range(18):
        sa[y, :, 3] = int(sa[y, :, 3].mean() * (y / 18.0))
    bg.alpha_composite(Image.fromarray(sa, "RGBA"), (0, 588))

    return bg.convert("RGB").resize((MAP_W, MAP_H), Image.LANCZOS)


def render_jungle_map(st) -> Image.Image:
    w, h = 960, 648
    # Radial sunlit lime-emerald jungle turf
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    nx = (xx - w * 0.5) / (w * 0.62)
    ny = (yy - h * 0.42) / (h * 0.68)
    dist = np.clip(np.sqrt(nx * nx + ny * ny), 0.0, 1.2)
    if st["id"] == 2:
        c_in = np.array([154, 224, 34], dtype=np.float32)
        c_out = np.array([32, 168, 48], dtype=np.float32)
        swirl_c = (182, 238, 68, 48)
    else:
        c_in = np.array([62, 214, 128], dtype=np.float32)
        c_out = np.array([12, 134, 86], dtype=np.float32)
        swirl_c = (128, 240, 166, 46)
    t = np.clip(dist, 0.0, 1.0)[..., None]
    rgb = c_in * (1.0 - t) + c_out * t
    im = Image.fromarray(np.clip(rgb, 0, 255).astype(np.uint8), "RGB").convert("RGBA")
    _draw_swirl_pattern(im, swirl_c, spacing=116, seed=300 + st["id"])

    # Soft mud road mask
    outer_m = _make_path_mask((w, h), st["path"], 46)
    rim_m = _make_path_mask((w, h), st["path"], 41)
    core_m = _make_path_mask((w, h), st["path"], 35)

    # Subtle outer grass shadow
    sh = Image.new("RGBA", (w, h), (14, 82, 20, 115))
    sh.putalpha(outer_m.filter(ImageFilter.GaussianBlur(4)))
    im.alpha_composite(sh, (0, 4))

    # Dark olive soil rim + warm brown mud core
    rim_col = Image.new("RGBA", (w, h), (124, 82, 16, 255))
    im.paste(rim_col, (0, 0), rim_m)

    mud = Image.new("RGBA", (w, h), (168, 114, 24, 255))
    md = ImageDraw.Draw(mud)
    rng = random.Random(400 + st["id"])
    for _ in range(260):
        px, py = rng.randint(0, w), rng.randint(0, h)
        rx = rng.randint(6, 20)
        ry = int(rx * rng.uniform(0.65, 1.15))
        tone = rng.choice([(132, 86, 12, 150), (144, 94, 16, 130), (192, 136, 40, 110)])
        md.ellipse((px - rx, py - ry, px + rx, py + ry), fill=tone)
    im.paste(mud, (0, 0), core_m)

    # Decorative bottom jungle bushes & golden curled vines (in skirt row 6: y=576..648)
    sk = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    sd = ImageDraw.Draw(sk)
    for bx in range(-20, w + 40, 72):
        r = rng.randint(36, 52)
        by = h - rng.randint(6, 24)
        col = (24, 128, 32, 255) if (bx // 72) % 2 == 0 else (38, 156, 38, 255)
        sd.ellipse((bx - r, by - r, bx + r, by + r), fill=col, outline=(12, 76, 18, 255), width=3)
    # Golden curled vine accents at left & right corners
    for vx_base, dir_s in ((38, 1), (w - 38, -1)):
        for k in range(3):
            cx = vx_base + dir_s * (k * 56)
            cy = h - 18 - (k % 2) * 18
            sd.arc((cx - 32, cy - 26, cx + 32, cy + 26), 190 if dir_s > 0 else 280, 70 if dir_s > 0 else 160,
                   fill=(226, 166, 28, 255), width=14)
            sd.arc((cx - 32, cy - 26, cx + 32, cy + 26), 190 if dir_s > 0 else 280, 70 if dir_s > 0 else 160,
                   fill=(178, 108, 12, 255), width=4)
    im.alpha_composite(sk)
    return im.convert("RGB").resize((MAP_W, MAP_H), Image.LANCZOS)


def render_desert_map(st) -> Image.Image:
    w, h = 960, 648
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    nx = (xx - w * 0.5) / (w * 0.62)
    ny = (yy - h * 0.44) / (h * 0.68)
    dist = np.clip(np.sqrt(nx * nx + ny * ny), 0.0, 1.2)
    if st["id"] == 4:
        c_in = np.array([218, 152, 28], dtype=np.float32)
        c_out = np.array([138, 82, 8], dtype=np.float32)
    else:
        c_in = np.array([204, 138, 22], dtype=np.float32)
        c_out = np.array([124, 72, 6], dtype=np.float32)
    t = np.clip(dist, 0.0, 1.0)[..., None]
    rgb = c_in * (1.0 - t) + c_out * t
    # Fine sand grain
    rng_np = np.random.default_rng(500 + st["id"])
    rgb += rng_np.normal(0, 4.5, size=(h, w, 1))
    im = Image.fromarray(np.clip(rgb, 0, 255).astype(np.uint8), "RGB").convert("RGBA")
    _draw_swirl_pattern(im, (242, 186, 62, 30), spacing=128, seed=520 + st["id"])

    # Soft shadow under sandstone brick road
    outer_m = _make_path_mask((w, h), st["path"], 46)
    sh = Image.new("RGBA", (w, h), (72, 38, 4, 128))
    sh.putalpha(outer_m.filter(ImageFilter.GaussianBlur(4)))
    im.alpha_composite(sh, (0, 5))

    # Draw authentic carved golden-sandstone paving bricks along each tile of the path
    # Only bridge CONSECUTIVE path steps so adjacent parallel lanes stay visually distinct!
    road = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    rd = ImageDraw.Draw(road)
    s = 3
    rng = random.Random(600 + st["id"])
    linked = set()
    for i in range(1, len(st["path"])):
        a, b = st["path"][i - 1], st["path"][i]
        linked.add((a, b))
        linked.add((b, a))
    for c, r in st["path"]:
        x0, y0 = c * TILE_SIZE * s, r * TILE_SIZE * s
        pad = 6
        rd.rectangle((x0 + pad, y0 + pad, x0 + 96 - pad, y0 + 96 - pad), fill=(116, 78, 22, 255))
        rows_b = 2
        inner_h = 96 - 2 * pad
        bh = inner_h // rows_b
        for bi in range(rows_b):
            by0 = y0 + pad + bi * bh
            by1 = by0 + bh - 2
            split_x = rng.randint(36, 50) if bi == 0 else rng.randint(30, 44)
            for bx0, bx1 in ((x0 + pad, x0 + pad + split_x - 2), (x0 + pad + split_x, x0 + 96 - pad)):
                tone_d = rng.randint(-12, 12)
                base_c = (218 + tone_d, 186 + tone_d, 108 + tone_d // 2, 255)
                hi_c = (242 + tone_d // 2, 218 + tone_d // 2, 148, 255)
                lo_c = (176 + tone_d, 142 + tone_d, 72, 255)
                rd.rounded_rectangle((bx0, by0, bx1, by1), radius=4, fill=base_c, outline=(108, 72, 18, 255), width=2)
                rd.line((bx0 + 4, by0 + 3, bx1 - 4, by0 + 3), fill=hi_c, width=3)
                rd.line((bx0 + 4, by1 - 3, bx1 - 4, by1 - 3), fill=lo_c, width=3)
                if rng.random() < 0.45:
                    cx = rng.randint(bx0 + 8, bx1 - 8)
                    cy = rng.randint(by0 + 10, by1 - 10)
                    rd.line((cx, cy, cx + rng.randint(-8, 8), cy + rng.randint(4, 10)), fill=(138, 98, 36, 150), width=2)
        if ((c, r), (c + 1, r)) in linked:
            rd.rectangle((x0 + 96 - pad - 1, y0 + pad + 2, x0 + 96 + pad + 1, y0 + 96 - pad - 2), fill=(214, 182, 104, 255))
            rd.line((x0 + 96 - pad - 1, y0 + pad + 1, x0 + 96 + pad + 1, y0 + pad + 1), fill=(108, 72, 18, 255), width=2)
            rd.line((x0 + 96 - pad - 1, y0 + 96 - pad - 1, x0 + 96 + pad + 1, y0 + 96 - pad - 1), fill=(108, 72, 18, 255), width=2)
        if ((c, r), (c, r + 1)) in linked:
            rd.rectangle((x0 + pad + 2, y0 + 96 - pad - 1, x0 + 96 - pad - 2, y0 + 96 + pad + 1), fill=(214, 182, 104, 255))
            rd.line((x0 + pad + 1, y0 + 96 - pad - 1, x0 + pad + 1, y0 + 96 + pad + 1), fill=(108, 72, 18, 255), width=2)
            rd.line((x0 + 96 - pad - 1, y0 + 96 - pad - 1, x0 + 96 - pad - 1, y0 + 96 + pad + 1), fill=(108, 72, 18, 255), width=2)

    road.putalpha(ImageChops.multiply(road.getchannel("A"), outer_m))
    im.alpha_composite(road)

    # Bottom stepped Mayan golden pyramids on left & right skirt corners
    sk = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    sd = ImageDraw.Draw(sk)
    for px_c in (152, w - 152):
        # 4 stepped tiers
        for tier, (tw, ty0, ty1) in enumerate(((196, 628, 648), (156, 608, 628), (118, 590, 608), (78, 576, 590))):
            col_l = (232 - tier * 4, 178 - tier * 5, 62, 255)
            col_r = (176 - tier * 4, 120 - tier * 4, 22, 255)
            sd.rectangle((px_c - tw // 2, ty0, px_c, ty1), fill=col_l, outline=(112, 68, 8, 255), width=2)
            sd.rectangle((px_c, ty0, px_c + tw // 2, ty1), fill=col_r, outline=(112, 68, 8, 255), width=2)
        # Central dark stairs
        sd.polygon([(px_c - 16, 576), (px_c + 16, 576), (px_c + 26, 648), (px_c - 26, 648)], fill=(128, 78, 16, 255))
        for sy in range(582, 648, 8):
            sd.line((px_c - 20, sy, px_c + 20, sy), fill=(86, 48, 6, 200), width=2)
    # Small sandy pebbles in middle bottom skirt
    for rx in range(290, 670, 88):
        sd.ellipse((rx - 22, h - 30, rx + 26, h - 4), fill=(214, 146, 28, 255), outline=(112, 64, 8, 255), width=2)
        sd.ellipse((rx + 18, h - 22, rx + 48, h - 2), fill=(192, 124, 18, 255), outline=(112, 64, 8, 255), width=2)
    im.alpha_composite(sk)
    return im.convert("RGB").resize((MAP_W, MAP_H), Image.LANCZOS)


def render_deepsea_map(st) -> Image.Image:
    w, h = 960, 648
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    nx = (xx - w * 0.5) / (w * 0.58)
    ny = (yy - h * 0.44) / (h * 0.62)
    dist = np.clip(np.sqrt(nx * nx + ny * ny), 0.0, 1.2)
    if st["id"] == 6:
        c_in = np.array([58, 206, 248], dtype=np.float32)
        c_out = np.array([6, 98, 178], dtype=np.float32)
    else:
        c_in = np.array([38, 188, 244], dtype=np.float32)
        c_out = np.array([4, 78, 158], dtype=np.float32)
    t = np.clip(dist, 0.0, 1.0)[..., None]
    rgb = c_in * (1.0 - t) + c_out * t
    im = Image.fromarray(np.clip(rgb, 0, 255).astype(np.uint8), "RGB").convert("RGBA")

    # Subtle caustic water ripples & bubbles
    ov = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    od = ImageDraw.Draw(ov)
    rng = random.Random(700 + st["id"])
    for _ in range(14):
        cx = rng.randint(20, w - 20)
        cy = rng.randint(20, h - 80)
        rx = rng.randint(40, 110)
        ry = rng.randint(14, 34)
        od.ellipse((cx - rx, cy - ry, cx + rx, cy + ry), outline=(170, 242, 255, 36), width=4)
    for _ in range(36):
        bx = rng.randint(16, w - 16)
        by = rng.randint(16, h - 72)
        br = rng.randint(6, 18)
        od.ellipse((bx - br, by - br, bx + br, by + br), fill=(180, 244, 255, 34), outline=(228, 252, 255, 86), width=2)
        od.ellipse((bx - br // 2, by - br // 2, bx - br // 6, by - br // 6), fill=(255, 255, 255, 130))
    im.alpha_composite(ov)

    # Creamy pale-sand reef road with glowing cyan-white outer halo
    halo_m = _make_path_mask((w, h), st["path"], 48)
    edge_m = _make_path_mask((w, h), st["path"], 41)
    core_m = _make_path_mask((w, h), st["path"], 34)

    halo = Image.new("RGBA", (w, h), (112, 232, 255, 145))
    halo.putalpha(halo_m.filter(ImageFilter.GaussianBlur(7)))
    im.alpha_composite(halo)

    rim = Image.new("RGBA", (w, h), (222, 198, 138, 255))
    im.paste(rim, (0, 0), edge_m)

    sand = Image.new("RGBA", (w, h), (246, 232, 188, 255))
    sd = ImageDraw.Draw(sand)
    for _ in range(320):
        px, py = rng.randint(0, w), rng.randint(0, h)
        r = rng.randint(2, 6)
        col = rng.choice([(232, 208, 146, 150), (255, 248, 224, 170), (242, 186, 166, 90)])
        sd.ellipse((px - r, py - r, px + r, py + r), fill=col)
    im.paste(sand, (0, 0), core_m)

    # Decorative coral/pebble seabed skirt (row 6: y=576..648)
    sk = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    kd = ImageDraw.Draw(sk)
    for sx in range(28, w, 96):
        # Rounded blue shell pebble + coral sprigs + lime stone
        kd.line((sx + 20, h - 18, sx + 34, h - 54), fill=(228, 118, 72, 255), width=8)
        kd.line((sx + 28, h - 38, sx + 48, h - 46), fill=(242, 148, 96, 255), width=6)
        kd.ellipse((sx - 28, h - 44, sx + 26, h + 6), fill=(96, 204, 246, 255), outline=(28, 118, 178, 255), width=3)
        kd.ellipse((sx - 18, h - 38, sx - 2, h - 22), fill=(214, 246, 255, 190))
        kd.ellipse((sx + 16, h - 32, sx + 52, h + 4), fill=(198, 228, 66, 255), outline=(118, 144, 24, 255), width=3)
        kd.ellipse((sx - 44, h - 22, sx - 16, h + 4), fill=(248, 214, 92, 255), outline=(156, 118, 22, 255), width=3)
    im.alpha_composite(sk)
    return im.convert("RGB").resize((MAP_W, MAP_H), Image.LANCZOS)


def render_stage_map(st) -> Image.Image:
    th = st["theme"]
    if th == "sky":
        return render_sky_map(st)
    if th == "jungle":
        return render_jungle_map(st)
    if th == "desert":
        return render_desert_map(st)
    return render_deepsea_map(st)


# -------------------------------------------------------------------------
# RGB565 Indexed Quantization (Row-Major for menus, Tile-Major for maps)
# -------------------------------------------------------------------------
def quantize_rgb565(im_rgb: Image.Image, target_w: int, target_h: int, dither: bool = True):
    small = im_rgb.resize((target_w, target_h), Image.LANCZOS) if im_rgb.size != (target_w, target_h) else im_rgb
    d_mode = Image.Dither.FLOYDSTEINBERG if dither else Image.Dither.NONE
    q = small.quantize(colors=256, method=Image.Quantize.MEDIANCUT, dither=d_mode)
    raw_pal = q.getpalette() or [0] * 768
    raw_pal = (raw_pal + [0] * 768)[:768]
    pal565 = []
    for i in range(256):
        r, g, b = raw_pal[i * 3], raw_pal[i * 3 + 1], raw_pal[i * 3 + 2]
        c = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)
        pal565.append(c)
    idx_bytes = bytes(q.tobytes())
    assert len(idx_bytes) == target_w * target_h

    idx_arr = np.frombuffer(idx_bytes, dtype=np.uint8).reshape((target_h, target_w))
    pal_lut = np.zeros((256, 3), dtype=np.uint8)
    for i, c in enumerate(pal565):
        pal_lut[i, 0] = ((c >> 11) & 0x1F) << 3
        pal_lut[i, 1] = ((c >> 5) & 0x3F) << 2
        pal_lut[i, 2] = (c & 0x1F) << 3
    rec_im = Image.fromarray(pal_lut[idx_arr], mode="RGB")
    return pal565, idx_bytes, rec_im


def to_tile_major(idx_bytes: bytes) -> bytes:
    """Reorder 320x216 row-major indices into 60x(32x32) + 10x(32x24) contiguous tiles."""
    arr = np.frombuffer(idx_bytes, dtype=np.uint8).reshape((MAP_H, MAP_W))
    out = bytearray()
    for r in range(GRID_ROWS):
        y0 = r * TILE_SIZE
        for c in range(GRID_COLS):
            x0 = c * TILE_SIZE
            out.extend(arr[y0 : y0 + TILE_SIZE, x0 : x0 + TILE_SIZE].tobytes())
    y0 = GRID_ROWS * TILE_SIZE
    for c in range(GRID_COLS):
        x0 = c * TILE_SIZE
        out.extend(arr[y0 : y0 + SKIRT_H, x0 : x0 + TILE_SIZE].tobytes())
    assert len(out) == MAP_W * MAP_H
    return bytes(out)


def format_c_array_u16(vals, per_line=16):
    lines = []
    for i in range(0, len(vals), per_line):
        lines.append("    " + ",".join(f"0x{v:04X}u" for v in vals[i : i + per_line]) + ",")
    return "\n".join(lines)


def format_c_array_u8(data: bytes, per_line=24):
    lines = []
    for i in range(0, len(data), per_line):
        lines.append("    " + ",".join(f"0x{b:02X}u" for b in data[i : i + per_line]) + ",")
    return "\n".join(lines)


def update_main_menu_in_game_assets_c(pal565, idx_bytes):
    with open(ASSETS_C, "r", encoding="utf-8") as f:
        src = f.read()

    new_pal = "const uint16_t g_title_bg_pal[256] = {\n" + format_c_array_u16(pal565) + "\n};"
    new_idx = "const uint8_t g_title_bg_idx[76800] = {\n" + format_c_array_u8(idx_bytes) + "\n};"

    src2, n1 = re.subn(r"const uint16_t g_title_bg_pal\[256\]\s*=\s*\{[^}]*\};", new_pal, src, count=1)
    src3, n2 = re.subn(r"const uint8_t g_title_bg_idx\[76800\]\s*=\s*\{[^}]*\};", new_idx, src2, count=1)
    if n1 != 1 or n2 != 1:
        raise RuntimeError(f"Failed to replace g_title_bg arrays in game_assets.c (n1={n1}, n2={n2})")

    with open(ASSETS_C, "w", encoding="utf-8") as f:
        f.write(src3)
    print(f"Updated g_title_bg_pal/idx in {ASSETS_C} (+0 B Flash)")


def main():
    validate_stages()
    print("Validated all 8 stage definitions (paths, bounds, obstacle separation).")

    # Stage Select reads these same map tiles at runtime.
    map_imgs = [render_stage_map(st) for st in STAGES]

    screens_menu = [
        ("00_MAIN_MENU",       make_main_menu_single_btn()),
        ("01_SET_OPT_11",      make_settings_options(True, True)),
        ("02_SET_OPT_01",      make_settings_options(False, True)),
        ("03_SET_OPT_10",      make_settings_options(True, False)),
        ("04_SET_OPT_00",      make_settings_options(False, False)),
        ("05_SET_STATS",       make_settings_stats_base()),
        ("06_SET_CREDITS",     make_settings_credits()),
        ("07_ABOUT_HELP_1",    make_about_help_1()),
        ("08_ABOUT_HELP_2",    make_about_help_2()),
        ("09_ABOUT_HELP_3",    make_about_help_3()),
        ("10_DEVICE_1",        make_device_guide(0)),
        ("11_ABOUT_MONSTERS",  make_about_monsters()),
        ("12_ABOUT_TOWER_1",   make_tower_backdrop()),
        ("13_DEVICE_2",        make_device_guide(1)),
        ("14_RESERVED",        None),
        ("15_SEL_GITHUB",      make_star_screen()),
        ("16_SEL_SKY",         make_unlocked_chapter_select(1, "02_card_sky_cn.png",     (512, 99, 710, 155), (22, 128, 198, 255), (14, 92, 152, 255))),
        ("17_SEL_JUNGLE",      make_unlocked_chapter_select(2, "03_card_jungle_cn.png",  (504, 99, 702, 155), (76, 158, 36, 255),  (46, 112, 20, 255))),
        ("18_SEL_DESERT",      make_unlocked_chapter_select(3, "04_card_desert_cn.png",  (504, 99, 702, 155), (164, 110, 28, 255), (112, 70, 12, 255))),
        ("19_SEL_DEEPSEA",     make_unlocked_chapter_select(4, "05_card_deepsea_cn.png", (320, 93, 518, 152), (18, 106, 196, 255), (12, 70, 146, 255))),
        ("20_RESERVED", None), ("21_RESERVED", None),
        ("22_RESERVED", None), ("23_RESERVED", None),
    ]
    assert len(screens_menu) == 24

    map_entries = [
        ("24_MAP_SKY_1",     map_imgs[0]),
        ("25_MAP_SKY_2",     map_imgs[1]),
        ("26_MAP_JUNGLE_1",  map_imgs[2]),
        ("27_MAP_JUNGLE_2",  map_imgs[3]),
        ("28_MAP_DESERT_1",  map_imgs[4]),
        ("29_MAP_DESERT_2",  map_imgs[5]),
        ("30_MAP_DEEPSEA_1", map_imgs[6]),
        ("31_MAP_DEEPSEA_2", map_imgs[7]),
    ]
    assert len(map_entries) == 8

    payload = bytearray()
    entries = []
    menu_previews = []
    map_previews = []

    print(f"{'ID':<3} {'Name':<18} {'Size':>7} {'Offset':>10} {'Bytes':>8}")
    print("-" * 52)

    for sid, (name, im_rgb) in enumerate(screens_menu):
        if im_rgb is None:
            # Keep all map and menu IDs stable. Reuse a valid entry without
            # storing the removed page or any of the old two-map cards.
            alias = 10 if sid == 14 else sid - 4
            entries.append(entries[alias])
            menu_previews.append((name, menu_previews[alias][1]))
            continue
        use_dither = not (1 <= sid <= 15)
        pal565, idx_bytes, rec_im = quantize_rgb565(im_rgb, LCD_W, LCD_H, dither=use_dither)
        if sid == 0:
            update_main_menu_in_game_assets_c(pal565, idx_bytes)

        rel_off = UI_PACK_HEADER_SIZE + len(payload)
        assert (rel_off % ALIGN_BYTES) == 0, f"Unaligned offset 0x{rel_off:X}"
        blob = struct.pack("<256H", *pal565) + idx_bytes
        payload.extend(blob)
        entries.append((rel_off, LCD_W, LCD_H))
        menu_previews.append((name, rec_im))
        print(f"{sid:<3} {name:<18} 320x240 0x{rel_off:08X} {len(blob):8d}")

    for idx_m, (name, im_rgb) in enumerate(map_entries):
        sid = 24 + idx_m
        pal565, idx_bytes, rec_im = quantize_rgb565(im_rgb, MAP_W, MAP_H)
        tm_bytes = to_tile_major(idx_bytes)

        rel_off = UI_PACK_HEADER_SIZE + len(payload)
        assert (rel_off % ALIGN_BYTES) == 0, f"Unaligned offset 0x{rel_off:X}"
        blob = struct.pack("<256H", *pal565) + tm_bytes
        payload.extend(blob)
        entries.append((rel_off, MAP_W, MAP_H))
        map_previews.append((name, rec_im))
        print(f"{sid:<3} {name:<18} 320x216 0x{rel_off:08X} {len(blob):8d}")

    assert len(entries) == 32
    total_size = UI_PACK_HEADER_SIZE + len(payload)
    assert total_size <= UI_MAX_SIZE, f"UI pack exceeds W25Q64_UI_MAX_SIZE: {total_size} > {UI_MAX_SIZE}"
    crc = zlib.crc32(payload) & 0xFFFFFFFF

    hdr = bytearray()
    hdr.extend(struct.pack("<IIIII", UI_PACK_MAGIC, UI_PACK_VERSION, len(entries), total_size, crc))
    for i in range(UI_MAX_SCREENS):
        if i < len(entries):
            hdr.extend(struct.pack("<IHH", *entries[i]))
        else:
            hdr.extend(struct.pack("<IHH", 0, 0, 0))
    assert len(hdr) <= UI_PACK_HEADER_SIZE
    hdr.extend(b"\x00" * (UI_PACK_HEADER_SIZE - len(hdr)))

    with open(OUT_BIN, "wb") as f:
        f.write(hdr)
        f.write(payload)

    print("-" * 52)
    print(f"Wrote {OUT_BIN}: {total_size} bytes ({total_size / 1024.0:.2f} KB / {UI_MAX_SIZE / 1024.0:.2f} KB), CRC32=0x{crc:08X}")
    print(f"Headroom in UI partition: {UI_MAX_SIZE - total_size} bytes ({(UI_MAX_SIZE - total_size) / 1024.0:.2f} KB)")

    os.makedirs(SCRATCH_DIR, exist_ok=True)
    f_lbl = font(14, True)

    # Preview 1: Focus on updated & new menus (16..23 + stats 05) in 3x3 grid + full 4x6 optional
    cols, rows = 4, 6
    pad_x, pad_y = 12, 22
    cw = cols * LCD_W + (cols + 1) * pad_x
    ch = rows * LCD_H + (rows + 1) * pad_y + 16
    sheet = Image.new("RGB", (cw, ch), (24, 34, 46))
    sd = ImageDraw.Draw(sheet)
    for i, (name, rec_im) in enumerate(menu_previews):
        c, r = i % cols, i // cols
        x = pad_x + c * (LCD_W + pad_x)
        y = 10 + pad_y + r * (LCD_H + pad_y)
        sheet.paste(rec_im, (x, y))
        sd.text((x + 4, y - 18), name, font=f_lbl, fill=(224, 242, 255))
    sheet.save(PREVIEW_MENUS_PNG, "PNG")
    print(f"Saved menu preview sheet: {PREVIEW_MENUS_PNG}")

    # Preview 2: All 8 quantized 320x216 maps in 2x4 grid (with subtle tile grid overlay option off for clean look)
    mcols, mrows = 2, 4
    mcw = mcols * MAP_W + (mcols + 1) * 16
    mch = mrows * MAP_H + (mrows + 1) * 28 + 12
    msheet = Image.new("RGB", (mcw, mch), (20, 28, 38))
    md = ImageDraw.Draw(msheet)
    for i, (name, rec_im) in enumerate(map_previews):
        c, r = i % mcols, i // mcols
        x = 16 + c * (MAP_W + 16)
        y = 8 + 24 + r * (MAP_H + 28)
        msheet.paste(rec_im, (x, y))
        md.text((x + 4, y - 18), name, font=f_lbl, fill=(235, 245, 255))
    msheet.save(PREVIEW_MAPS_PNG, "PNG")
    print(f"Saved maps preview sheet: {PREVIEW_MAPS_PNG}")


if __name__ == "__main__":
    main()
