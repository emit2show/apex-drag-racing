#!/usr/bin/env python3
"""
Importa uma folha 2x2 PNG transparente (RGBA) com pintura azul cobalto (#0066FF)
e rodas assinaladas a roxo (#9401E6 / magenta) para o formato HD do jogo:
  - data/assets/cars/<car_id>_{paint,trim,mask}.png
  - data/assets/cars/<car_id>_kit{1..3}_{paint,trim,mask}.png
  - Atualiza data/cars.json (visual_profile) e data/car_anchors.json
  - Sem dependencias de OpenCV/SciPy (usa apenas numpy + Pillow).

Uso:
  python tools/import_cobalt_car.py --sheet caminho.png --car-id car_073_ibiza_6k_cupra [--preview out.png] [--dry-run]
"""
import argparse
import json
import os
from collections import deque
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
KIT_SPAN = (0.18, 1.08, 1.22)  # [-0.18, +1.08] largura x 1.22 altura do Stock


def connected_components(mask):
    """8-connected components in pure Python+numpy returning list of (area, ys, xs) sorted by area desc."""
    h, w = mask.shape
    vis = bytearray(h * w)
    mb = mask.tobytes()
    comps = []
    ys_all, xs_all = np.where(mask)
    for sy, sx in zip(ys_all.tolist(), xs_all.tolist()):
        sidx = sy * w + sx
        if vis[sidx]:
            continue
        vis[sidx] = 1
        q = deque([(sy, sx)])
        cys, cxs = [sy], [sx]
        while q:
            cy, cx = q.popleft()
            for dy in (-1, 0, 1):
                ny = cy + dy
                if ny < 0 or ny >= h:
                    continue
                roff = ny * w
                for dx in (-1, 0, 1):
                    if dy == 0 and dx == 0:
                        continue
                    nx = cx + dx
                    if 0 <= nx < w:
                        idx = roff + nx
                        if mb[idx] and not vis[idx]:
                            vis[idx] = 1
                            q.append((ny, nx))
                            cys.append(ny)
                            cxs.append(nx)
        comps.append((len(cys), np.array(cys, dtype=np.int32), np.array(cxs, dtype=np.int32)))
    comps.sort(key=lambda c: c[0], reverse=True)
    return comps


def fit_circle_from_mask(mask):
    """Fit exact circle (cx, cy, r) to boundary of a purple wheel mask (handles top occluded by fender)."""
    h, w = mask.shape
    pad = np.pad(mask, 1, constant_values=False)
    interior = pad[:-2, 1:-1] & pad[2:, 1:-1] & pad[1:-1, :-2] & pad[1:-1, 2:]
    border = mask & ~interior
    ys, xs = np.where(border)
    y_min, y_max = int(ys.min()), int(ys.max())
    x_min, x_max = int(xs.min()), int(xs.max())
    # If top of wheel is tucked behind fender arch, fit only lower 65% of the circle perimeter
    if (y_max - y_min) < (x_max - x_min) * 0.96:
        keep = ys > (y_min + (y_max - y_min) * 0.35)
        ys, xs = ys[keep], xs[keep]
    p = np.column_stack([xs.astype(np.float64), ys.astype(np.float64)])
    A = np.column_stack([2.0 * p[:, 0], 2.0 * p[:, 1], np.ones(len(p))])
    b = p[:, 0] ** 2 + p[:, 1] ** 2
    sol, _, _, _ = np.linalg.lstsq(A, b, rcond=None)
    cx, cy = float(sol[0]), float(sol[1])
    r = float(np.sqrt(max(1.0, sol[2] + cx * cx + cy * cy)))
    return cx, cy, r


def dilate_mask(mask, iters=1):
    m = mask.copy()
    for _ in range(iters):
        p = np.pad(m, 1, constant_values=False)
        m = (
            p[:-2, 1:-1] | p[2:, 1:-1] | p[1:-1, :-2] | p[1:-1, 2:] |
            p[:-2, :-2] | p[:-2, 2:] | p[2:, :-2] | p[2:, 2:] | m
        )
    return m


def find_purple_wheels(rgba):
    """Detect the 2 purple wheel regions (left=rear, right=front), merging any concentric purple rings."""
    r = rgba[..., 0].astype(np.int16)
    g = rgba[..., 1].astype(np.int16)
    b = rgba[..., 2].astype(np.int16)
    a = rgba[..., 3]
    purple = (a > 80) & (r > 95) & (b > 125) & (g < 105) & ((r - g) > 45) & ((b - g) > 65)
    ys_all, xs_all = np.where(purple)
    assert len(xs_all) > 1000, f"Poucos pixeis roxos encontrados ({len(xs_all)})"
    mid_x = 0.5 * (float(xs_all.min()) + float(xs_all.max()))

    wheels = []
    wheel_mask = np.zeros(purple.shape, dtype=bool)
    for is_front in (False, True):
        side = purple.copy()
        if is_front:
            side[:, :int(mid_x)] = False
        else:
            side[:, int(mid_x):] = False
        assert side.sum() > 400, f"Roda roxa {'dianteira' if is_front else 'traseira'} nao encontrada"
        cx, cy, rad = fit_circle_from_mask(side)
        # Fill the full fitted circle (merging any dark concentric rings inside the purple disc!)
        h, w = purple.shape
        yy, xx = np.mgrid[0:h, 0:w]
        filled = (side | ((np.hypot(xx - cx, yy - cy) <= rad + 1.5) & (a > 40)))
        wheel_mask |= filled
        wheels.append((cx, cy, rad, filled))
    return wheels, wheel_mask


def exposed_tyre_radius(alpha, cx, cy, rad):
    """Radius of the whole wheel, measured straight down to the background (0 when it cannot be measured)."""
    h, w = alpha.shape
    found = []
    for deg in range(62, 119, 4):
        dx, dy = np.cos(np.radians(deg)), np.sin(np.radians(deg))
        for d in np.arange(rad * 0.9, rad * 2.8, 0.5):
            x, y = int(round(cx + dx * d)), int(round(cy + dy * d))
            if not (0 <= x < w and 0 <= y < h):
                break
            if alpha[y, x] < 0.15:
                found.append(float(d))
                break
    if len(found) < 8:
        return 0.0
    radius = float(np.median(found))
    spread = float(np.percentile(found, 80) - np.percentile(found, 20))
    return radius if spread < rad * 0.15 else 0.0


def remove_wheels_and_bottom_ring(rgba, wheels, wheel_mask):
    """
    Remove purple wheel discs, anti-aliased purple fringe, AND the thin dark outline ring
    around the bottom half of the purple disc (outside the car body), while preserving
    the crisp fender arch outline!
    """
    h, w = rgba.shape[:2]
    out = rgba.astype(np.float32) / 255.0
    rgb = out[..., :3]
    alpha = out[..., 3].copy()

    # 1. Remove purple disc + 1px AA purple border
    r, g, b = rgb[..., 0], rgb[..., 1], rgb[..., 2]
    near_wheel = dilate_mask(wheel_mask, 3)
    # Any pixel inside wheel_mask or purple-tinted AA right next to it
    is_purple_aa = near_wheel & ((r - g) > 0.10) & ((b - g) > 0.14) & (b > 0.18)
    cut = wheel_mask | is_purple_aa

    # 2. Remove the thin black outline ring belonging strictly to the wheel circle:
    # For each wheel (cx, cy, rad), pixels in the annulus [rad - 3, rad + 6] that are dark/neutral
    # and NOT backed by painted/solid bodywork on the outside (i.e. pixels below the fender lip
    # where the circle pokes out into empty transparency below the bumper/sill).
    yy, xx = np.mgrid[0:h, 0:w]
    # First, mark pixels that are definitely outside the car body (transparent in original)
    orig_trans = alpha < 0.15
    near_orig_trans = dilate_mask(orig_trans, 4)

    eff_rads = []
    guard = np.zeros((h, w), dtype=bool)
    for cx, cy, rad, wm in wheels:
        dist = np.hypot(xx - cx, yy - cy)
        luma = 0.299 * r + 0.587 * g + 0.114 * b
        sat = np.maximum(np.maximum(r, g), b) - np.minimum(np.minimum(r, g), b)
        # If the model drew a black/dark-purple tire ring around the purple rim disc, flood-fill
        # all dark neutral or dark-purple pixels connected to the purple disc within radius <= rad * 1.50!
        is_dark_purple_ring = (b > g + 0.04) & (r > g + 0.03) & (luma < 0.52)
        is_dark_tire = (((luma < 0.36) & (sat < 0.18)) | is_dark_purple_ring) & (alpha > 0.15) & (dist <= rad * 1.72)
        # Seed from 2px ring outside purple mask
        tire_seed = dilate_mask(wm, 2) & (~wm) & is_dark_tire
        tire_cut = np.zeros((h, w), dtype=bool)
        if tire_seed.sum() > 250:  # genuine black tire ring present around purple rim!
            allowed = is_dark_tire & (dist <= rad * 1.68)
            tq = deque()
            sys_s, sxs_s = np.where(tire_seed & allowed)
            for ty, tx in zip(sys_s.tolist(), sxs_s.tolist()):
                tire_cut[ty, tx] = True
                tq.append((ty, tx))
            ab = allowed.tobytes()
            tb = bytearray(tire_cut.tobytes())
            while tq:
                cy_t, cx_t = tq.popleft()
                for dy in (-1, 0, 1):
                    ny = cy_t + dy
                    if ny < 0 or ny >= h:
                        continue
                    roff = ny * w
                    for dx in (-1, 0, 1):
                        nx = cx_t + dx
                        if 0 <= nx < w:
                            idx = roff + nx
                            if ab[idx] and not tb[idx]:
                                tb[idx] = 1
                                tq.append((ny, nx))
            tire_cut = np.frombuffer(tb, dtype=np.bool_).reshape((h, w)).copy()
            tys, txs = np.where(tire_cut)
            eff_rad = max(rad, float(np.percentile(np.hypot(txs - cx, tys - cy), 96))) if len(tys) else rad
        else:
            eff_rad = rad
        whole = exposed_tyre_radius(rgba[..., 3].astype(np.float32) / 255.0, cx, cy, rad)
        if 0.0 < whole <= rad * 1.06:
            # The purple disc is the whole wheel: whatever dark trim touches it belongs to the car
            eff_rad = rad
            tire_cut[:] = False
        elif whole > 0.0:
            eff_rad = whole
            # Everything inside the tyre circle goes, except bodywork in front of it and its ink line.
            # The dark wheel well around the tyre stays: it gives the arch its clean round edge.
            tire_cut[:] = False
            body = (b > r + 0.16) & (b > g + 0.08) & (g > r + 0.02)
            chrome = (luma > 0.55) & (sat < 0.20) & (alpha > 0.9)  # no tyre is this pale
            body = (body | chrome) & (dist > rad + 3.0) & (dist < whole - 3.0)
            in_front = ~dilate_mask(~dilate_mask(body, 10), 6)  # grown by 4 px, small holes closed
            in_front = np.array(Image.fromarray(in_front.astype(np.uint8) * 255).filter(ImageFilter.GaussianBlur(4))) > 127
            guard |= in_front
            tyre = (dist <= whole + 1.5) & (~in_front)
            for _, tys, txs in connected_components(tyre):
                if wm[tys, txs].any():  # a hole away from the wheel would show through the bodywork
                    tire_cut[tys, txs] = True
        eff_rads.append(eff_rad)

        inside_circle = dist <= (rad + 1.0)
        ring = (dist >= eff_rad - 3.5) & (dist <= eff_rad + 5.5)
        is_dark_outline = (luma < 0.42) & (sat < 0.22)
        bottom_ring_stroke = ring & near_orig_trans & is_dark_outline & (yy > cy - eff_rad * 0.20)
        cut |= (inside_circle & dilate_mask(wm, 2)) | tire_cut | bottom_ring_stroke

    # Soft edge on the wheel cut-out, so the arch does not look stepped
    for (cx, cy, rad, _), eff in zip(wheels, eff_rads):
        dist = np.hypot(xx - cx, yy - cy)
        soft = np.clip(dist - (eff + 1.0), 0.0, 1.0)
        rim = (dist < eff + 2.0) & (~cut) & (~guard)
        alpha = np.where(rim & (dist > eff), np.minimum(alpha, soft), alpha)

    # Clean up tiny isolated 1-3px dark specks hanging on the bottom edge of the removed wheel circle
    alpha[cut] = 0.0

    # Connected component filter on remaining alpha > 0.1 to drop any tiny detached outline specks (< 60 px)
    fg = alpha > 0.12
    comps = connected_components(fg)
    if comps:
        keep = np.zeros_like(fg)
        for area, ys, xs in comps:
            # What is left loose inside a wheel is a piece of tyre
            if area < 0.01 * h * w and any(
                    np.hypot(xs - cx, ys - cy).max() < eff + 3.0 for (cx, cy, _, _), eff in zip(wheels, eff_rads)):
                continue
            # Keep main car body (and thin detached antenna if any > 25 px)
            if area >= 60 or (area >= 20 and ys.mean() < h * 0.45):
                keep[ys, xs] = True
        alpha = np.where(keep, alpha, 0.0)

    # Neutralize any 1px residual purple tint on the inner edge of the fender arch
    arch_edge = dilate_mask(cut, 2) & (alpha > 0.05) & ((r - g) > 0.05) & ((b - g) > 0.07)
    dark_neutral = np.minimum(np.minimum(r, g), b) * 0.5 + g * 0.5
    rgb_clean = rgb.copy()
    for c in range(3):
        rgb_clean[..., c] = np.where(arch_edge, dark_neutral, rgb_clean[..., c])

    return rgb_clean, alpha, eff_rads


def separate_cobalt_paint(rf, fg_alpha):
    """Separate vivid cobalt blue (#0066FF) into paint_la and trim_rgba with ZERO bleed on glass."""
    r, g, b = rf[..., 0], rf[..., 1], rf[..., 2]
    mx = np.maximum(np.maximum(r, g), b)
    b_over_r = np.maximum(0.0, b - r)
    hue_ratio = (g - r) / np.maximum(b_over_r, 1e-5)
    is_blue_hue = (b > r) & (b > g) & (hue_ratio > 0.12) & (hue_ratio < 0.72)
    rel_blue = b_over_r / np.maximum(mx, 0.08)

    # Threshold cleanly above subtle cool reflection on smoked glass
    w_abs = np.clip((b_over_r - 0.12) / 0.12, 0.0, 1.0)
    w_rel = np.clip((rel_blue - 0.30) / 0.22, 0.0, 1.0)
    paint_w = np.where(is_blue_hue, np.minimum(w_abs, w_rel), 0.0) * fg_alpha

    # Calibrate tone for kPaintColour shader (140/255 = 0.549 -> t = 1.000)
    raw_val = 0.52 * b + 0.30 * g + 0.18 * r
    strong = paint_w > 0.85
    scale = 0.555 / max(float(np.median(raw_val[strong])), 0.15) if strong.any() else 1.0
    tone = np.clip(raw_val * scale, 0.05, 0.98)

    # Extend paint 1px underneath trim AA edges so paint->trim never leaves a dark seam,
    # while keeping paint_alpha = 0 inside windows so vinyls NEVER draw on glass!
    p_pad = np.pad(paint_w, 1, mode="edge")
    t_pad = np.pad(tone, 1, mode="edge")
    nb_pw = np.maximum.reduce([
        p_pad[:-2, 1:-1], p_pad[2:, 1:-1], p_pad[1:-1, :-2], p_pad[1:-1, 2:],
        p_pad[:-2, :-2], p_pad[:-2, 2:], p_pad[2:, :-2], p_pad[2:, 2:], paint_w
    ])
    nb_t = np.maximum.reduce([
        t_pad[:-2, 1:-1] * (p_pad[:-2, 1:-1] > 0.5),
        t_pad[2:, 1:-1] * (p_pad[2:, 1:-1] > 0.5),
        t_pad[1:-1, :-2] * (p_pad[1:-1, :-2] > 0.5),
        t_pad[1:-1, 2:] * (p_pad[1:-1, 2:] > 0.5),
        tone * (paint_w > 0.5)
    ])
    tone_final = np.where(paint_w > 0.65, tone, np.where(nb_t > 0.01, nb_t, tone))
    # Only paint pixels (and 1px under ink border) get paint_alpha > 0!
    paint_alpha = np.where(paint_w > 0.02, fg_alpha, np.where(nb_pw > 0.55, fg_alpha * 0.85, 0.0))
    paint_alpha = np.minimum(paint_alpha, fg_alpha)

    trim_alpha = (1.0 - paint_w) * fg_alpha
    trim_rgb = rf.copy()
    fringe = (paint_w > 0.005) & (paint_w < 0.995) & is_blue_hue
    subtle_blue_edge = (nb_pw > 0.35) & is_blue_hue & (b_over_r < 0.16) & (mx < 0.55)
    neutral_val = np.minimum(r, g) * 0.6 + g * 0.4
    mask_fix = fringe | subtle_blue_edge
    for c in range(3):
        trim_rgb[..., c] = np.where(mask_fix, neutral_val, trim_rgb[..., c])

    return tone_final, paint_alpha, trim_rgb, trim_alpha


def estimate_anchors(rf, fg_alpha, paint_alpha, trim_alpha, wheels, x0, y0, width, height, x_off=0):
    """Compute CarAnchors geometry (top profile, hood_x0, sill, head/tail lamp centers, glass bbox, arch)."""
    sil = fg_alpha > 0.25

    def edge(n, top):
        x = min(sil.shape[1] - 1, max(0, int(round(x_off + n * width))))
        col = sil[:, max(0, x - 1):x + 2].any(1)
        if not col.any():
            return 0.0
        return round(float(height - int(col.argmax()) if top else int(col[::-1].argmax())) / height, 4)

    profile = [edge(i / 50.0, True) for i in range(51)]
    profile[0], profile[50] = edge(0.006, True), edge(0.994, True)

    # Hood inflection point (where windshield meets hood on right half: 0.58..0.85)
    fine = np.array([edge(i / 200.0, True) for i in range(201)], dtype=np.float32)
    # 5-pt moving average
    fine_s = np.convolve(np.pad(fine, 2, mode="edge"), np.ones(5) / 5.0, mode="valid")
    best_i = max(range(118, 172), key=lambda i: float(fine_s[i - 9] - 2 * fine_s[i] + fine_s[i + 9]))
    hood_x0 = round(best_i / 200.0 + 0.012, 4)

    # Headlight (bright neutral patch in front 14% of body, mid-height)
    r, g, b = rf[..., 0], rf[..., 1], rf[..., 2]
    luma = 0.299 * r + 0.587 * g + 0.114 * b
    sat = np.maximum(np.maximum(r, g), b) - np.minimum(np.minimum(r, g), b)
    yy, xx = np.mgrid[0:sil.shape[0], 0:sil.shape[1]]
    nx = (xx - x_off) / float(width)
    nv = 1.0 - yy / float(height)

    head_mask = sil & (trim_alpha > 0.5) & (luma > 0.58) & (sat < 0.22) & (nx > 0.85) & (nx < 1.02) & (nv > 0.22) & (nv < 0.65)
    head = []
    if head_mask.sum() > 25:
        hy, hx = np.where(head_mask)
        head = [round(float((hx.mean() - x_off) / width), 4), round(float(1.0 - hy.mean() / height), 4)]

    # Taillight (red/orange patch in rear 14% of body)
    tail_mask = sil & (trim_alpha > 0.5) & (r > g * 1.35) & (r > b * 1.55) & (r > 0.35) & (nx > -0.05) & (nx < 0.14) & (nv > 0.25) & (nv < 0.78)
    tail = []
    if tail_mask.sum() > 20:
        ty, tx = np.where(tail_mask)
        tail = [round(float((tx.mean() - x_off) / width), 4), round(float(1.0 - ty.mean() / height), 4)]

    # Glass bounding box (neutral medium-dark non-paint pixels in upper cabin nv > 0.45)
    glass_cand = sil & (paint_alpha < 0.15) & (trim_alpha > 0.5) & (luma > 0.12) & (luma < 0.55) & (sat < 0.14) & (nv > 0.46) & (nv < 0.96) & (nx > 0.08) & (nx < 0.82)
    glass = [0.15, 0.65, 0.55, 0.90]
    if glass_cand.sum() > 200:
        gy, gx = np.where(glass_cand)
        glass = [
            round(float((gx.min() - x_off) / width), 4),
            round(float((gx.max() - x_off) / width), 4),
            round(float(1.0 - gy.max() / height), 4),
            round(float(1.0 - gy.min() / height), 4),
        ]

    # Arch radius ratio (slightly larger than wheel radius so fender arch shadow fits cleanly)
    arch = 1.14

    return {
        "top": profile,
        "hood_x0": hood_x0,
        "front_bottom": edge(0.965, False),
        "rear_bottom": edge(0.03, False),
        "sill": edge(0.50, False),
        "arch": arch,
        "head": head,
        "tail": tail,
        "glass": glass,
        "wing": False,
    }


def render_shader_preview(tone, paint_a, trim_rgb, trim_a, color_rgb, wheels_px, bg_rgb=(0.14, 0.15, 0.18)):
    """Simulate the exact in-game rendering: 3D wheels + wheel wells behind, then paint shader + trim on top!"""
    h, w = tone.shape
    canvas = Image.new("RGB", (w, h), tuple(int(c * 255) for c in bg_rgb))
    draw = ImageDraw.Draw(canvas)

    # 1. Draw dark wheel wells + simulated 3D racing wheels BEHIND the car bodywork!
    for cx, cy, r in wheels_px:
        ar = r * 1.12
        # Dark wheel well
        draw.pieslice([cx - ar, cy - ar, cx + ar, cy + ar], 180, 360, fill=(10, 11, 14))
        draw.rectangle([cx - ar, cy, cx + ar, cy + r * 0.4], fill=(10, 11, 14))
        # Tire
        draw.ellipse([cx - r, cy - r, cx + r, cy + r], fill=(24, 26, 30), outline=(45, 48, 54), width=2)
        # Sidewall ring
        draw.ellipse([cx - r * 0.84, cy - r * 0.84, cx + r * 0.84, cy + r * 0.84], outline=(38, 40, 46), width=2)
        # Alloy rim (bright white/silver multi-spoke)
        rr = r * 0.68
        draw.ellipse([cx - rr, cy - rr, cx + rr, cy + rr], fill=(18, 20, 24), outline=(228, 232, 240), width=4)
        # Brake rotor + yellow caliper
        br = rr * 0.72
        draw.ellipse([cx - br, cy - br, cx + br, cy + br], fill=(140, 144, 152), outline=(90, 94, 100), width=2)
        draw.pieslice([cx - br * 0.95, cy - br * 0.95, cx + br * 0.95, cy + br * 0.95], 140, 220, fill=(245, 205, 20))
        # 10 spokes
        for k in range(10):
            ang = k * (2.0 * np.pi / 10.0)
            x2 = cx + np.cos(ang) * (rr - 2)
            y2 = cy + np.sin(ang) * (rr - 2)
            draw.line([(cx, cy), (x2, y2)], fill=(232, 236, 242), width=3)
        draw.ellipse([cx - rr * 0.22, cy - rr * 0.22, cx + rr * 0.22, cy + rr * 0.22], fill=(210, 214, 222), outline=(100, 105, 115), width=2)

    out = np.array(canvas, dtype=np.float32) / 255.0

    # 2. Paint shader (exact kPaintColour)
    v = np.linspace(0.0, 1.0, h, dtype=np.float32)[:, None]
    t = tone * 1.8214
    c0 = np.array(color_rgb, dtype=np.float32)[None, None, :]
    luma = float(0.30 * color_rgb[0] + 0.59 * color_rgb[1] + 0.11 * color_rgb[2])
    shade = np.power(np.maximum(0.0001, np.minimum(t, 1.32)), 1.12)
    c = c0 * shade[..., None]

    def smoothstep(e0, e1, x):
        s = np.clip((x - e0) / (e1 - e0), 0.0, 1.0)
        return s * s * (3.0 - 2.0 * s)

    sb = (v - 0.31) * 6.4
    skyBand = np.exp(-sb * sb) * smoothstep(0.45, 1.15, t)
    hd = (v - 0.55) * 10.5
    horizonDip = np.exp(-hd * hd)
    groundBounce = smoothstep(0.62, 0.88, v) * smoothstep(0.25, 0.95, t)
    c = c * (1.0 - horizonDip[..., None] * 0.16 * (0.35 + 0.65 * luma))
    c = c + np.array([0.09, 0.10, 0.13])[None, None, :] * (skyBand * (1.05 - 0.45 * luma))[..., None]
    c = c + np.array([0.055, 0.062, 0.075])[None, None, :] * groundBounce[..., None]
    c = c + np.array([0.075, 0.085, 0.105])[None, None, :] * (np.minimum(t, 1.35) * (1.0 - luma))[..., None]
    c = c + (c * 0.68 + 0.32) * (smoothstep(0.88, 1.42, t) * 0.16)[..., None]
    c = c + np.array([0.96, 0.98, 1.0])[None, None, :] * (smoothstep(1.26, 1.68, t) * 0.42)[..., None]
    c = np.clip(c, 0.0, 1.0)

    pa = paint_a[..., None]
    out = c * pa + out * (1.0 - pa)
    ta = trim_a[..., None]
    out = trim_rgb * ta + out * (1.0 - ta)
    return (np.clip(out, 0.0, 1.0) * 255.0).astype(np.uint8)


def bare_profile(alpha):
    """Height of the bodywork over the ground in every column, in pixels, without aerials, stumps and other narrow things."""
    h, w = alpha.shape
    solid = alpha > 0.45
    top = np.where(solid.any(axis=0), h - solid.argmax(axis=0), 0).astype(np.float32)
    n = int(0.045 * w) | 1
    wide = np.pad(top, n // 2, mode="edge")
    low = np.lib.stride_tricks.sliding_window_view(wide, n).min(axis=1)
    return np.lib.stride_tricks.sliding_window_view(np.pad(low, n // 2, mode="edge"), n).max(axis=1)


def smooth_top(top, alpha):
    """The outline of the anchors, without what bare_profile() leaves out."""
    h, w = alpha.shape
    clear = bare_profile(alpha) / float(h)
    out = [float(t) for t in top]
    for i in range(2, len(top) - 2):    # at both ends the car is narrower than what is left out
        out[i] = min(out[i], float(clear[int(round(i / (len(top) - 1) * (w - 1)))]) + 0.006)
    return [round(t, 4) for t in out]


def factory_wing(stock_alpha, kit_alphas, left_px, base_w):
    """
    The factory rear wing: what the stock car has at the back, above the deck, and at least one of the
    kits does not (all of them stand on the same axles). The game hides it when another wing is fitted.
    """
    h, w = stock_alpha.shape
    body = np.ones((h, w), dtype=bool)
    roof = slice(int(w * 0.24), int(w * 0.36))
    stock_top = (stock_alpha > 0.4).argmax(axis=0)[roof]
    for ka in kit_alphas:
        x0, y0 = int(round(left_px)), ka.shape[0] - h
        part = np.zeros((h, w), dtype=bool)
        cut = ka[max(0, y0):max(0, y0) + h, x0:x0 + w] > 0.4
        part[:cut.shape[0], :cut.shape[1]] = cut
        # Some kits sit a little lower: level the rooflines before comparing
        drop = int(round(float(np.median(part.argmax(axis=0)[roof] - stock_top))))
        if drop > 0:
            part = np.vstack([part[drop:], np.repeat(part[-1:], drop, axis=0)])
        body &= dilate_mask(part, 3)
    extra = (stock_alpha > 0.05) & (~body)
    extra[:, int(w * 0.24):] = False
    core = ~dilate_mask(~extra, 3)
    wing = np.zeros((h, w), dtype=bool)
    for area, ys, xs in connected_components(core):
        if area < 0.0012 * base_w * h:
            break
        if ys.mean() < h * 0.52:
            wing[ys, xs] = True
    # With the empty pixels around it, or a thin outline of the wing stays behind when it is hidden
    wing = dilate_mask(wing, 5) & extra
    if not wing.any():
        return wing
    wing |= dilate_mask(wing, 4) & (stock_alpha < 0.45)
    # Stumps of its supports: whatever still stands out of the boot lid
    left = np.where(wing, 0.0, stock_alpha)
    over = (h - np.arange(h))[:, None] > bare_profile(left)[None, :] + 1.0
    over[:, int(w * 0.30):] = False
    return wing | over


def save_car_layers(base_path, tone, paint_a, trim_rgb, trim_a, wing=None):
    """Save <base>_{paint,trim,mask}.png in exact game format."""
    h, w = tone.shape
    paint_la = np.dstack([
        np.clip(tone * 255.0, 0, 255).round().astype(np.uint8),
        np.clip(paint_a * 255.0, 0, 255).round().astype(np.uint8),
    ])
    trim_rgba = np.dstack([
        np.clip(trim_rgb * 255.0, 0, 255).round().astype(np.uint8),
        np.clip(trim_a * 255.0, 0, 255).round().astype(np.uint8),
    ])
    trim_rgba[trim_rgba[..., 3] < 4] = 0
    # Mask: green is the factory wing. The rest is zero because paint_alpha is already 0 on windows (so vinyls never touch glass)
    # and trim_rgba draws 100% opaque studio glass natively!
    mask_rgb = np.zeros((h, w, 3), dtype=np.uint8)
    if wing is not None:
        mask_rgb[..., 1] = wing * 255

    Image.fromarray(paint_la, "LA").save(base_path + "_paint.png", optimize=True)
    Image.fromarray(trim_rgba, "RGBA").save(base_path + "_trim.png", optimize=True)
    Image.fromarray(mask_rgb, "RGB").save(base_path + "_mask.png", optimize=True)


def warp_rgba_to_canvas(rgb, alpha, scale, tx, ty, out_w, out_h):
    """Resample (rgb, alpha) via Pillow affine transform (x_out = x_in * scale + tx, y_out = y_in * scale + ty)."""
    # PIL AFFINE expects inverse mapping: (x_in, y_in) = (a*x_out + b*y_out + c, d*x_out + e*y_out + f)
    inv_s = 1.0 / scale
    coeffs = (inv_s, 0.0, -tx * inv_s, 0.0, inv_s, -ty * inv_s)
    rgba_u8 = np.dstack([
        np.clip(rgb * 255.0, 0, 255).round().astype(np.uint8),
        np.clip(alpha * 255.0, 0, 255).round().astype(np.uint8),
    ])
    # Premultiply alpha before resampling to avoid dark halos on edges
    pm = rgba_u8.astype(np.float32)
    pm[..., :3] *= (pm[..., 3:4] / 255.0)
    im = Image.fromarray(np.clip(pm, 0, 255).round().astype(np.uint8), "RGBA")
    warped = np.array(im.transform((out_w, out_h), Image.Transform.AFFINE, coeffs, resample=Image.Resampling.BICUBIC), dtype=np.float32)
    a_out = np.clip(warped[..., 3] / 255.0, 0.0, 1.0)
    rgb_out = np.where(a_out[..., None] > 0.01, warped[..., :3] / np.maximum(warped[..., 3:4], 1.0), 0.0)
    return np.clip(rgb_out, 0.0, 1.0), a_out


def find_enclosed_background(rf, cand, bg):
    """
    Pieces of the white background that the border flood fill cannot reach: the gaps between wing
    struts, canards and wheelie bars, and windows drawn see-through. Lamps and chrome are also pale,
    but they are shaded, so only flat pure white counts. Returns (holes, windows).
    """
    h, w = cand.shape
    unit = (w / 2048.0) ** 2
    mn = rf.min(axis=-1)
    blue = ((rf[..., 2] - rf[..., 0]) > 0.25) & (rf[..., 2] > rf[..., 1])
    purple = ((rf[..., 0] - rf[..., 1]) > 0.35) & ((rf[..., 2] - rf[..., 1]) > 0.45)
    holes = np.zeros((h, w), dtype=bool)
    windows = np.zeros((h, w), dtype=bool)
    for area, ys, xs in connected_components(cand & (~bg)):
        if area < 10 * unit:
            break
        part = np.zeros((int(np.ptp(ys)) + 3, int(np.ptp(xs)) + 3), dtype=bool)
        part[ys - ys.min() + 1, xs - xs.min() + 1] = True
        core = ~dilate_mask(~part, 2)
        inner = core[ys - ys.min() + 1, xs - xs.min() + 1]
        vals = mn[ys, xs][inner] if inner.sum() > 5 else mn[ys, xs]
        small = area < 60 * unit
        cx = int(xs.mean())
        half_w, half_h = w // 2, h // 2
        fx = (cx % half_w) / float(half_w) if w == h else cx / float(w)
        low, mean = float(np.percentile(vals, 5)), float(vals.mean())
        flat = mean >= (0.975 if small else 0.95) and low >= (0.95 if small else 0.925)
        # Behind the tail (wing struts) and ahead of the lamps (splitter rods) there is no lamp to confuse it with
        ends = mean >= 0.955 and ((fx < 0.20 and low >= 0.88) or (fx > 0.915 and low >= 0.88))
        if not (flat or ends):
            continue
        # Lamps sit above the axles and chrome bumpers level with them: a real gap at the front is
        # under the axle line (splitter rods), and at the tail over it (wing struts)
        cy = float(ys.mean())
        rows = slice(0, half_h) if cy < half_h or w != h else slice(half_h, h)
        cols = (slice(0, half_w) if cx < half_w else slice(half_w, w)) if w == h else slice(0, w)
        wheel = np.where(purple[rows, cols].any(axis=1))[0]
        if len(wheel):
            axle, rim = rows.start + 0.5 * (wheel[0] + wheel[-1]), 0.5 * (wheel[-1] - wheel[0])
            if (fx > 0.86 and cy < axle) or (fx < 0.14 and cy > axle - 0.4 * rim):
                continue
        # A see-through window has painted roof right above it and lies inside the cabin
        y0 = int(ys.min())
        top = 0 if y0 < half_h else half_h
        roof = int(blue[max(top, y0 - int(0.05 * w)):y0, cx].sum())
        if 0.17 < fx < 0.80 and roof > 0:
            windows[ys, xs] = True
        else:
            holes[ys, xs] = True
    return holes, windows


def load_rgba_auto_bg(path):
    """Load PNG/JPEG; if opaque (white bg), strip pure white #FFFFFF background cleanly via corner-seeded BFS."""
    im = Image.open(path)
    arr = np.array(im.convert("RGBA"))
    # If already has real transparency (>5% transparent pixels), use alpha directly!
    if (arr[..., 3] < 20).mean() > 0.05:
        return arr
    # Otherwise remove pure white exterior background via exact 8-connected corner-seeded BFS
    h, w = arr.shape[:2]
    rf = arr[..., :3].astype(np.float32) / 255.0
    mn = rf.min(axis=-1)
    mx = rf.max(axis=-1)
    sat = mx - mn
    cand = (mn > 0.87) & (sat < 0.11)
    bg = np.zeros((h, w), dtype=bool)
    q = deque()
    for x in range(w):
        if cand[0, x] and not bg[0, x]:
            bg[0, x] = True; q.append((0, x))
        if cand[h - 1, x] and not bg[h - 1, x]:
            bg[h - 1, x] = True; q.append((h - 1, x))
    for y in range(h):
        if cand[y, 0] and not bg[y, 0]:
            bg[y, 0] = True; q.append((y, 0))
        if cand[y, w - 1] and not bg[y, w - 1]:
            bg[y, w - 1] = True; q.append((y, w - 1))
    cb = cand.tobytes()
    bb = bytearray(bg.tobytes())
    while q:
        cy, cx = q.popleft()
        for dy in (-1, 0, 1):
            ny = cy + dy
            if ny < 0 or ny >= h:
                continue
            roff = ny * w
            for dx in (-1, 0, 1):
                if dy == 0 and dx == 0:
                    continue
                nx = cx + dx
                if 0 <= nx < w:
                    idx = roff + nx
                    if cb[idx] and not bb[idx]:
                        bb[idx] = 1
                        q.append((ny, nx))
    bg = np.frombuffer(bb, dtype=np.bool_).reshape((h, w))
    holes, windows = find_enclosed_background(rf, cand, bg)
    bg = bg | holes
    if windows.any():
        # Dark smoked glass with a soft vertical sheen, like the glass of the other variants
        pane = dilate_mask(windows, 2) & (mn > 0.30) & (sat < 0.15)
        for c, (lo, hi) in enumerate(((0.12, 0.25), (0.13, 0.265), (0.15, 0.29))):
            ys_w = np.where(windows)[0]
            t = np.clip((np.arange(h) - ys_w.min()) / max(1.0, float(np.ptp(ys_w))), 0.0, 1.0)[:, None]
            rf[..., c] = np.where(pane, hi + (lo - hi) * t, rf[..., c])
        mn = rf.min(axis=-1)
        sat = rf.max(axis=-1) - mn
    # 1px inward matte choke + crisp dark ink border along exterior contour:
    # Guarantees 0.00% white/grey JPEG halo on dark garage & night track backgrounds!
    near1 = dilate_mask(bg, 1) & (~bg)
    near2 = dilate_mask(bg, 2) & (~bg) & (~near1)
    near3 = dilate_mask(bg, 3) & (~bg) & (~near1) & (~near2)
    luma = 0.299 * rf[..., 0] + 0.587 * rf[..., 1] + 0.114 * rf[..., 2]

    # Choke 1px inward: drop the outermost white-blended halo pixel (near1) where bright/semi-bright,
    # and apply clean smooth alpha on near1/near2 so the outer silhouette steps cleanly 1px inside the dark ink!
    alpha = np.where(bg, 0.0, 1.0).astype(np.float32)
    # Outermost pixel (near1): drop if luma > 0.38 (white/grey halo), keep softly only if genuinely dark ink
    a1 = np.where(luma > 0.38, 0.0, np.clip((0.40 - luma) / 0.26, 0.0, 0.85))
    # Second pixel inward (near2): smooth outer AA edge; drop if still bright white bleed
    a2 = np.where((luma > 0.72) & (sat < 0.14), np.clip((0.88 - luma) / 0.30, 0.0, 1.0), 1.0)
    alpha = np.where(near1, a1, np.where(near2, a2, alpha))

    # Crisp 1px dark outer ink tint on the new outermost visible pixels (near1/near2/near3 touching zero alpha)
    new_bg = alpha < 0.08
    outer_edge = dilate_mask(new_bg, 1) & (~new_bg)
    # Decontaminate white bleed on near2/near3 and gently pull outermost 1px edge toward clean dark ink (#121418)
    for c, ink_c in enumerate((0.07, 0.08, 0.095)):
        # Remove white bleed from any semi-transparent edge pixel
        decon = np.clip((rf[..., c] - (1.0 - alpha)) / np.maximum(alpha, 0.12), 0.0, 1.0)
        rf[..., c] = np.where((near1 | near2) & (alpha < 0.99), decon, rf[..., c])
        # Pull neutral bright fringe on the 1px inward boundary cleanly to dark ink
        is_pale_edge = outer_edge & (luma > 0.22)
        rf[..., c] = np.where(is_pale_edge, rf[..., c] * 0.28 + ink_c * 0.72, rf[..., c])
        # Ensure remaining dark outer edge never has pale grey JPEG ringing
        rf[..., c] = np.where(outer_edge & (~is_pale_edge), np.minimum(rf[..., c], ink_c + 0.08), rf[..., c])

    arr[..., :3] = np.clip(rf * 255.0, 0, 255).round().astype(np.uint8)
    arr[..., 3] = np.clip(alpha * 255.0, 0, 255).round().astype(np.uint8)
    return arr


def extract_4_variants(sheet_path=None, sheet_a=None, sheet_b=None):
    """
    Supports two input layouts:
      - 2x2 grid (--sheet): TL=Stock, TR=Kit1, BL=Kit2, BR=Kit3
      - 2 stacked HD sheets (--sheet-a + --sheet-b):
          sheet_a: Top=Stock, Bottom=Kit1 (~920px wide each!)
          sheet_b: Top=Kit2,  Bottom=Kit3 (~920px wide each!)
    """
    if sheet_a and sheet_b:
        fa = load_rgba_auto_bg(sheet_a)
        fb = load_rgba_auto_bg(sheet_b)
        ha, wa = fa.shape[:2]
        hb, wb = fb.shape[:2]
        return [
            ("Stock OEM", fa[0:ha // 2, 0:wa]),
            ("Kit 1 - Street", fa[ha // 2:ha, 0:wa]),
            ("Kit 2 - Time-Attack", fb[0:hb // 2, 0:wb]),
            ("Kit 3 - Pro Drag", fb[hb // 2:hb, 0:wb]),
        ]
    full = load_rgba_auto_bg(sheet_path)
    H, W = full.shape[:2]
    mh, mw = H // 2, W // 2
    return [
        ("Stock OEM", full[0:mh, 0:mw]),
        ("Kit 1 - Street", full[0:mh, mw:W]),
        ("Kit 2 - Time-Attack", full[mh:H, 0:mw]),
        ("Kit 3 - Pro Drag", full[mh:H, mw:W]),
    ]


def process_sheet(sheet_path, car_id, preview_path=None, dry_run=False, drop_extra_kits=True, sheet_a=None, sheet_b=None):
    quads = extract_4_variants(sheet_path=sheet_path, sheet_a=sheet_a, sheet_b=sheet_b)

    # --- 1. Process Stock (Top-Left) ---
    stock_wheels, stock_wmask = find_purple_wheels(quads[0][1])
    stock_rgb, stock_a, stock_eff_rads = remove_wheels_and_bottom_ring(quads[0][1], stock_wheels, stock_wmask)

    ys, xs = np.where(stock_a > 0.12)
    x0, x1 = int(xs.min()), int(xs.max()) + 1
    y0 = int(ys.min())
    # Ground line y1 = bottom of the full tire (uses eff_rad if black tire ring existed around purple rim!)
    r_cx, r_cy, r_rad, _ = stock_wheels[0]
    f_cx, f_cy, f_rad, _ = stock_wheels[1]
    hub_y = 0.5 * (r_cy + f_cy)
    tyre_r = 0.5 * (stock_eff_rads[0] + stock_eff_rads[1])
    y1 = int(round(hub_y + tyre_r))
    base_w = x1 - x0
    base_h = y1 - y0

    # Crop stock strictly to [y0:y1, x0:x1] (padding bottom if needed)
    pad_bot = max(0, y1 - stock_a.shape[0])
    if pad_bot > 0:
        stock_rgb = np.pad(stock_rgb, ((0, pad_bot), (0, 0), (0, 0)))
        stock_a = np.pad(stock_a, ((0, pad_bot), (0, 0)))
    s_rgb = stock_rgb[y0:y1, x0:x1]
    s_a = stock_a[y0:y1, x0:x1]
    s_tone, s_pa, s_trgb, s_ta = separate_cobalt_paint(s_rgb, s_a)

    # Stock wheel coords inside cropped stock sprite
    s_rear = (r_cx - x0, r_cy - y0, tyre_r)
    s_front = (f_cx - x0, f_cy - y0, tyre_r)
    base_wb = f_cx - r_cx

    print(f"STOCK {car_id}: size=({base_w}x{base_h}), rear_axle={(s_rear[0]/base_w):.4f}, front_axle={(s_front[0]/base_w):.4f}, tyre_r={tyre_r:.1f}px")

    # Load cars.json and car_anchors.json
    cars_json_path = os.path.join(ROOT, "data", "cars.json")
    anchors_json_path = os.path.join(ROOT, "data", "car_anchors.json")
    cars_db = json.load(open(cars_json_path, encoding="utf-8"))
    anchors_db = json.load(open(anchors_json_path, encoding="utf-8"))
    entry = next(c for c in cars_db["cars"] if c["id"] == car_id)
    vis = entry["visual_profile"]
    scale_m_per_px = vis["length_m"] / float(base_w)

    stock_anc = estimate_anchors(s_rgb, s_a, s_pa, s_ta, [s_rear, s_front], 0, 0, base_w, base_h, x_off=0)
    stock_anc["kits"] = {}

    preview_items = [(f"Stock OEM ({base_w}x{base_h}) + Rodas 3D", s_tone, s_pa, s_trgb, s_ta, [s_rear, s_front])]

    # --- 2. Process Kits 1, 2, 3 aligned to Stock purple wheels! ---
    kit_w = int(round((KIT_SPAN[0] + KIT_SPAN[1]) * base_w))   # 1.26 * base_w
    kit_h = int(round(KIT_SPAN[2] * base_h))                   # 1.22 * base_h
    left_px = KIT_SPAN[0] * base_w                             # 0.18 * base_w
    # In kit canvas: stock x0 maps to left_px, stock y1 (ground) maps to kit_h!
    target_rear_x = left_px + s_rear[0]
    target_rear_y = kit_h - tyre_r
    target_front_x = left_px + s_front[0]
    target_front_y = kit_h - tyre_r

    kits_data = []
    kit_alphas = []
    for k_idx, (k_label, k_quad) in enumerate(quads[1:], start=1):
        kw, kwmask = find_purple_wheels(k_quad)
        krgb, ka, _ = remove_wheels_and_bottom_ring(k_quad, kw, kwmask)
        kr_cx, kr_cy, kr_rad, _ = kw[0]
        kf_cx, kf_cy, kf_rad, _ = kw[1]
        k_wb = kf_cx - kr_cx
        # Align wheelbase & rear wheel center identically onto stock wheel positions!
        k_scale = base_wb / max(k_wb, 1.0)
        k_hub_y = 0.5 * (kr_cy + kf_cy)
        tx = target_rear_x - kr_cx * k_scale
        ty = target_rear_y - k_hub_y * k_scale
        w_rgb, w_a = warp_rgba_to_canvas(krgb, ka, k_scale, tx, ty, kit_w, kit_h)
        k_tone, k_pa, k_trgb, k_ta = separate_cobalt_paint(w_rgb, w_a)

        k_anc = estimate_anchors(w_rgb, w_a, k_pa, k_ta, [(target_rear_x, target_rear_y, tyre_r), (target_front_x, target_front_y, tyre_r)],
                                 0, 0, base_w, kit_h, x_off=left_px)
        kit_out_anc = {"arch": k_anc["arch"]}
        if k_anc["head"]:
            kit_out_anc["head"] = [k_anc["head"][0], round(k_anc["head"][1] * KIT_SPAN[2], 4)]
        if k_anc["tail"]:
            kit_out_anc["tail"] = [k_anc["tail"][0], round(k_anc["tail"][1] * KIT_SPAN[2], 4)]
        kit_out_anc["sill"] = round(k_anc["sill"] * KIT_SPAN[2], 4)
        kit_out_anc["glass"] = [
            k_anc["glass"][0], k_anc["glass"][1],
            round(k_anc["glass"][2] * KIT_SPAN[2], 4),
            round(k_anc["glass"][3] * KIT_SPAN[2], 4),
        ]
        stock_anc["kits"][str(k_idx)] = kit_out_anc
        kits_data.append((k_idx, k_tone, k_pa, k_trgb, k_ta))
        kit_alphas.append(w_a)
        preview_items.append((f"{k_label} (alinhado ao Stock) + Rodas 3D", k_tone, k_pa, k_trgb, k_ta,
                              [(target_rear_x, target_rear_y, tyre_r), (target_front_x, target_front_y, tyre_r)]))
        print(f"  KIT {k_idx}: scale={k_scale:.4f}, size=({kit_w}x{kit_h}), head={kit_out_anc.get('head')}, tail={kit_out_anc.get('tail')}")

    # The deck line of the anchors goes under the factory wing, so other wings stand on the bodywork
    wing = factory_wing(s_a, kit_alphas, left_px, base_w)
    stock_anc["wing"] = bool(wing.any())
    if stock_anc["wing"]:
        bare = estimate_anchors(s_rgb, np.where(wing, 0.0, s_a), s_pa, s_ta, [s_rear, s_front], 0, 0, base_w, base_h, x_off=0)
        stock_anc["top"] = bare["top"]
    stock_anc["top"] = smooth_top(stock_anc["top"], np.where(wing, 0.0, s_a))
    print(f"  factory wing: {int(wing.sum())} px")

    # --- 3. Save preview with simulated 3D wheels & 4 distinct colors ---
    if preview_path:
        cols = [
            ("Lima Acido", (0.64, 0.96, 0.10)),
            ("Vermelho Corsa", (0.88, 0.10, 0.12)),
            ("Branco Perola", (0.94, 0.95, 0.97)),
            ("Azul Electrico", (0.10, 0.52, 0.98)),
        ]
        cell_w, cell_h, pad, hdr = 940, 360, 22, 32
        canvas = Image.new("RGB", (cell_w * 2 + pad * 3, (cell_h + hdr) * 2 + pad * 3), (22, 24, 30))
        draw = ImageDraw.Draw(canvas)
        for idx, ((lbl, tn, pa, trgb, ta, wpx), (cname, col)) in enumerate(zip(preview_items, cols)):
            comp = Image.fromarray(render_shader_preview(tn, pa, trgb, ta, col, wpx))
            r_i, c_i = idx // 2, idx % 2
            cx0 = pad + c_i * (cell_w + pad)
            cy0 = pad + r_i * (cell_h + hdr + pad)
            draw.rectangle([cx0, cy0, cx0 + cell_w, cy0 + hdr + cell_h], fill=(35, 38, 46), outline=(72, 78, 92))
            draw.text((cx0 + 12, cy0 + 8), f"{lbl}  |  {cname}", fill=(235, 242, 250))
            sc = min((cell_w - 20) / comp.width, (cell_h - 16) / comp.height)
            nw, nh = int(comp.width * sc), int(comp.height * sc)
            canvas.paste(comp.resize((nw, nh), Image.Resampling.LANCZOS), (cx0 + (cell_w - nw) // 2, cy0 + hdr + (cell_h - nh) // 2))
        canvas.save(preview_path)
        print("Saved preview:", preview_path)

    # --- 4. Write game files unless --dry-run ---
    if not dry_run:
        cars_dir = os.path.join(ROOT, "data", "assets", "cars")
        save_car_layers(os.path.join(cars_dir, car_id), s_tone, s_pa, s_trgb, s_ta, wing)
        for k_idx, k_tone, k_pa, k_trgb, k_ta in kits_data:
            save_car_layers(os.path.join(cars_dir, f"{car_id}_kit{k_idx}"), k_tone, k_pa, k_trgb, k_ta)
        if drop_extra_kits:
            # Remove stale old kit4..6 files if present so no legacy pixelated kit lingers
            for old_k in range(len(kits_data) + 1, 7):
                for suf in ("_paint.png", "_trim.png", "_mask.png"):
                    p = os.path.join(cars_dir, f"{car_id}_kit{old_k}{suf}")
                    if os.path.exists(p):
                        try:
                            os.remove(p)
                        except OSError:
                            old = os.path.join(ROOT, "_to_delete", "kits_antigos")
                            os.makedirs(old, exist_ok=True)
                            os.replace(p, os.path.join(old, os.path.basename(p)))

        vis["rear_axle_x"] = round(s_rear[0] / float(base_w), 4)
        vis["front_axle_x"] = round(s_front[0] / float(base_w), 4)
        vis["wheel_radius_m"] = round(tyre_r * scale_m_per_px, 4)
        vis["height_m"] = round(base_h * scale_m_per_px, 4)

        anchors_db["cars"][car_id] = stock_anc
        with open(cars_json_path, "w", encoding="utf-8", newline="\r\n") as f:
            json.dump(cars_db, f, ensure_ascii=False, indent=2)
        json.dump(anchors_db, open(anchors_json_path, "w", encoding="utf-8"), separators=(",", ":"))
        print(f"UPDATED GAME ASSETS & METADATA for {car_id}!")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--sheet", default=None)
    ap.add_argument("--sheet-a", default=None)
    ap.add_argument("--sheet-b", default=None)
    ap.add_argument("--car-id", required=True)
    ap.add_argument("--preview", default=None)
    ap.add_argument("--dry-run", action="store_true")
    args = ap.parse_args()
    if not args.sheet and not (args.sheet_a and args.sheet_b):
        ap.error("Provide either --sheet (2x2) or both --sheet-a and --sheet-b (2-stacked HD).")
    process_sheet(args.sheet, args.car_id, preview_path=args.preview, dry_run=args.dry_run,
                  sheet_a=args.sheet_a, sheet_b=args.sheet_b)


if __name__ == "__main__":
    main()
