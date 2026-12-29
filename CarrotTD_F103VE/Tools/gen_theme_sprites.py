#!/usr/bin/env python3
"""
Generate 19 theme-specific RGB565 sprites for Jungle, Desert, and DeepSea themes:
- 10 sprites from CarrotTD_Art/original_cutouts/{jungle,desert,deepsea}_sprites/transparent_png/
- 9 obstacle sprites cleanly keyed from CarrotTD_Art/mobile_screenshots/

Updates:
- CarrotTD_F103VE/User/APP/game_assets.c (between THEME_SPRITES_BEGIN/END markers)
- CarrotTD_F103VE/User/APP/game_assets.h (between THEME_SPRITES_BEGIN/END markers)

Also renders a visual contact sheet to verify masks & edges on both checkerboard
and theme ground colors.
"""

import os
import re
from collections import deque
import numpy as np
from PIL import Image, ImageDraw, ImageFont

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
REPO_ROOT = os.path.abspath(os.path.join(SCRIPT_DIR, "..", ".."))
ART_ROOT = os.path.join(REPO_ROOT, "CarrotTD_Art")
CUTOUTS = os.path.join(ART_ROOT, "original_cutouts")
SHOTS = os.path.join(ART_ROOT, "mobile_screenshots")

ASSETS_C = os.path.join(REPO_ROOT, "CarrotTD_F103VE", "User", "APP", "game_assets.c")
ASSETS_H = os.path.join(REPO_ROOT, "CarrotTD_F103VE", "User", "APP", "game_assets.h")

PREVIEW_PNG = os.path.join(REPO_ROOT, "CarrotTD_F103VE", "Doc", "theme_sprites_preview.png")

SPR_KEY_TRANS = 0x0001
SPR_KEY_SHADOW = 0x0002

MARK_BEGIN = "/* === THEME_SPRITES_BEGIN === */"
MARK_END = "/* === THEME_SPRITES_END === */"

FONT_BOLD = r"C:\Windows\Fonts\msyhbd.ttc"


def load_rgba(path: str) -> Image.Image:
    return Image.open(path).convert("RGBA")


def trim_and_fit(im: Image.Image, target_w: int, target_h: int) -> Image.Image:
    """Trim transparent margin and fit cleanly inside target_w x target_h centered."""
    arr = np.array(im)
    alpha = arr[:, :, 3]
    ys, xs = np.where(alpha >= 48)
    if len(xs) > 0 and len(ys) > 0:
        x0, x1 = int(xs.min()), int(xs.max()) + 1
        y0, y1 = int(ys.min()), int(ys.max()) + 1
        im = im.crop((x0, y0, x1, y1))

    w, h = im.size
    scale = min(target_w / max(1, w), target_h / max(1, h))
    nw = max(1, int(round(w * scale)))
    nh = max(1, int(round(h * scale)))
    resized = im.resize((nw, nh), Image.LANCZOS)

    canvas = Image.new("RGBA", (target_w, target_h), (0, 0, 0, 0))
    ox = (target_w - nw) // 2
    oy = (target_h - nh) // 2
    canvas.alpha_composite(resized, (ox, oy))
    return canvas


def extract_bg_keyed(
    src_path: str,
    crop_box,
    bg_mode: str,
    dist_lo: float,
    dist_hi: float,
    keep_shadow_dark: bool = True,
    extra_fn=None,
) -> Image.Image:
    """
    Flood-fill from border pixels matching the theme background color model so
    interior colors (like white windmill sails or light sand highlights) remain intact.
    """
    im = Image.open(src_path).convert("RGB").crop(crop_box)
    arr = np.array(im, dtype=np.float32)
    h, w, _ = arr.shape
    r, g, b = arr[:, :, 0], arr[:, :, 1], arr[:, :, 2]

    # Sample border pixels to estimate local background color
    border = np.concatenate([arr[0, :], arr[-1, :], arr[:, 0], arr[:, -1]], axis=0)
    bg_med = np.median(border, axis=0)

    if bg_mode == "jungle_green":
        # Swirly jungle grass: green strongly dominates blue/red, bright teal-green or lime
        dist = np.sqrt(((r - bg_med[0]) * 1.1) ** 2 + ((g - bg_med[1]) * 0.8) ** 2 + ((b - bg_med[2]) * 1.2) ** 2)
        is_bg_like = ((g > r + 28) & (g > 115) & (dist < dist_hi * 1.35)) | (dist < dist_lo)
        # Protect bright neutral white (windmill sails), yellow-green stump rings, and dark brown wood/soil
        is_bg_like &= ~((r > 195) & (g > 195) & (b > 195))
        is_bg_like &= ~((r > 105) & (g > 115) & (b < 80))
        is_bg_like &= ~((r > g - 8) & (b < 85))
    elif bg_mode == "jungle_windmill":
        # Windmill sits on a brown soil mound over green grass
        dist = np.sqrt(((r - bg_med[0]) * 1.1) ** 2 + ((g - bg_med[1]) * 0.8) ** 2 + ((b - bg_med[2]) * 1.2) ** 2)
        is_bg_like = ((g > r + 32) & (g > 120) & (r < 115)) | (dist < dist_lo)
        # Protect white sails & dark teal/blue body
        is_bg_like &= ~((r > 180) & (g > 180) & (b > 180))
        is_bg_like &= ~((g > 130) & (b > 110) & (r < 60) & (dist > dist_lo * 0.8))
    elif bg_mode == "desert_sand":
        # Warm golden-brown desert ground with subtle radial vignette
        dist = np.sqrt((r - bg_med[0]) ** 2 + (g - bg_med[1]) ** 2 + (b - bg_med[2]) ** 2)
        is_bg_like = (dist < dist_hi) & (b < 75) & (r > g * 1.15)
        # Protect orange-red boxes & bright gold/ivory skull/chest
        is_bg_like &= ~((r > 195) & (g > 135))
        is_bg_like &= ~((r > 180) & (g < 88))
        # Also detect dark-brown desert bg swirl/vignette near border
        is_bg_like |= (dist < dist_lo)
    elif bg_mode == "desert_dark_sand":
        # Desert sand near middle/lower region: slightly richer amber/brown
        dist = np.sqrt((r - bg_med[0]) ** 2 + (g - bg_med[1]) ** 2 + (b - bg_med[2]) ** 2)
        is_bg_like = (dist < dist_hi) & (r < 188) & (b < 58) & (r > g * 1.18)
        is_bg_like &= ~((r > 180) & (g > 110))
        is_bg_like |= (dist < dist_lo)
    elif bg_mode == "deepsea_blue":
        # Clean cerulean/azure water background
        dist = np.sqrt(((r - bg_med[0]) * 1.2) ** 2 + ((g - bg_med[1]) * 1.0) ** 2 + ((b - bg_med[2]) * 0.85) ** 2)
        is_bg_like = ((b > r + 45) & (b > 140) & (g > r + 25) & (dist < dist_hi * 1.35)) | (dist < dist_lo)
        # Protect bright white/cyan specular highlights on blue shell and warm wood/gold/coral
        is_bg_like &= ~((r > 175) & (g > 185))
        is_bg_like &= ~((r > 140) & (g > 95) & (b < 140))
    else:
        dist = np.sqrt((r - bg_med[0]) ** 2 + (g - bg_med[1]) ** 2 + (b - bg_med[2]) ** 2)
        is_bg_like = dist < dist_hi

    if extra_fn is not None:
        is_bg_like = extra_fn(arr, is_bg_like, bg_med)

    # Flood-fill exterior background from all 4 border edges
    bg_mask = np.zeros((h, w), dtype=bool)
    q = deque()
    for x in range(w):
        if is_bg_like[0, x] and not bg_mask[0, x]:
            bg_mask[0, x] = True
            q.append((0, x))
        if is_bg_like[h - 1, x] and not bg_mask[h - 1, x]:
            bg_mask[h - 1, x] = True
            q.append((h - 1, x))
    for y in range(h):
        if is_bg_like[y, 0] and not bg_mask[y, 0]:
            bg_mask[y, 0] = True
            q.append((y, 0))
        if is_bg_like[y, w - 1] and not bg_mask[y, w - 1]:
            bg_mask[y, w - 1] = True
            q.append((y, w - 1))

    while q:
        cy, cx = q.popleft()
        for ny, nx in ((cy - 1, cx), (cy + 1, cx), (cy, cx - 1), (cy, cx + 1)):
            if 0 <= ny < h and 0 <= nx < w and not bg_mask[ny, nx] and is_bg_like[ny, nx]:
                bg_mask[ny, nx] = True
                q.append((ny, nx))

    # Build RGBA output with gentle 1px fringe softening against background
    alpha = np.where(bg_mask, 0, 255).astype(np.uint8)
    out = np.zeros((h, w, 4), dtype=np.uint8)
    out[:, :, :3] = np.clip(arr, 0, 255).astype(np.uint8)
    out[:, :, 3] = alpha

    # Also treat enclosed background pockets (e.g. between windmill sails!) for windmill
    if bg_mode == "jungle_windmill":
        # Open-air green gaps between the 4 white lattice sails
        gap_green = (g > r + 42) & (g > 135) & (r < 110) & (b < 140)
        # Keep only green pixels whose neighbors aren't deep teal body of windmill
        out[gap_green, 3] = 0

    # Gentle edge fringe feathering
    if keep_shadow_dark:
        # Any opaque pixel adjacent to bg_mask that is very close to bg color gets alpha 0
        padded = np.pad(bg_mask, 1, mode="constant", constant_values=True)
        adj_bg = padded[:-2, 1:-1] | padded[2:, 1:-1] | padded[1:-1, :-2] | padded[1:-1, 2:]
        lum = 0.299 * r + 0.587 * g + 0.114 * b
        if bg_mode in ("jungle_green", "jungle_windmill"):
            fringe = adj_bg & (~bg_mask) & (g > r + 26) & (g > 115) & (r < 105)
            out[fringe, 3] = 0
        elif bg_mode == "deepsea_blue":
            fringe = adj_bg & (~bg_mask) & (b > r + 28) & (g > r + 15) & (lum < 190)
            out[fringe, 3] = 0
        elif bg_mode == "desert_chest":
            fringe = adj_bg & (~bg_mask) & (dist < dist_lo * 0.95) & (b < 55)
            out[fringe, 3] = 0
        elif bg_mode.startswith("desert"):
            fringe = adj_bg & (~bg_mask) & (dist < dist_hi * 1.1) & (b < 70)
            out[fringe, 3] = 0
            # Ground shadow directly beneath desert props -> soft shadow key
            shadow_px = adj_bg & (out[:, :, 3] > 0) & (lum < 72) & (r > b + 20)
            out[shadow_px, 3] = 135

    return Image.fromarray(out, mode="RGBA")


def rgba_to_rgb565_list(im: Image.Image):
    """Convert RGBA PIL image to list of uint16 RGB565 with SPR_KEY_TRANS / SPR_KEY_SHADOW."""
    arr = np.array(im, dtype=np.uint8)
    h, w, _ = arr.shape
    vals = []
    for y in range(h):
        for x in range(w):
            r, g, b, a = int(arr[y, x, 0]), int(arr[y, x, 1]), int(arr[y, x, 2]), int(arr[y, x, 3])
            if a < 96:
                vals.append(SPR_KEY_TRANS)
            else:
                lum = (r * 299 + g * 587 + b * 114) // 1000
                if a < 176 and lum < 90:
                    vals.append(SPR_KEY_SHADOW)
                else:
                    c = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)
                    if c == SPR_KEY_TRANS or c == SPR_KEY_SHADOW:
                        c = 0x0003
                    vals.append(c)
    return vals


def rgb565_list_to_rgba(vals, w: int, h: int) -> Image.Image:
    out = np.zeros((h, w, 4), dtype=np.uint8)
    for y in range(h):
        for x in range(w):
            c = vals[y * w + x]
            if c == SPR_KEY_TRANS:
                out[y, x] = (0, 0, 0, 0)
            elif c == SPR_KEY_SHADOW:
                out[y, x] = (0, 0, 0, 110)
            else:
                out[y, x, 0] = ((c >> 11) & 0x1F) << 3
                out[y, x, 1] = ((c >> 5) & 0x3F) << 2
                out[y, x, 2] = (c & 0x1F) << 3
                out[y, x, 3] = 255
    return Image.fromarray(out, mode="RGBA")


def format_sprite_c(name: str, w: int, h: int, vals) -> str:
    arr_name = f"s_pix_{name}"
    spr_name = f"g_spr_{name}"
    lines = [f"static const uint16_t {arr_name}[{len(vals)}] = {{"]
    for i in range(0, len(vals), 16):
        lines.append("    " + ",".join(f"0x{v:04X}u" for v in vals[i : i + 16]) + ",")
    lines.append("};")
    lines.append(f"const Sprite_t {spr_name} = {{ {w}u, {h}u, {arr_name} }};")
    return "\n".join(lines)


def update_marked_block(path: str, block_text: str):
    with open(path, "r", encoding="utf-8") as f:
        src = f.read()

    pattern = re.escape(MARK_BEGIN) + r".*?" + re.escape(MARK_END)
    replacement = f"{MARK_BEGIN}\n{block_text}\n{MARK_END}"
    if re.search(pattern, src, flags=re.S):
        new_src = re.sub(pattern, replacement, src, count=1, flags=re.S)
    else:
        if path.endswith(".h"):
            guard = "#endif /* __GAME_ASSETS_H__ */"
            if guard not in src:
                raise RuntimeError(f"Could not find header guard in {path}")
            new_src = src.replace(guard, f"\n{replacement}\n\n{guard}")
        else:
            new_src = src.rstrip() + f"\n\n{replacement}\n"

    with open(path, "w", encoding="utf-8") as f:
        f.write(new_src)


def extract_polygon_cutout(src_path: str, crop_box, poly_pts) -> Image.Image:
    im = Image.open(src_path).convert("RGB").crop(crop_box)
    mask = Image.new("L", im.size, 0)
    md = ImageDraw.Draw(mask)
    md.polygon(poly_pts, fill=255)
    rgba = im.convert("RGBA")
    rgba.putalpha(mask)
    return rgba


def desert_chest_cutout(src_path: str) -> Image.Image:
    poly = [
        (44, 6), (64, 6), (96, 11), (130, 17), (145, 22), (154, 30),
        (159, 46), (160, 68), (160, 88), (158, 100), (120, 130),
        (108, 130), (24, 102), (16, 94), (15, 72), (14, 46), (18, 27), (28, 14),
    ]
    return extract_polygon_cutout(src_path, (674, 300, 846, 444), poly)


def desert_skull_extra(arr, is_bg_like, bg_med):
    # Keep the bright ivory skull & brownish horns; drop outer orange pebble & dark brown pit shadow
    r, g, b = arr[:, :, 0], arr[:, :, 1], arr[:, :, 2]
    is_ivory = (r > 175) & (g > 158) & (b > 118)
    is_horn = (r > 105) & (g > 88) & (b > 56) & (np.abs(r - g) < 42)
    is_pit_shadow = (r < 115) & (g < 85) & (b < 55)
    is_pebble = (r > 165) & (g < 135) & (b < 55)
    is_bg_like = (is_bg_like | is_pit_shadow | is_pebble) & ~(is_ivory | is_horn)
    return is_bg_like


def desert_redbox_extra(arr, is_bg_like, bg_med):
    # Red chest has strong R >> G (red/terracotta) and gold lock
    r, g, b = arr[:, :, 0], arr[:, :, 1], arr[:, :, 2]
    is_red = (r > g + 78) & (r > 145)
    is_lock = (r > 190) & (g > 155) & (b < 95)
    is_bg_like &= ~(is_red | is_lock)
    return is_bg_like


def desert_rocks_extra(arr, is_bg_like, bg_med):
    # Orange-gold rounded boulders have brighter orange tops (r>195, g>115) & dark base outlines
    r, g, b = arr[:, :, 0], arr[:, :, 1], arr[:, :, 2]
    is_boulder_hi = (r > 185) & (g > 105)
    is_outline = (r < 95) & (g < 58)
    is_bg_like &= ~(is_boulder_hi | is_outline)
    return is_bg_like


def deepsea_coral_extra(arr, is_bg_like, bg_med):
    # Protect bright cyan-white dome shell (g > 155, b > 195) and orange coral (r > 155) and yellow/lime pebbles
    r, g, b = arr[:, :, 0], arr[:, :, 1], arr[:, :, 2]
    is_shell_hi = (r > 120) & (g > 175) & (b > 205)
    is_coral = (r > 150) & (r > b * 0.9)
    is_pebble = (r > 140) & (g > 165) & (b < 140)
    is_outline = (r < 55) & (g < 90) & (b < 130)
    is_bg_like &= ~(is_shell_hi | is_coral | is_pebble | is_outline)
    return is_bg_like


def deepsea_chest_extra(arr, is_bg_like, bg_med):
    # Protect open wooden treasure chest + gold pile
    r, g, b = arr[:, :, 0], arr[:, :, 1], arr[:, :, 2]
    is_warm = r > b + 5
    is_outline = (r < 95) & (g < 75) & (b < 80)
    is_bg_like &= ~(is_warm | is_outline)
    return is_bg_like


def main():
    j06 = os.path.join(SHOTS, "丛林", "jungle_06_01.jpg")
    d01 = os.path.join(SHOTS, "沙漠", "desert_01_01.jpg")
    d10 = os.path.join(SHOTS, "沙漠", "desert_10_01.jpg")
    s07 = os.path.join(SHOTS, "深海", "deepsea_07_01.png")

    specs = [
        # (c_name, w, h, theme_bg_rgb, loader_fn)
        # --- Jungle obstacles (5) ---
        ("obs_j_ladybird", 26, 26, (94, 198, 42),
         lambda: load_rgba(os.path.join(CUTOUTS, "jungle_sprites", "transparent_png", "cover_01_ladybird.png"))),
        ("obs_j_vine", 28, 22, (94, 198, 42),
         lambda: load_rgba(os.path.join(CUTOUTS, "jungle_sprites", "transparent_png", "cover_02_vine.png"))),
        ("obs_j_tree", 28, 30, (46, 196, 108),
         lambda: extract_bg_keyed(j06, (764, 86, 836, 178), "jungle_green", 38, 62)),
        ("obs_j_stump", 30, 24, (46, 196, 108),
         lambda: extract_bg_keyed(j06, (956, 84, 1104, 178), "jungle_green", 38, 62)),
        ("obs_j_windmill", 42, 32, (46, 196, 108),
         lambda: extract_bg_keyed(j06, (1048, 302, 1228, 488), "jungle_windmill", 34, 58)),

        # --- Desert obstacles (5) ---
        ("obs_d_cactus", 28, 28, (158, 102, 22),
         lambda: load_rgba(os.path.join(CUTOUTS, "desert_sprites", "transparent_png", "cover_01_cactus.png"))),
        ("obs_d_chest", 42, 30, (158, 102, 22),
         lambda: desert_chest_cutout(d10)),
        ("obs_d_redbox", 26, 24, (158, 102, 22),
         lambda: extract_bg_keyed(d10, (578, 92, 674, 178), "desert_sand", 26, 52, True, desert_redbox_extra)),
        ("obs_d_skull", 38, 22, (158, 102, 22),
         lambda: extract_bg_keyed(d01, (694, 88, 834, 172), "desert_sand", 26, 52, True, desert_skull_extra)),
        ("obs_d_rocks", 28, 20, (158, 102, 22),
         lambda: extract_bg_keyed(d01, (232, 456, 362, 536), "desert_dark_sand", 24, 48, True, desert_rocks_extra)),

        # --- DeepSea obstacles (5) ---
        ("obs_s_starfish", 26, 26, (22, 148, 212),
         lambda: load_rgba(os.path.join(CUTOUTS, "deepsea_sprites", "transparent_png", "cover_01_starfish.png"))),
        ("obs_s_yfish", 28, 20, (22, 148, 212),
         lambda: load_rgba(os.path.join(CUTOUTS, "deepsea_sprites", "transparent_png", "cover_02_yellow_fish.png"))),
        ("obs_s_ofish", 24, 18, (22, 148, 212),
         lambda: load_rgba(os.path.join(CUTOUTS, "deepsea_sprites", "transparent_png", "cover_03_orange_fish.png"))),
        ("obs_s_chest", 42, 30, (22, 148, 212),
         lambda: extract_bg_keyed(s07, (156, 55, 256, 152), "deepsea_blue", 32, 58, True, deepsea_chest_extra)),
        ("obs_s_coral", 28, 24, (22, 148, 212),
         lambda: extract_bg_keyed(s07, (48, 52, 146, 107), "deepsea_blue", 28, 50, True, deepsea_coral_extra)),

        # --- Theme monsters (4) ---
        ("mon_j_pirate", 34, 28, (148, 108, 42),
         lambda: load_rgba(os.path.join(CUTOUTS, "jungle_sprites", "transparent_png", "cover_03_pirate.png"))),
        ("mon_d_mummy", 34, 28, (206, 174, 108),
         lambda: load_rgba(os.path.join(CUTOUTS, "desert_sprites", "transparent_png", "cover_02_mummy.png"))),
        ("mon_d_horns", 24, 24, (206, 174, 108),
         lambda: load_rgba(os.path.join(CUTOUTS, "desert_sprites", "transparent_png", "cover_03_horns.png"))),
        ("mon_s_crab", 36, 28, (238, 224, 182),
         lambda: load_rgba(os.path.join(CUTOUTS, "deepsea_sprites", "transparent_png", "cover_04_hermit_crab.png"))),
    ]

    c_blocks = []
    h_lines = []
    total_bytes = 0
    preview_items = []

    print(f"{'Sprite':<22} {'Size':>7} {'Bytes':>7}")
    print("-" * 40)
    for name, w, h, bg_rgb, loader in specs:
        raw_im = loader()
        fit_im = trim_and_fit(raw_im, w, h)
        vals = rgba_to_rgb565_list(fit_im)
        nbytes = len(vals) * 2
        total_bytes += nbytes
        c_blocks.append(format_sprite_c(name, w, h, vals))
        h_lines.append(f"extern const Sprite_t g_spr_{name};")
        preview_items.append((name, w, h, bg_rgb, rgb565_list_to_rgba(vals, w, h)))
        print(f"g_spr_{name:<16} {w:2d}x{h:<2d}  {nbytes:6d} B")

    print("-" * 40)
    print(f"Total new sprite pixel RO-data: {total_bytes} B ({total_bytes / 1024.0:.2f} KB)")

    update_marked_block(ASSETS_C, "\n\n".join(c_blocks))
    update_marked_block(ASSETS_H, "\n".join(h_lines))
    print(f"Updated {ASSETS_C}")
    print(f"Updated {ASSETS_H}")

    # Render contact sheet: 5 columns x 4 rows, each cell shows 2x checkerboard + 2x theme bg
    cols, rows = 5, 4
    cell_w, cell_h = 220, 128
    sheet = Image.new("RGB", (cols * cell_w + 16, rows * cell_h + 16), (26, 32, 42))
    d = ImageDraw.Draw(sheet)
    try:
        fnt = ImageFont.truetype(FONT_BOLD, 13)
    except Exception:
        fnt = ImageFont.load_default()

    for idx, (name, w, h, bg_rgb, spr_im) in enumerate(preview_items):
        c, r = idx % cols, idx // cols
        x0 = 8 + c * cell_w
        y0 = 8 + r * cell_h
        d.rectangle((x0 + 4, y0 + 4, x0 + cell_w - 4, y0 + cell_h - 4), fill=(40, 48, 60), outline=(80, 96, 118))
        d.text((x0 + 10, y0 + 8), f"{name} ({w}x{h})", fill=(235, 245, 255), font=fnt)

        # Left preview box: checkerboard (2x zoom)
        zw, zh = w * 2, h * 2
        spr2 = spr_im.resize((zw, zh), Image.NEAREST)
        bx1, by1 = x0 + 14, y0 + 36
        ck = Image.new("RGBA", (92, 76), (200, 200, 200, 255))
        cd = ImageDraw.Draw(ck)
        for yy in range(0, 76, 8):
            for xx in range(0, 92, 8):
                if ((xx // 8) + (yy // 8)) & 1:
                    cd.rectangle((xx, yy, xx + 7, yy + 7), fill=(150, 150, 150, 255))
        ck.alpha_composite(spr2, ((92 - zw) // 2, (76 - zh) // 2))
        sheet.paste(ck.convert("RGB"), (bx1, by1))

        # Right preview box: theme background color (2x zoom)
        bx2 = x0 + 114
        tb = Image.new("RGBA", (92, 76), (*bg_rgb, 255))
        tb.alpha_composite(spr2, ((92 - zw) // 2, (76 - zh) // 2))
        sheet.paste(tb.convert("RGB"), (bx2, by1))

    os.makedirs(os.path.dirname(PREVIEW_PNG), exist_ok=True)
    sheet.save(PREVIEW_PNG, "PNG")
    print(f"Saved preview sheet: {PREVIEW_PNG}")


if __name__ == "__main__":
    main()
