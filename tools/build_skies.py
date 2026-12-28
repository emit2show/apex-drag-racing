#!/usr/bin/env python3
"""Desenha os ceus das pistas: data/assets/scenery/ceu_<hora>.png. O resto dos cenarios e de tools/scenery3d.

Uso: pip install numpy pillow ; python3 tools/build_skies.py
"""
import os

import numpy as np
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "data", "assets", "scenery")
SKY_W, SKY_H = 1280, 350


def noise(w, h, cx, cy, seed):
    """Ruido suave que se repete em x (cx celulas na largura)."""
    r = np.random.default_rng(seed)
    g = r.random((cy + 2, cx))
    x = np.arange(w) * cx / w
    y = np.arange(h) * cy / h
    xi, yi = x.astype(int), y.astype(int)
    fx, fy = x - xi, y - yi
    fx, fy = fx * fx * (3 - 2 * fx), (fy * fy * (3 - 2 * fy))[:, None]
    a = g[np.ix_(yi, xi % cx)] * (1 - fx) + g[np.ix_(yi, (xi + 1) % cx)] * fx
    b = g[np.ix_(yi + 1, xi % cx)] * (1 - fx) + g[np.ix_(yi + 1, (xi + 1) % cx)] * fx
    return a * (1 - fy) + b * fy


def fbm(w, h, cx, cy, seed, octaves=5, gain=.5):
    out, amp, tot = np.zeros((h, w)), 1.0, 0.0
    for o in range(octaves):
        out += amp * noise(w, h, cx << o, max(1, cy << o), seed + o * 17)
        tot += amp
        amp *= gain
    return out / tot


def sky(name, top, mid, low, clouds=0.0, cloud_lit=(1, 1, 1), cloud_dark=(.6, .65, .72), stars=0, sun=None, seed=1, cover=.56, gap=0.0):
    yy = np.linspace(0, 1, SKY_H)[:, None, None]
    a, b, c = (np.array(v) for v in (top, mid, low))
    rgb = np.where(yy < .55, a + (b - a) * (yy / .55), b + (c - b) * ((yy - .55) / .45)) * np.ones((1, SKY_W, 1))
    if stars:
        r = np.random.default_rng(seed)
        for _ in range(stars):
            x, y = int(r.random() * SKY_W), int(r.random() ** 1.5 * SKY_H * .8)
            k = r.random() ** 3
            rgb[y, x] += .25 + .7 * k
            if k > .7 and x + 1 < SKY_W:
                rgb[y, x + 1] += .3
    if sun:
        sx, sy, col, size, power = sun
        x = np.arange(SKY_W)[None, :]
        d = np.sqrt((x - sx) ** 2 + (yy[..., 0] * SKY_H - sy) ** 2)
        rgb += (np.exp(-(d / (size * 7)) ** .9) * power)[..., None] * np.array(col)
        rgb += np.clip(size - d, 0, 1)[..., None] * np.array(col)
    if clouds > 0:
        # Mais espalmadas perto do horizonte
        n = fbm(SKY_W * 2, SKY_H, 7, 7, seed + 3, 7, .56)[:, :SKY_W]
        m = fbm(SKY_W * 2, SKY_H, 5, 16, seed + 40, 6, .55)[:, :SKY_W]
        t = yy[..., 0]
        n = n * (1 - t) + m * t
        # gap: o rasgo limpo junto ao horizonte, por onde entra a ultima luz
        k = np.clip((n - cover - gap * np.clip((t - .52) / .40, 0, 1)) * 5.0, 0, 1)
        k = (k * k * (3 - 2 * k)) * clouds
        up = np.roll(n, 9, 0)
        light = np.clip(.55 + (n - up) * 6.0 + (.62 - n) * 1.4, 0, 1)[..., None]
        col = np.array(cloud_dark) * (1 - light) + np.array(cloud_lit) * light
        rgb = rgb * (1 - k[..., None]) + col * k[..., None]
    r = np.random.default_rng(9)
    rgb += (r.random(rgb.shape[:2])[..., None] - .5) / 200  # sem isto notam-se as faixas do degrade
    Image.fromarray((np.clip(rgb, 0, 1) * 255).astype(np.uint8)).save(os.path.join(OUT, "ceu_%s.png" % name))


def skies():
    sky("dia", (.16, .42, .78), (.42, .66, .92), (.80, .89, .96), .85, seed=4, cover=.58, sun=(1010, 60, (1, .96, .84), 17, .55))
    sky("nublado", (.44, .50, .58), (.60, .65, .71), (.76, .79, .82), 1.0, (.86, .88, .91), (.46, .51, .58), seed=8, cover=.36)
    sky("chuva", (.20, .24, .30), (.32, .37, .43), (.48, .53, .58), 1.0, (.50, .55, .61), (.20, .24, .30), seed=15, cover=.30)
    sky("crepusculo", (.15, .12, .29), (.52, .25, .43), (1.0, .55, .27), 1.0, (.86, .46, .46), (.17, .13, .27), seed=52, cover=.33, gap=.34, sun=(420, 338, (1, .60, .28), 1, .55))
    sky("poente", (.20, .20, .46), (.80, .40, .42), (1.0, .72, .40), .85, (1, .66, .44), (.44, .26, .42), seed=21, cover=.52, sun=(930, 268, (1, .72, .36), 24, .60))
    sky("noite", (.016, .024, .070), (.050, .062, .16), (.16, .13, .25), .5, (.17, .17, .28), (.05, .06, .13), stars=620, seed=27, cover=.60, sun=(300, 70, (.92, .94, 1), 13, .16))
    sky("noite_nublado", (.035, .040, .075), (.075, .080, .125), (.17, .155, .21), 1.0, (.20, .195, .26), (.055, .060, .10), seed=33, cover=.40)


if __name__ == "__main__":
    skies()
