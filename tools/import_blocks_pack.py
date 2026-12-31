#!/usr/bin/env python3
"""
Importa o Pack completo BLOCKS (28 carros estilo blocos + logo Blocks + 16 jantes HD novas):
  - Adiciona marca "Blocks" a data/brands.json e data/assets/brands.png
  - Corta as 16 jantes HD novas e adiciona a data/assets/wheels.png + data/wheels.json
  - Importa os 28 carros Blocks (#135..#162) em data/assets/cars/, data/cars.json e data/car_anchors.json
  - Gera previews visuais completos para verificacao.
"""
import copy
import json
import os
import sys
import numpy as np
from PIL import Image, ImageDraw

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import import_cobalt_car as icc

UPLOADS = r"C:\Users\emit2\.gemini\antigravity\brain\f3ba8a8e-fbc1-4e7f-a104-0e55d86c24ef\.user_uploaded"
ART_DIR = r"C:\Users\emit2\.gemini\antigravity\brain\f3ba8a8e-fbc1-4e7f-a104-0e55d86c24ef"

LOGO_PATH = os.path.join(UPLOADS, "media_1798740868636_b75d100e.png")
WHEELS_SHEET = os.path.join(UPLOADS, "media_1798740558361_40e6ccff.jpg")

# 7 sheets x 4 quadrants (TL, TR, BL, BR) = 28 Blocks cars (#135..#162)
# Tuple: (sheet_file, quad_idx, number, id, display_name, year, template_car_id, wheel_idx_0_15, default_color)
BLOCKS_CARS = [
    # Sheet 1
    ("media_1798740558025_9befb322.png", 0, 135, "car_135_blocks_r34",       "Blocks R34 GT-R",        1999, "car_001_r34",            4, [24, 98, 224]),
    ("media_1798740558025_9befb322.png", 1, 136, "car_136_blocks_countach",  "Blocks Countach V12",    1985, "car_054_countach_lp5000", 2, [242, 206, 26]),
    ("media_1798740558025_9befb322.png", 2, 137, "car_137_blocks_mustang69", "Blocks Fastback '69",    1969, "car_023_mustang_boss429", 15, [214, 34, 38]),
    ("media_1798740558025_9befb322.png", 3, 138, "car_138_blocks_quattro",   "Blocks Quattro S1",      1985, "car_042_quattro_s1",     8, [238, 240, 245]),
    # Sheet 2
    ("media_1798740558097_8e8d1f77.png", 0, 139, "car_139_blocks_rally_ht",  "Blocks Rally Hatch",     2021, "car_118_kuroi_gr3",      0, [224, 30, 42]),
    ("media_1798740558097_8e8d1f77.png", 1, 140, "car_140_blocks_911_gt3",   "Blocks 911 GT3 RS",      2018, "car_051_911_gt2rs",      1, [142, 232, 28]),
    ("media_1798740558097_8e8d1f77.png", 2, 141, "car_141_blocks_f40",       "Blocks F40 Twin-Turbo",  1989, "car_052_f40",            2, [226, 24, 28]),
    ("media_1798740558097_8e8d1f77.png", 3, 142, "car_142_blocks_458",       "Blocks 458 GTB",         2012, "car_053_458_italia",     3, [238, 194, 22]),
    # Sheet 3
    ("media_1798740558148_04270139.png", 0, 143, "car_143_blocks_golf_gti",  "Blocks Golf GTI",        1987, "car_066_golf_gti_mk2",   10, [228, 36, 36]),
    ("media_1798740558148_04270139.png", 1, 144, "car_144_blocks_c8_z06",    "Blocks Stingray C8",     2023, "car_030_corvette_c8z06", 11, [242, 118, 22]),
    ("media_1798740558148_04270139.png", 2, 145, "car_145_blocks_classic_gt","Blocks Classic GT '65",  1966, "car_113_cobra_427",      12, [176, 184, 196]),
    ("media_1798740558148_04270139.png", 3, 146, "car_146_blocks_supra",     "Blocks Supra RZ",        1994, "car_004_supra_mk4",      13, [246, 128, 24]),
    # Sheet 4
    ("media_1798740558205_5c4c9f54.png", 0, 147, "car_147_blocks_civic_fk8", "Blocks Type-R FK8",      2018, "car_122_kaze_fk",        14, [240, 242, 246]),
    ("media_1798740558205_5c4c9f54.png", 1, 148, "car_148_blocks_mclaren",   "Blocks Hyper 720",       2018, "car_057_mclaren_720s",   11, [248, 122, 18]),
    ("media_1798740558205_5c4c9f54.png", 2, 149, "car_149_blocks_m3_e30",    "Blocks M3 E30 Evo",      1990, "car_036_m3_e30",         6, [232, 236, 242]),
    ("media_1798740558205_5c4c9f54.png", 3, 150, "car_150_blocks_charger",   "Blocks Charger Blower",  1969, "car_021_charger_69",     15, [28, 30, 36]),
    # Sheet 5
    ("media_1798740558262_fb063e51.png", 0, 151, "car_151_blocks_rx7_fd",    "Blocks RX-7 FD3S",       1993, "car_006_rx7_fd",         4, [246, 206, 28]),
    ("media_1798740558262_fb063e51.png", 1, 152, "car_152_blocks_rally_037", "Blocks Rally 037",       1985, "car_047_delta_integrale", 5, [236, 238, 244]),
    ("media_1798740558262_fb063e51.png", 2, 153, "car_153_blocks_impreza",   "Blocks Impreza STI",     1998, "car_016_impreza_22b",    6, [22, 82, 212]),
    ("media_1798740558262_fb063e51.png", 3, 154, "car_154_blocks_190e_evo2", "Blocks 190E Evo II",     1990, "car_044_190e_evo2",      7, [36, 40, 48]),
    # Sheet 6
    ("media_1798740558307_7335f867.png", 0, 155, "car_155_blocks_mini",      "Blocks Mini Cooper",     1972, "car_074_mini_1275gt",    12, [214, 30, 36]),
    ("media_1798740558307_7335f867.png", 1, 156, "car_156_blocks_s15",       "Blocks Silvia S15",      1999, "car_017_silvia_s15",     13, [26, 156, 232]),
    ("media_1798740558307_7335f867.png", 2, 157, "car_157_blocks_chiron",    "Blocks Chiron W16",      2017, "car_059_chiron_w16",     14, [24, 112, 242]),
    ("media_1798740558307_7335f867.png", 3, 158, "car_158_blocks_muscle",    "Blocks Muscle V8",       1970, "car_028_chevelle_454",   15, [186, 24, 34]),
    # Sheet 7
    ("media_1798740558380_cee52c11.png", 0, 159, "car_159_blocks_r5_turbo",  "Blocks R5 Turbo",        1981, "car_049_renault5_turbo", 8, [232, 42, 34]),
    ("media_1798740558380_cee52c11.png", 1, 160, "car_160_blocks_ford_gt",   "Blocks GT40 Heritage",   2005, "car_058_ford_gt05",      9, [38, 158, 232]),
    ("media_1798740558380_cee52c11.png", 2, 161, "car_161_blocks_evo",       "Blocks Lancer Evo",      2006, "car_015_evo_ix",         10, [238, 240, 245]),
    ("media_1798740558380_cee52c11.png", 3, 162, "car_162_blocks_huracan",   "Blocks V12 Super",       2018, "car_055_huracan_perf",   11, [132, 224, 24]),
]


def add_blocks_brand_logo():
    brands_json_path = os.path.join(ROOT, "data", "brands.json")
    brands_png_path = os.path.join(ROOT, "data", "assets", "brands.png")
    bj = json.load(open(brands_json_path, encoding="utf-8"))
    cw, ch, cols = bj["cell_w"], bj["cell_h"], bj["columns"]
    if "Blocks" not in bj["brands"]:
        bj["brands"].append("Blocks")
    idx = bj["brands"].index("Blocks")
    rows_needed = (len(bj["brands"]) + cols - 1) // cols

    atlas = Image.open(brands_png_path).convert("RGBA")
    if atlas.height < rows_needed * ch:
        new_atlas = Image.new("RGBA", (cols * cw, rows_needed * ch), (0, 0, 0, 0))
        new_atlas.paste(atlas, (0, 0))
        atlas = new_atlas

    logo = Image.open(LOGO_PATH).convert("RGBA")
    # Crop tight around non-transparent pixels
    arr = np.array(logo)
    ys, xs = np.where(arr[..., 3] > 20)
    logo_c = logo.crop((int(xs.min()), int(ys.min()), int(xs.max()) + 1, int(ys.max()) + 1))
    # Fit inside cell with 10px margin
    sc = min((cw - 20) / logo_c.width, (ch - 14) / logo_c.height)
    nw, nh = int(round(logo_c.width * sc)), int(round(logo_c.height * sc))
    logo_r = logo_c.resize((nw, nh), Image.Resampling.LANCZOS)

    r, c = divmod(idx, cols)
    ox = c * cw + (cw - nw) // 2
    oy = r * ch + (ch - nh) // 2
    # Clear cell first then paste
    atlas.paste(Image.new("RGBA", (cw, ch), (0, 0, 0, 0)), (c * cw, r * ch))
    atlas.paste(logo_r, (ox, oy), logo_r)
    atlas.save(brands_png_path, optimize=True)
    json.dump(bj, open(brands_json_path, "w", encoding="utf-8"), ensure_ascii=False, indent=2)
    print(f"Added 'Blocks' brand logo at cell #{idx} ({r},{c}) -> atlas {atlas.size}")
    return logo_r


def extract_16_wheels():
    """Extract 16 rims from the 4x4 black-background wheel sheet into 128x128 RGBA cells (rim_px=60)."""
    im = np.array(Image.open(WHEELS_SHEET).convert("RGB"))
    H, W = im.shape[:2]
    ch_s, cw_s = H // 4, W // 4
    CELL, RIM_PX = 128, 60
    tiles = []

    for r in range(4):
        for c in range(4):
            cell = im[r * ch_s:(r + 1) * ch_s, c * cw_s:(c + 1) * cw_s].astype(np.float32)
            # Find bounding box of wheel (tire + rim) vs pure black background
            lum = 0.299 * cell[..., 0] + 0.587 * cell[..., 1] + 0.114 * cell[..., 2]
            ys, xs = np.where(lum > 14.0)
            cx = 0.5 * (xs.min() + xs.max())
            cy = 0.5 * (ys.min() + ys.max())
            tire_r = 0.25 * ((xs.max() - xs.min()) + (ys.max() - ys.min()))

            # Detect rim radius via radial brightness profile: rim lip sits around 0.68..0.82 of tire_r
            yy, xx = np.mgrid[0:cell.shape[0], 0:cell.shape[1]]
            rad = np.hypot(xx - cx, yy - cy) / max(tire_r, 1.0)
            # Measure radial mean brightness from 0.62..0.90
            rs = np.arange(0.62, 0.90, 0.005)
            prof = np.array([float(np.percentile(lum[(rad >= a) & (rad < a + 0.01)], 75)) for a in rs])
            # Rim outer lip is the outermost radius where 75th percentile brightness > 42 (or steep drop)
            bright_idx = np.where(prof > 42.0)[0]
            rim_ratio = float(rs[bright_idx[-1]] + 0.012) if len(bright_idx) else 0.77
            rim_ratio = float(np.clip(rim_ratio, 0.71, 0.83))
            rim_r_px = tire_r * rim_ratio

            # Create clean circular alpha mask for the rim + transparent spoke holes!
            # Scale so rim_r_px maps to RIM_PX (60px) centered at (64, 64)
            scale = RIM_PX / max(rim_r_px, 1.0)
            inv_s = 1.0 / scale
            tx = CELL * 0.5 - cx * scale
            ty = CELL * 0.5 - cy * scale
            coeffs = (inv_s, 0.0, -tx * inv_s, 0.0, inv_s, -ty * inv_s)
            pil_rgb = Image.fromarray(cell.astype(np.uint8), "RGB")
            warped = np.array(pil_rgb.transform((CELL, CELL), Image.Transform.AFFINE, coeffs, resample=Image.Resampling.BICUBIC), dtype=np.float32)

            wy, wx = np.mgrid[0:CELL, 0:CELL]
            wrad = np.hypot(wx - CELL * 0.5 + 0.5, wy - CELL * 0.5 + 0.5)
            wlum = 0.299 * warped[..., 0] + 0.587 * warped[..., 1] + 0.114 * warped[..., 2]

            # Outer rim edge smooth AA
            alpha = np.clip((RIM_PX + 0.5 - wrad) / 1.5, 0.0, 1.0)
            # Make dark inner spoke gaps transparent so 3D brake rotor & colored caliper show through!
            metal = float(np.percentile(wlum[wrad < RIM_PX * 0.92], 70))
            hole_thresh = 24.0 if metal > 65.0 else 15.0
            in_spokes = (wrad > RIM_PX * 0.24) & (wrad < RIM_PX * 0.88)
            hole_a = np.clip((wlum - hole_thresh) / 16.0, 0.0, 1.0)
            alpha = np.where(in_spokes, np.minimum(alpha, hole_a), alpha)

            keep = alpha > 0.85
            avg = warped[keep].mean(axis=0) if keep.any() else np.array([150.0, 150.0, 150.0])
            tile_rgba = np.dstack([
                np.clip(warped, 0, 255).round().astype(np.uint8),
                np.clip(alpha * 255.0, 0, 255).round().astype(np.uint8),
            ])
            tiles.append((tile_rgba, round(metal / 255.0, 3), [int(round(v)) for v in avg]))
    print(f"Extracted {len(tiles)} HD wheels (128x128, rim_px=60)")
    return tiles


def update_wheels_atlas(tiles):
    w_png_path = os.path.join(ROOT, "data", "assets", "wheels.png")
    w_json_path = os.path.join(ROOT, "data", "wheels.json")
    wj = json.load(open(w_json_path, encoding="utf-8"))
    CELL, COLS = wj["cell"], wj["columns"]
    max_num = max(c[2] for c in BLOCKS_CARS)
    rows_needed = (max_num + COLS - 1) // COLS

    atlas = Image.open(w_png_path).convert("RGBA")
    if atlas.height < rows_needed * CELL:
        new_atlas = Image.new("RGBA", (COLS * CELL, rows_needed * CELL), (0, 0, 0, 0))
        new_atlas.paste(atlas, (0, 0))
        atlas = new_atlas

    by_car = {w["car"]: w for w in wj["wheels"]}
    for entry in BLOCKS_CARS:
        num = entry[2]
        w_idx = entry[7]
        tile_rgba, metal, avg = tiles[w_idx]
        r, c = divmod(num - 1, COLS)
        atlas.paste(Image.fromarray(tile_rgba, "RGBA"), (c * CELL, r * CELL))
        by_car[num] = {"car": num, "metal": metal, "average": avg}

    wj["wheels"] = sorted(by_car.values(), key=lambda x: x["car"])
    atlas.save(w_png_path, optimize=True)
    json.dump(wj, open(w_json_path, "w", encoding="utf-8"), indent=1)
    print(f"Updated wheels.png ({atlas.size}) and wheels.json ({len(wj['wheels'])} entries)")


def import_all_28_blocks_cars():
    cars_json_path = os.path.join(ROOT, "data", "cars.json")
    anchors_json_path = os.path.join(ROOT, "data", "car_anchors.json")
    cars_dir = os.path.join(ROOT, "data", "assets", "cars")
    os.makedirs(os.path.join(ROOT, "art", "sheets_hd", "blocks"), exist_ok=True)

    cars_db = json.load(open(cars_json_path, encoding="utf-8"))
    anchors_db = json.load(open(anchors_json_path, encoding="utf-8"))
    by_id = {c["id"]: c for c in cars_db["cars"]}

    loaded_sheets = {}
    previews = []

    for sheet_file, q_idx, num, car_id, disp_name, year, tpl_id, w_idx, def_col in BLOCKS_CARS:
        src_path = os.path.join(UPLOADS, sheet_file)
        if sheet_file not in loaded_sheets:
            full = icc.load_rgba_auto_bg(src_path)
            # Backup raw sheet into repo art/sheets_hd/blocks/
            Image.open(src_path).save(os.path.join(ROOT, "art", "sheets_hd", "blocks", sheet_file))
            H, W = full.shape[:2]
            mh, mw = H // 2, W // 2
            loaded_sheets[sheet_file] = [
                full[0:mh, 0:mw],
                full[0:mh, mw:W],
                full[mh:H, 0:mw],
                full[mh:H, mw:W],
            ]
        quad = loaded_sheets[sheet_file][q_idx]
        wheels, wmask = icc.find_purple_wheels(quad)
        rgb, a, eff_rads = icc.remove_wheels_and_bottom_ring(quad, wheels, wmask)

        ys, xs = np.where(a > 0.12)
        x0, x1 = int(xs.min()), int(xs.max()) + 1
        y0 = int(ys.min())
        r_cx, r_cy, _, _ = wheels[0]
        f_cx, f_cy, _, _ = wheels[1]
        hub_y = 0.5 * (r_cy + f_cy)
        tyre_r = 0.5 * (eff_rads[0] + eff_rads[1])
        y1 = int(round(hub_y + tyre_r))
        base_w = x1 - x0
        base_h = y1 - y0

        pad_bot = max(0, y1 - a.shape[0])
        if pad_bot > 0:
            rgb = np.pad(rgb, ((0, pad_bot), (0, 0), (0, 0)))
            a = np.pad(a, ((0, pad_bot), (0, 0)))
        s_rgb = rgb[y0:y1, x0:x1]
        s_a = a[y0:y1, x0:x1]
        s_tone, s_pa, s_trgb, s_ta = icc.separate_cobalt_paint(s_rgb, s_a)

        s_rear = (r_cx - x0, r_cy - y0, tyre_r)
        s_front = (f_cx - x0, f_cy - y0, tyre_r)

        # Save game sprite layers
        icc.save_car_layers(os.path.join(cars_dir, car_id), s_tone, s_pa, s_trgb, s_ta)

        # Build car entry cloned from template car with Blocks branding & lighter brick weight
        tpl = copy.deepcopy(by_id[tpl_id])
        tpl["number"] = num
        tpl["year"] = year
        tpl["id"] = car_id
        tpl["name"] = disp_name
        tpl["manufacturer"] = "Blocks"
        tpl["category"] = "Blocks"
        tpl["weight_kg"] = round(tpl["weight_kg"] * 0.88, 1)
        tpl["default_color"] = def_col
        vis = tpl["visual_profile"]
        scale_m_per_px = vis["length_m"] / float(base_w)
        vis["rear_axle_x"] = round(s_rear[0] / float(base_w), 4)
        vis["front_axle_x"] = round(s_front[0] / float(base_w), 4)
        vis["wheel_radius_m"] = round(tyre_r * scale_m_per_px, 4)
        vis["height_m"] = round(base_h * scale_m_per_px, 4)

        # Replace or append in cars_db["cars"]
        existing_i = next((i for i, c in enumerate(cars_db["cars"]) if c["id"] == car_id), None)
        if existing_i is not None:
            cars_db["cars"][existing_i] = tpl
        else:
            cars_db["cars"].append(tpl)

        # Anchors
        anc = icc.estimate_anchors(s_rgb, s_a, s_pa, s_ta, [s_rear, s_front], 0, 0, base_w, base_h, x_off=0)
        anc["kits"] = {}
        anchors_db["cars"][car_id] = anc

        col_f = tuple(v / 255.0 for v in def_col)
        comp = icc.render_shader_preview(s_tone, s_pa, s_trgb, s_ta, col_f, [s_rear, s_front])
        previews.append((f"#{num} {disp_name}", Image.fromarray(comp)))
        print(f"  OK #{num} {car_id}: {base_w}x{base_h}, tyre_r={tyre_r:.1f}px")

    json.dump(cars_db, open(cars_json_path, "w", encoding="utf-8"), ensure_ascii=False, indent=2)
    json.dump(anchors_db, open(anchors_json_path, "w", encoding="utf-8"), separators=(",", ":"))
    print(f"Imported all {len(BLOCKS_CARS)} Blocks cars! Total base cars in cars.json: {len(cars_db['cars'])}")
    return previews


def make_contact_sheets(previews, logo_r, wheel_tiles):
    # 1. 4x7 contact sheet of all 28 Blocks cars
    cols, rows = 4, 7
    cw, ch, pad, hdr = 460, 180, 14, 26
    canvas = Image.new("RGB", (cols * cw + (cols + 1) * pad, rows * (ch + hdr) + (rows + 1) * pad), (20, 22, 28))
    draw = ImageDraw.Draw(canvas)
    for i, (lbl, im) in enumerate(previews):
        r, c = divmod(i, cols)
        x = pad + c * (cw + pad)
        y = pad + r * (ch + hdr + pad)
        draw.rectangle([x, y, x + cw, y + hdr + ch], fill=(34, 38, 46), outline=(68, 76, 92))
        draw.text((x + 10, y + 6), lbl, fill=(235, 242, 250))
        sc = min((cw - 16) / im.width, (ch - 12) / im.height)
        nw, nh = int(im.width * sc), int(im.height * sc)
        canvas.paste(im.resize((nw, nh), Image.Resampling.LANCZOS), (x + (cw - nw) // 2, y + hdr + (ch - nh) // 2))
    p1 = os.path.join(ART_DIR, "blocks_28_preview.png")
    canvas.save(p1)

    # 2. Logo + 16 wheels preview
    w_can = Image.new("RGB", (1100, 620), (24, 26, 32))
    wd = ImageDraw.Draw(w_can)
    wd.text((24, 16), "LOGO MARCA BLOCKS + 16 JANTES HD NOVAS", fill=(180, 235, 255))
    # Brand box
    wd.rectangle([24, 52, 300, 230], fill=(38, 42, 52), outline=(80, 90, 110))
    w_can.paste(logo_r, (24 + (276 - logo_r.width) // 2, 52 + (178 - logo_r.height) // 2), logo_r)
    # 4x4 wheels on brake disc backdrop
    for idx, (tile_rgba, metal, avg) in enumerate(wheel_tiles):
        r, c = divmod(idx, 4)
        bx = 340 + c * 180
        by = 52 + r * 138
        wd.rectangle([bx, by, bx + 160, by + 128], fill=(32, 36, 44), outline=(66, 72, 86))
        # Simulated brake disc behind rim to prove spoke holes are transparent!
        cx, cy = bx + 80, by + 64
        wd.ellipse([cx - 56, cy - 56, cx + 56, cy + 56], fill=(130, 134, 142))
        wd.pieslice([cx - 52, cy - 52, cx + 52, cy + 52], 140, 220, fill=(245, 200, 20))
        rim_im = Image.fromarray(tile_rgba, "RGBA").resize((112, 112), Image.Resampling.LANCZOS)
        w_can.paste(rim_im, (cx - 56, cy - 56), rim_im)
    p2 = os.path.join(ART_DIR, "blocks_wheels_logo_preview.png")
    w_can.save(p2)
    print("Saved previews:", p1, p2)


if __name__ == "__main__":
    logo_r = add_blocks_brand_logo()
    wheel_tiles = extract_16_wheels()
    update_wheels_atlas(wheel_tiles)
    previews = import_all_28_blocks_cars()
    make_contact_sheets(previews, logo_r, wheel_tiles)
