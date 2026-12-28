#!/usr/bin/env python3
"""Desenha os cenarios das pistas: data/assets/scenery/<pista>.png e <pista>_luz.png, e os ceus ceu_<hora>.png.

Cada cenario tem duas faixas que se repetem na horizontal, uma por cima da outra na mesma imagem:
  0..FAR_H      longe (montanhas, cidade ao fundo), anda devagar
  FAR_H..fim    perto (casas, arvores, dunas), anda depressa
As cores sao as do meio-dia; o jogo escurece-as conforme a hora. A imagem _luz tem so o que brilha de noite, a metade do
tamanho, e e somada por cima.

Uso: pip install numpy pillow cairocffi ; python3 tools/build_scenery.py [pista ...]
"""
import math
import os
import random
import sys

import cairocffi as cairo
import numpy as np
from PIL import Image, ImageFilter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "data", "assets", "scenery")
W, FAR_H, NEAR_H = 2048, 270, 210
SKY_W, SKY_H = 1280, 350


# ------------------------------------------------------------------------------------------------ ruido e luz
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


def ridge_line(cx, seed, octaves=6, gain=.5, sharp=True):
    n = np.zeros(W)
    amp, tot = 1.0, 0.0
    for o in range(octaves):
        v = noise(W, 1, cx << o, 1, seed + o * 31)[0]
        n += amp * ((1 - np.abs(2 * v - 1)) if sharp else v)
        tot += amp
        amp *= gain
    n /= tot
    return (n - n.min()) / (n.max() - n.min())


def mix(a, b, t):
    return tuple(a[i] + (b[i] - a[i]) * t for i in range(3))


class Layer:
    def __init__(self, h, seed):
        self.h = h
        self.surf = cairo.ImageSurface(cairo.FORMAT_ARGB32, W, h)
        self.c = cairo.Context(self.surf)
        self.glow = cairo.ImageSurface(cairo.FORMAT_ARGB32, W, h)
        self.g = cairo.Context(self.glow)
        self.r = random.Random(seed)
        self.seed = seed

    # Tudo o que passa a borda da direita volta a entrar pela esquerda
    def tiled(self, fn, *ctx):
        for c in ctx or (self.c,):
            for dx in (-W, 0, W):
                c.save()
                c.translate(dx, 0)
                fn(c)
                c.restore()

    def paste(self, rgb, alpha):
        """Junta uma imagem numpy (h, W, 3) 0..1 com alpha (h, W)."""
        a = np.clip(alpha, 0, 1)
        buf = np.zeros((self.h, W, 4), np.uint8)
        for i, k in enumerate((2, 1, 0)):
            buf[..., i] = (np.clip(rgb[..., k], 0, 1) * a * 255).astype(np.uint8)
        buf[..., 3] = (a * 255).astype(np.uint8)
        data = bytearray(buf.tobytes())
        s = cairo.ImageSurface(cairo.FORMAT_ARGB32, W, self.h, data, W * 4)
        self.c.set_source_surface(s, 0, 0)
        self.c.paint()

    def lamp(self, x, y, r, col, a=1.0):
        def f(c):
            p = cairo.RadialGradient(x, y, 0, x, y, r)
            p.add_color_stop_rgba(0, *col, a)
            p.add_color_stop_rgba(.25, *col, a * .45)
            p.add_color_stop_rgba(1, *col, 0)
            c.set_source(p)
            c.arc(x, y, r, 0, 7)
            c.fill()
        self.tiled(f, self.g)

    def shade(self, x0, x1, y0, y1, a):
        """Sombra suave para assentar as coisas no chao."""
        def f(c):
            p = cairo.LinearGradient(0, y0, 0, y1)
            p.add_color_stop_rgba(0, 0, 0, 0, 0)
            p.add_color_stop_rgba(1, 0, 0, 0, a)
            c.set_source(p)
            c.rectangle(x0, y0, x1 - x0, y1 - y0)
            c.fill()
        self.tiled(f)

    # -------------------------------------------------------------------------------------- terreno
    def mountains(self, base, height, cx, seed, lit, dark, haze, haze_t, snow=None, sharp=True, gain=.5, rough=1.0, green=None):
        top = base - height * ridge_line(cx, seed, 7, gain, sharp)
        yy = np.arange(self.h)[:, None]
        alpha = np.clip(yy - top + .5, 0, 1) * (yy < self.h)
        # Encostas: o relevo iluminado de lado
        n = fbm(W, self.h, max(6, cx * 5), 6, seed + 5, 6, .58)
        warp = (n * 60 * rough).astype(int)
        xi = (np.arange(W)[None, :] + warp) % W
        n2 = fbm(W, self.h, max(8, cx * 9), 9, seed + 9, 5, .55)
        n2 = np.take_along_axis(n2, xi, 1)
        gx = np.roll(n2, -2, 1) - np.roll(n2, 2, 1)
        light = np.clip(.5 + gx * 7.0 * rough + (n - .5) * .5, 0, 1)[..., None]
        depth = np.clip((yy - top) / max(1, height), 0, 1)[..., None]
        rgb = np.array(dark) * (1 - light) + np.array(lit) * light
        if green is not None:
            k = np.clip((depth - .30) * 2.6 + (n[..., None] - .5) * 1.6, 0, 1)
            rgb = rgb * (1 - k) + (np.array(green) * (.62 + .60 * light)) * k
        if snow is not None:
            k = np.clip((snow - depth) * 6 + (n2[..., None] - .5) * 3.0, 0, 1)
            rgb = rgb * (1 - k) + (np.array((.94, .96, 1.0)) * (.74 + .30 * light)) * k
        t = haze_t * (.35 + .65 * depth)
        rgb = rgb * (1 - t) + np.array(haze) * t
        self.paste(rgb, alpha)

    def ground(self, y, col_a, col_b, seed, rough=.25, scale=24):
        yy = np.arange(self.h)[:, None]
        edge = y + 3 * ridge_line(5, seed, 4, .5, False)
        n = fbm(W, self.h, scale, 14, seed, 5, .6)[..., None]
        t = np.clip((yy - y) / max(1, self.h - y), 0, 1)[..., None]
        rgb = np.array(col_a) * (1 - t) + np.array(col_b) * t
        rgb = rgb * (1 - rough + 2 * rough * n)
        self.paste(rgb, np.clip(yy - edge + .5, 0, 1))

    def water(self, y0, y1, col_a, col_b, seed):
        yy = np.arange(self.h)[:, None]
        t = np.clip((yy - y0) / (y1 - y0), 0, 1)[..., None]
        n = fbm(W, self.h, 40, 90, seed, 3, .6)[..., None]
        rgb = np.array(col_a) * (1 - t) + np.array(col_b) * t
        rgb = rgb * (.86 + .28 * n) + np.clip(n - .66, 0, 1) * 1.5 * np.array((.9, .95, 1.0))
        self.paste(rgb, ((yy >= y0) & (yy <= y1)).astype(float) * np.ones((1, W)))

    # -------------------------------------------------------------------------------------- construcoes
    def building(self, x, base, w, h, col, win=(8, 11), lit=.35, glass=None, roof=None, haze=(0, 0, 0), haze_t=0.0, warm=.75, side=.14):
        r = self.r
        col = mix(col, haze, haze_t)
        cw, ch = win
        cells = []
        nx, ny = int((w - 6) / cw), int((h - 8) / ch)
        ox = (w - nx * cw) / 2
        for i in range(nx):
            for j in range(ny):
                cells.append((ox + i * cw, 6 + j * ch, r.random(), r.random()))
        glass = mix(glass or (.20, .26, .34), haze, haze_t)

        def f(c):
            p = cairo.LinearGradient(x, 0, x + w, 0)
            p.add_color_stop_rgb(0, *mix(col, (1, 1, 1), .10))
            p.add_color_stop_rgb(1 - side, *col)
            p.add_color_stop_rgb(1 - side + .001, *mix(col, (0, 0, 0), .26))
            p.add_color_stop_rgb(1, *mix(col, (0, 0, 0), .34))
            c.set_source(p)
            c.rectangle(x, base - h, w, h)
            c.fill()
            for wx, wy, k, _ in cells:
                c.set_source_rgb(*mix(glass, (1, 1, 1) if k > .80 else (0, 0, 0), .20 if k > .80 else k * .22))
                c.rectangle(x + wx + cw * .18, base - h + wy + ch * .16, cw * .62, ch * .60)
                c.fill()
            if roof:
                c.set_source_rgb(*mix(roof, haze, haze_t))
                c.rectangle(x - 1.5, base - h - 3, w + 3, 4)
                c.fill()
        self.tiled(f)

        def g(c):
            for wx, wy, _, k in cells:
                if k < lit:
                    a = .55 + .45 * (k / lit)
                    c.set_source_rgba(*((1.0, .78, .44) if (k * 97) % 1 < warm else (.66, .84, 1.0)), a * (1 - haze_t * .55))
                    c.rectangle(x + wx + cw * .18, base - h + wy + ch * .16, cw * .62, ch * .60)
                    c.fill()
        self.tiled(g, self.g)

    def skyline(self, base, hmin, hmax, wmin, wmax, cols, density=1.0, **k):
        x = 0
        while x < W - wmin * .5:
            w = self.r.uniform(wmin, wmax)
            if self.r.random() < density:
                hh = hmin + (hmax - hmin) * self.r.random() ** 1.7
                self.building(x, base, w, hh, self.r.choice(cols), **k)
                if hh > hmin + (hmax - hmin) * .55 and self.r.random() < .5:
                    ax = x + w * .5
                    self.tiled(lambda c, ax=ax, t=base - hh: (c.set_source_rgb(.30, .32, .38), c.set_line_width(1.6), c.move_to(ax, t), c.line_to(ax, t - 16), c.stroke()))
                    self.lamp(ax, base - hh - 16, 7, (1, .2, .2))
            x += w * self.r.uniform(.92, 1.12)

    def house(self, x, base, w, h, wall, roof, floors=2, pitched=True, tiles=None):
        r = self.r
        n = max(2, int(w / 13))
        fh = h / floors
        lit = [[r.random() < .5 for _ in range(n)] for _ in range(floors)]
        shut = mix(wall, r.choice([(.2, .4, .3), (.25, .3, .5), (.45, .2, .15)]), .6)

        def f(c):
            p = cairo.LinearGradient(x, 0, x + w, 0)
            p.add_color_stop_rgb(0, *mix(wall, (1, 1, 1), .12))
            p.add_color_stop_rgb(1, *mix(wall, (0, 0, 0), .16))
            c.set_source(p)
            c.rectangle(x, base - h, w, h)
            c.fill()
            if tiles:
                c.set_source_rgba(*tiles, .35)
                for i in range(int(w / 4)):
                    for j in range(int(h / 4)):
                        if (i + j) % 2:
                            c.rectangle(x + i * 4, base - h + j * 4, 3, 3)
                c.fill()
            for j in range(floors):
                for i in range(n):
                    wx = x + (i + .5) * w / n - 3.2
                    wy = base - h + j * fh + fh * .24
                    c.set_source_rgb(*mix(wall, (1, 1, 1), .55))
                    c.rectangle(wx - 1.4, wy - 1.4, 9.2, fh * .56 + 2.8)
                    c.fill()
                    c.set_source_rgb(*shut) if (i + j) % 3 == 0 else c.set_source_rgb(.18, .22, .28)
                    c.rectangle(wx, wy, 6.4, fh * .56)
                    c.fill()
            if pitched:
                c.set_source_rgb(*roof)
                c.move_to(x - 3, base - h)
                c.line_to(x + w * .5, base - h - min(18, w * .32))
                c.line_to(x + w + 3, base - h)
                c.close_path()
                c.fill()
                c.set_source_rgba(0, 0, 0, .22)
                c.move_to(x + w * .5, base - h - min(18, w * .32))
                c.line_to(x + w + 3, base - h)
                c.line_to(x + w * .62, base - h)
                c.close_path()
                c.fill()
            else:
                c.set_source_rgb(*roof)
                c.rectangle(x - 1, base - h - 3, w + 2, 4)
                c.fill()
        self.tiled(f)

        def g(c):
            for j in range(floors):
                for i in range(n):
                    if lit[j][i]:
                        c.set_source_rgba(1, .76, .42, .85)
                        c.rectangle(x + (i + .5) * w / n - 3.2, base - h + j * fh + fh * .24, 6.4, fh * .56)
                        c.fill()
        self.tiled(g, self.g)

    # -------------------------------------------------------------------------------------- arvores
    def pine(self, x, base, h, col):
        r = random.Random(int(x * 7 + h))

        def f(c):
            c.set_source_rgb(.22, .16, .12)
            c.rectangle(x - h * .02, base - h * .14, h * .04, h * .14)
            c.fill()
            for i in range(7):
                t = i / 6
                y = base - h * .10 - h * .74 * t
                w = h * .20 * (1 - t) + h * .025
                k = (.72 + .10 * r.random()) + .28 * t
                for side, kk in ((-1, 1.12), (1, .74)):
                    c.set_source_rgb(*[min(1, v * k * kk) for v in col])
                    c.move_to(x, y - h * .19)
                    c.line_to(x + side * w, y + h * .02 * r.random())
                    c.line_to(x + side * w * .5, y - h * .018)
                    c.line_to(x, y + h * .01)
                    c.close_path()
                    c.fill()
        self.tiled(f)

    def tree(self, x, base, h, col, blossom=None):
        r = random.Random(int(x * 13 + h * 3))
        blobs = []
        for _ in range(46):
            a, d = r.uniform(0, 2 * math.pi), math.sqrt(r.random())
            blobs.append((x + math.cos(a) * d * h * .36, base - h * .64 + math.sin(a) * d * h * .28, h * r.uniform(.07, .14)))
        blobs.sort(key=lambda b: -b[1])

        def f(c):
            c.set_source_rgb(.27, .20, .16)
            c.set_line_width(max(1.5, h * .05))
            c.move_to(x, base)
            c.line_to(x, base - h * .5)
            c.stroke()
            for bx, by, br in blobs:
                k = np.clip(.62 + (base - h * .36 - by) / (h * .62) * .55 + (x - bx) / h * .4, .45, 1.25)
                c.set_source_rgb(*[min(1, v * k) for v in (blossom or col)])
                c.arc(bx, by, br, 0, 7)
                c.fill()
        self.tiled(f)

    def palm(self, x, base, h, lean=0.0, col=(.24, .44, .20)):
        r = random.Random(int(x * 5 + h))
        tx, ty = x + lean * h, base - h
        fr = [(math.radians(a + r.uniform(-9, 9)), h * r.uniform(.30, .40)) for a in (-12, 12, 42, 74, 106, 138, 168, 192)]

        def f(c):
            for k, col_t in ((0, (.36, .28, .21)), (1.2, (.52, .42, .32))):
                c.set_source_rgb(*col_t)
                c.set_line_width(max(2.0, h * .036) - k)
                c.move_to(x - k * .4, base)
                c.curve_to(x, base - h * .4, tx - lean * h * .3, ty + h * .3, tx - k * .4, ty)
                c.stroke()
            for a, length in fr:
                ex, ey = tx + math.cos(a) * length, ty - math.sin(a) * length * .55 + length * .42
                mx, my = tx + math.cos(a) * length * .55, ty - math.sin(a) * length * .75 - length * .10
                for i in range(22):
                    t = (i + 2) / 24
                    px = (1 - t) ** 2 * tx + 2 * t * (1 - t) * mx + t * t * ex
                    py = (1 - t) ** 2 * ty + 2 * t * (1 - t) * my + t * t * ey
                    leaf = length * .26 * (1 - abs(t - .4))
                    kk = .75 + .45 * (1 - t) * (1.2 if math.cos(a) < 0 else .8)
                    c.set_source_rgb(*[min(1, v * kk) for v in col])
                    c.set_line_width(1.5)
                    c.move_to(px, py)
                    c.line_to(px + math.cos(a) * leaf * .5, py + leaf)
                    c.stroke()
        self.tiled(f)

    def lamp_post(self, x, base, h, col=(1, .84, .56)):
        self.tiled(lambda c: (c.set_source_rgb(.26, .28, .33), c.set_line_width(2.2), c.move_to(x, base), c.line_to(x, base - h), c.line_to(x + 9, base - h - 2), c.stroke()))
        self.lamp(x + 9, base - h, 26, col)
        self.lamp(x + 9, base - h, 5, (1, 1, .92))

    def crowd(self, x0, x1, base, rows=3):
        r = self.r
        people = [(r.uniform(x0, x1), base - 9 * j + r.uniform(-1, 1), r.choice([(.75, .24, .24), (.27, .43, .75), (.86, .86, .88), (.24, .25, .29), (.86, .67, .24), (.35, .60, .42)]))
                  for j in range(rows) for _ in range(int((x1 - x0) / 9))]

        def f(c):
            for x, y, col in people:
                c.set_source_rgb(*col)
                c.rectangle(x, y - 9, 4.6, 9)
                c.fill()
                c.set_source_rgb(.76, .60, .49)
                c.arc(x + 2.3, y - 11, 2.1, 0, 7)
                c.fill()
        self.tiled(f)

    def stand(self, x, base, w):
        def f(c):
            p = cairo.LinearGradient(0, base - 84, 0, base)
            p.add_color_stop_rgb(0, .44, .46, .52)
            p.add_color_stop_rgb(1, .20, .21, .26)
            c.set_source(p)
            c.move_to(x, base)
            c.line_to(x + 10, base - 64)
            c.line_to(x + w - 10, base - 64)
            c.line_to(x + w, base)
            c.close_path()
            c.fill()
            c.set_source_rgb(.80, .82, .87)
            c.rectangle(x - 4, base - 92, w + 8, 6)
            c.fill()
            c.set_source_rgb(.36, .38, .44)
            for i in range(int(w / 80) + 1):
                c.rectangle(x + 8 + i * (w - 18) / int(w / 80), base - 88, 3, 88)
            c.fill()
        self.tiled(f)
        self.crowd(x + 14, x + w - 14, base - 6, 6)
        for i in range(int(w / 60)):
            self.lamp(x + 30 + i * 60, base - 84, 34, (.95, .97, 1), .8)

    def image(self):
        out = []
        for s in (self.surf, self.glow):
            a = np.frombuffer(bytes(s.get_data()), np.uint8).reshape(self.h, W, 4).astype(np.float32)
            al = a[..., 3:4]
            rgb = np.where(al > 0, a[..., 2::-1] * 255 / np.maximum(al, 1), 0)
            out.append((np.concatenate([np.clip(rgb, 0, 255), al], 2)).astype(np.uint8))
        light = out[1][..., :3].astype(np.float32) * (out[1][..., 3:4] / 255.0)
        return out[0], light


# ------------------------------------------------------------------------------------------------ pistas
HAZE = (.70, .78, .88)


def porto(far, near):
    far.mountains(FAR_H, 60, 3, 11, (.50, .56, .46), (.34, .42, .36), HAZE, .55, sharp=False)
    # Casario em socalcos
    pal = [(.92, .88, .78), (.90, .72, .40), (.80, .46, .34), (.70, .80, .84), (.94, .94, .92), (.78, .64, .52), (.62, .70, .60)]
    for row, (y, n) in enumerate(((196, 46), (222, 42), (250, 38))):
        hill = ridge_line(3, 90, 4, .5, False)
        for i in range(n):
            x = i * W / n + far.r.uniform(-6, 6)
            up = 58 * hill[int(x) % W] * (1 - row * .28)
            far.house(x, y - up + 14, W / n * far.r.uniform(.86, 1.05), far.r.uniform(30, 48), mix(far.r.choice(pal), HAZE, .22 - row * .07), mix((.76, .36, .24), HAZE, .2 - row * .06), 3)
    # Torre alta
    def tower(c):
        c.set_source_rgb(.72, .70, .66)
        for w, y0, y1 in ((24, 70, 220), (18, 40, 72), (10, 18, 42)):
            c.rectangle(520 - w / 2, y0, w, y1 - y0)
        c.fill()
        c.set_source_rgb(.44, .44, .44)
        for y in (72, 42, 110, 150):
            c.rectangle(506, y, 28, 3)
        c.fill()
    far.tiled(tower)
    far.lamp(520, 34, 32, (1, .8, .5), .8)
    # Rio e ponte de ferro em arco
    far.water(250, FAR_H, (.42, .54, .62), (.30, .42, .52), 5)
    near.water(150, NEAR_H, (.36, .48, .56), (.24, .34, .42), 6)

    def bridge(c):
        x0, x1, deck, foot = 760, 1500, 34, 168
        mid = (x0 + x1) / 2
        c.set_source_rgb(.33, .37, .43)
        c.set_line_width(5)
        c.move_to(x0 - 130, deck)
        c.line_to(x1 + 130, deck)
        c.stroke()
        for k, lw in ((0, 5), (18, 3)):
            c.set_line_width(lw)
            c.move_to(x0, foot)
            c.curve_to(x0 + 150, deck + 4 + k, x1 - 150, deck + 4 + k, x1, foot)
            c.stroke()
        c.set_line_width(1.8)
        for i in range(1, 30):
            t = i / 30
            b = lambda k: ((1 - t) ** 3 * foot + 3 * t * (1 - t) ** 2 * (deck + 4 + k) + 3 * t * t * (1 - t) * (deck + 4 + k) + t ** 3 * foot)
            x = (1 - t) ** 3 * x0 + 3 * t * (1 - t) ** 2 * (x0 + 150) + 3 * t * t * (1 - t) * (x1 - 150) + t ** 3 * x1
            c.move_to(x, b(0))
            c.line_to(x + 11, b(18))
            c.move_to(x + 11, b(0))
            c.line_to(x, b(18))
            if i % 3 == 0:
                c.move_to(x, b(0))
                c.line_to(x, deck)
        c.stroke()
        c.set_line_width(4)
        c.move_to(x0 - 20, foot - 26)
        c.line_to(x1 + 20, foot - 26)
        c.stroke()
        c.set_line_width(1.2)
        for i in range(24):
            x = x0 + 60 + i * (x1 - x0 - 120) / 23
            c.move_to(x, foot - 26)
            c.line_to(x, deck + 60 + abs(x - mid) * .13)
        c.stroke()
    near.tiled(bridge)
    for i in range(18):
        near.lamp(640 + i * 58, 30, 16, (1, .84, .55))
    for i, x in enumerate(range(20, 700, 58)):
        near.house(x, 178, 54, near.r.uniform(84, 122), near.r.choice(pal), (.74, .34, .22), 4, tiles=(.30, .44, .66) if i % 3 == 0 else None)
    for x in range(1580, 2040, 60):
        near.house(x, 178, 56, near.r.uniform(80, 118), near.r.choice(pal), (.74, .34, .22), 4, tiles=(.30, .44, .66) if x % 3 == 0 else None)

    def boats(c):
        for x in (830, 1090, 1370):
            c.set_source_rgb(.22, .15, .11)
            c.move_to(x - 52, 180)
            c.curve_to(x - 30, 202, x + 30, 202, x + 62, 170)
            c.line_to(x + 48, 186)
            c.line_to(x - 40, 186)
            c.close_path()
            c.fill()
            c.set_line_width(2.5)
            c.move_to(x, 186)
            c.line_to(x, 112)
            c.stroke()
            c.set_source_rgb(.90, .86, .76)
            c.move_to(x + 2, 114)
            c.curve_to(x + 40, 124, x + 38, 150, x + 34, 164)
            c.line_to(x + 2, 160)
            c.close_path()
            c.fill()
    near.tiled(boats)


def toquio(far, near):
    cols = [(.52, .56, .62), (.62, .64, .68), (.44, .50, .58), (.70, .68, .66)]
    far.skyline(FAR_H, 70, 170, 30, 58, cols, win=(6, 8), lit=.42, haze=HAZE, haze_t=.45)
    far.skyline(FAR_H, 40, 130, 34, 70, cols, win=(7, 9), lit=.46, haze=HAZE, haze_t=.20, warm=.55)

    def tower(c):
        for x, h in ((1180, 246),):
            for i in range(26):
                t = i / 26
                y0, y1 = FAR_H - h * t, FAR_H - h * (t + 1 / 26)
                w0, w1 = 46 * (1 - t) ** 1.9 + 2, 46 * max(0, 1 - t - 1 / 26) ** 1.9 + 2
                c.set_source_rgb(*((.92, .32, .16) if (i // 4) % 2 == 0 else (.95, .94, .92)))
                c.set_line_width(2.2)
                for a, b in ((x - w0, x - w1), (x + w0, x + w1), (x - w0, x + w1), (x + w0, x - w1)):
                    c.move_to(a, y0)
                    c.line_to(b, y1)
                c.stroke()
            c.set_source_rgb(.95, .94, .92)
            c.rectangle(x - 19, FAR_H - h * .47, 38, 11)
            c.rectangle(x - 10, FAR_H - h * .74, 20, 7)
            c.fill()
    far.tiled(tower)
    for i in range(16):
        far.lamp(1180, FAR_H - 14 * i - 8, 26 - i, (1, .46, .18), .55)
    near.skyline(NEAR_H - 28, 46, 150, 54, 104, [(.40, .42, .48), (.52, .50, .52), (.34, .38, .46), (.60, .58, .56)], win=(9, 11), lit=.42, warm=.5)
    neon = [(1, .16, .46), (.10, .85, 1), (1, .78, .10), (.30, 1, .50), (.72, .30, 1), (1, .30, .12)]
    for _ in range(44):
        x, y = near.r.uniform(0, W), near.r.uniform(50, 142)
        w, h = near.r.choice([(13, 44), (15, 56), (44, 15), (58, 18)])
        col = near.r.choice(neon)

        def f(c, x=x, y=y, w=w, h=h, col=col):
            c.set_source_rgb(*mix(col, (.1, .1, .12), .45))
            c.rectangle(x, y, w, h)
            c.fill()
            c.set_source_rgb(*mix(col, (1, 1, 1), .7))
            for k in range(3 if h > w else 4):
                c.rectangle(*((x + 3, y + 5 + k * h / 3.3, w - 6, h / 5.5) if h > w else (x + 5 + k * w / 4.2, y + 4, w / 6.5, h - 8)))
            c.fill()
        near.tiled(f, near.c, near.g)
        near.lamp(x + w / 2, y + h / 2, 52, col, .55)
    near.ground(NEAR_H - 30, (.34, .35, .39), (.22, .23, .27), 3)
    for i in range(16):
        near.lamp_post(40 + i * 128, NEAR_H - 14, 62, (.85, .92, 1))


def fuji(far, near):
    yy = np.arange(FAR_H)[:, None].astype(float)
    x = np.arange(W).astype(float)
    d = np.abs(x - 1000)
    prof = 262 * np.exp(-(d / 300) ** 1.02)
    prof = np.minimum(prof, 222 + 4 * np.sin(x * .09))
    n = fbm(W, FAR_H, 50, 7, 7, 6, .6)
    top = FAR_H - prof
    light = np.clip(.52 + (n - .5) * 1.5 + np.where(x < 1000, .16, -.16), 0, 1)[..., None]
    rgb = np.array((.30, .36, .50)) * (1 - light) + np.array((.52, .58, .70)) * light
    streak = fbm(W, FAR_H, 110, 2, 21, 4, .6)
    cap = np.clip((58 + (streak - .5) * 90 - (yy - top)) / 12, 0, 1)[..., None]
    rgb = rgb * (1 - cap) + (np.array((.93, .95, 1)) * (.76 + .28 * light)) * cap
    hz = np.clip((yy - 110) / 170, 0, 1)[..., None] * .75
    rgb = rgb * (1 - hz) + np.array(HAZE) * hz
    far.paste(rgb, np.clip(yy - top, 0, 1) * (prof > 2))
    far.mountains(FAR_H, 74, 5, 32, (.42, .56, .46), (.24, .38, .36), HAZE, .42, sharp=False)
    for i in range(170):
        far.tree(far.r.uniform(0, W), FAR_H + 4, far.r.uniform(22, 38), mix((.32, .48, .30), HAZE, .22), mix((.96, .74, .82), HAZE, .12) if far.r.random() < .4 else None)
    near.ground(150, (.44, .56, .32), (.32, .42, .24), 4)

    def pagoda(c, x=700, b=164):
        for i in range(5):
            w, y = 58 - i * 7, b - i * 25
            c.set_source_rgb(.72, .20, .16)
            c.rectangle(x - w * .5, y - 20, w, 20)
            c.fill()
            c.set_source_rgb(.94, .90, .82)
            c.rectangle(x - w * .42, y - 16, w * .84, 11)
            c.fill()
            c.set_source_rgb(.20, .23, .28)
            c.move_to(x - w * .92, y - 17)
            c.curve_to(x - w * .55, y - 21, x - w * .4, y - 26, x - w * .34, y - 30)
            c.line_to(x + w * .34, y - 30)
            c.curve_to(x + w * .4, y - 26, x + w * .55, y - 21, x + w * .92, y - 17)
            c.close_path()
            c.fill()
        c.set_source_rgb(.70, .56, .22)
        c.rectangle(x - 1.5, b - 158, 3, 34)
        c.fill()
    near.tiled(pagoda)
    for i in range(5):
        near.lamp(700, 152 - i * 25, 40 - i * 4, (1, .62, .30), .8)
    for i in range(3):
        gx = 1330 + i * 78

        def gate(c, x=gx):
            c.set_source_rgb(.86, .24, .14)
            c.rectangle(x - 22, 112, 5, 58)
            c.rectangle(x + 17, 112, 5, 58)
            c.rectangle(x - 26, 122, 52, 4)
            c.fill()
            c.move_to(x - 34, 106)
            c.curve_to(x - 14, 112, x + 14, 112, x + 34, 106)
            c.line_to(x + 32, 113)
            c.curve_to(x + 14, 117, x - 14, 117, x - 32, 113)
            c.close_path()
            c.fill()
        near.tiled(gate)
    for i in range(48):
        x = near.r.uniform(0, W)
        if abs(x - 700) < 90 or 1290 < x < 1540:
            continue
        near.tree(x, near.r.uniform(160, 186), near.r.uniform(74, 122), (.34, .50, .28), (.98, .74, .84) if near.r.random() < .72 else None)
    for i in range(12):
        near.lamp_post(80 + i * 170, 192, 44, (1, .72, .45))


def nevada(far, near):
    far.mountains(FAR_H, 104, 4, 41, (.80, .56, .44), (.50, .34, .32), (.86, .74, .68), .42)
    # Mesas de rocha
    lv = ridge_line(6, 77, 5, .5, False)
    step = np.clip((lv - .52) * 22, 0, 1) * 120 + np.clip((lv - .70) * 26, 0, 1) * 56
    step = step + 8 * noise(W, 1, 90, 1, 5)[0]
    yy = np.arange(FAR_H)[:, None]
    n = fbm(W, FAR_H, 70, 4, 8, 5, .6)
    band = .5 + .5 * np.sin((yy + n * 9) * .52)
    rgb = (np.array((.80, .42, .27)) * (.68 + .5 * n[..., None])) * (.86 + .20 * band[..., None])
    rgb = rgb * .86 + np.array((.86, .74, .68)) * .14
    far.paste(rgb, np.clip(yy - (FAR_H - 20 - step), 0, 1))
    near.mountains(NEAR_H - 40, 30, 4, 55, (.82, .62, .42), (.60, .42, .28), (.8, .6, .45), .1, sharp=False)
    near.ground(NEAR_H - 58, (.80, .62, .42), (.62, .46, .31), 9, .22, 60)

    def cactus(c, x, b, h):
        for k, lw in (((.20, .36, .22), h * .17), ((.32, .50, .30), h * .09)):
            c.set_source_rgb(*k)
            c.set_line_cap(cairo.LINE_CAP_ROUND)
            c.set_line_width(lw)
            c.move_to(x, b)
            c.line_to(x, b - h)
            c.move_to(x, b - h * .38)
            c.curve_to(x - h * .34, b - h * .36, x - h * .30, b - h * .52, x - h * .30, b - h * .74)
            c.move_to(x, b - h * .50)
            c.curve_to(x + h * .32, b - h * .48, x + h * .28, b - h * .62, x + h * .28, b - h * .84)
            c.stroke()
    for _ in range(26):
        x, b, h = near.r.uniform(0, W), near.r.uniform(170, 200), near.r.uniform(34, 78)
        near.tiled(lambda c, x=x, b=b, h=h: cactus(c, x, b, h))
    for _ in range(120):
        x, b, s = near.r.uniform(0, W), near.r.uniform(158, 206), near.r.uniform(4, 11)
        near.tiled(lambda c, x=x, b=b, s=s: (c.set_source_rgb(*near.r.choice([(.52, .50, .30), (.44, .44, .28), (.60, .44, .30)])), c.arc(x, b, s, math.pi, 0), c.fill()))
    # Estacao de servico com letreiro
    def station(c):
        c.set_source_rgb(.92, .90, .84)
        c.rectangle(1180, 126, 150, 50)
        c.fill()
        c.set_source_rgb(.80, .18, .16)
        c.rectangle(1100, 104, 250, 14)
        c.fill()
        c.set_source_rgb(.60, .60, .62)
        c.rectangle(1112, 118, 5, 60)
        c.rectangle(1162, 118, 5, 60)
        c.fill()
        c.set_source_rgb(.24, .34, .42)
        c.rectangle(1196, 138, 74, 26)
        c.fill()
        c.set_source_rgb(.36, .36, .40)
        c.rectangle(1410, 30, 6, 148)
        c.fill()
        c.set_source_rgb(.80, .18, .16)
        c.rectangle(1376, 26, 74, 40)
        c.fill()
        c.set_source_rgb(1, .92, .6)
        c.rectangle(1384, 33, 58, 26)
        c.fill()
    near.tiled(station)
    near.lamp(1413, 46, 44, (1, .62, .28))
    for x in (1130, 1200, 1270, 1330):
        near.lamp(x, 120, 46, (1, .95, .82))
    for i in range(8):
        near.lamp_post(100 + i * 256, 196, 58)


def miami(far, near):
    far.water(204, FAR_H, (.24, .62, .74), (.30, .74, .78), 5)
    far.skyline(210, 40, 150, 26, 52, [(.86, .88, .92), (.78, .84, .90), (.92, .86, .84), (.70, .80, .88)], .62, win=(6, 8), lit=.40, haze=HAZE, haze_t=.36, glass=(.34, .52, .66))
    near.ground(136, (.94, .86, .70), (.86, .76, .58), 6, .10, 40)
    pastel = [(.98, .74, .78), (.72, .90, .88), (.99, .90, .68), (.80, .80, .95), (.97, .96, .94), (.99, .80, .62)]
    x = 60
    while x < W - 140:
        w, h = near.r.uniform(116, 168), near.r.uniform(78, 124)
        col = near.r.choice(pastel)
        acc = near.r.choice([(1, .20, .56), (.10, .84, .96), (1, .54, .16)])

        def deco(c, x=x, w=w, h=h, col=col, acc=acc):
            b = 178
            c.set_source_rgb(*col)
            c.rectangle(x, b - h, w, h)
            c.fill()
            c.set_source_rgb(*mix(col, (1, 1, 1), .5))
            c.rectangle(x + w * .40, b - h - 22, w * .20, h + 22)
            c.fill()
            c.set_source_rgb(*mix(acc, (1, 1, 1), .25))
            for k in (.44, .50, .56):
                c.rectangle(x + w * k - 1.5, b - h - 16, 3, h * .8)
            c.fill()
            fl = int(h / 25)
            for j in range(fl):
                y = b - h + 9 + j * 25
                for a0 in (.05, .66):
                    c.set_source_rgb(.26, .42, .52)
                    c.rectangle(x + w * a0, y, w * .29, 12)
                    c.fill()
                    c.set_source_rgb(1, 1, 1)
                    c.rectangle(x + w * a0 - 3, y - 3, w * .29 + 6, 2.6)
                    c.fill()
        near.tiled(deco)
        near.lamp(x + w * .5, 178 - h - 4, 60, acc, .9)
        for j in range(int(h / 25)):
            for a0 in (.05, .66):
                def win(c, x=x, w=w, h=h, j=j, a0=a0):
                    c.set_source_rgba(1, .82, .52, .8)
                    c.rectangle(x + w * a0, 187 - h + j * 25, w * .29, 12)
                    c.fill()
                near.tiled(win, near.g)
        x += w + near.r.uniform(30, 90)
    for i in range(30):
        near.palm(near.r.uniform(0, W), near.r.uniform(178, 200), near.r.uniform(92, 158), near.r.uniform(-.12, .12))


def dubai(far, near):
    far.skyline(FAR_H, 60, 150, 26, 46, [(.72, .78, .84), (.82, .80, .76), (.62, .72, .80)], .8, win=(5, 8), lit=.44, haze=(.90, .82, .72), haze_t=.44, glass=(.40, .54, .66))

    def spire(c):
        for x, h, w in ((900, 262, 30), (1560, 200, 26)):
            for i in range(9):
                t = i / 9
                c.set_source_rgb(*mix((.60, .68, .76), (.90, .82, .72), .28))
                ww = w * (1 - t) + 2
                c.rectangle(x - ww, FAR_H - h * (t + .13), ww * 2, h * .14)
                c.fill()
                c.set_source_rgba(.32, .40, .50, .45)
                c.rectangle(x + ww * .2, FAR_H - h * (t + .13), ww * .8, h * .14)
                c.fill()
    far.tiled(spire)
    for x, h in ((900, 262), (1560, 200)):
        for i in range(18):
            far.lamp(x, FAR_H - h * i / 18, 15, (.86, .92, 1), .6)

    def sail(c):
        c.set_source_rgb(.94, .95, .97)
        c.move_to(420, FAR_H)
        c.line_to(420, 104)
        c.curve_to(494, 140, 500, 220, 492, FAR_H)
        c.close_path()
        c.fill()
        c.set_source_rgb(.44, .60, .72)
        c.set_line_width(2)
        for i in range(12):
            c.move_to(424, 140 + i * 11)
            c.line_to(462 + i * 2.4, 144 + i * 11)
        c.stroke()
    far.tiled(sail)
    far.lamp(452, 200, 90, (.50, .74, 1), .6)
    # Dunas com crista iluminada
    for k, (b, hh, cx, a, d) in enumerate(((120, 62, 3, (.90, .70, .46), (.68, .46, .28)), (NEAR_H, 104, 2, (.95, .75, .49), (.72, .48, .28)))):
        crest = b + 10 - hh * ridge_line(cx, 60 + k * 7, 3, .32, False)
        yy = np.arange(NEAR_H)[:, None]
        slope = np.gradient(np.convolve(np.tile(crest, 3), np.ones(41) / 41, "same"))[W:2 * W]
        l = np.clip(.55 + slope * 1.5 - (yy - crest) / 260, 0, 1)[..., None]
        rip = .5 + .5 * np.sin((yy - crest) * .9 + fbm(W, NEAR_H, 24, 5, 3, 4) * 26)
        rgb = np.array(d) * (1 - l) + np.array(a) * l
        near.paste(rgb * (.95 + .07 * rip[..., None]), np.clip(yy - crest, 0, 1))
    for i in range(14):
        near.palm(near.r.uniform(0, W), near.r.uniform(188, 204), near.r.uniform(76, 120), near.r.uniform(-.08, .08), (.34, .44, .22))
    for i in range(10):
        near.lamp_post(90 + i * 204, 200, 66, (1, .88, .66))


def alpes(far, near):
    far.mountains(FAR_H, 232, 3, 71, (.66, .70, .76), (.32, .38, .48), HAZE, .34, snow=.26, rough=1.3)
    far.mountains(FAR_H, 122, 4, 83, (.52, .62, .52), (.24, .36, .32), HAZE, .26, green=(.30, .48, .28))
    for i in range(240):
        x = far.r.uniform(0, W)
        far.pine(x, FAR_H + 6 - far.r.uniform(0, 30), far.r.uniform(18, 34), mix((.18, .36, .24), HAZE, .22))
    near.mountains(NEAR_H, 104, 2, 91, (.52, .70, .30), (.34, .52, .22), HAZE, .06, sharp=False, gain=.35, rough=.6)
    near.ground(NEAR_H - 48, (.46, .64, .28), (.34, .50, .22), 12)
    for x in (260, 420, 1010, 1180, 1660, 1850):
        b = near.r.uniform(160, 178)

        def chalet(c, x=x, b=b):
            c.set_source_rgb(.94, .92, .86)
            c.rectangle(x, b - 26, 76, 26)
            c.fill()
            c.set_source_rgb(.50, .32, .20)
            c.rectangle(x, b - 50, 76, 26)
            c.move_to(x, b - 50)
            c.line_to(x + 38, b - 76)
            c.line_to(x + 76, b - 50)
            c.close_path()
            c.fill()
            c.set_source_rgb(.30, .20, .15)
            c.set_line_width(6)
            c.move_to(x - 12, b - 44)
            c.line_to(x + 38, b - 80)
            c.line_to(x + 88, b - 44)
            c.stroke()
            for i in range(3):
                for y in (b - 45, b - 19):
                    c.set_source_rgb(.18, .24, .30)
                    c.rectangle(x + 10 + i * 23, y, 11, 12)
                    c.fill()
            c.set_source_rgb(.84, .22, .22)
            for i in range(3):
                c.rectangle(x + 8 + i * 23, b - 33, 15, 3.5)
            c.fill()
        near.tiled(chalet)
        for i in range(3):
            def wl(c, x=x, b=b, i=i):
                c.set_source_rgba(1, .78, .42, .9)
                c.rectangle(x + 10 + i * 23, b - 45, 11, 12)
                c.rectangle(x + 10 + i * 23, b - 19, 11, 12)
                c.fill()
            near.tiled(wl, near.g)
        near.lamp(x + 38, b - 30, 64, (1, .7, .36), .35)
    for i in range(64):
        x = near.r.uniform(0, W)
        near.pine(x, near.r.uniform(150, 206), near.r.uniform(62, 128), (.17, .36, .22))


def londres(far, near):
    cols = [(.58, .56, .54), (.66, .60, .54), (.50, .52, .56), (.70, .66, .60)]
    far.skyline(FAR_H, 40, 112, 34, 74, cols, win=(7, 10), lit=.40, haze=(.74, .77, .80), haze_t=.44)
    far.building(1500, FAR_H, 46, 210, (.50, .58, .64), (5, 7), .4, haze=(.74, .77, .80), haze_t=.4)

    def shard(c):
        c.set_source_rgb(.62, .70, .76)
        c.move_to(1240, FAR_H)
        c.line_to(1272, 26)
        c.line_to(1280, 26)
        c.line_to(1318, FAR_H)
        c.close_path()
        c.fill()
        c.set_source_rgba(.36, .44, .52, .6)
        c.move_to(1280, 26)
        c.line_to(1318, FAR_H)
        c.line_to(1284, FAR_H)
        c.close_path()
        c.fill()
    far.tiled(shard)

    def clock(c):
        c.set_source_rgb(.74, .62, .44)
        c.rectangle(560, 88, 34, 182)
        c.fill()
        c.set_source_rgb(.60, .48, .32)
        for i in range(5):
            c.rectangle(564 + i * 6.4, 140, 2, 130)
        c.fill()
        c.set_source_rgb(.78, .66, .46)
        c.rectangle(555, 84, 44, 44)
        c.fill()
        c.set_source_rgb(.96, .95, .90)
        c.arc(577, 106, 15, 0, 7)
        c.fill()
        c.set_source_rgb(.14, .14, .16)
        c.set_line_width(2)
        c.move_to(577, 95)
        c.line_to(577, 106)
        c.line_to(585, 110)
        c.stroke()
        c.set_source_rgb(.26, .30, .32)
        c.move_to(553, 84)
        c.line_to(577, 26)
        c.line_to(601, 84)
        c.close_path()
        c.fill()
        c.set_source_rgb(.74, .62, .44)
        c.rectangle(594, 196, 270, 74)
        c.fill()
        for i in range(14):
            c.rectangle(598 + i * 19, 176, 5, 24)
        c.fill()
        c.set_source_rgb(.34, .30, .26)
        for i in range(26):
            c.rectangle(602 + i * 10, 210, 4, 50)
        c.fill()
    far.tiled(clock)
    far.lamp(577, 106, 40, (1, .92, .62))
    for i in range(14):
        far.lamp(606 + i * 19, 226, 24, (1, .74, .40), .6)
    near.water(168, NEAR_H, (.40, .46, .50), (.28, .33, .38), 3)

    def wheel(c):
        cx, cy, r = 1380, 94, 70
        c.set_source_rgb(.88, .90, .94)
        c.set_line_width(3)
        c.arc(cx, cy, r, 0, 7)
        c.stroke()
        c.set_line_width(.8)
        for i in range(32):
            a = i * math.pi / 16
            c.move_to(cx, cy)
            c.line_to(cx + math.cos(a) * r, cy + math.sin(a) * r)
        c.stroke()
        c.set_line_width(5)
        c.move_to(cx - 44, 176)
        c.line_to(cx, cy)
        c.line_to(cx + 44, 176)
        c.stroke()
        for i in range(32):
            a = i * math.pi / 16
            c.set_source_rgb(.62, .74, .84)
            c.arc(cx + math.cos(a) * (r + 5), cy + math.sin(a) * (r + 5), 4.2, 0, 7)
            c.fill()
    near.tiled(wheel)
    for i in range(32):
        a = i * math.pi / 16
        near.lamp(1380 + math.cos(a) * 73, 94 + math.sin(a) * 73, 15, (.90, .30, .60))
    brick = [(.62, .34, .26), (.56, .32, .26), (.70, .44, .32), (.84, .80, .72)]
    x = 0
    while x < W:
        w = near.r.uniform(54, 84)
        if not (1270 < x + w / 2 < 1490):
            near.house(x, 172, w, near.r.uniform(70, 104), near.r.choice(brick), (.30, .32, .36), 3)
        x += w + 2
    for i in range(15):
        near.lamp_post(60 + i * 136, 178, 50, (1, .88, .64))


def rio(far, near):
    yy = np.arange(FAR_H)[:, None]
    x = np.arange(W).astype(float)
    n = fbm(W, FAR_H, 46, 7, 31, 6, .6)
    for cx, w, h, sq in ((360, 120, 170, 2.6), (640, 200, 110, 2.0), (1240, 150, 214, 2.8), (1460, 190, 120, 2.0), (1820, 230, 150, 2.1)):
        d = np.minimum(np.abs(x - cx), W - np.abs(x - cx))
        prof = h * np.clip(1 - (d / w) ** sq, 0, 1) ** .62 + 5 * noise(W, 1, 80, 1, cx)[0] * (d < w)
        top = FAR_H - 34 - prof
        l = np.clip(.5 + (n - .5) * 1.4 + np.where(x < cx, .14, -.14), 0, 1)[..., None]
        rock = np.array((.42, .44, .46)) * (1 - l) + np.array((.66, .64, .62)) * l
        g = np.array((.20, .40, .24)) * (.7 + .7 * l)
        k = np.clip((yy - top) / h * 1.7 + (n - .5) * 2.2 - .15, 0, 1)[..., None]
        rgb = (rock * (1 - k) + g * k) * .74 + np.array(HAZE) * .26
        far.paste(rgb, np.clip(yy - top, 0, 1) * (prof > 1))
    far.water(232, FAR_H, (.20, .50, .64), (.26, .60, .70), 4)
    for i in range(90):
        far.lamp(far.r.uniform(0, W), far.r.uniform(208, 234), 7, (1, .82, .50))
    near.skyline(150, 50, 118, 44, 78, [(.93, .92, .88), (.86, .84, .80), (.80, .86, .88), (.95, .90, .80)], .9, win=(8, 10), lit=.45, warm=.85)
    # Bairro colorido a subir
    fav = [(.90, .44, .30), (.98, .78, .32), (.36, .64, .76), (.52, .74, .44), (.92, .60, .64), (.94, .92, .86)]
    for row in range(5):
        for i in range(15):
            near.house(900 + i * 27 + row * 8, 160 - row * 19, 25, 21, near.r.choice(fav), (.60, .40, .30), 1, pitched=False)
    near.ground(150, (.93, .84, .66), (.84, .74, .56), 6, .09, 40)
    for i in range(40):
        near.palm(near.r.uniform(0, W), near.r.uniform(172, 202), near.r.uniform(80, 140), near.r.uniform(-.10, .10), (.20, .46, .20))
    for i in range(13):
        near.lamp_post(70 + i * 158, 196, 58)


def santorini(far, near):
    far.water(150, FAR_H, (.24, .50, .74), (.16, .42, .68), 9)
    far.mountains(190, 86, 3, 25, (.62, .54, .48), (.40, .36, .38), (.74, .82, .92), .52, sharp=False)
    near.mountains(NEAR_H, 184, 3, 26, (.62, .48, .40), (.42, .32, .29), HAZE, .05, sharp=False, gain=.4)
    line = NEAR_H - 30 - 154 * ridge_line(3, 26, 7, .4, False)
    r = near.r
    spots = []
    for row in range(4):
        x = 0
        while x < W:
            w = r.uniform(26, 48)
            spots.append((row, x, w, line[int(x + w / 2) % W] + 10 + row * 27, r.uniform(20, 32), r.random()))
            x += w * r.uniform(.9, 1.5)
    for row, x, w, y, h, k in sorted(spots):
        b = min(y + h * .5, NEAR_H - 2)

        def cube(c, x=x, w=w, b=b, h=h, k=k):
            p = cairo.LinearGradient(x, 0, x + w, 0)
            p.add_color_stop_rgb(0, 1, 1, .99)
            p.add_color_stop_rgb(1, .80, .84, .91)
            c.set_source(p)
            c.rectangle(x, b - h, w, h)
            c.fill()
            if k < .20:
                c.arc(x + w / 2, b - h, w * .34, math.pi, 0)
                p = cairo.RadialGradient(x + w * .4, b - h - w * .2, 1, x + w / 2, b - h, w * .4)
                p.add_color_stop_rgb(0, .42, .64, .92)
                p.add_color_stop_rgb(1, .12, .30, .64)
                c.set_source(p)
                c.fill()
                c.set_source_rgb(1, 1, 1)
                c.rectangle(x + w / 2 - .8, b - h - w * .34 - 7, 1.6, 8)
                c.rectangle(x + w / 2 - 3, b - h - w * .34 - 5, 6, 1.4)
                c.fill()
            c.set_source_rgb(.16, .36, .66)
            c.rectangle(x + w * .2, b - h * .62, 5.5, h * .5)
            c.rectangle(x + w * .62, b - h * .66, 5.5, 8)
            c.fill()
        near.tiled(cube)
        near.lamp(x + w * .4, b - h * .4, 22, (1, .80, .46), .9)
    for i in range(26):
        x = r.uniform(0, W)
        y = line[int(x)] + r.uniform(50, 110)
        near.tiled(lambda c, x=x, y=y: [(c.set_source_rgb(*q), c.arc(x + dx, y + dy, 6, 0, 7), c.fill()) for dx, dy, q in ((-5, 0, (.80, .20, .50)), (4, -3, (.92, .30, .60)), (0, 4, (.30, .46, .26)))])


def detroit(far, near):
    cols = [(.46, .42, .42), (.52, .48, .46), (.40, .42, .46)]
    far.skyline(FAR_H, 40, 150, 32, 64, cols, .85, win=(7, 9), lit=.26, haze=(.66, .66, .68), haze_t=.46)

    def stacks(c):
        for x in (240, 300, 360, 980, 1050, 1640, 1700, 1760):
            p = cairo.LinearGradient(x, 0, x + 18, 0)
            p.add_color_stop_rgb(0, .70, .60, .56)
            p.add_color_stop_rgb(1, .40, .34, .33)
            c.set_source(p)
            c.move_to(x, FAR_H)
            c.line_to(x + 3, 92)
            c.line_to(x + 15, 92)
            c.line_to(x + 18, FAR_H)
            c.close_path()
            c.fill()
            c.set_source_rgb(.82, .28, .22)
            c.rectangle(x + 2.4, 96, 13, 10)
            c.rectangle(x + 2, 118, 14, 10)
            c.fill()
    far.tiled(stacks)
    for x in (240, 300, 360, 980, 1050, 1640, 1700, 1760):
        far.lamp(x + 9, 90, 16, (1, .24, .18))
        for i in range(9):
            q = far.r.uniform(8, 22) + i * 2.6
            far.tiled(lambda c, x=x, i=i, q=q: (c.set_source_rgba(.86, .86, .88, .16), c.arc(x + 14 + i * 13, 86 - i * 7, q, 0, 7), c.fill()))
    r = near.r
    x = 0
    while x < W - 60:
        w, h = r.uniform(190, 300), r.uniform(70, 104)
        col = r.choice([(.56, .32, .26), (.50, .40, .36), (.46, .48, .50), (.62, .40, .30)])
        broken = [r.random() for _ in range(200)]

        def shed(c, x=x, w=w, h=h, col=col, broken=broken):
            b = 178
            c.set_source_rgb(*col)
            c.rectangle(x, b - h, w, h)
            c.fill()
            m = int(w / 38)
            for i in range(m):
                xx = x + i * w / m
                c.set_source_rgb(*mix(col, (.2, .2, .22), .55))
                c.move_to(xx, b - h)
                c.line_to(xx, b - h - 22)
                c.line_to(xx + w / m, b - h)
                c.close_path()
                c.fill()
                c.set_source_rgb(.56, .66, .72)
                c.move_to(xx + 1, b - h - 3)
                c.line_to(xx + 1, b - h - 19)
                c.line_to(xx + 7, b - h - 15)
                c.line_to(xx + 7, b - h - 3)
                c.close_path()
                c.fill()
            k = 0
            for i in range(int(w / 15)):
                for j in range(int(h / 20)):
                    c.set_source_rgb(*((.26, .32, .36) if broken[k % 200] < .7 else (.08, .09, .10)))
                    c.rectangle(x + 5 + i * 15, b - h + 8 + j * 20, 10, 12)
                    c.fill()
                    k += 1
        near.tiled(shed)

        def on(c, x=x, w=w, h=h, broken=broken):
            k = 0
            for i in range(int(w / 15)):
                for j in range(int(h / 20)):
                    if broken[k % 200] < .22:
                        c.set_source_rgba(1, .70, .34, .85)
                        c.rectangle(x + 5 + i * 15, 186 - h + j * 20, 10, 12)
                        c.fill()
                    k += 1
        near.tiled(on, near.g)
        x += w + r.uniform(16, 70)

    def tank(c):
        for x in (610, 1470):
            c.set_source_rgb(.40, .42, .46)
            c.set_line_width(4)
            for dx in (-24, 24, -8, 8):
                c.move_to(x + dx, 180)
                c.line_to(x + dx * .8, 86)
            c.stroke()
            p = cairo.LinearGradient(x - 34, 0, x + 34, 0)
            p.add_color_stop_rgb(0, .80, .84, .88)
            p.add_color_stop_rgb(1, .44, .48, .54)
            c.set_source(p)
            c.rectangle(x - 34, 44, 68, 44)
            c.move_to(x - 36, 45)
            c.line_to(x, 22)
            c.line_to(x + 36, 45)
            c.fill()
    near.tiled(tank)
    near.ground(NEAR_H - 34, (.44, .43, .42), (.30, .30, .31), 3)
    for i in range(14):
        near.lamp_post(50 + i * 146, 194, 70, (1, .70, .36))


def texas(far, near):
    """A pista classica: bancadas cheias dos dois lados."""
    far.skyline(FAR_H, 36, 120, 30, 60, [(.50, .54, .62), (.60, .62, .66), (.44, .48, .56)], .9, win=(6, 8), lit=.40, haze=HAZE, haze_t=.40)
    for i in range(120):
        far.tree(far.r.uniform(0, W), FAR_H + 5, far.r.uniform(20, 36), mix((.30, .44, .26), HAZE, .22))
    near.ground(NEAR_H - 40, (.40, .52, .28), (.30, .40, .22), 5)
    for x in (20, 700, 1380):
        near.stand(x, 186, 600)


PLACES = {"porto": porto, "toquio": toquio, "fuji": fuji, "nevada": nevada, "miami": miami, "dubai": dubai, "alpes": alpes, "londres": londres,
          "rio": rio, "santorini": santorini, "detroit": detroit, "texas": texas}


# ------------------------------------------------------------------------------------------------ ceus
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


def photo(rgba, blur, seed):
    """Tira o ar de desenho: sujidade e luz desiguais, sombra em baixo e o desfoque de quem fotografa o carro e nao o fundo."""
    h = rgba.shape[0]
    a = rgba[..., 3:4].astype(np.float32) / 255
    rgb = rgba[..., :3].astype(np.float32) / 255
    big = fbm(W, h, 9, 4, seed + 100, 4, .5)[..., None]
    fine = fbm(W, h, 300, 60, seed + 200, 3, .7)[..., None]
    drop = fbm(W, h, 420, 5, seed + 300, 3, .6)[..., None]  # escorridos na vertical
    yy = np.linspace(0, 1, h)[:, None, None]
    rgb = rgb * (.80 + .40 * big) * (.88 + .24 * fine) * (.91 + .18 * drop) * (1.06 - .20 * yy)
    grey = rgb @ np.array((.3, .59, .11), np.float32)
    rgb = grey[..., None] + (rgb - grey[..., None]) * .80
    # O desfoque e feito com a cor ja multiplicada pelo alpha, e em volta para as pontas continuarem a encaixar
    pm = np.concatenate([np.clip(rgb, 0, 1) * a, a], 2)
    pad = 16
    pm = np.concatenate([pm[:, -pad:], pm, pm[:, :pad]], 1)
    pm = np.stack([np.asarray(Image.fromarray((pm[..., i] * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(blur))) for i in range(4)], 2)[:, pad:-pad].astype(np.float32) / 255
    out = np.concatenate([np.clip(pm[..., :3] / np.maximum(pm[..., 3:4], 1e-3), 0, 1), pm[..., 3:4]], 2)
    return (out * 255).astype(np.uint8)


def save(name):
    far, near = Layer(FAR_H, sum(map(ord, name))), Layer(NEAR_H, sum(map(ord, name)) + 1)
    PLACES[name](far, near)
    parts = [l.image() for l in (far, near)]
    parts = [(photo(p[0], b, k), p[1]) for k, (p, b) in enumerate(zip(parts, (1.5, 1.1)))]
    color = Image.fromarray(np.concatenate([p[0] for p in parts], 0), "RGBA")
    color.save(os.path.join(OUT, name + ".png"), optimize=True)
    light = np.concatenate([p[1] for p in parts], 0).clip(0, 255).astype(np.uint8)
    light = Image.fromarray(light).resize((W // 2, (FAR_H + NEAR_H) // 2), Image.Resampling.BOX).filter(ImageFilter.GaussianBlur(.4))
    light.quantize(128, dither=Image.Dither.FLOYDSTEINBERG).save(os.path.join(OUT, name + "_luz.png"))


def main():
    os.makedirs(OUT, exist_ok=True)
    want = sys.argv[1:] or list(PLACES) + ["ceus"]
    for n in want:
        skies() if n == "ceus" else save(n)
        print(n)


if __name__ == "__main__":
    main()
