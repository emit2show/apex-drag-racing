#!/usr/bin/env python3
"""
Importa os 12 Hero Bodykits HD (Cinema = kit5, Jogos = kit6) alinhando cada kit
ao sub-pixel sobre os eixos das rodas do Stock atual do carro respetivo!
"""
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

# (sheet_file, quad_idx, car_id, kit_num, label, preview_color_rgb)
HERO_KITS = [
    # Sheet 1 — Cinema (kit5)
    ("media_1798741358337_98a74cdd.png", 0, "car_001_r34",            5, "R34 GT-R Kit 5 (C-West)",       (0.75, 0.78, 0.84)),
    ("media_1798741358337_98a74cdd.png", 1, "car_004_supra_mk4",      5, "Supra MK4 Kit 5 (Bomex)",       (0.96, 0.42, 0.08)),
    ("media_1798741358337_98a74cdd.png", 2, "car_006_rx7_fd",         5, "RX-7 FD Kit 5 (VeilSide)",      (0.96, 0.44, 0.06)),
    ("media_1798741358337_98a74cdd.png", 3, "car_015_evo_ix",         5, "Evo IX Kit 5 (Street Hero)",    (0.64, 0.94, 0.12)),
    # Sheet 2 — Cinema (kit5)
    ("media_1798741358389_0b27d254.png", 0, "car_085_eclipse_gsx",    5, "Eclipse GSX Kit 5 (Blitz)",     (0.32, 0.86, 0.14)),
    ("media_1798741358389_0b27d254.png", 1, "car_023_mustang_boss429",5, "Mustang '69 Kit 5 (Eleanor)",   (0.45, 0.48, 0.54)),
    ("media_1798741358389_0b27d254.png", 2, "car_021_charger_69",     5, "Charger '69 Kit 5 (Blower WB)", (0.12, 0.13, 0.15)),
    ("media_1798741358389_0b27d254.png", 3, "car_051_911_gt2rs",      5, "911 GT2 RS Kit 5 (RWB GT)",     (0.92, 0.14, 0.16)),
    # Sheet 3 — Jogos (kit6)
    ("media_1798741358447_3a86f701.png", 0, "car_037_m3_e46",         6, "M3 E46 Kit 6 (GTR MostWanted)", (0.78, 0.81, 0.86)),
    ("media_1798741358447_3a86f701.png", 1, "car_019_350z_z33",       6, "350Z Z33 Kit 6 (Underground2)", (0.28, 0.84, 0.24)),
    ("media_1798741358447_3a86f701.png", 2, "car_001_r34",            6, "R34 GT-R Kit 6 (Underground)",  (0.92, 0.52, 0.10)),
    ("media_1798741358447_3a86f701.png", 3, "car_006_rx7_fd",         6, "RX-7 FD Kit 6 (Carbon WB)",     (0.88, 0.12, 0.16)),
    # Sheet 4 — Hero Pack 2 (kit5)
    ("media_1798741432812_d3a634a9.png", 0, "car_029_corvette_c6zr1", 5, "Corvette C6 Kit 5 (GT Hero)",   (0.14, 0.16, 0.20)),
    ("media_1798741432812_d3a634a9.png", 1, "car_016_impreza_22b",    5, "Impreza STI Kit 5 (Hatch)",     (0.10, 0.36, 0.86)),
    ("media_1798741432812_d3a634a9.png", 2, "car_002_r32",            5, "Skyline R32/R33 Kit 5 (Hero)",  (0.94, 0.84, 0.14)),
    ("media_1798741432812_d3a634a9.png", 3, "car_003_r35",            5, "GT-R R35 Kit 5 (Liberty Walk)", (0.94, 0.95, 0.97)),
    # Sheet 5 — Hero Pack 3 (kit5)
    ("media_1798741432868_a5400d46.png", 0, "car_012_s2000_ap1",      5, "S2000 Kit 5 (Hardtop Hero)",    (0.96, 0.36, 0.68)),
    ("media_1798741432868_a5400d46.png", 1, "car_017_silvia_s15",     5, "Silvia Kit 5 (Mona Lisa WB)",   (0.12, 0.42, 0.88)),
    ("media_1798741432868_a5400d46.png", 2, "car_097_passat_w8",      5, "VW Sedan Kit 5 (Street Hero)",  (0.94, 0.95, 0.97)),
    ("media_1798741432868_a5400d46.png", 3, "car_007_rx7_fc",         5, "Rotary Coupe Kit 5 (Hero WB)",  (0.14, 0.56, 0.92)),
]


def convert_cyan_wheels_to_purple(quad):
    q = quad.copy()
    r, g, b, a = q[..., 0], q[..., 1], q[..., 2], q[..., 3]
    cyan = (a > 128) & (r < 40) & (g > 130) & (b > 215)
    comps = icc.connected_components(cyan)
    for area, ys, xs in comps[:2]:
        q[ys, xs, 0] = 148
        q[ys, xs, 1] = 1
        q[ys, xs, 2] = 230
    # Strip thin horizontal floor shadow bar at very bottom if present (pixels in bottom 10 rows with transparent gap above)
    ys_a, _ = np.where(a > 30)
    if len(ys_a):
        y_bot = int(ys_a.max())
        for y in range(max(0, y_bot - 10), y_bot + 1):
            above_empty = (a[max(0, y - 10):max(1, y - 1)] < 20).any(axis=0)
            q[y, above_empty, 3] = 0
    return q


def main():
    cars_json_path = os.path.join(ROOT, "data", "cars.json")
    anchors_json_path = os.path.join(ROOT, "data", "car_anchors.json")
    cars_dir = os.path.join(ROOT, "data", "assets", "cars")
    os.makedirs(os.path.join(ROOT, "art", "sheets_hd", "hero_kits"), exist_ok=True)

    cars_db = json.load(open(cars_json_path, encoding="utf-8"))
    anchors_db = json.load(open(anchors_json_path, encoding="utf-8"))
    by_id = {c["id"]: c for c in cars_db["cars"]}

    loaded = {}
    previews = []

    for sheet_file, q_idx, car_id, kit_num, label, col_rgb in HERO_KITS:
        src_path = os.path.join(UPLOADS, sheet_file)
        if sheet_file not in loaded:
            full = icc.load_rgba_auto_bg(src_path)
            Image.open(src_path).save(os.path.join(ROOT, "art", "sheets_hd", "hero_kits", sheet_file))
            H, W = full.shape[:2]
            mh, mw = H // 2, W // 2
            loaded[sheet_file] = [
                full[0:mh, 0:mw],
                full[0:mh, mw:W],
                full[mh:H, 0:mw],
                full[mh:H, mw:W],
            ]

        quad = convert_cyan_wheels_to_purple(loaded[sheet_file][q_idx])
        kw, kwmask = icc.find_purple_wheels(quad)
        krgb, ka, keff = icc.remove_wheels_and_bottom_ring(quad, kw, kwmask)
        kr_cx, kr_cy, _, _ = kw[0]
        kf_cx, kf_cy, _, _ = kw[1]
        k_wb = kf_cx - kr_cx
        k_hub_y = 0.5 * (kr_cy + kf_cy)

        # Read Stock dimensions & wheel geometry directly from existing Stock sprite + cars.json
        stock_im = Image.open(os.path.join(cars_dir, f"{car_id}_paint.png"))
        base_w, base_h = stock_im.size
        vis = by_id[car_id]["visual_profile"]
        s_rear_x = vis["rear_axle_x"] * base_w
        s_front_x = vis["front_axle_x"] * base_w
        base_wb = s_front_x - s_rear_x
        tyre_r = vis["wheel_radius_m"] / vis["length_m"] * base_w

        # Kit canvas: [-0.18, +1.08] x 1.22 of Stock
        kit_w = int(round((icc.KIT_SPAN[0] + icc.KIT_SPAN[1]) * base_w))
        kit_h = int(round(icc.KIT_SPAN[2] * base_h))
        left_px = icc.KIT_SPAN[0] * base_w
        target_rear_x = left_px + s_rear_x
        target_rear_y = kit_h - tyre_r
        target_front_x = left_px + s_front_x

        k_scale = base_wb / max(k_wb, 1.0)
        tx = target_rear_x - kr_cx * k_scale
        ty = target_rear_y - k_hub_y * k_scale

        w_rgb, w_a = icc.warp_rgba_to_canvas(krgb, ka, k_scale, tx, ty, kit_w, kit_h)
        k_tone, k_pa, k_trgb, k_ta = icc.separate_cobalt_paint(w_rgb, w_a)

        # Save kit layers
        icc.save_car_layers(os.path.join(cars_dir, f"{car_id}_kit{kit_num}"), k_tone, k_pa, k_trgb, k_ta)

        # Compute kit anchors
        k_anc = icc.estimate_anchors(
            w_rgb, w_a, k_pa, k_ta,
            [(target_rear_x, target_rear_y, tyre_r), (target_front_x, target_rear_y, tyre_r)],
            0, 0, base_w, kit_h, x_off=left_px
        )
        kit_out_anc = {"arch": k_anc["arch"]}
        if k_anc["head"]:
            kit_out_anc["head"] = [k_anc["head"][0], round(k_anc["head"][1] * icc.KIT_SPAN[2], 4)]
        if k_anc["tail"]:
            kit_out_anc["tail"] = [k_anc["tail"][0], round(k_anc["tail"][1] * icc.KIT_SPAN[2], 4)]
        kit_out_anc["sill"] = round(k_anc["sill"] * icc.KIT_SPAN[2], 4)
        kit_out_anc["glass"] = [
            k_anc["glass"][0], k_anc["glass"][1],
            round(k_anc["glass"][2] * icc.KIT_SPAN[2], 4),
            round(k_anc["glass"][3] * icc.KIT_SPAN[2], 4),
        ]
        anchors_db["cars"].setdefault(car_id, {}).setdefault("kits", {})[str(kit_num)] = kit_out_anc

        comp = icc.render_shader_preview(
            k_tone, k_pa, k_trgb, k_ta, col_rgb,
            [(target_rear_x, target_rear_y, tyre_r), (target_front_x, target_rear_y, tyre_r)]
        )
        previews.append((label, Image.fromarray(comp)))
        print(f"  OK {car_id}_kit{kit_num}: scale={k_scale:.4f}, size=({kit_w}x{kit_h}), head={kit_out_anc.get('head')}, tail={kit_out_anc.get('tail')}")

    json.dump(anchors_db, open(anchors_json_path, "w", encoding="utf-8"), separators=(",", ":"))

    # 4x5 contact sheet preview for all 20 Hero Kits
    cols, rows = 4, 5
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
    out_p = os.path.join(ART_DIR, "hero_kits_12_preview.png")
    canvas.save(out_p)
    print("Saved preview:", out_p)


if __name__ == "__main__":
    main()
