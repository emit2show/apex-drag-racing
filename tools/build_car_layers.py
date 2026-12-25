#!/usr/bin/env python3
"""Gera, a partir de art/cars/*_{paint,trim}.png, as camadas que o jogo usa:
  data/assets/cars/<id>_{paint,trim,mask}.png   (2x, contornos suaves; mask: R=vidro, G=asa de origem)
  data/car_anchors.json                            (pontos de encaixe medidos na silhueta de cada carro)
Uso: python3 tools/build_car_layers.py   (precisa de numpy, scipy, pillow e opencv-python)
"""
import glob
import json
import os
import cv2
import numpy as np
from PIL import Image
from scipy import ndimage as nd

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "art/cars/")
DST = os.path.join(ROOT, "data/assets/cars/")
UP = 2
# Os kits cobrem [-0.18, 1.08] do comprimento e 1.22x a altura do carro
KIT_X0, KIT_W, KIT_H = 0.18, 1.26, 1.22
# Kits cujo recorte de origem perdeu a carrocaria: o jogo usa o carro base com pecas desenhadas
BROKEN_KITS = {"car_021_charger_69_kit3", "car_021_charger_69_kit4", "car_050_911_930_kit3",
               "car_004_supra_mk4_kit3", "car_006_rx7_fd_kit3", "car_010_civic_ek9_kit3"}

# Vidros marcados a mao (x em largura/590, y em pixeis dessa mesma escala); "+" soma a detecao automatica
MANUAL = {
    "car_022": ("=", [[(185, 45), (235, 15), (310, 12), (375, 50), (372, 60), (200, 58)]]),
    "car_028": ("=", [[(186, 45), (192, 27), (212, 17), (244, 15), (242, 45)], [(252, 14), (345, 15), (378, 45), (376, 52), (252, 50)]]),
    "car_042": ("=", [[(125, 66), (158, 33), (204, 30), (196, 68)], [(236, 68), (238, 33), (330, 32), (345, 60), (340, 70)]]),
    "car_044": ("=", [[(175, 128), (200, 92), (235, 82), (268, 80), (268, 130)], [(280, 80), (340, 82), (378, 120), (375, 132), (280, 132)]]),
    "car_049": ("=", [[(122, 98), (150, 48), (212, 42), (208, 100)], [(244, 98), (246, 44), (325, 42), (362, 85), (355, 100)]]),
    "car_054": ("=", [[(246, 48), (254, 14), (335, 12), (385, 44), (380, 50)]]),
    "car_056": ("=", [[(228, 50), (262, 22), (310, 16), (370, 48), (365, 58), (300, 56)]]),
    "car_084": ("=", [[(98, 52), (128, 24), (190, 22), (192, 72), (120, 70)], [(212, 72), (214, 22), (300, 24), (352, 62), (345, 78)]]),
    "car_093": ("+", [[(180, 70), (184, 26), (256, 24), (258, 70)]]),
    "car_095": ("+", [[(175, 60), (205, 20), (268, 16), (270, 66), (200, 66)]]),
    "car_102": ("+", [[(45, 62), (55, 28), (160, 26), (158, 62)], [(172, 62), (176, 27), (268, 27), (270, 62)]]),
    "car_106": ("=", [[(282, 86), (288, 42), (345, 42), (392, 82), (390, 88)]]),
    "car_108": ("=", [[(165, 54), (205, 18), (265, 14), (265, 54)], [(280, 55), (283, 16), (330, 18), (372, 52), (370, 57)]]),
    "car_010": ("+", [[(95, 58), (118, 24), (200, 18), (212, 58)]]),
}

# Paineis que o recorte de origem apagou: fecham-se com pintura lisa (coordenadas em largura/890)
PATCH = {
    "car_042": [[(5, 118), (310, 110), (600, 110), (885, 140), (880, 262), (5, 262)]],
    "car_066": [[(8, 180), (330, 180), (640, 185), (880, 215), (886, 240), (880, 310), (20, 310), (5, 230)]],
    "car_028": [[(165, 66), (290, 60), (360, 80), (360, 140), (5, 145), (8, 120), (95, 112)]],
    "car_039": [[(60, 95), (180, 85), (520, 110), (560, 125), (560, 165), (90, 250), (8, 245), (12, 132)]],
    "car_046": [[(10, 140), (130, 130), (540, 165), (600, 180), (540, 200), (8, 200)], [(5, 235), (60, 235), (95, 310), (10, 310)]],
}


def patch_body(pid, paint, trim):
    hole = np.zeros(paint.shape[:2], np.uint8)
    for poly in PATCH.get(pid, []):
        cv2.fillPoly(hole, [np.int32(np.array(poly, np.float32) * (paint.shape[1] / 890.0))], 1)
    miss = (hole > 0) & (np.maximum(paint[..., 3], trim[..., 3]) < 200)
    paint[miss] = (252, 252, 252, 255)
    trim[miss, 3] = 0


def load(pid, kind):
    return cv2.imread(SRC + pid + "_" + kind + ".png", cv2.IMREAD_UNCHANGED).astype(np.float32)


def detect_glass(pid, paint, trim):
    a = trim[..., 3:] / 255
    comp = (paint[..., :3] * np.array([.86, .36, .16], np.float32) * (1 - a) + trim[..., :3] * a).astype(np.float32)
    sil = np.maximum(paint[..., 3], trim[..., 3]) > 60
    h, w = sil.shape
    big = cv2.resize(comp, (w * 2, h * 2), interpolation=cv2.INTER_CUBIC)
    s2 = cv2.resize(sil.astype(np.uint8), (w * 2, h * 2), interpolation=cv2.INTER_NEAREST) > 0
    H, W = s2.shape
    out = np.zeros(s2.shape, bool)
    mode, polys = MANUAL.get(pid[:7], ("+", []))
    if mode == "+":
        grad = np.zeros((H, W), np.float32)
        for k in range(3):
            gx = cv2.Sobel(big[..., k], cv2.CV_32F, 1, 0)
            gy = cv2.Sobel(big[..., k], cv2.CV_32F, 0, 1)
            grad = np.maximum(grad, np.hypot(gx, gy) / 4)
        top = np.where(s2.any(0), s2.argmax(0), H)
        roof = np.percentile(top[int(W * .3):int(W * .6)], 15)
        span = H - roof
        edge = nd.distance_transform_edt(s2)
        lum = big.mean(2)
        band = slice(int(roof + span * .50), int(roof + span * .62))
        body = np.median(lum[band][s2[band]])
        for thr in (8, 11, 14, 18, 22, 26, 31, 37, 44):
            lab, _ = nd.label((grad < thr) & s2)
            for i, sl in enumerate(nd.find_objects(lab), 1):
                y0, y1, x0, x1 = sl[0].start, sl[0].stop, sl[1].start, sl[1].stop
                if y1 - y0 < H * .07 or x1 - x0 < W * .025 or y1 > roof + span * .52 or y0 > roof + span * .27:
                    continue
                if x0 < W * .05 or x1 > W * .84:
                    continue
                m = lab[sl] == i
                area = m.sum() / (H * W)
                if area < .0025 or area > .15 or edge[sl][m].min() < 3:
                    continue
                f = nd.binary_fill_holes(nd.binary_closing(np.pad(m, 8), iterations=4))[8:-8, 8:-8]
                cn, _ = cv2.findContours(f.astype(np.uint8), cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_NONE)
                big_c = max(cn, key=cv2.contourArea)
                hull = cv2.contourArea(cv2.convexHull(big_c))
                if hull <= 0 or cv2.contourArea(big_c) / hull < .80 or abs(lum[sl][m].mean() / body - 1) < .08:
                    continue
                out[sl] |= f
        out = nd.binary_closing(np.pad(out, 12), iterations=5)[12:-12, 12:-12]
        out = nd.binary_dilation(nd.binary_fill_holes(out), iterations=2) & s2
    canvas = out.astype(np.uint8)
    for poly in polys:
        cv2.fillPoly(canvas, [np.int32(np.array(poly, np.float32) * (W / 590.0))], 1)
    pad = cv2.copyMakeBorder((canvas & s2).astype(np.uint8), 24, 24, 24, 24, cv2.BORDER_CONSTANT)
    disc = cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (15, 15))
    pad = cv2.morphologyEx(cv2.morphologyEx(pad, cv2.MORPH_CLOSE, disc), cv2.MORPH_OPEN, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (9, 9)))
    soft = cv2.GaussianBlur(pad.astype(np.float32), (0, 0), 3.2)
    soft = cv2.GaussianBlur((soft > .5).astype(np.float32), (0, 0), 1.6)[24:-24, 24:-24]
    return np.clip((soft - .30) / .40, 0, 1)


def align_glass(glass, base_lum, kit_lum):
    """O recorte do kit pode estar uns pixeis desviado do carro base: procura o melhor encaixe."""
    zone = cv2.dilate(glass, np.ones((25, 25))) > .5
    ys, xs = np.where(zone)
    base_v = base_lum[ys, xs]
    best = (1e9, 0, 0)
    H, W = kit_lum.shape
    for dy in range(-16, 25):
        for dx in range(-12, 13):
            yy, xx = ys + dy, xs + dx
            if yy.min() < 0 or yy.max() >= H or xx.min() < 0 or xx.max() >= W:
                continue
            e = np.abs(kit_lum[yy, xx] - base_v).mean()
            if e < best[0]:
                best = (e, dy, dx)
    return np.roll(glass, best[1:], (0, 1))


def upscale(img):
    """2x com cor pre-multiplicada e contorno redesenhado (sem dentes de serra)."""
    h, w = img.shape[:2]
    a = img[..., 3:] / 255
    pre = cv2.resize((img[..., :3] * a).astype(np.float32), (w * UP, h * UP), interpolation=cv2.INTER_CUBIC)
    al = cv2.resize(a[..., 0].astype(np.float32), (w * UP, h * UP), interpolation=cv2.INTER_CUBIC)
    rgb = np.clip(pre / np.maximum(al, .02)[..., None], 0, 255)
    return rgb, np.clip(al, 0, 1)


def smooth_edge(al):
    return np.clip((cv2.GaussianBlur(al.astype(np.float32), (0, 0), 1.7) - .30) / .40, 0, 1)


def bleed(rgb, solid):
    """Estende a cor para fora do contorno para a filtragem bilinear nao criar orlas."""
    dist, idx = nd.distance_transform_edt(~solid, return_indices=True)
    out = rgb[idx[0], idx[1]]
    out[dist > 6] = 0
    return out


def comp_lum(p_rgb, p_a, t_rgb, t_a):
    return (p_rgb.mean(2) * .5 * p_a * (1 - t_a) + t_rgb.mean(2) * t_a).astype(np.float32)


def main():
    os.makedirs(DST, exist_ok=True)
    db = json.load(open(os.path.join(ROOT, "data/cars.json"), encoding="utf-8"))
    cars = db["cars"] if isinstance(db, dict) else db
    anchors = {}
    for car in cars:
        cid, vis = car["id"], car["visual_profile"]
        if not os.path.exists(SRC + cid + "_paint.png"):
            continue
        paint, trim = load(cid, "paint"), load(cid, "trim")
        patch_body(cid[:7], paint, trim)
        glass = detect_glass(cid, paint, trim)
        base_sill = [None]
        base_top = [None]
        variants = [cid] + sorted(os.path.basename(f)[:-10] for f in glob.glob(SRC + cid + "_kit*_paint.png"))
        for pid in variants:
            if pid in BROKEN_KITS:
                continue
            kit = pid != cid
            if kit:
                paint, trim = load(pid, "paint"), load(pid, "trim")
            p_rgb, p_a = upscale(paint)
            t_rgb, t_a = upscale(trim)
            H, W = p_a.shape
            x_of = (lambda n: (n + KIT_X0) / KIT_W * W) if kit else (lambda n: n * W)
            px_len = W / KIT_W if kit else W
            r = vis["wheel_radius_m"] / vis["length_m"] * px_len
            yy, xx = np.mgrid[0:H, 0:W]
            wheel = np.zeros((H, W), bool)
            for ax in ("rear_axle_x", "front_axle_x"):
                wheel |= (xx - x_of(vis[ax])) ** 2 + (yy - (H - r)) ** 2 < (r * 1.035) ** 2

            if not kit:
                base_comp = [comp_lum(p_rgb, p_a, t_rgb, t_a)]
                base_layers = [(p_rgb.copy(), p_a.copy(), t_rgb.copy(), t_a.copy())]
            if kit and pid.endswith("kit4"):
                # a traseira do recorte ficou cinzenta: usa a do carro base e mantem o para-quedas e as barras
                bp_rgb, bp_a, bt_rgb, bt_a = base_layers[0]
                gw, gh, x0 = int(round(W / KIT_W)), int(round(H / KIT_H)), int(round(x_of(0)))
                n = int(vis["rear_axle_x"] * gw)
                rs = lambda a: cv2.resize(a.astype(np.float32), (gw, gh), interpolation=cv2.INTER_AREA)[:, :n]
                area = (slice(H - gh, H), slice(x0, x0 + n))
                inside = np.maximum(rs(bp_a), rs(bt_a)) > .5
                for dst_l, src_l in ((p_rgb, bp_rgb), (p_a, bp_a), (t_rgb, bt_rgb), (t_a, bt_a)):
                    dst_l[area][inside] = rs(src_l)[inside]
            if kit and pid[-1] in "23":
                # asas em carbono: o recorte misturava tinta e preto aos bocados
                outline = np.interp(np.arange(W), x_of(0) + np.arange(len(base_top[0])) / len(base_top[0]) * px_len, base_top[0], left=base_top[0][0])
                above = (yy < H - outline - 3) & (xx < x_of(.16)) & (np.maximum(p_a, t_a) > .3)
                lum_w = np.minimum(p_rgb.mean(2) * (1 - t_a) + t_rgb.mean(2) * t_a, 255)
                t_rgb[above] = (18 + lum_w[above] * .14)[:, None]
                t_a[above] = np.maximum(p_a, t_a)[above]
                p_a[above] = 0

            sil = np.maximum(p_a, t_a) > .35
            sil &= ~wheel
            mid = slice(int(x_of(vis["rear_axle_x"]) + r * 1.3), int(x_of(vis["front_axle_x"]) - r * 1.3))
            if not kit:
                bottoms = [H - 1 - sil[::-1, x].argmax() for x in range(mid.start, mid.stop) if sil[:, x].any()]
                base_sill[0] = (H - np.median(bottoms)) / px_len
            # tudo o que fica abaixo da soleira e chao, sombra ou resto de roda da imagem original
            cut = H - (base_sill[0] - (.012 if kit else .004)) * px_len
            floor = yy > cut
            if kit:
                floor &= xx > x_of(-.005) if pid.endswith("kit4") else True
            p_a[floor | wheel] = 0
            t_a[floor | wheel] = 0
            sil = np.maximum(p_a, t_a) > .35

            # antenas: riscos verticais finos acima da carrocaria
            if not kit:
                thick = nd.binary_opening(sil, np.ones((1, 9)))
                thin = sil & ~nd.binary_dilation(thick, iterations=2)
                p_a[thin] = 0
                t_a[thin] = 0
                sil &= ~thin
            lab, n = nd.label(sil, np.ones((3, 3)))
            if n > 1:
                sizes = nd.sum(sil, lab, range(1, n + 1))
                main_i = int(np.argmax(sizes)) + 1
                keep = lab == main_i
                if kit:
                    for i, s in enumerate(sizes, 1):
                        if s > 400:
                            keep |= lab == i
                sil = keep
            near = nd.binary_dilation(sil, iterations=2)
            p_a[~near] = 0
            t_a[~near] = 0

            solid = smooth_edge(sil.astype(np.float32))
            solid[wheel | floor] = 0
            p_core = cv2.GaussianBlur(p_a.astype(np.float32), (0, 0), .8)
            both = np.maximum(p_a, t_a) > .5
            p_out = np.where(both & (p_a > .5), 1, p_core) * solid
            t_out = cv2.GaussianBlur(t_a.astype(np.float32), (0, 0), .6) * solid

            if kit:
                g = np.zeros((H, W), np.float32)
                gw, gh = int(round(W / KIT_W)), int(round(H / KIT_H))
                gr = cv2.resize(glass, (gw, gh), interpolation=cv2.INTER_LINEAR)
                x0 = int(round(x_of(0)))
                g[H - gh:, x0:x0 + gw] = gr[:, :W - x0]
                ref = np.zeros((H, W), np.float32)
                ref[H - gh:, x0:x0 + gw] = cv2.resize(base_comp[0], (gw, gh), interpolation=cv2.INTER_LINEAR)[:, :W - x0]
                g = align_glass(g, ref, comp_lum(p_rgb, p_a, t_rgb, t_a))
            else:
                g = cv2.resize(glass, (W, H), interpolation=cv2.INTER_LINEAR)
            g *= solid

            # asa de origem: partes da traseira com um vazio por baixo, mais os seus apoios
            wing = np.zeros((H, W), bool)
            if not kit:
                x1 = int(W * .24)
                deck = np.full(x1, np.nan)
                for x in range(x1):
                    c = sil[:, x]
                    start = int(H - vis["wheel_radius_m"] / vis["length_m"] * W * 1.9)
                    if not c[start]:
                        ys = np.where(c)[0]
                        if len(ys) == 0:
                            continue
                        start = ys[np.argmin(abs(ys - start))]
                    up = np.where(~c[:start][::-1])[0]
                    deck[x] = start - (up[0] if len(up) else start)
                ok = ~np.isnan(deck)
                if ok.sum() > 20:
                    d = np.interp(np.arange(x1), np.where(ok)[0], deck[ok])
                    env = nd.maximum_filter1d(d, int(W * .055))
                    env = nd.minimum_filter1d(env, int(W * .055))
                    env = nd.uniform_filter1d(env, 9)
                    raw = np.array([sil[:, x].argmax() if sil[:, x].any() else H for x in range(x1)])
                    has_gap = np.array([ok[x] and (d[x] - raw[x]) > H * .035 for x in range(x1)])
                    if has_gap.sum() > W * .02:
                        xs = np.where(has_gap)[0]
                        a0, a1 = max(0, xs[0] - int(W * .03)), min(x1, xs[-1] + int(W * .03))
                        for x in range(a0, a1):
                            wing[:max(0, int(env[x]) - 1), x] = True
                        wing &= sil

            paint_rgb = bleed(p_rgb, p_a > .6) if (p_a > .6).any() else p_rgb
            trim_rgb = bleed(t_rgb, t_a > .05) if (t_a > .05).any() else t_rgb
            mask = np.zeros((H, W, 3), np.uint8)
            mask[..., 2] = np.uint8(g * 255)
            mask[..., 1] = np.uint8(cv2.GaussianBlur(wing.astype(np.float32), (0, 0), .8) * 255)
            lum = paint_rgb.mean(2)
            u8 = lambda a: a.round().clip(0, 255).astype(np.uint8)
            Image.fromarray(u8(np.dstack([lum, p_out * 255])), "LA").save(DST + pid + "_paint.png")
            Image.fromarray(u8(np.dstack([trim_rgb[..., ::-1], t_out * 255])), "RGBA").save(DST + pid + "_trim.png")
            Image.fromarray(mask[..., ::-1].copy(), "RGB").save(DST + pid + "_mask.png")

            if kit:
                continue
            body = sil & ~wing
            base_top[0] = np.array([H - body[:, x].argmax() if body[:, x].any() else 0 for x in range(W)], np.float32)
            def top_at(n):
                x = min(W - 1, max(0, int(n * W)))
                c = body[:, max(0, x - 1):x + 2].any(1)
                return round(float(H - c.argmax()) / H, 4) if c.any() else 0.0
            def bot_at(n):
                x = min(W - 1, max(0, int(n * W)))
                c = body[:, max(0, x - 1):x + 2].any(1)
                return round(float(c[::-1].argmax()) / H, 4) if c.any() else 0.0
            prof = [top_at(i / 50) for i in range(51)]
            prof[0], prof[50] = top_at(.006), top_at(.994)
            smooth = nd.uniform_filter1d(np.array([top_at(i / 200) for i in range(201)]), 5)
            cand = [(smooth[i - 9] - 2 * smooth[i] + smooth[i + 9], i / 200) for i in range(118, 172)]
            hood0 = max(cand)[1]
            gx = np.where(g.max(0) > .5)[0]
            gy = np.where(g.max(1) > .5)[0]
            rear = [i / 200 for i in range(0, 60) if smooth[i] > .75 * smooth.max()]
            anchors[cid] = {
                "top": prof,
                "hood_x0": round(float(hood0 + .012), 4),
                "deck_x1": round(float(rear[0]) if rear else .22, 4),
                "front_bottom": bot_at(.965), "rear_bottom": bot_at(.03), "sill": bot_at(.5),
                "glass": [round(float(v), 4) for v in (gx[0] / W, gx[-1] / W, 1 - gy[-1] / H, 1 - gy[0] / H)] if len(gx) else [],
                "wing": bool(wing.sum() > 60),
            }
    json.dump({"cars": anchors}, open(os.path.join(ROOT, "data/car_anchors.json"), "w"), separators=(",", ":"))
    print(len(anchors), "carros;", sum(a["wing"] for a in anchors.values()), "com asa de origem separavel;",
          sum(not a["glass"] for a in anchors.values()), "sem vidro")


if __name__ == "__main__":
    main()
