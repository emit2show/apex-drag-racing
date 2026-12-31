#!/usr/bin/env python3
"""Draws the 80 spoilers seen from the side, in the hand of the kits of the cars, into data/assets/spoilers.png and data/spoilers.json.

Every one is described in metres. x grows towards the front of the car and y upwards, and (0, 0) is where it touches the
bodywork: the rear edge of the roof on a hatchback, the boot lid on the others. All cells have the same scale.
Needs: pip install skia-python pillow numpy
"""
import json
import math
import os

import numpy as np
import skia
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CELL_W, CELL_H, COLUMNS = 360, 240, 10
SPAN_M = 0.80                       # metres across a cell; render/car_renderer_hd.cpp uses the same (kSpoilerCellM)
AX, AY = 0.56, 0.86                 # where (0, 0) falls in the cell
FINE = 4                            # drawn this much larger and then reduced
K = CELL_W * FINE / SPAN_M
INK = 0.0062

# Light tone at the top, tone at the bottom, strength of the light along the upper edge. "gloss" is bodywork: the game gives
# it the colour of the car
MATERIALS = {
    "matte": ((70, 72, 77), (44, 45, 49), 70),
    "gloss": ((158, 158, 158), (104, 104, 104), 120),
    "carbon": ((62, 64, 67), (43, 44, 47), 70),
    "forged": ((74, 75, 79), (48, 49, 53), 70),
    "alu": ((222, 223, 226), (176, 178, 183), 170),
    "titanium": ((168, 158, 146), (112, 104, 97), 120),
    "smoke": ((92, 86, 88), (58, 54, 57), 90),
    "anodised": ((66, 69, 84), (40, 41, 52), 90),
    "red": ((178, 42, 40), (120, 24, 26), 90),
    "gold": ((196, 158, 82), (138, 104, 46), 110),
}


def noise_image(seed, cells):
    rng = np.random.default_rng(seed)
    a = np.full((512, 512), 0.0, np.float32)
    pts = rng.random((cells, 2)) * 512
    shade = rng.random(cells)
    yy, xx = np.mgrid[0:512, 0:512]
    best = np.full((512, 512), 1e9)
    for (px, py), s in zip(pts, shade):
        d = np.minimum(abs(xx - px), 512 - abs(xx - px)) ** 2 + (1.8 * np.minimum(abs(yy - py), 512 - abs(yy - py))) ** 2
        near = d < best
        best[near] = d[near]
        a[near] = s
    return a


class Pen:
    def __init__(self):
        self.surface = skia.Surface(CELL_W * FINE, CELL_H * FINE)
        self.c = self.surface.getCanvas()
        self.c.clear(skia.ColorTRANSPARENT)
        self.c.translate(CELL_W * FINE * AX, CELL_H * FINE * AY)
        self.c.scale(K, -K)
        self.dim = 1.0
        self.used = set()
        self.plain = False          # bodywork next to other materials is left in matte black

    def path(self, pts, closed=True, round_r=0.0):
        """Points are (x, y), or ('q', cx, cy, x, y) and ('c', ax, ay, bx, by, x, y) for curves."""
        p = skia.Path()
        for i, q in enumerate(pts):
            if q[0] == "q":
                p.quadTo(*q[1:])
            elif q[0] == "c":
                p.cubicTo(*q[1:])
            elif i == 0:
                p.moveTo(*q)
            else:
                p.lineTo(*q)
        if closed:
            p.close()
        if round_r > 0.0:
            out = skia.Path()
            paint = skia.Paint(PathEffect=skia.CornerPathEffect.Make(round_r))
            paint.getFillPath(p, out)
            return out
        return p

    def tone(self, c, shade=1.0):
        return skia.Color(*(int(min(255, v * shade * self.dim)) for v in c))

    def far(self, dx, dy, size, draw):
        """The same piece on the other side of the car: a little further, smaller and in the shade."""
        self.c.save()
        self.c.translate(dx, dy)
        self.c.scale(size, size)
        self.dim *= 0.66
        draw()
        self.dim /= 0.66
        self.c.restore()

    def fill(self, p, material, line=INK, shade=1.0):
        self.used.add(material)
        if material == "gloss" and self.plain:
            material = "matte"
        top, low, glint = MATERIALS[material]
        b = p.computeTightBounds()
        paint = skia.Paint(AntiAlias=True)
        paint.setShader(skia.GradientShader.MakeLinear([(b.left(), b.bottom()), (b.left() + 0.10 * b.width(), b.top())], [self.tone(top, shade), self.tone(low, shade)]))
        self.c.drawPath(p, paint)
        self.c.save()
        self.c.clipPath(p, True)
        if material == "carbon":
            self.weave(b)
        elif material == "forged":
            self.flakes(b)
        elif material in ("alu", "titanium"):
            self.c.drawRect(skia.Rect.MakeLTRB(b.left(), b.top(), b.right(), b.top() + 0.40 * b.height()), skia.Paint(AntiAlias=True, Color=skia.Color(20, 24, 32, 34)))
        # Light along the upper edges and shade along the lower ones, soft as in the bodywork
        for dy, col in ((-INK * 1.25, skia.Color(255, 255, 255, int(glint * shade * self.dim))), (INK * 1.3, skia.Color(0, 0, 0, 80))):
            self.c.save()
            self.c.translate(0.0, dy)
            self.c.drawPath(p, skia.Paint(AntiAlias=True, Style=skia.Paint.kStroke_Style, StrokeWidth=INK * 0.8, Color=col, MaskFilter=skia.MaskFilter.MakeBlur(skia.kNormal_BlurStyle, INK * 0.35)))
            self.c.restore()
        self.c.restore()
        self.outline(p, line)

    def outline(self, p, line=INK):
        self.c.drawPath(p, skia.Paint(AntiAlias=True, Style=skia.Paint.kStroke_Style, StrokeWidth=line, StrokeJoin=skia.Paint.kRound_Join, StrokeCap=skia.Paint.kRound_Cap, Color=skia.Color(9, 9, 11)))

    def weave(self, b):
        step = 0.0088
        light = skia.Paint(AntiAlias=True, Style=skia.Paint.kStroke_Style, StrokeWidth=step * 0.40, Color=skia.Color(196, 198, 200, int(62 * self.dim)))
        x = b.left() - b.height()
        while x < b.right() + b.height():
            self.c.drawLine(x + b.height(), b.top(), x, b.bottom(), light)
            x += step

    def flakes(self, b):
        a = FLAKES
        rgba = np.zeros((512, 512, 4), np.uint8)
        rgba[..., :3] = np.where(a[..., None] > 0.5, 255, 0)
        rgba[..., 3] = (np.abs(a - 0.5) * 90).astype(np.uint8)
        premul = rgba.copy()
        premul[..., :3] = (rgba[..., :3].astype(np.uint16) * rgba[..., 3:] // 255).astype(np.uint8)
        im = skia.Image.fromarray(premul, colorType=skia.kRGBA_8888_ColorType)
        m = skia.Matrix()
        m.setScale(0.36 / 512, 0.36 / 512)
        self.c.drawRect(b, skia.Paint(Shader=im.makeShader(skia.TileMode.kRepeat, skia.TileMode.kRepeat, skia.SamplingOptions(skia.FilterMode.kLinear), m)))

    def line(self, pts, width=INK * 0.55, color=(8, 9, 11, 220)):
        self.c.drawPath(self.path(pts, closed=False), skia.Paint(AntiAlias=True, Style=skia.Paint.kStroke_Style, StrokeWidth=width, StrokeCap=skia.Paint.kRound_Cap, StrokeJoin=skia.Paint.kRound_Join, Color=skia.Color(*color)))

    def bolt(self, x, y, r=0.0034, material="alu"):
        r = min(r, 0.0040)
        self.c.drawCircle(x, y, r + 0.0022, skia.Paint(AntiAlias=True, Color=skia.Color(14, 14, 16, 210)))
        self.c.drawCircle(x, y, r, skia.Paint(AntiAlias=True, Color=self.tone((168, 170, 174))))

    def contact(self, x0, x1):
        """Shade of a support on the bodywork."""
        self.c.drawOval(skia.Rect.MakeLTRB(x0 - 0.012, -0.013, x1 + 0.012, 0.004), skia.Paint(AntiAlias=True, Color=skia.Color(0, 0, 0, 90), MaskFilter=skia.MaskFilter.MakeBlur(skia.kNormal_BlurStyle, 0.004)))

    def image(self):
        a = self.surface.makeImageSnapshot().toarray(colorType=skia.kRGBA_8888_ColorType)
        im = Image.fromarray(a, "RGBA")
        # Reduced with the colour weighed by the cover, so that no dark or light rim is left around it
        f = np.asarray(im).astype(np.float32) / 255.0
        f[..., :3] *= f[..., 3:]
        small = f.reshape(CELL_H, FINE, CELL_W, FINE, 4).mean((1, 3))
        small[..., :3] /= np.maximum(small[..., 3:], 1e-4)
        return Image.fromarray((small.clip(0, 1) * 255).round().astype(np.uint8), "RGBA")


FLAKES = noise_image(3, 420)


# ---- Pieces ----------------------------------------------------------------------------------------------------------

def turned(pts, cx, cy, deg):
    s, c = math.sin(math.radians(deg)), math.cos(math.radians(deg))
    return [(cx + (x - cx) * c - (y - cy) * s, cy + (x - cx) * s + (y - cy) * c) for x, y in pts]


def foil(p, x, y, chord, material, tilt=8.0, thick=0.13, shade=0.92):
    """Section of a wing: (x, y) is its middle, the nose points to the front and the tail is `tilt` degrees higher."""
    n = 18
    up, low = [], []
    for i in range(n + 1):
        t = i / n                                   # 0 = nose
        half = thick * chord * 2.6 * (0.2969 * math.sqrt(t) - 0.126 * t - 0.3516 * t * t + 0.2843 * t ** 3 - 0.1015 * t ** 4)
        bend = -0.07 * chord * math.sin(math.pi * t)
        px = x + chord * (0.5 - t)
        up.append((px, y + bend + half * 0.8))
        low.append((px, y + bend - half * 1.2))
    p.fill(p.path(turned(up + low[::-1], x, y, -tilt)), material, shade=shade)


PLATES = {
    # x from the rear (0) to the front (1), y from the lower edge (0) to the upper one (1)
    "rect": [(0, 0), (0, 1), (1, 1), (1, 0)],
    "street": [(0.02, 0.1), (0, 1), (0.86, 0.92), (1, 0.62), (0.94, 0.1), (0.8, 0)],
    "gt": [(0, 0.22), (0, 1), (0.9, 1), (1, 0.8), (1, 0.34), (0.78, 0), (0.2, 0)],
    "gt3": [(0, -0.35), (0, 1), (0.82, 1), (1, 0.72), (1, 0.18), (0.46, 0), (0.26, -0.35)],
    "sweep": [(0.1, 0), (0, 1), (0.74, 1), (1, 0.4), (0.92, 0)],
    "drop": [(0, -0.8), (0, 1), (0.9, 1), (1, 0.8), (1, 0.12), (0.62, 0), (0.3, -0.8)],
    "wedge": [(0, 0), (0, 1), (0.3, 1), (1, 0.42), (1, 0)],
    "spill": [(0, 0), (0, 1), (0.12, 1), (1, 0.52), (1, 0.18), (0.9, 0)],
    "blade": [(0, 0.25), (0.05, 1), (0.9, 0.8), (1, 0.45), (0.86, 0)],
    "aero": [(0, 0), (0.06, 1), (0.7, 0.9), (1, 0.2), (0.96, 0)],
    "tall": [(0.04, 0), (0, 1), (0.94, 1), (1, 0.9), (1, 0.2), (0.9, 0)],
}


def plate(p, x, y, w, h, shape, material, bolts=3, radius=0.012, rim=None, bolt_material="alu"):
    """End plate with its lower rear corner at (x, y)."""
    pts = turned([(x + a * w, y + b * h) for a, b in PLATES[shape]], x + w / 2, y + h / 2, -3.5)
    path = p.path(pts, round_r=radius)
    p.fill(path, material)
    if rim:
        p.c.save()
        p.c.clipPath(path, True)
        top, _, _ = MATERIALS[rim]
        p.c.drawPath(path, skia.Paint(AntiAlias=True, Style=skia.Paint.kStroke_Style, StrokeWidth=0.020, Color=p.tone(top)))
        p.c.restore()
        p.outline(path)
    for i in range(bolts):
        p.bolt(x + w * (0.24 + 0.52 * i / max(1, bolts - 1)), y + h * 0.56, material=bolt_material)


def bars(p, runs, material, width=0.0135):
    """Bars that meet at their ends."""
    out = skia.Path()
    for run in runs:
        for (xa, ya), (xb, yb) in zip(run, run[1:]):
            n = math.hypot(xb - xa, yb - ya)
            nx, ny = -(yb - ya) / n * width / 2, (xb - xa) / n * width / 2
            bar = p.path([(xa + nx, ya + ny), (xb + nx, yb + ny), (xb - nx, yb - ny), (xa - nx, ya - ny)])
            out = skia.Op(out, bar, skia.PathOp.kUnion_PathOp)
    p.fill(out, material)


def foot(p, x, w, material):
    p.contact(x - w / 2, x + w / 2)
    p.fill(p.path([(x - w / 2, -0.008), (x - w / 2 + 0.003, 0.006), (x + w / 2 - 0.003, 0.006), (x + w / 2, -0.008)]), material, line=INK * 0.8)


def stand(p, kind, x0, x1, y1, material, w=0.09):
    """Support from (x0, 0) on the bodywork to (x1, y1) under the wing, or over it for a swan neck."""
    if kind == "truss":
        a, b, c = x0 - w * 0.42, x0 + w * 0.52, x1 + w * 0.10
        p.contact(a, b)
        bars(p, [[(x1 - w * 0.46, y1), (a, -0.004), (c, y1), (b, -0.004), (a, -0.004)]], material)
    elif kind == "blade":
        p.contact(x0 - w * 0.4, x0 + w * 0.5)
        p.fill(p.path([(x0 - w * 0.5, -0.008), ("q", x0 - w * 0.30 + (x1 - x0) * 0.3, y1 * 0.6, x1 - w * 0.34, y1), (x1 + w * 0.34, y1), ("q", x0 + w * 0.35 + (x1 - x0) * 0.4, y1 * 0.55, x0 + w * 0.55, -0.008)]), material)
    elif kind == "twin":
        a, b = x0 - w * 0.5, x0 + w * 0.5
        p.contact(a, b)
        bars(p, [[(a, -0.004), (x1 - w * 0.42, y1)], [(b, -0.004), (x1 + w * 0.30, y1)], [(a + (x1 - w * 0.42 - a) * 0.12, y1 * 0.12), (b + (x1 + w * 0.30 - b) * 0.62, y1 * 0.62)]], material, 0.0125)
    elif kind == "swan":
        lift = y1 + 0.044
        p.contact(x0 - w * 0.4, x0 + w * 0.6)
        outer = p.path([(x0 - w * 0.40, -0.008), ("c", x0 - 0.004, y1 * 0.45, x0 + 0.020, y1 * 0.85, x0 - 0.006, lift - 0.026), ("q", x0 - 0.03, lift - 0.016, x1 + 0.005, lift - 0.024), (x1 - 0.026, y1 + 0.004), (x1 - 0.056, y1 + 0.006), (x1 - 0.046, lift), ("q", x0 - 0.02, lift + 0.018, x0 + 0.026, lift - 0.004), ("c", x0 + 0.062, y1 * 0.9, x0 + w * 0.75, y1 * 0.4, x0 + w * 0.62, -0.008)])
        hole = p.path([(x0 - w * 0.12, y1 * 0.10), (x0 + 0.018, y1 * 0.72), (x0 + w * 0.34, y1 * 0.10)], round_r=0.008)
        p.fill(skia.Op(outer, hole, skia.PathOp.kDifference_PathOp), material)
    elif kind == "strut":
        for d in (0.0, w):
            strut(p, x0 + d, 0.004, x1 + d * 0.55, y1, material)
    elif kind == "single":
        strut(p, x0, 0.004, x1, y1, material)


def strut(p, xa, ya, xb, yb, material, r=0.0045):
    length = math.hypot(xb - xa, yb - ya)
    nx, ny = -(yb - ya) / length, (xb - xa) / length
    p.contact(xa - 0.008, xa + 0.008)
    p.fill(p.path([(xa + nx * -r, ya + ny * -r), (xb + nx * -r, yb + ny * -r), (xb + nx * r, yb + ny * r), (xa + nx * r, ya + ny * r)]), "alu" if material == "alu" else "titanium", line=INK * 0.75)
    p.fill(p.path([(xa - 0.010, -0.008), (xa - 0.006, 0.009), (xa + 0.006, 0.009), (xa + 0.010, -0.008)], round_r=0.002), "matte", line=INK * 0.7)


def ducktail(p, front, rear, rise, material, lip=0.0, belly=0.45, drop=0.030, seam=False, wicker=None, rivets=0):
    """Blended tail: starts flush at `front`, sweeps up to (rear, rise) and falls to the bodywork behind."""
    top = [(front, 0.002), ("c", front - (front - rear) * 0.45, 0.006, rear + (front - rear) * (1.0 - belly) * 0.6, rise * 0.55, rear, rise)]
    tail = [(rear - 0.004, rise - 0.014 - lip), ("q", rear + 0.030, rise * 0.3, rear + 0.036, -drop), (front, -0.012)]
    if wicker:
        p.fill(p.path([(rear - 0.004, rise - 0.03), (rear - 0.018, rise + 0.052), (rear + 0.002, rise + 0.054), (rear + 0.030, rise - 0.022)], round_r=0.003), wicker)
    p.contact(rear + 0.055, front - 0.02)
    body = p.path(top + tail)
    p.fill(body, material)
    p.c.save()
    p.c.clipPath(body, True)
    p.c.drawPath(p.path([(rear - 0.02, rise + 0.01), (rear + 0.016, rise - 0.004), ("q", rear + 0.052, rise * 0.35, rear + 0.066, -drop), (rear - 0.02, -drop)]), skia.Paint(AntiAlias=True, Color=skia.Color(0, 0, 0, 66)))
    p.c.restore()
    p.outline(body)
    if seam:
        x = rear + (front - rear) * 0.55
        p.line([(x, -0.01), (x - 0.012, rise * 0.30)])
    for i in range(rivets):
        t = (i + 0.7) / (rivets + 0.4)
        p.bolt(rear + 0.034 + (front - rear - 0.06) * t, 0.004 + rise * 0.50 * (1 - t) ** 2.2, 0.0046)


def roof_lip(p, back, material, thick=0.034, up=0.004, front=0.17, kick=0.0, seam=False, belly=0.05):
    """Visor that carries the roof line backwards."""
    p.fill(p.path([(front, 0.004), ("c", front * 0.4, 0.020 + up, -back * 0.4, 0.014 + up, -back + 0.02, up + 0.004), ("q", -back, up + kick * 0.4, -back - 0.012, up + kick + 0.004), (-back - 0.006, up - thick * 0.45), ("c", -back * 0.55, -thick * 0.9, -back * 0.15, -belly, 0.030, -belly - 0.018), (0.050, -0.012), (front, -0.010)]), material)
    if seam:
        p.line([(0.045, 0.012 + up), (0.030, -0.03)])


def hoop(p, pts, material, holes=(), radius=0.014, over=None, deep=0.075):
    """Side of a wing whose ends come down to the bodywork. `over` is the part of its outline the blade joins to the other side."""
    path = p.path(pts, round_r=radius)
    for h in holes:
        path = skia.Op(path, p.path(h, round_r=0.012), skia.PathOp.kDifference_PathOp)
    if over is None:
        flat = [(q[-2], q[-1]) for q in pts]
        high = max(y for _, y in flat)
        crest = [q for q in flat if q[1] > high * 0.80]
        over = (min(crest), max(crest))
    if over:
        p.far(deep, -0.004, 0.92, lambda: p.fill(path, material))
        (xa, ya), (xb, yb) = over
        blade = p.path([(xa + 0.010, ya - 0.004), (xb - 0.006, yb - 0.002), (xb * 0.92 + deep - 0.004, yb * 0.92 - 0.006), (xb * 0.92 + deep - 0.016, yb * 0.92 - 0.026), (xb - 0.012, yb - 0.030), (xa + 0.012, ya - 0.028)])
        p.fill(blade, material, shade=0.80)
    lowest = [q for q in ((q[-2], q[-1]) for q in pts) if q[1] < 0.0]
    if lowest:
        p.contact(min(q[0] for q in lowest) + 0.01, max(q[0] for q in lowest) - 0.01)
    p.fill(path, material)


# ---- The 80 ----------------------------------------------------------------------------------------------------------

def big_wing(p, h, chord, shape, ep_w, ep_h, stand_kind, main="carbon", ends="carbon", legs="matte", back=0.12, foils=1, tilt=8.0,
             bolts=3, foot_x=0.03, leg_w=0.09, rim=None, ep_drop=0.55, radius=0.012, gurney=False, lean=0.05, slots=0, accent=None):
    """A wing on supports: `h` is the height of the wing over the bodywork, `back` how far behind the supports it stands."""
    x = foot_x - back
    deep = min(0.135, 0.10 + ep_w * 0.10)
    drop = -0.010
    low = h - ep_h * (ep_drop - 0.10 * (foils - 1))

    def ends_plate(count):
        plate(p, x - ep_w * 0.54, low, ep_w, ep_h, shape, ends, count, radius, rim)

    def side():
        stand(p, stand_kind, foot_x, x + lean, h - 0.004, legs, leg_w)

    # From the far side to this one: end plate, support, the wing itself, support and end plate
    if ep_w > 0.0:
        p.far(deep, drop, 0.90, lambda: ends_plate(0))
    p.far(deep * 0.62, 0.0, 0.97, side)
    if stand_kind != "swan":
        side()
    nose = x + deep + chord * 0.40
    up = h + drop * 0.6
    wing = p.path([(x - chord * 0.46, h + 0.020 + chord * 0.05), (x + chord * 0.20, h + 0.016), ("c", x + chord * 0.42, h + 0.018, nose - 0.050, up + 0.010, nose, up - 0.004), ("c", nose - 0.016, up - 0.016, nose - 0.060, up - 0.018, x + chord * 0.30, h - 0.022), (x - chord * 0.30, h - 0.012)])
    p.fill(wing, main, shade=0.86)
    p.line([(x + chord * 0.20, h + 0.004), ("q", nose - 0.060, up + 0.004, nose - 0.018, up - 0.003)], INK * 0.5, (225, 226, 230, 90))
    for i in range(1, foils):
        fx, fy = x - chord * (0.52 + 0.10 * i), h + chord * (0.10 + 0.15 * i)
        for back_side in (True, False):
            draw = lambda: foil(p, fx, fy, chord * (0.40 - 0.05 * i), main, tilt + 10.0 * i, 0.15)
            if back_side:
                p.far(0.030, 0.003, 1.0, draw)
            else:
                draw()
    if stand_kind == "swan":
        side()
    if gurney:
        g = x - ep_w * 0.50
        p.fill(p.path([(g - 0.004, low + ep_h * 0.7), (g - 0.010, low + ep_h + 0.028), (g + 0.004, low + ep_h + 0.028), (g + 0.010, low + ep_h * 0.7)]), "alu", line=INK * 0.8)
    if ep_w > 0.0:
        ends_plate(bolts)
        for i in range(slots):
            at = x - ep_w * 0.40 + ep_w * 0.085 * i
            p.line([(at + ep_w * 0.10, low + ep_h * 0.88), (at, low + ep_h * 0.74)], INK * 0.9)
        if accent:
            top, _, _ = MATERIALS[accent]
            p.line([(x - ep_w * 0.47, low + ep_h * 0.10), (x + ep_w * 0.16, low + ep_h * 0.10)], INK * 0.9, (*top, 230))


def hatch():
    return [
        lambda p: roof_lip(p, 0.13, "matte", seam=True),
        lambda p: roof_lip(p, 0.11, "carbon", thick=0.026, up=0.002, front=0.14, belly=0.036),
        lambda p: roof_lip(p, 0.15, "gloss", kick=0.055, up=0.006, front=0.15),
        lambda p: (stand(p, "blade", 0.02, -0.05, 0.050, "matte", 0.10), foil(p, -0.06, 0.066, 0.25, "gloss", 4.0, 0.12), plate(p, -0.20, 0.040, 0.24, 0.060, "blade", "gloss", 0, 0.014)),
        lambda p: hoop(p, [(0.13, -0.01), (0.06, 0.028), ("q", -0.02, 0.110, -0.15, 0.118), (-0.215, 0.124), (-0.205, 0.088), ("q", -0.10, 0.074, -0.06, 0.012), (-0.03, -0.055), (0.03, -0.035)], "gloss"),
        lambda p: big_wing(p, 0.150, 0.22, "tall", 0.235, 0.125, "truss", "matte", "matte", "alu", back=0.12, tilt=12, leg_w=0.085),
        lambda p: (hoop(p, [(0.12, -0.01), (0.00, 0.215), (-0.215, 0.232), (-0.225, 0.165), (-0.120, 0.150), (-0.150, 0.085), (-0.205, 0.080), (-0.205, 0.030), (-0.055, -0.050), (0.03, -0.035)], "matte"),
                   foil(p, -0.120, 0.222, 0.21, "carbon", 8.0), foil(p, -0.135, 0.070, 0.16, "carbon", 8.0)),
        lambda p: big_wing(p, 0.150, 0.21, "gt", 0.255, 0.170, "truss", "matte", "carbon", "alu", back=0.125, tilt=10, rim="red", leg_w=0.08),
        lambda p: (hoop(p, [(0.12, -0.01), (0.01, 0.165), (-0.185, 0.186), (-0.200, 0.140), ("q", -0.09, 0.115, -0.06, 0.020), (-0.045, -0.050), (0.03, -0.035)], "gloss"),
                   foil(p, -0.095, 0.176, 0.20, "carbon", 9.0),
                   [p.fill(p.path([(x + 0.036, 0.186), (x - 0.030, 0.222), (x - 0.040, 0.192)], round_r=0.003), "carbon") for x in (-0.02, -0.085, -0.150)]),
        lambda p: (hoop(p, [(0.12, -0.01), (0.03, 0.145), (-0.17, 0.200), (-0.215, 0.196), (-0.190, 0.060), (-0.05, -0.050), (0.03, -0.035)], "carbon", holes=[[(-0.005, 0.030), (-0.035, 0.105), (-0.130, 0.128), (-0.120, 0.055)]]),
                   foil(p, -0.10, 0.182, 0.21, "carbon", 14.0)),
        lambda p: big_wing(p, 0.185, 0.21, "street", 0.225, 0.100, "truss", "alu", "alu", "alu", back=0.10, tilt=8),
        lambda p: big_wing(p, 0.165, 0.22, "gt", 0.235, 0.110, "swan", "carbon", "carbon", "matte", back=0.13, tilt=8),
        lambda p: big_wing(p, 0.235, 0.25, "drop", 0.285, 0.135, "twin", "carbon", "carbon", "matte", back=0.12, foils=2, tilt=9, leg_w=0.085, slots=4, accent="red"),
        lambda p: big_wing(p, 0.180, 0.22, "gt3", 0.265, 0.140, "truss", "carbon", "carbon", "alu", back=0.12, foils=2, tilt=6, leg_w=0.08, slots=3),
        lambda p: ducktail(p, 0.15, -0.135, 0.078, "matte", wicker="alu", rivets=4, drop=0.045),
        lambda p: big_wing(p, 0.130, 0.24, "spill", 0.255, 0.100, "strut", "alu", "alu", "matte", back=0.16, tilt=7, foot_x=0.06, leg_w=0.05, ep_drop=0.42),
        lambda p: big_wing(p, 0.066, 0.31, "wedge", 0.325, 0.095, "blade", "carbon", "carbon", "matte", back=0.11, tilt=5, ep_drop=0.40, foot_x=0.03),
        lambda p: (big_wing(p, 0.270, 0.21, "tall", 0.0, 0.0, "twin", "carbon", "carbon", "matte", back=0.10, tilt=10, leg_w=0.08),
                   foil(p, -0.085, 0.150, 0.20, "carbon", 10.0), plate(p, -0.205, 0.095, 0.245, 0.235, "tall", "carbon", 3)),
        lambda p: big_wing(p, 0.200, 0.25, "gt3", 0.285, 0.150, "truss", "carbon", "carbon", "matte", back=0.13, tilt=10, gurney=True, leg_w=0.095),
        lambda p: big_wing(p, 0.110, 0.30, "blade", 0.315, 0.080, "strut", "carbon", "matte", "matte", back=0.15, tilt=5, foot_x=0.07, leg_w=0.06, ep_drop=0.42),
    ]


def coupe():
    return [
        lambda p: ducktail(p, 0.13, -0.175, 0.040, "carbon", seam=False),
        lambda p: ducktail(p, 0.13, -0.195, 0.098, "matte", rivets=3, belly=0.35),
        lambda p: (hoop(p, [(0.095, -0.01), (-0.005, 0.135), (-0.205, 0.150), (-0.205, 0.020), (-0.155, -0.020)], "gloss"), foil(p, -0.105, 0.150, 0.215, "gloss", 5.0), p.bolt(-0.02, 0.03), p.bolt(-0.165, 0.03)),
        lambda p: hoop(p, [(0.10, -0.01), (0.045, 0.030), ("q", -0.02, 0.128, -0.14, 0.132), (-0.225, 0.134), (-0.215, 0.100), ("q", -0.115, 0.092, -0.105, 0.030), (-0.115, -0.015)], "gloss", radius=0.016),
        lambda p: ducktail(p, 0.13, -0.180, 0.052, "carbon", wicker="matte", rivets=4),
        lambda p: big_wing(p, 0.180, 0.22, "blade", 0.225, 0.090, "truss", "matte", "gloss", "matte", back=0.09, tilt=6),
        lambda p: (hoop(p, [(0.085, -0.01), (-0.030, 0.165), (-0.205, 0.176), (-0.185, 0.020), (-0.150, -0.018)], "matte", holes=[[(0.015, 0.024), (-0.045, 0.125), (-0.158, 0.132), (-0.145, 0.024)]]), foil(p, -0.115, 0.172, 0.21, "matte", 7.0)),
        lambda p: big_wing(p, 0.200, 0.21, "gt3", 0.220, 0.100, "truss", "alu", "alu", "alu", back=0.09, tilt=9),
        lambda p: big_wing(p, 0.190, 0.23, "sweep", 0.235, 0.100, "truss", "carbon", "carbon", "matte", back=0.10, tilt=8),
        lambda p: (hoop(p, [(0.080, -0.01), (0.010, 0.075), (-0.02, 0.190), (-0.215, 0.206), (-0.215, 0.110), (-0.150, 0.055), (-0.115, -0.015)], "matte", radius=0.016), foil(p, -0.12, 0.196, 0.205, "matte", 6.0), foil(p, -0.10, 0.108, 0.20, "matte", 6.0)),
        lambda p: big_wing(p, 0.175, 0.23, "gt", 0.245, 0.115, "swan", "carbon", "carbon", "matte", back=0.12, tilt=7, accent="red"),
        lambda p: big_wing(p, 0.310, 0.23, "gt3", 0.235, 0.110, "twin", "carbon", "matte", "matte", back=0.13, tilt=9, leg_w=0.10, foot_x=0.02),
        lambda p: big_wing(p, 0.225, 0.25, "drop", 0.300, 0.150, "swan", "carbon", "carbon", "matte", back=0.12, foils=3, tilt=8, bolts=4, slots=4, accent="gold"),
        lambda p: big_wing(p, 0.105, 0.25, "blade", 0.265, 0.080, "blade", "carbon", "carbon", "matte", back=0.09, tilt=3),
        lambda p: big_wing(p, 0.195, 0.23, "sweep", 0.245, 0.105, "truss", "forged", "forged", "alu", back=0.10, tilt=8),
        lambda p: big_wing(p, 0.150, 0.25, "wedge", 0.260, 0.100, "strut", "alu", "alu", "alu", back=0.13, tilt=7, foot_x=0.05, leg_w=0.055, ep_drop=0.42),
        lambda p: big_wing(p, 0.170, 0.27, "drop", 0.290, 0.100, "twin", "carbon", "carbon", "matte", back=0.12, foils=2, tilt=6, leg_w=0.09),
        lambda p: big_wing(p, 0.100, 0.30, "spill", 0.315, 0.095, "truss", "matte", "matte", "alu", back=0.11, tilt=4, leg_w=0.07, ep_drop=0.45),
        lambda p: big_wing(p, 0.150, 0.27, "spill", 0.290, 0.125, "strut", "matte", "matte", "alu", back=0.13, tilt=8, foot_x=0.06, leg_w=0.07, gurney=True, ep_drop=0.45),
        lambda p: big_wing(p, 0.160, 0.29, "drop", 0.310, 0.105, "strut", "carbon", "carbon", "matte", back=0.13, tilt=7, foot_x=0.07, leg_w=0.09, bolts=4),
    ]


def muscle():
    return [
        lambda p: (ducktail(p, 0.15, -0.190, 0.056, "gloss", belly=0.3), p.line([(-0.12, 0.030), (0.06, 0.007)], INK * 0.5, (255, 255, 255, 70))),
        lambda p: big_wing(p, 0.108, 0.24, "street", 0.245, 0.080, "blade", "gloss", "gloss", "gloss", back=0.10, tilt=5, leg_w=0.11),
        lambda p: (hoop(p, [(0.12, -0.012), (0.075, 0.020), (-0.085, 0.400), (-0.205, 0.410), (-0.120, 0.020), (-0.125, -0.012)], "gloss", radius=0.010), foil(p, -0.150, 0.412, 0.19, "gloss", 5.0, 0.12)),
        lambda p: ducktail(p, 0.14, -0.200, 0.080, "gloss", belly=0.4),
        lambda p: ducktail(p, 0.12, -0.185, 0.066, "matte", seam=True, belly=0.3),
        lambda p: ducktail(p, 0.13, -0.180, 0.044, "gloss", wicker="smoke", rivets=3),
        lambda p: big_wing(p, 0.145, 0.24, "aero", 0.250, 0.090, "blade", "carbon", "carbon", "carbon", back=0.10, tilt=8, leg_w=0.10),
        lambda p: big_wing(p, 0.220, 0.26, "drop", 0.290, 0.170, "truss", "carbon", "carbon", "matte", back=0.12, foils=2, tilt=10, bolts=4, leg_w=0.10, slots=5, accent="red"),
        lambda p: big_wing(p, 0.125, 0.25, "sweep", 0.260, 0.095, "blade", "carbon", "carbon", "gloss", back=0.09, tilt=6, leg_w=0.12),
        lambda p: big_wing(p, 0.190, 0.23, "gt", 0.245, 0.115, "truss", "alu", "alu", "alu", back=0.10, foils=2, tilt=6),
        lambda p: (hoop(p, [(0.11, -0.012), (0.09, 0.040), (-0.205, 0.108), (-0.215, 0.000), (-0.140, -0.016)], "alu", radius=0.006), [p.bolt(0.06 - 0.052 * i, 0.028 + 0.010 * i, 0.0046) for i in range(6)], p.line([(0.10, 0.014), (-0.20, 0.022)])),
        lambda p: big_wing(p, 0.140, 0.26, "wedge", 0.270, 0.095, "strut", "carbon", "carbon", "matte", back=0.13, tilt=6, foot_x=0.05, leg_w=0.05, ep_drop=0.42),
        lambda p: (hoop(p, [(0.12, -0.012), (0.10, 0.022), (-0.205, 0.086), (-0.215, 0.000), (-0.150, -0.016)], "matte", radius=0.006), p.fill(p.path([(-0.196, 0.070), (-0.224, 0.150), (-0.208, 0.153), (-0.170, 0.074)], round_r=0.003), "alu"), strut(p, -0.075, 0.062, -0.190, 0.118, "alu", 0.006), [p.bolt(0.04 - 0.06 * i, 0.016 + 0.011 * i, 0.0046) for i in range(4)]),
        lambda p: (hoop(p, [(0.14, -0.012), (0.12, 0.020), (-0.150, 0.052), (-0.215, 0.070), (-0.215, 0.010), (-0.140, -0.016)], "carbon", radius=0.008), p.fill(p.path([(-0.060, 0.000), (-0.080, 0.048), (-0.050, 0.044), (-0.022, 0.000)], round_r=0.004), "alu"), p.bolt(-0.052, 0.012, 0.005)),
        lambda p: ducktail(p, 0.10, -0.165, 0.052, "carbon", belly=0.25, drop=0.050),
        lambda p: big_wing(p, 0.175, 0.29, "wedge", 0.305, 0.115, "strut", "alu", "alu", "alu", back=0.13, tilt=6, foot_x=0.05, leg_w=0.10, bolts=4, ep_drop=0.42),
        lambda p: big_wing(p, 0.100, 0.29, "spill", 0.305, 0.130, "blade", "anodised", "anodised", "anodised", back=0.10, tilt=6, bolts=4, ep_drop=0.50),
        lambda p: big_wing(p, 0.150, 0.32, "blade", 0.335, 0.100, "strut", "carbon", "carbon", "matte", back=0.12, tilt=4, foot_x=0.05, leg_w=0.09, bolts=4, ep_drop=0.45),
        lambda p: (big_wing(p, 0.180, 0.26, "gt", 0.300, 0.185, "truss", "alu", "alu", "alu", back=0.11, tilt=9, bolts=4), p.line([(-0.20, 0.215), (0.02, 0.180)], INK * 0.5)),
        lambda p: big_wing(p, 0.205, 0.27, "gt3", 0.300, 0.140, "strut", "alu", "alu", "alu", back=0.12, foils=2, tilt=7, foot_x=0.05, leg_w=0.09, bolts=4),
    ]


def supercar():
    def louvres(p, xs, y0, y1):
        for x in xs:
            p.line([(x, y0), (x - 0.016, y1)], INK * 0.9)
    return [
        lambda p: (hoop(p, [(0.17, -0.012), (0.09, 0.022), ("q", -0.06, 0.055, -0.165, 0.092), (-0.232, 0.120), (-0.236, 0.080), ("q", -0.150, 0.040, -0.120, -0.015)], "gloss", radius=0.010), louvres(p, (0.075, 0.045, 0.015, -0.015), 0.006, 0.026), p.line([(-0.222, 0.098), ("q", -0.13, 0.060, -0.02, 0.040)], INK * 0.5)),
        lambda p: (ducktail(p, 0.15, -0.205, 0.108, "gloss", belly=0.5), louvres(p, (0.075, 0.045, 0.015), 0.002, 0.012)),
        lambda p: (hoop(p, [(0.170, -0.012), (0.070, 0.265), (-0.205, 0.285), (-0.215, 0.255), (-0.150, 0.120), (-0.160, -0.012)], "gloss", radius=0.010), foil(p, -0.070, 0.282, 0.29, "gloss", 3.0, 0.10), p.line([(0.055, 0.225), (-0.170, 0.225)])),
        lambda p: (p.fill(p.path([(0.10, -0.012), (-0.045, 0.145), (0.010, 0.145), (0.155, -0.012)]), "gloss"), big_wing(p, 0.165, 0.25, "sweep", 0.300, 0.080, "blade", "gloss", "gloss", "gloss", back=0.13, tilt=4, bolts=0, foot_x=0.055, ep_drop=0.5)),
        lambda p: ducktail(p, 0.15, -0.175, 0.034, "carbon", belly=0.3),
        lambda p: (strut(p, 0.045, 0.012, -0.035, 0.145, "titanium", 0.011), strut(p, -0.035, 0.012, -0.110, 0.140, "titanium", 0.011), foil(p, -0.080, 0.165, 0.30, "gloss", 11.0, 0.12), p.fill(p.path([(0.08, -0.012), (0.066, 0.012), (-0.066, 0.012), (-0.08, -0.012)], round_r=0.004), "matte")),
        lambda p: big_wing(p, 0.175, 0.24, "sweep", 0.260, 0.110, "truss", "carbon", "carbon", "matte", back=0.10, foils=2, tilt=6),
        lambda p: (hoop(p, [(0.080, -0.012), (0.045, 0.045), ("q", -0.02, 0.150, -0.235, 0.178), (-0.225, 0.140), ("q", -0.080, 0.110, -0.060, 0.040), (-0.090, -0.012)], "carbon", radius=0.012), p.line([(-0.215, 0.160), ("q", -0.06, 0.130, 0.00, 0.060)], INK * 0.5)),
        lambda p: big_wing(p, 0.135, 0.25, "sweep", 0.270, 0.100, "blade", "forged", "forged", "gloss", back=0.10, tilt=6, bolts=2, leg_w=0.13),
        lambda p: (ducktail(p, 0.16, -0.200, 0.030, "gloss"), p.fill(p.path([(0.060, 0.004), ("q", -0.06, 0.030, -0.165, 0.128), (-0.205, 0.130), (-0.185, 0.026)], round_r=0.006), "gloss")),
        lambda p: (big_wing(p, 0.200, 0.24, "drop", 0.300, 0.120, "swan", "carbon", "gloss", "matte", back=0.12, foils=2, tilt=6, bolts=3, slots=3), p.line([(-0.18, 0.225), (-0.09, 0.212)])),
        lambda p: (big_wing(p, 0.160, 0.27, "aero", 0.300, 0.105, "swan", "carbon", "carbon", "carbon", back=0.13, tilt=8, bolts=0), p.fill(p.path([(0.17, -0.012), ("q", 0.06, 0.030, 0.00, 0.070), (0.02, -0.012)]), "carbon")),
        lambda p: big_wing(p, 0.180, 0.23, "gt3", 0.255, 0.125, "swan", "carbon", "carbon", "alu", back=0.12, tilt=7),
        lambda p: big_wing(p, 0.195, 0.23, "gt", 0.250, 0.120, "truss", "carbon", "carbon", "titanium", back=0.10, foils=2, tilt=7),
        lambda p: (p.fill(p.path([(0.24, -0.012), ("q", 0.10, 0.130, -0.030, 0.150), (-0.130, 0.150), (-0.115, -0.012)], round_r=0.006), "forged"), big_wing(p, 0.150, 0.23, "gt", 0.250, 0.125, "blade", "carbon", "carbon", "matte", back=0.16, tilt=5)),
        lambda p: (stand(p, "twin", 0.03, -0.06, 0.24, "matte", 0.09), foil(p, -0.085, 0.265, 0.22, "carbon", 9.0), foil(p, -0.085, 0.140, 0.22, "carbon", 9.0), plate(p, -0.215, 0.080, 0.265, 0.245, "gt", "carbon", 4)),
        lambda p: big_wing(p, 0.225, 0.27, "drop", 0.320, 0.150, "swan", "carbon", "carbon", "matte", back=0.13, foils=2, tilt=8, bolts=4, leg_w=0.11, slots=5, accent="gold"),
        lambda p: big_wing(p, 0.062, 0.32, "wedge", 0.330, 0.060, "blade", "carbon", "carbon", "matte", back=0.09, tilt=2, bolts=2, ep_drop=0.45),
        lambda p: big_wing(p, 0.150, 0.28, "wedge", 0.290, 0.100, "strut", "carbon", "carbon", "alu", back=0.13, tilt=6, foot_x=0.05, leg_w=0.07, ep_drop=0.42),
        lambda p: (hoop(p, [(0.17, -0.012), ("q", 0.02, 0.050, -0.215, 0.050), (-0.240, 0.040), ("q", -0.180, 0.010, -0.120, -0.014)], "gloss", radius=0.006), p.fill(p.path([(0.010, 0.030), ("q", -0.09, 0.050, -0.175, 0.132), (-0.215, 0.130), (-0.190, 0.046)], round_r=0.006), "gloss")),
    ]


def main():
    path = os.path.join(ROOT, "data", "spoilers.json")
    data = json.load(open(path, encoding="utf-8"))
    sheet = Image.new("RGBA", (CELL_W * COLUMNS, CELL_H * 8))
    for name, drawings in (("hatch", hatch()), ("coupe", coupe()), ("muscle", muscle()), ("supercar", supercar())):
        items = data["groups"][name]
        if len(items) != len(drawings):
            raise SystemExit(f"{name}: {len(items)} no json, {len(drawings)} desenhos")
        for item, draw in zip(items, drawings):
            p = Pen()
            draw(p)
            painted = p.used == {"gloss"}
            if "gloss" in p.used and not painted:
                p = Pen()
                p.plain = True
                draw(p)
            im = p.image()
            a = np.asarray(im)[..., 3]
            if a[0].any() or a[-1].any() or a[:, 0].any() or a[:, -1].any():
                print("sai da caixa:", name, item["style"], item["name"])
            sheet.paste(im, (item["cell"] % COLUMNS * CELL_W, item["cell"] // COLUMNS * CELL_H))
            item["ax"], item["ay"] = AX, AY
            ys, xs = np.where(a > 8)
            item["box"] = [int(xs.min()), int(ys.min()), int(xs.max() - xs.min() + 1), int(ys.max() - ys.min() + 1)]
            # Low ones are part of the bodywork and lie along it; the others stand on supports
            item["painted"] = painted
            item["flush"] = bool((AY * CELL_H - ys.min()) * SPAN_M / CELL_W < 0.125)
    data["cell_w"], data["cell_h"], data["columns"] = CELL_W, CELL_H, COLUMNS
    sheet.save(os.path.join(ROOT, "data", "assets", "spoilers.png"), optimize=True)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        json.dump(data, f, ensure_ascii=False, indent=2)
        f.write("\n")


if __name__ == "__main__":
    main()
