#!/usr/bin/env python3
"""
Quinto e sexto kits: cada folha traz quatro carros diferentes, um por quadrante, todos com o kit montado.
Encaixa cada um nos eixos do carro que ja esta no jogo e grava <id>_kit<N>_{paint,trim,mask}.png e as medidas.

Uso:
  python tools/import_wide_kit.py --style 6 --sheet folha.png --cars id_cima_esq id_cima_dir id_baixo_esq id_baixo_dir
  (um "-" no lugar de um id salta esse quadrante)
"""
import argparse
import json
import os
import numpy as np
from PIL import Image

import import_cobalt_car as cobalt


def clear_wells(rgb, alpha, wheels, radii):
    """Takes away the bits of tyre left at the top of an arch: dark, inside the wheel and away from any paint."""
    blue = (rgb[..., 2] - rgb[..., 0] > 0.25) & (alpha > 0.5)
    yy, xx = np.mgrid[0:alpha.shape[0], 0:alpha.shape[1]]
    for (cx, cy, _, _), radius in zip(wheels, radii):
        dist = np.hypot(xx - cx, yy - cy)
        near_paint = cobalt.dilate_mask(blue & (dist < radius - 1.0), 7)
        alpha = np.where((dist < radius - 1.0) & ~near_paint, 0.0, alpha)
        for area, ys, xs in cobalt.connected_components((alpha > 0.35) & (dist < radius + 2.0)):
            if not (dist[ys, xs] > radius + 1.0).any() or (area > 60 and np.ptp(ys) < 0.2 * radius and ys.max() < cy and not blue[ys, xs].any()):
                alpha[ys, xs] = 0.0
    return alpha


def clear_wing_gaps(quad, wheels):
    """The white background seen between the struts of a wing: pale pieces at the tail, well above the axle and the lamps."""
    h, w = quad.shape[:2]
    rear_x, axle = wheels[0][0], 0.5 * (wheels[0][1] + wheels[1][1])
    pale = (quad[..., :3].min(axis=-1) > 205) & (quad[..., 3] > 128)
    out, cut = quad.copy(), 0
    for area, ys, xs in cobalt.connected_components(pale):
        if area < 6:
            break
        if xs.max() < rear_x and ys.max() < axle - 0.09 * w and quad[ys, xs, :3].min(axis=-1).mean() > 232:
            hole = np.zeros((h, w), dtype=bool)
            hole[ys, xs] = True
            out[cobalt.dilate_mask(hole, 1), 3] = 0
            cut += area
    return out, cut


def fit(quad, car, base_size):
    """The car of one quadrant on the canvas of a kit, over the axles of the stock artwork."""
    vis = car["visual_profile"]
    base_w, base_h = base_size
    tyre_r = vis["wheel_radius_m"] * base_w / vis["length_m"]
    span = cobalt.KIT_SPAN
    kit_w, kit_h, left = int(round((span[0] + span[1]) * base_w)), int(round(span[2] * base_h)), span[0] * base_w
    rear, front, hub = left + vis["rear_axle_x"] * base_w, left + vis["front_axle_x"] * base_w, kit_h - tyre_r

    wheels, wheel_mask = cobalt.find_purple_wheels(quad)
    quad, gaps = clear_wing_gaps(quad, wheels)
    rgb, alpha, radii = cobalt.remove_wheels_and_bottom_ring(quad, wheels, wheel_mask)
    alpha = clear_wells(rgb, alpha, wheels, radii)
    (rx, ry, _, _), (fx, fy, _, _) = wheels
    scale = (front - rear) / (fx - rx)
    rgb, alpha = cobalt.warp_rgba_to_canvas(rgb, alpha, scale, rear - rx * scale, hub - 0.5 * (ry + fy) * scale, kit_w, kit_h)
    layers = cobalt.separate_cobalt_paint(rgb, alpha)
    found = cobalt.estimate_anchors(rgb, alpha, layers[1], layers[3], [(rear, hub, tyre_r), (front, hub, tyre_r)], 0, 0, base_w, kit_h, x_off=left)
    high = lambda y: round(y * span[2], 4)
    anchors = {"arch": found["arch"]}
    for lamp in ("head", "tail"):
        if found[lamp]:
            anchors[lamp] = [found[lamp][0], high(found[lamp][1])]
    anchors["sill"] = high(found["sill"])
    g = found["glass"]
    anchors["glass"] = [g[0], g[1], high(g[2]), high(g[3])]
    return layers, anchors, scale, gaps, bool((alpha[0] > 0.1).any() or (alpha[:, 0] > 0.1).any() or (alpha[:, -1] > 0.1).any())


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--style", type=int, choices=(5, 6), required=True)
    ap.add_argument("--sheet", required=True)
    ap.add_argument("--cars", nargs=4, required=True)
    args = ap.parse_args()
    data = os.path.join(cobalt.ROOT, "data")
    with open(os.path.join(data, "cars.json"), encoding="utf-8") as f:
        cars = {c["id"]: c for c in json.load(f)["cars"]}
    anchors_path = os.path.join(data, "car_anchors.json")
    with open(anchors_path, encoding="utf-8") as f:
        db = json.load(f)
    for car_id, (_, quad) in zip(args.cars, cobalt.extract_4_variants(sheet_path=args.sheet)):
        if car_id == "-":
            continue
        base = os.path.join(data, "assets", "cars", car_id)
        layers, anchors, scale, gaps, cut = fit(quad, cars[car_id], Image.open(base + "_paint.png").size)
        cobalt.save_car_layers(f"{base}_kit{args.style}", *layers)
        db["cars"][car_id]["kits"][str(args.style)] = anchors
        print(f"{car_id}: escala {scale:.3f}, falhas da asa {gaps} px{'  CORTADO' if cut else ''}")
    with open(anchors_path, "w", encoding="utf-8") as f:
        json.dump(db, f, separators=(",", ":"))


if __name__ == "__main__":
    main()
