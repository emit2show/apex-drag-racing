#!/usr/bin/env python3
"""Pictures of the gauges: housings (data/assets/hud_cases.png and hud_cases_2.png), loose parts and digits (data/assets/hud_parts.png), and where each one is (data/hud.json).

Every housing is a drawing turned into a relief: the distance to its edge gives the height, the height gives the light. Needs cairocffi, numpy, opencv, Pillow.
The numbers of each housing are the ones ui/hud_gauges.cpp draws with: a canvas of 480 x 270."""
import json
import math
import os

import cairocffi as cairo
import cv2
import numpy as np
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')
W, H = 480, 270
K = 1.87            # pixels of the picture per unit
SS = 2              # and it is worked at twice that
Z = K * SS
rng = np.random.default_rng(7)


# ---- Drawing and light -------------------------------------------------------------------------------------------------
class Sheet:
    def __init__(self, w=W, h=H, z=Z):
        self.w, self.h, self.z = int(round(w * z)), int(round(h * z)), z

    def mask(self, draw):
        s = cairo.ImageSurface(cairo.FORMAT_A8, self.w, self.h)
        c = cairo.Context(s)
        c.scale(self.z, self.z)
        c.set_source_rgba(1, 1, 1, 1)
        draw(c)
        a = np.frombuffer(s.get_data(), np.uint8).reshape(self.h, s.get_stride())[:, :self.w]
        return a.astype(np.float32) / 255

    def grid(self):
        y, x = np.mgrid[0:self.h, 0:self.w].astype(np.float32)
        return x / self.z, y / self.z


def slide(a, dy):
    """Moved down, with nothing coming in at the top"""
    k = int(dy)
    if k <= 0:
        return a
    out = np.zeros_like(a)
    out[k:] = a[:-k]
    return out


def blur(a, r):
    return cv2.GaussianBlur(a, (0, 0), max(0.3, r)) if r > 0 else a


def relief(mask, width, z, flat=0.0, soft=0.35):
    """Normals of a shape with a rounded edge `width` units wide"""
    d = cv2.distanceTransform((mask > 0.5).astype(np.uint8), cv2.DIST_L2, 5) / (width * z)
    t = np.clip(d, 0, 1)
    h = np.sqrt(np.clip(1 - (1 - t) ** 2, 0, 1)) * (1 - flat) + t * flat
    h = blur(h.astype(np.float32), soft * z) * width * z
    nx = -cv2.Sobel(h, cv2.CV_32F, 1, 0, ksize=3) / 8
    ny = -cv2.Sobel(h, cv2.CV_32F, 0, 1, ksize=3) / 8
    n = np.sqrt(nx * nx + ny * ny + 1)
    return nx / n, ny / n, 1 / n


def ramp(v, stops):
    at = np.array([s[0] for s in stops], np.float32)
    return np.stack([np.interp(v, at, [s[1][k] for s in stops]) for k in range(3)], -1).astype(np.float32)


def metal(n, kind):
    """What a polished surface sees of the world around it"""
    nx, ny, nz = n
    up = -ny * 0.92 - nx * 0.38     # 1 looks at the light above, on the left
    if kind == 'chrome':
        c = ramp(up, [(-1, (.10, .11, .13)), (-.55, (.34, .36, .40)), (-.25, (.16, .17, .19)), (-.04, (.30, .32, .35)), (.10, (.62, .65, .70)), (.42, (.86, .88, .92)), (.62, (1, 1, 1)), (.80, (.74, .78, .84)), (1, (.98, .99, 1))])
    elif kind == 'satin':
        c = ramp(up, [(-1, (.16, .17, .18)), (-.5, (.30, .31, .33)), (0, (.44, .45, .47)), (.5, (.70, .71, .73)), (.8, (.92, .93, .94)), (1, (.80, .81, .83))])
    elif kind == 'gun':
        c = ramp(up, [(-1, (.05, .055, .065)), (-.4, (.12, .13, .15)), (0, (.17, .18, .205)), (.5, (.34, .36, .40)), (.8, (.58, .61, .66)), (1, (.42, .44, .49))])
    else:                           # hard black plastic
        c = ramp(up, [(-1, (.02, .022, .028)), (-.3, (.066, .072, .083)), (0, (.108, .116, .132)), (.45, (.20, .212, .235)), (.75, (.46, .48, .52)), (1, (.32, .335, .37))])
    return c


def carbon(sheet, cell=2.3):
    x, y = sheet.grid()
    u, v = x / cell, y / cell
    iu, iv = np.floor(u), np.floor(v)
    warp = ((iu + iv) % 4) < 2
    fu, fv = u - iu, v - iv
    along = np.where(warp, fu, fv)
    lum = np.where(warp, .205, .115) + .065 * np.sin(along * math.pi)
    lum *= .86 + .14 * np.sin((np.where(warp, fv, fu)) * math.pi)
    lum = blur(lum.astype(np.float32), .25 * sheet.z)
    return np.stack([lum * .98, lum, lum * 1.06], -1)


def grain(sheet, much, r=.5):
    n = blur(rng.standard_normal((sheet.h, sheet.w)).astype(np.float32), r)
    return n / n.std() * much


class Picture:
    def __init__(self, sheet):
        self.s = sheet
        self.rgb = np.zeros((sheet.h, sheet.w, 3), np.float32)
        self.a = np.zeros((sheet.h, sheet.w), np.float32)

    def put(self, rgb, a):
        a = np.clip(a, 0, 1)
        if not hasattr(rgb, 'shape') or rgb.ndim == 1:
            rgb = np.broadcast_to(np.array(rgb, np.float32), self.rgb.shape)
        out = a + self.a * (1 - a)
        k = a[..., None]
        self.rgb = np.where(out[..., None] > 1e-5, (rgb * k + self.rgb * self.a[..., None] * (1 - k)) / np.maximum(out, 1e-5)[..., None], 0).astype(np.float32)
        self.a = out.astype(np.float32)

    def shadow(self, mask, r, dy, k):
        m = blur(mask, r * self.s.z)
        m = slide(m, dy * self.s.z)
        self.put((0, 0, 0), m * k)

    def solid(self, mask, width, kind, tex=None, flat=0.0, coat=.55, soft=.35):
        """A body with a rounded edge. With `tex` the material shows on the flat, under a clear coat"""
        n = relief(mask, width, self.s.z, flat, soft)
        c = metal(n, kind)
        if tex is not None:
            slope = np.clip((1 - n[2]) * 3.2, 0, 1)[..., None]
            lit = 1 + (-n[1] * .9 - n[0] * .4)[..., None] * .9
            c = tex * lit * (1 - slope * coat) + c * slope * coat
        self.put(c, mask)

    def inside(self, mask, r, k, dy=1.5):
        """The shade that an edge throws over what is below it"""
        hole = 1 - slide(mask, dy * self.s.z)
        self.put((0, 0, 0), np.clip(blur(hole, r * self.s.z) * 1.7, 0, 1) * mask * k)

    def image(self):
        h, w = self.s.h // SS, self.s.w // SS
        a = cv2.resize(self.a, (w, h), interpolation=cv2.INTER_AREA)
        rgb = cv2.resize(self.rgb * self.a[..., None], (w, h), interpolation=cv2.INTER_AREA) / np.maximum(a, 1e-4)[..., None]
        out = np.dstack([np.clip(rgb, 0, 1), np.clip(a, 0, 1)])
        return (out * 255 + .5).astype(np.uint8)


def circle(x, y, r):
    def d(c):
        c.arc(x, y, r, 0, math.tau)
        c.fill()
    return d


def ring(x, y, r1, r0):
    def d(c):
        c.set_fill_rule(cairo.FILL_RULE_EVEN_ODD)
        for q in (r1, r0):
            c.new_sub_path()
            c.arc(x, y, q, 0, math.tau)
            c.close_path()
        c.fill()
    return d


def poly(pts, r=0.0):
    """Closed shape with every corner rounded"""
    def d(c):
        path(c, pts, r)
        c.fill()
    return d


def path(c, pts, r):
    n = len(pts)
    for i in range(n):
        p0, p1, p2 = pts[i - 1], pts[i], pts[(i + 1) % n]
        rr = p1[2] if len(p1) > 2 else r
        a = np.array(p0[:2], float) - p1[:2]
        b = np.array(p2[:2], float) - p1[:2]
        la, lb = np.hypot(*a), np.hypot(*b)
        k = min(rr, la * .5, lb * .5)
        s = np.array(p1[:2]) + a / la * k
        e = np.array(p1[:2]) + b / lb * k
        (c.move_to if i == 0 else c.line_to)(*s)
        q = np.array(p1[:2])
        c.curve_to(*(s + (q - s) * .62), *(e + (q - e) * .62), *e)
    c.close_path()


def box(x, y, w, h):
    return [(x, y), (x + w, y), (x + w, y + h), (x, y + h)]


def mirror(pts, cx=W / 2):
    return [(2 * cx - p[0], *p[1:]) for p in reversed(pts)]


def both(*draws):
    def d(c):
        for f in draws:
            f(c)
    return d


def screw(p, x, y, r=4.2, ang=.5):
    s = p.s
    m = s.mask(circle(x, y, r + 1.1))
    p.put((.0, .0, .0), blur(m, .5 * s.z) * .8)
    p.solid(s.mask(circle(x, y, r)), 1.3, 'gun')
    hexa = [(x + math.cos(ang + i * math.pi / 3) * r * .52, y + math.sin(ang + i * math.pi / 3) * r * .52) for i in range(6)]
    p.put((.01, .012, .015), s.mask(poly(hexa, .3)))


def turned(p, x, y, r1, r0, kind):
    """A ring straight from the lathe: its profile is half a circle"""
    s = p.s
    gx, gy = s.grid()
    d = np.maximum(np.hypot(gx - x, gy - y), 1e-3)
    t = np.clip((d - (r1 + r0) * .5) / ((r1 - r0) * .5), -.97, .97)
    n = ((gx - x) / d * t, (gy - y) / d * t, np.sqrt(1 - t * t))
    # Fine marks of the tool, that run round
    p.put(np.clip(metal(n, kind) * (1 + .035 * np.sin(d * 9.0))[..., None], 0, 1), s.mask(ring(x, y, r1, r0)))


def bezel(p, x, y, r1, r0, kind, lip='black', lip_w=3.0):
    """Turned metal ring, with a dark step on its inside"""
    s = p.s
    hole = s.mask(circle(x, y, r0))
    turned(p, x, y, r1, r0 + lip_w * .6, kind)
    turned(p, x, y, r0 + lip_w, r0, lip)
    return hole


def cut(p, hole):
    """Opens the housing: what is behind shows through"""
    p.a = p.a * (1 - hole)


# ---- The housings ------------------------------------------------------------------------------------------------------
def pods(kind, lamp_side, carbon_arms):
    """One big clock, two small ones on arms, and the lamp of the gear changes"""
    s = Sheet()
    p = Picture(s)
    cx, cy = 240, 150
    lx = 62
    left, right = (lx, 208), (W - lx, 208)
    arms = both(poly([(lx - 14, 172), (128, 92), (150, 118), (150, 214), (92, 236)], 16), poly(mirror([(lx - 14, 172), (128, 92), (150, 118), (150, 214), (92, 236)]), 16))
    m = s.mask(arms)
    x = 392 if lamp_side > 0 else 88
    y = 47
    # The barrel of the lamp goes back and in
    ax, ay = cx + lamp_side * 84, cy - 62
    dx, dy = ax - x, ay - y
    ln = math.hypot(dx, dy)
    ux, uy = dx / ln, dy / ln
    px, py = -uy, ux
    barrel = [(x + px * 31, y + py * 31), (x + ux * 58 + px * 27, y + uy * 58 + py * 27), (x + ux * 58 - px * 27, y + uy * 58 - py * 27), (x - px * 31, y - py * 31)]
    stalk = [(x + ux * 40 + px * 11, y + uy * 40 + py * 11), (ax + px * 13, ay + py * 13), (ax - px * 13, ay - py * 13), (x + ux * 40 - px * 11, y + uy * 40 - py * 11)]
    allm = np.maximum(np.maximum(m, s.mask(circle(cx, cy, 117))), np.maximum(s.mask(circle(x, y, 36)), np.maximum(s.mask(circle(*left, 47)), s.mask(circle(*right, 47)))))
    p.shadow(np.maximum(allm, s.mask(poly(barrel, 6))), 4.0, 3, .62)
    p.solid(s.mask(poly(stalk, 3)), 5, 'gun' if carbon_arms else kind)
    # Cylinder: the light depends on how far round it is
    gx, gy = s.grid()
    across = np.clip(((gx - x) * px + (gy - y) * py) / 31, -1, 1)
    side = across if (px * -.38 + py * -.92) > 0 else -across
    body = ramp(side, [(-1, (.03, .03, .035)), (-.5, (.12, .125, .14)), (.1, (.20, .21, .23)), (.55, (.56, .58, .62)), (.72, (.86, .88, .92)), (.85, (.40, .42, .46)), (1, (.16, .17, .19))])
    if carbon_arms:
        body = body * .42
    deep = ((gx - x) * ux + (gy - y) * uy)
    grooves = 1 - .55 * (np.abs(((deep - 34) % 7) - 3.5) < .8) * (deep > 34) * (deep < 54)
    p.put(body * grooves[..., None], s.mask(poly(barrel, 6)))
    if carbon_arms:
        p.solid(m, 4, 'black', np.full((s.h, s.w, 3), .105, np.float32) + grain(s, .006)[..., None], coat=.9)
    else:
        p.solid(m, 11, 'satin', coat=0)
        # Brushed along its length
        lines = cv2.GaussianBlur(rng.standard_normal((s.h, s.w)).astype(np.float32), (0, 0), sigmaX=18, sigmaY=.5)
        p.put((1, 1, 1), np.clip(lines / lines.std() * .05, 0, 1) * m)
        p.put((0, 0, 0), np.clip(-lines / lines.std() * .07, 0, 1) * m)
    for at in (left, right):
        p.shadow(s.mask(circle(*at, 46)), 3, 2, .6)
        hole = bezel(p, *at, 46, 38.5, kind, lip_w=2.2)
        cut(p, hole)
        p.inside(hole, 3.2, .78)
    p.shadow(s.mask(circle(cx, cy, 116)), 4, 2, .7)
    hole = bezel(p, cx, cy, 116, 101, kind, lip_w=3.6)
    cut(p, hole)
    p.inside(hole, 6.5, .85)
    # Rim of the lamp
    p.shadow(s.mask(circle(x, y, 34)), 2.5, 1, .7)
    hole = bezel(p, x, y, 35, 28, kind, lip_w=2.5)
    p.put((.03, .008, .008), hole)
    p.inside(hole, 3, .9)
    if carbon_arms:
        for lxx in (113, W - 113):
            p.put((0, 0, 0), blur(s.mask(circle(lxx, 116, 8)), .6 * Z) * .8)
            p.solid(s.mask(ring(lxx, 116, 8, 5.4)), 1.4, 'gun')
            p.put((.012, .02, .015), s.mask(circle(lxx, 116, 5.4)))
    else:
        p.put((0, 0, 0), blur(s.mask(circle(362, 246, 9)), .6 * Z) * .8)
        p.solid(s.mask(ring(362, 246, 9, 6)), 1.6, 'chrome')
        p.put((.02, .012, .012), s.mask(circle(362, 246, 6)))
    return p


def performance():
    s = Sheet()
    p = Picture(s)
    cx, cy = 240, 152
    wing = [(34, 98, 16), (120, 78, 8), (170, 78), (170, 226), (112, 226, 8), (30, 208, 18), (18, 152, 60)]
    foot = [(56, 206), (190, 200), (200, 252, 10), (80, 252, 14)]
    outer = both(poly(wing, 12), poly(mirror(wing), 12))
    feet = both(poly(foot, 8), poly(mirror(foot), 8))
    crown = poly([(116, 100), (150, 34, 40), (240, 4, 90), (330, 34, 40), (364, 100), (240, 130)], 12)
    m = np.maximum(np.maximum(s.mask(outer), s.mask(feet)), np.maximum(s.mask(crown), s.mask(circle(cx, cy, 114))))
    p.shadow(m, 4, 3, .62)
    p.solid(s.mask(feet), 4, 'black')
    p.solid(s.mask(crown), 7, 'black')

    def slot(c):
        c.set_line_width(17)
        c.set_line_cap(cairo.LINE_CAP_ROUND)
        c.arc(cx, cy, 129, math.radians(217), math.radians(323))
        c.stroke()
    arc = s.mask(slot)
    p.put((.006, .007, .009), arc)
    p.inside(arc, 1.6, .9, .8)
    for x in (132, W - 132):
        screw(p, x, 88, 4)
    # Side windows: metal rim round a dark screen
    wm = s.mask(outer)
    p.solid(wm, 5.5, 'satin', soft=.25)
    inner = [(42, 106, 12), (124, 87, 6), (170, 87), (170, 217), (116, 217, 6), (38, 200, 14), (27, 152, 52)]
    im = s.mask(both(poly(inner, 9), poly(mirror(inner), 9)))
    gy = s.grid()[1]
    p.put(ramp((gy - 80) / 150, [(0, (.075, .085, .10)), (.5, (.030, .035, .044)), (1, (.020, .023, .030))]), im)
    p.inside(im, 3, .85)
    p.shadow(s.mask(circle(cx, cy, 113)), 4, 1, .75)
    hole = bezel(p, cx, cy, 113, 100, 'satin', lip_w=4)
    cut(p, hole)
    p.inside(hole, 6, .85)
    return p


def dash(kind):
    """The display of a race car. 'race': black with a dark screen. 'lcd': carbon with a pale one"""
    s = Sheet()
    p = Picture(s)
    if kind == 'race':
        half = [(240, 6), (146, 6, 10), (124, 26, 10), (48, 26, 26), (18, 56, 16), (18, 142, 14), (34, 164, 14), (34, 238, 22), (56, 262, 14), (128, 262, 8), (142, 252, 8), (240, 252)]
        scr = (56, 58, 368, 184)
    else:
        half = [(240, 4), (150, 6, 24), (122, 28, 16), (52, 50, 40), (16, 92, 24), (16, 148, 12), (26, 166, 12), (26, 238, 20), (48, 262, 12), (240, 262)]
        scr = None
    pts = [q for q in half if q[0] != 240] + mirror([q for q in half if q[0] != 240])
    m = s.mask(poly(pts, 12))
    p.shadow(m, 4, 3, .62)
    if kind == 'race':
        p.solid(m, 6, 'black', np.full((s.h, s.w, 3), .088, np.float32) + grain(s, .008)[..., None], coat=.95)
        rim = m - s.mask(lambda c: (c.translate(W / 2, H / 2 - 1), c.scale(.965, .94), c.translate(-W / 2, -H / 2 + 1), poly(pts, 12)(c)))
        p.put((.17, .185, .21), np.clip(blur(rim, .4) - .75, 0, 1) * .5)
        frame = s.mask(poly(box(scr[0] - 5, scr[1] - 5, scr[2] + 10, scr[3] + 10), 9))
        p.solid(frame, 2, 'gun')
        glass = s.mask(poly(box(*scr), 6))
        gy = s.grid()[1]
        p.put(ramp((gy - scr[1]) / scr[3], [(0, (.070, .082, .102)), (.35, (.030, .036, .047)), (1, (.018, .021, .028))]), glass)
        p.inside(glass, 2.4, .8)
        for x in (38, W - 38):
            for y in range(4):
                p.put((0, 0, 0), blur(s.mask(circle(x, 76 + y * 21, 6)), .5 * Z) * .7)
                p.solid(s.mask(ring(x, 76 + y * 21, 6, 4.2)), 1, 'gun')
                p.put((.02, .023, .028), s.mask(circle(x, 76 + y * 21, 4.2)))
        for i in range(10):
            p.put((0, 0, 0), blur(s.mask(circle(158 + i * 18.2, 27, 7)), .5 * Z) * .8)
            p.put((.02, .022, .026), s.mask(circle(158 + i * 18.2, 27, 6.4)))
    else:
        p.solid(m, 7, 'black', carbon(s, 2.6), coat=.8)
        pod = [(136, 42, 8), (156, 12, 9), (324, 12, 9), (344, 42, 8)]
        p.solid(s.mask(poly(pod, 8)), 3, 'black')
        frame = [(52, 86, 14), (118, 57, 16), (362, 57, 16), (428, 86, 14), (428, 236, 10), (52, 236, 10)]
        inner = [(57, 90, 12), (121, 62, 14), (359, 62, 14), (423, 90, 12), (423, 231, 8), (57, 231, 8)]
        p.solid(s.mask(poly(frame, 12)), 3.2, 'black', soft=.2)
        glass = s.mask(poly(inner, 10))
        cut(p, glass)
        p.inside(glass, 3.4, .55, 1.2)
        for i in range(9):
            p.put((0, 0, 0), blur(s.mask(circle(172 + i * 17, 27, 7.4)), .5 * Z) * .8)
            p.put((.02, .022, .026), s.mask(circle(172 + i * 17, 27, 6.6)))
        for x, y in ((104, 53), (W - 104, 53), (34, 112), (34, 130), (34, 148), (W - 34, 112), (W - 34, 130), (W - 34, 148)):
            screw(p, x, y, 5 if y > 60 else 4.4, .2 + x * .01)
    return p


def neo():
    s = Sheet()
    p = Picture(s)
    half = [(14, 116, 14), (30, 76, 16), (150, 20, 8), (170, 30, 8), (310, 30, 8), (330, 20, 8), (450, 76, 16), (466, 116, 14), (430, 226, 18), (356, 262, 8), (330, 246, 8), (150, 246, 8), (124, 262, 8), (50, 226, 18)]
    m = s.mask(poly(half, 10))
    p.shadow(m, 5, 2, .5)
    gx, gy = s.grid()
    r = np.hypot((gx - 240) / 230, (gy - 120) / 150)
    p.put(ramp(r, [(0, (.050, .085, .125)), (.6, (.022, .038, .060)), (1.1, (.012, .020, .034))]), m * .90)
    # Fine lines etched in the glass
    net = np.zeros_like(m)
    for k in range(-20, 40):
        net = np.maximum(net, np.clip(1 - np.abs((gx + gy * .58) - k * 22) * Z * .5, 0, 1))
        net = np.maximum(net, np.clip(1 - np.abs((gx - gy * .58) - k * 22) * Z * .5, 0, 1))
    p.put((.35, .62, .85), net * m * .055)
    edge = s.mask(lambda c: (path(c, half, 10), c.set_line_width(2.2), c.stroke()))
    p.solid(np.clip(edge * 1.2, 0, 1), 1.1, 'gun')
    p.put((.45, .72, .92), s.mask(lambda c: (path(c, half, 10), c.set_line_width(.8), c.stroke())) * .75)
    p.inside(m, 5, .5, 0)
    return p


def hyper():
    s = Sheet()
    p = Picture(s)
    out = [(8, 146, 30), (34, 78, 26), (138, 22, 10), (166, 34, 10), (314, 34, 10), (342, 22, 10), (446, 78, 26), (472, 146, 30), (444, 232, 26), (356, 264, 10), (330, 250, 10), (150, 250, 10), (124, 264, 10), (36, 232, 26)]
    inn = [(24, 146, 26), (46, 88, 20), (140, 38, 8), (166, 50, 8), (314, 50, 8), (340, 38, 8), (434, 88, 20), (456, 146, 26), (432, 220, 20), (354, 248, 8), (328, 235, 8), (152, 235, 8), (126, 248, 8), (48, 220, 20)]
    m = s.mask(poly(out, 12))
    p.shadow(np.maximum(m, s.mask(poly([(150, 30), (172, 16, 12), (308, 16, 12), (330, 30)], 8))), 4.5, 3, .62)
    p.solid(s.mask(poly([(146, 40), (170, 14, 14), (310, 14, 14), (334, 40)], 10)), 6, 'black')
    p.solid(m, 9, 'gun', soft=.3)
    glass = s.mask(poly(inn, 10))
    gx, gy = s.grid()
    r = np.hypot((gx - 240) / 230, (gy - 130) / 130)
    p.put(ramp(r, [(0, (.030, .045, .062)), (.7, (.014, .018, .026)), (1.1, (.006, .008, .012))]), glass)
    p.inside(glass, 5, .8)
    p.put((1, 1, 1), glass * s.mask(poly([(20, 20), (280, 20), (200, 260), (20, 260)])) * np.interp(gy, [30, 250], [.07, .01]).astype(np.float32))
    p.put((.30, .75, .95), s.mask(lambda c: (path(c, [(q[0] + (240 - q[0]) * .035, q[1] + (142 - q[1]) * .045, *q[2:]) for q in inn], 10), c.set_line_width(.9), c.stroke())) * .28)
    return p


def tuner():
    s = Sheet()
    p = Picture(s)
    cx, cy = 236, 138
    back = [(26, 62, 26), (92, 34, 14), (170, 24, 40), (240, 8, 60), (316, 22, 40), (372, 50, 26), (392, 118, 20), (448, 150, 40), (456, 200, 40), (424, 256, 22), (320, 262, 14), (150, 262, 20), (52, 258, 30), (22, 214, 40), (34, 142, 10)]
    m = s.mask(poly(back, 14))
    p.shadow(m, 4, 3, .62)
    p.solid(m, 6, 'black', carbon(s), coat=.8)
    strip = [(330, 34, 8), (352, 26, 8), (392, 82, 14), (398, 116, 8), (372, 122, 8), (364, 90, 14)]
    p.shadow(s.mask(poly(strip, 7)), 2, 1, .6)
    p.solid(s.mask(poly(strip, 7)), 3, 'black')
    for i, (x, y) in enumerate(((347, 42), (361, 60), (372, 80), (380, 102))):
        p.solid(s.mask(ring(x, y, 9, 6.8)), 1.3, 'gun')
        p.put((.02, .022, .026), s.mask(circle(x, y, 6.8)))
    for at in ((70, 98), (74, 200), (412, 186)):
        p.shadow(s.mask(circle(*at, 47)), 3, 2, .7)
        hole = bezel(p, *at, 46, 39, 'satin', lip_w=2)
        cut(p, hole)
        p.inside(hole, 3, .5)
    p.shadow(s.mask(circle(cx, cy, 118)), 4, 2, .75)
    hole = bezel(p, cx, cy, 118, 104, 'chrome', lip_w=3)
    cut(p, hole)
    p.inside(hole, 5, .5)
    plate = poly([(340, 236, 4), (420, 236, 6), (412, 254, 6), (340, 254, 4)], 4)
    p.put((.015, .017, .021), s.mask(plate))
    for x, y in ((120, 40), (128, 244)):
        screw(p, x, y, 4.4, .3)
    return p


def wave():
    """Armoured display: a side box with the lights of the start, and one wide screen"""
    s = Sheet()
    p = Picture(s)
    body = [(10, 74, 10), (24, 52, 10), (70, 44, 6), (138, 40, 8), (160, 12, 8), (322, 12, 8), (344, 40, 8), (424, 44, 12), (462, 62, 14), (470, 84, 10), (470, 104, 4), (464, 112, 4), (464, 160, 4), (470, 168, 4), (470, 196, 12), (442, 232, 12),
            (396, 238, 6), (384, 224, 6), (298, 224, 8), (284, 246, 8), (198, 246, 8), (184, 224, 8), (98, 224, 6), (86, 238, 6), (44, 232, 14), (16, 210, 12), (10, 186, 8)]
    m = s.mask(poly(body, 8))
    p.shadow(m, 4.5, 3, .62)
    p.solid(m, 6.5, 'gun', soft=.3)
    p.put((0, 0, 0), m * .14)
    screen = [(76, 56, 6), (146, 52, 8), (168, 72, 0), (314, 72, 0), (336, 52, 8), (418, 54, 10), (450, 70, 10), (456, 90, 6), (452, 112, 4), (452, 160, 4), (456, 184, 6), (434, 212, 10), (304, 212, 6), (290, 234, 6), (192, 234, 6), (178, 212, 6), (84, 212, 8), (76, 200, 6)]
    side = [(20, 78, 8), (30, 62, 6), (66, 56, 6), (66, 214, 6), (46, 218, 10), (24, 204, 10), (20, 184, 6)]
    tab = [(158, 40, 4), (170, 19, 5), (312, 19, 5), (324, 40, 4), (308, 66, 5), (174, 66, 5)]
    gx, gy = s.grid()
    for q, r0 in ((screen, 6), (side, 6), (tab, 4)):
        g = s.mask(poly(q, r0))
        edge = s.mask(lambda c: (path(c, q, r0), c.set_line_width(4), c.stroke()))
        p.put((.01, .012, .016), np.clip(edge, 0, 1) * .9)
        p.put(ramp((gy - 20) / 210, [(0, (.030, .070, .078)), (1, (.012, .026, .032))]), g)
        p.inside(g, 3, .7)
    g = s.mask(poly(screen, 6))
    grid = np.maximum(np.clip(1 - np.abs((gx % 13) - 6.5) * Z * .5, 0, 1), np.clip(1 - np.abs((gy % 13) - 6.5) * Z * .5, 0, 1))
    p.put((.35, .85, .80), grid * g * .07)
    # Cuts and bolts of the armour
    for x in (52, 58, 64):
        p.put((0, 0, 0), s.mask(poly([(x, 49), (x + 3, 49), (x - 1, 54), (x - 4, 54)], .4)) * .7)
    for x in (396, 402, 408):
        p.put((0, 0, 0), s.mask(poly([(x, 219), (x + 3, 219), (x - 1, 229), (x - 4, 229)], .4)) * .7)
    for x, y in ((430, 222), (440, 54)):
        screw(p, x, y, 3.4, .4)
    return p


def tray(s, r0, r1, a0, a1, cx=240, cy=150):
    def d(c):
        c.set_line_width(r1 - r0)
        c.set_line_cap(cairo.LINE_CAP_ROUND)
        c.arc(cx, cy, (r0 + r1) / 2, math.radians(a0), math.radians(a1))
        c.stroke()
    return s.mask(d)


def sunk(p, q, r0, depth=2.4):
    """A window let into the housing"""
    s = p.s
    p.put((0, 0, 0), np.clip(s.mask(lambda c: (path(c, q, r0), c.set_line_width(2.4), c.stroke())), 0, 1) * .8)
    g = s.mask(poly(q, r0))
    y = s.grid()[1]
    top = min(v[1] for v in q)
    p.put(ramp((y - top) / 60, [(0, (.060, .066, .078)), (1, (.022, .025, .031))]), g)
    p.inside(g, depth, .8)


def vtwelve():
    """Three clocks under one hood of carbon, with a turned rim all round"""
    s = Sheet()
    p = Picture(s)
    half = [(240, 6), (176, 9, 30), (146, 34, 16), (70, 66, 60), (8, 150, 50), (14, 222, 50), (90, 252, 40), (170, 244, 30), (240, 266)]
    q = [v for v in half if v[0] != 240]
    q = q + mirror(q)
    m = np.maximum(s.mask(poly(q, 20)), s.mask(circle(240, 150, 116)))
    p.shadow(m, 4.5, 3, .62)
    p.solid(m, 4.5, 'satin', soft=.25)
    inner = s.mask(lambda c: (c.translate(240, 136), c.scale(.968, .945), c.translate(-240, -136), poly(q, 20)(c)))
    p.solid(inner, 5, 'black', carbon(s), coat=.85)
    p.inside(inner, 3, .55)
    p.put((.006, .007, .009), tray(s, 117.5, 133, 234, 306))
    p.inside(tray(s, 117.5, 133, 234, 306), 1.6, .9, .8)
    for q1 in ([(62, 104, 6), (92, 80, 6), (142, 66, 6), (128, 98, 8), (112, 106, 6)], [(136, 222, 6), (152, 236, 6), (112, 240, 6)]):
        sunk(p, q1, 5)
        sunk(p, mirror(q1), 5)
    for at in ((74, 172), (406, 172)):
        p.shadow(s.mask(circle(*at, 58)), 3.5, 2, .75)
        hole = bezel(p, *at, 57, 49, 'satin', lip_w=2.6)
        cut(p, hole)
        p.inside(hole, 3.6, .75)
    p.shadow(s.mask(circle(240, 150, 115)), 4.5, 2, .8)
    hole = bezel(p, 240, 150, 115, 101, 'satin', lip_w=3.4)
    cut(p, hole)
    p.inside(hole, 5.5, .6)
    return p


def tourer():
    """A silver clock on a carbon crown, and two small ones on its arms"""
    s = Sheet()
    p = Picture(s)
    arms = [(106, 92, 14), (150, 74, 10), (196, 220, 10), (150, 246, 16), (96, 214, 14)]
    m = np.maximum(np.maximum(s.mask(both(poly(arms, 10), poly(mirror(arms), 10))), tray(s, 100, 139, 214, 326)), s.mask(circle(240, 150, 117)))
    allm = np.maximum(m, np.maximum(s.mask(circle(58, 170, 47)), s.mask(circle(422, 170, 47))))
    p.shadow(allm, 4.5, 3, .62)
    p.solid(m, 5, 'black', carbon(s), coat=.85)
    slot = tray(s, 118.5, 133, 219, 321)
    p.put((.006, .007, .009), slot)
    p.inside(slot, 1.6, .9, .8)
    for x, y in ((122, 100), (358, 100)):
        p.put((0, 0, 0), blur(s.mask(circle(x, y, 10)), .6 * Z) * .8)
        p.solid(s.mask(circle(x, y, 8.6)), 3, 'satin')
        p.put((.03, .03, .035), s.mask(circle(x, y, 4)))
    for x, y in ((128, 226), (352, 226)):
        p.put((0, 0, 0), blur(s.mask(circle(x, y, 9)), .6 * Z) * .8)
        p.solid(s.mask(ring(x, y, 8, 5.2)), 1.4, 'gun')
        p.put((.02, .022, .026), s.mask(circle(x, y, 5.2)))
    for at in ((58, 170), (422, 170)):
        p.shadow(s.mask(circle(*at, 47)), 3, 2, .7)
        hole = bezel(p, *at, 47, 39.5, 'satin', lip_w=2.2)
        cut(p, hole)
        p.inside(hole, 3.2, .75)
    p.shadow(s.mask(circle(240, 150, 116)), 4.5, 2, .8)
    hole = bezel(p, 240, 150, 116, 101, 'satin', lip_w=3.4)
    cut(p, hole)
    p.inside(hole, 5.5, .55)
    return p


def track():
    s = Sheet()
    p = Picture(s)
    half = [(6, 214, 26), (14, 92, 26), (34, 56, 30), (134, 20, 12), (152, 24, 8), (164, 38, 8)]
    low = [(166, 246, 8), (152, 254, 8), (122, 264, 12), (24, 248, 26)]
    q = half + mirror(half) + mirror(low) + low
    m = s.mask(poly(q, 10))
    p.shadow(np.maximum(m, s.mask(poly([(150, 40), (166, 22, 8), (314, 22, 8), (330, 40)], 8))), 4.5, 3, .62)
    p.solid(s.mask(poly([(148, 46), (164, 21, 8), (316, 21, 8), (332, 46)], 8)), 5, 'black')
    p.solid(m, 5.5, 'satin', soft=.28)
    mid = s.mask(lambda c: (c.translate(240, 144), c.scale(.968, .945), c.translate(-240, -144), poly(q, 10)(c)))
    p.solid(mid, 9, 'gun', soft=.35)
    glass = s.mask(lambda c: (c.translate(240, 144), c.scale(.915, .855), c.translate(-240, -144), poly(q, 12)(c)))
    gx, gy = s.grid()
    r = np.hypot((gx - 240) / 230, (gy - 150) / 120)
    p.put(ramp(r, [(0, (.036, .064, .092)), (.7, (.020, .034, .050)), (1.1, (.010, .016, .025))]), glass)
    p.inside(glass, 5, .85)
    p.put((1, 1, 1), glass * s.mask(poly([(20, 20), (290, 20), (210, 260), (20, 260)])) * np.interp(gy, [40, 240], [.065, .01]).astype(np.float32))
    # The round frame of the gear stands on the screen
    p.shadow(s.mask(circle(240, 190, 47)), 5, 3, .8)
    p.solid(s.mask(ring(240, 190, 47, 37)), 4.5, 'black', carbon(s, 2.0), coat=.9)
    turned(p, 240, 190, 47.5, 45, 'gun')
    turned(p, 240, 190, 38.5, 36, 'gun')
    p.put((.010, .017, .026), s.mask(circle(240, 190, 36)))
    p.inside(s.mask(circle(240, 190, 36)), 3, .8)
    return p


def angular():
    s = Sheet()
    p = Picture(s)
    half = [(4, 136, 3), (32, 70, 5), (150, 14, 5), (160, 8, 4)]
    low = [(170, 246, 4), (152, 262, 5), (120, 266, 5), (34, 208, 6)]
    q = half + mirror(half) + mirror(low) + low
    m = s.mask(poly(q, 4))
    p.shadow(m, 4.5, 3, .62)
    p.solid(m, 4, 'black', carbon(s, 2.5), coat=.95)
    ring_in = [(20, 138, 3), (44, 82, 4), (152, 34, 4), (162, 48, 4)]
    low_in = [(178, 234, 4), (150, 244, 4), (124, 250, 4), (44, 198, 5)]
    g = ring_in + mirror(ring_in) + mirror(low_in) + low_in
    p.put((0, 0, 0), s.mask(lambda c: (path(c, g, 4), c.set_line_width(5), c.stroke())) * .75)
    glass = s.mask(poly(g, 4))
    gx, gy = s.grid()
    r = np.hypot((gx - 240) / 220, (gy - 140) / 110)
    p.put(ramp(r, [(0, (.034, .058, .084)), (.7, (.018, .028, .042)), (1.1, (.008, .012, .020))]), glass)
    # A floor of lines that runs away
    floor = np.zeros_like(m)
    for k in range(-14, 15):
        floor = np.maximum(floor, np.clip(1 - np.abs((gx - 240) - k * (gy - 120) * .20) * Z * .4, 0, 1))
    for k in range(1, 9):
        floor = np.maximum(floor, np.clip(1 - np.abs(gy - (166 + 72 * (k / 8) ** 1.7)) * Z * .45, 0, 1))
    p.put((.30, .75, 1), floor * glass * np.clip((gy - 165) / 70, 0, 1) * np.clip(1 - np.abs(gx - 240) / 130, 0, 1) * .34)
    p.inside(glass, 4.5, .85)
    visor = [(146, 18, 4), (166, 11, 4), (314, 11, 4), (334, 18, 4), (312, 44, 4), (168, 44, 4)]
    p.solid(s.mask(poly(visor, 4)), 4, 'black')
    sunk(p, [(164, 20, 4), (316, 20, 4), (304, 37, 4), (176, 37, 4)], 4, 1.8)
    for sgn in (0, 1):
        v = [(124, 238, 3), (150, 230, 3), (166, 240, 3), (140, 249, 3)]
        p.solid(s.mask(poly(mirror(v) if sgn else v, 3)), 2.5, 'black')
    for x in (145, 335):
        screw(p, x, 239.5, 3.6, .2)
    return p


# ---- Loose parts: grey ones take the colour the player chose -------------------------------------------------------------
def tile(w, h, draw):
    """`draw(sheet, picture)` in units of one pixel of the final picture"""
    s = Sheet(w, h, SS)
    p = Picture(s)
    draw(s, p)
    return p.image()


def white(mask_draw, r=0.0, k=1.0):
    def d(s, p):
        p.put((1, 1, 1), blur(s.mask(mask_draw), r * s.z) * k)
    return d


def face(kind):
    def d(s, p):
        n = s.w / s.z
        x, y = s.grid()
        rr = np.hypot(x - n / 2, y - n / 2) / (n / 2)
        lum = np.interp(rr, [0, .75, 1], [1.0, .93, .72]).astype(np.float32)
        lum *= np.interp(y / n, [0, .4, 1], [.90, 1, 1.0]).astype(np.float32)
        if kind == 'carbon':
            lum = lum * (carbon(s, 5.2)[..., 1] / .13) * .93
        elif kind == 'worn':
            lum = lum * (1 + grain(s, .018, .8) + blur(grain(s, 1, 1), 26) * .35)
        else:
            lum = lum * (1 + grain(s, .008, .6))
        # Turned groove a little inside the edge
        lum = lum * (1 - .16 * np.exp(-((rr - .965) / .010) ** 2) + .10 * np.exp(-((rr - .945) / .008) ** 2))
        p.put(np.repeat(np.clip(lum, 0, 1)[..., None], 3, -1), s.mask(circle(n / 2, n / 2, n / 2 - 1)))
    return d


def needle(s, p):
    w, h = s.w / s.z, s.h / s.z
    m = s.mask(poly([(3, h * .5 - 7.5, 2), (w - 4, h * .5 - 2.2, 1), (w - 4, h * .5 + 2.2, 1), (3, h * .5 + 7.5, 2)], 1.5))
    y = s.grid()[1] - h * .5
    p.put(ramp(y, [(-7, (1, 1, 1)), (-.6, (.93, .93, .93)), (.6, (.70, .70, .70)), (7, (.56, .56, .56))]), m)


def hub(kind):
    def d(s, p):
        n = s.w / s.z
        p.shadow(s.mask(circle(n / 2, n / 2, n * .40)), 4, 3, .75)
        m = s.mask(circle(n / 2, n / 2, n * .40))
        p.solid(m, n * (.15 if kind != 'chrome' else .30), kind, soft=1.4)
        if kind == 'chrome':
            p.solid(s.mask(circle(n / 2, n / 2, n * .17)), n * .06, 'satin', soft=1)
        else:
            x, y = s.grid()
            p.put((1, 1, 1), np.clip(1 - np.hypot((x - n * .43) / (n * .22), (y - n * .37) / (n * .14)), 0, 1) * .10)
    return d


def led(on, shape):
    def d(s, p):
        w, h = s.w / s.z, s.h / s.z
        x, y = s.grid()
        m = s.mask(circle(w / 2, h / 2, w * .42) if shape == 'round' else poly(box(w * .10, h * .10, w * .80, h * .80), h * .16))
        r = np.hypot((x - w / 2) / (w * .42), (y - h / 2) / (h * .42))
        if on:
            lum = np.interp(r, [0, .45, 1, 1.4], [1, .97, .66, .5]).astype(np.float32)
        else:
            lum = np.interp(r, [0, .6, 1], [.17, .20, .12]).astype(np.float32)
        p.put(np.repeat(lum[..., None], 3, -1), m)
        if on:
            p.put((1, 1, 1), np.clip(1.1 - r * 1.9, 0, 1) * .85 * m)
        # Light caught by the lens
        p.put((1, 1, 1), np.clip(1 - np.hypot((x - w * .38) / (w * .20), (y - h * .30) / (h * .12)), 0, 1) * m * (.55 if on else .30))
    return d


def lens(s, p):
    """Big red lamp: fluted glass with a lamp behind"""
    n = s.w / s.z
    x, y = s.grid()
    r = np.hypot(x - n / 2, y - n / 2) / (n * .47)
    a = np.arctan2(y - n / 2, x - n / 2)
    lum = np.interp(r, [0, .5, .9, 1], [.92, .80, .58, .40]).astype(np.float32)
    lum *= 1 + .07 * np.cos(r * 58) + .05 * np.cos(a * 36) * np.clip(r * 2 - .5, 0, 1)
    p.put(np.repeat(np.clip(lum, 0, 1)[..., None], 3, -1), s.mask(circle(n / 2, n / 2, n * .47)))
    p.put((1, 1, 1), np.clip(1 - np.hypot((x - n * .40) / (n * .30), (y - n * .22) / (n * .12)), 0, 1) * .5)


def dots(s, p):
    n = s.w / s.z
    for i in range(8):
        a = (i + .5) * math.pi / 4
        p.put((1, 1, 1), s.mask(circle(n / 2 + math.cos(a) * n * .34, n / 2 + math.sin(a) * n * .34, n * .052)))


def window(kind):
    """A small display let into the dial (stretched: the corners stay)"""
    def d(s, p):
        w, h = s.w / s.z, s.h / s.z
        m = s.mask(poly(box(3, 3, w - 6, h - 6), 9))
        p.shadow(m, 1.6, 1, .5)
        p.solid(m, 4, 'gun' if kind != 'drum' else 'black', soft=.8)
        i = s.mask(poly(box(7, 7, w - 14, h - 14), 6))
        y = s.grid()[1] / h
        if kind == 'drum':
            p.put(ramp(y, [(0, (.30, .19, .07)), (.3, (.90, .64, .30)), (.5, (1, .78, .42)), (.7, (.90, .64, .30)), (1, (.30, .19, .07))]), i)
        else:
            p.put(ramp(y, [(0, (.075, .083, .098)), (.5, (.030, .034, .042)), (1, (.040, .045, .055))]), i)
        p.inside(i, 3, .7)
    return d


def glass_round(s, p):
    n = s.w / s.z
    x, y = s.grid()
    m = s.mask(circle(n / 2, n / 2, n / 2 - 2))
    # The sky seen in it: a crescent at the top left, and a faint one opposite
    a = blur(s.mask(circle(n * .46, n * .38, n * .52)) * (1 - s.mask(circle(n * .56, n * .66, n * .60))), 5)
    p.put((1, 1, 1), a * m * np.interp(y / n, [0, .45], [.26, .04]))
    b = s.mask(circle(n / 2, n / 2, n * .485)) * (1 - s.mask(circle(n * .47, n * .46, n * .485)))
    p.put((.8, .9, 1), blur(b, 4) * .20 * m)


def glass_flat(s, p):
    w, h = s.w / s.z, s.h / s.z
    m = s.mask(poly([(0, 0), (w * .62, 0), (w * .34, h), (0, h)], 0))
    x, y = s.grid()
    p.put((1, 1, 1), blur(m, .6) * np.interp(y / h, [0, 1], [.085, .015]).astype(np.float32))


def pane(s, p):
    """The thin glass of a head-up display: almost nothing, and an edge that catches the light"""
    w, h = s.w / s.z, s.h / s.z
    q = [(20, 5, 20), (w - 20, 5, 20), (w - 5, h * .5, 60), (w - 30, h - 5, 24), (30, h - 5, 24), (5, h * .5, 60)]
    m = s.mask(poly(q, 20))
    y = s.grid()[1] / h
    x = s.grid()[0] / w
    p.put((.55, .55, .55), m * np.interp(y, [0, .3, 1], [.17, .07, .12]).astype(np.float32))
    p.put((1, 1, 1), s.mask(lambda c: (path(c, q, 20), c.set_line_width(1.6), c.stroke())) * np.interp(y, [0, .12, .6, 1], [.62, .34, .12, .30]).astype(np.float32))
    band = np.clip(1 - np.abs(x - .30 + y * .16) / .055, 0, 1) + .6 * np.clip(1 - np.abs(x - .40 + y * .16) / .018, 0, 1)
    p.put((1, 1, 1), blur(band.astype(np.float32), 4) * m * .050)


def telltale(s, p):
    """Smoked window of the warning lights"""
    w, h = s.w / s.z, s.h / s.z
    m = s.mask(poly(box(4, 4, w - 8, h - 8), 11))
    p.shadow(m, 2.5, 1.5, .7)
    p.solid(m, 4.5, 'black', soft=.9)
    i = s.mask(poly(box(9, 9, w - 18, h - 18), 7))
    y = s.grid()[1] / h
    p.put(ramp(y, [(0, (.055, .058, .065)), (.5, (.020, .021, .025)), (1, (.030, .032, .037))]), i)
    p.inside(i, 3, .8)
    p.put((1, 1, 1), i * np.interp(y, [0, .42, .44, 1], [.10, .045, .0, 0]).astype(np.float32))


def icon(name):
    def d(c):
        c.set_line_width(5)
        c.set_line_join(cairo.LINE_JOIN_ROUND)
        c.set_line_cap(cairo.LINE_CAP_ROUND)
        if name == 'flame':
            c.set_fill_rule(cairo.FILL_RULE_EVEN_ODD)
            c.move_to(38, 5)
            c.curve_to(42, 20, 60, 28, 60, 46)
            c.curve_to(60, 60, 50, 68, 36, 68)
            c.curve_to(22, 68, 12, 60, 12, 46)
            c.curve_to(12, 36, 20, 30, 23, 21)
            c.curve_to(27, 26, 29, 30, 30, 33)
            c.curve_to(36, 26, 39, 16, 38, 5)
            c.close_path()
            c.move_to(37, 36)
            c.curve_to(39, 45, 48, 47, 47, 55)
            c.curve_to(46, 61, 42, 64, 36, 64)
            c.curve_to(30, 64, 25, 61, 25, 55)
            c.curve_to(25, 48, 35, 46, 37, 36)
            c.close_path()
            c.fill()
        elif name == 'turbo':
            c.arc(34, 40, 24, 0, math.tau)
            c.stroke()
            c.move_to(34, 16)
            c.line_to(66, 16)
            c.line_to(66, 30)
            c.line_to(56, 30)
            c.stroke()
            for i in range(6):
                a = i * math.pi / 3
                c.move_to(34 + math.cos(a) * 5, 40 + math.sin(a) * 5)
                c.curve_to(34 + math.cos(a + .2) * 10, 40 + math.sin(a + .2) * 10, 34 + math.cos(a + .6) * 14, 40 + math.sin(a + .6) * 14, 34 + math.cos(a + .9) * 16, 40 + math.sin(a + .9) * 16)
                c.stroke()
        elif name == 'heat':
            c.set_line_width(4.6)
            c.arc(36, 48, 11, -.9, math.pi + .9)
            c.line_to(29, 14)
            c.arc(36, 14, 7, math.pi, 0)
            c.close_path()
            c.stroke()
            c.arc(36, 48, 6, 0, math.tau)
            c.fill()
            c.move_to(36, 46)
            c.line_to(36, 26)
            c.stroke()
            for y in (16, 26, 36):
                c.move_to(52, y)
                c.line_to(60, y)
                c.stroke()
        elif name == 'tyre':
            c.arc(36, 36, 28, 0, math.tau)
            c.stroke()
            c.set_line_width(4)
            c.arc(36, 36, 16, 0, math.tau)
            c.stroke()
            for i in range(5):
                a = i * math.tau / 5 - math.pi / 2
                c.move_to(36 + math.cos(a) * 4, 36 + math.sin(a) * 4)
                c.line_to(36 + math.cos(a) * 16, 36 + math.sin(a) * 16)
                c.stroke()
        elif name == 'clutch':
            c.arc(36, 36, 28, 0, math.tau)
            c.stroke()
            c.arc(36, 36, 9, 0, math.tau)
            c.stroke()
            for i in range(4):
                a = i * math.pi / 2 + .78
                c.arc(36 + math.cos(a) * 19, 36 + math.sin(a) * 19, 3.4, 0, math.tau)
                c.fill()
        elif name == 'warn':
            c.move_to(36, 9)
            c.line_to(65, 60)
            c.line_to(7, 60)
            c.close_path()
            c.stroke()
            c.move_to(36, 28)
            c.line_to(36, 42)
            c.stroke()
            c.arc(36, 51, 3, 0, math.tau)
            c.fill()
        elif name == 'reticle':
            c.set_line_width(2.6)
            c.save()
            c.translate(36, 36)
            c.scale(1, .52)
            for r, a0, a1 in ((32, .5, 2.6), (32, 3.6, 5.8), (22, 0, math.tau)):
                c.new_sub_path()
                c.arc(0, 0, r, a0, a1)
            c.restore()
            c.stroke()
            for q in ((0, 36, 20, 36), (52, 36, 72, 36), (36, 14, 36, 26), (36, 46, 36, 58)):
                c.move_to(*q[:2])
                c.line_to(*q[2:])
            c.stroke()
            c.arc(36, 36, 4, 0, math.tau)
            c.fill()
    return d


def noise(w, h, cell, seed):
    """Smooth random field that repeats to the sides"""
    g = np.random.default_rng(seed).standard_normal((h // cell + 3, w // cell)).astype(np.float32)
    g = np.concatenate([g, g[:, :2]], 1)
    x = np.arange(w, dtype=np.float32) / cell
    y = np.arange(h, dtype=np.float32) / cell
    mx, my = np.meshgrid(x % (w // cell), y)
    return cv2.remap(g, mx, my, cv2.INTER_CUBIC, borderMode=cv2.BORDER_REPLICATE)


def fire(seed):
    """Tongues of fire that leave a ring and lean to one side. White: the colour is chosen in the game"""
    def d(s, p):
        n = s.w / s.z
        x, y = s.grid()
        rr = np.hypot(x - n / 2, y - n / 2) / (n / 2)
        a = np.arctan2(y - n / 2, x - n / 2) / math.tau
        up = np.clip((rr - .70) / .30, 0, 1)
        W0 = 1024
        field = sum(noise(W0, 512, c, seed + i) * k for i, (c, k) in enumerate(((128, .55), (64, .42), (32, .26), (16, .14))))
        u = ((a - up * .085) % 1.0) * W0
        v = np.clip(up * 210 + 20, 0, 511)
        f = cv2.remap(np.concatenate([field, field[:, :8]], 1), u.astype(np.float32), v.astype(np.float32), cv2.INTER_LINEAR)
        lum = np.clip(.62 + f * .42 - up * 1.02, 0, 1) * np.clip((rr - .665) / .04, 0, 1)
        core = np.exp(-((rr - .705) / .016) ** 2)
        p.put((1, 1, 1), np.clip(lum ** 1.35 * 1.25 + core * .8, 0, 1) * (rr < .995))
    return d


def piston(s, p):
    w, h = s.w / s.z, s.h / s.z
    x, y = s.grid()
    t = (x - w / 2) / (w * .46)
    steel = ramp(np.clip(t, -1, 1), [(-1, (.16, .17, .19)), (-.72, (.46, .48, .52)), (-.45, (.86, .88, .91)), (-.15, (.62, .64, .68)), (.25, (.40, .42, .46)), (.62, (.66, .68, .72)), (.85, (.30, .32, .35)), (1, (.12, .13, .15))])
    body = [(w * .04, h * .12), (w * .96, h * .12), (w * .96, h * .60), (w * .90, h * .96, 5), (w * .70, h * .96, 5), (w * .64, h * .80, 6), (w * .36, h * .80, 6), (w * .30, h * .96, 5), (w * .10, h * .96, 5), (w * .04, h * .60)]
    m = s.mask(poly(body, 2))
    p.shadow(m, 3, 2, .6)
    p.put(steel, m)
    # Grooves of the three rings
    for k in (.20, .28, .36):
        p.put((.03, .03, .035), m * np.clip(1 - np.abs(y - h * k - (1 - t * t) * 3) / 2.0, 0, 1) * .95)
        p.put((1, 1, 1), m * np.clip(1 - np.abs(y - h * k - 3.2 - (1 - t * t) * 3) / 1.0, 0, 1) * .35)

    def crown(c):
        c.save()
        c.translate(w / 2, h * .12)
        c.scale(1, .20)
        c.arc(0, 0, w * .46, 0, math.tau)
        c.restore()
        c.fill()
    top = s.mask(crown)
    p.put(ramp(np.clip(t * .6 + (y - h * .12) / 14, -1, 1), [(-1, (.62, .64, .68)), (0, (.84, .86, .89)), (1, (.97, .98, 1))]), top)
    q = [(w * .28, h * .44, 5), (w * .72, h * .44, 5), (w * .82, h * .56, 5), (w * .82, h * .72, 5), (w * .72, h * .84, 5), (w * .28, h * .84, 5), (w * .18, h * .72, 5), (w * .18, h * .56, 5)]
    plate = s.mask(poly(q, 4))
    p.solid(plate, 4, 'gun', soft=.8)
    p.put((.05, .035, .03), s.mask(lambda c: (c.translate(w / 2, h * .64), c.scale(.86, .82), c.translate(-w / 2, -h * .64), poly(q, 4)(c))))


def vessel(kind, layer):
    """Something transparent with a liquid in it: 'back' is the glass, 'fill' the shape the liquid takes, 'front' the shine on top"""
    def d(s, p):
        w, h = s.w / s.z, s.h / s.z
        x, y = s.grid()
        if kind == 'bottle':
            q = [(w * .34, h * .04, 3), (w * .66, h * .04, 3), (w * .66, h * .14, 2), (w * .60, h * .16, 2), (w * .60, h * .22, 4), (w * .94, h * .34, 12), (w * .94, h * .96, 10), (w * .06, h * .96, 10), (w * .06, h * .34, 12), (w * .40, h * .22, 4), (w * .40, h * .16, 2), (w * .34, h * .14, 2)]
        elif kind == 'tank':
            q = [(w * .10, h * .10, 16), (w * .90, h * .10, 16), (w * .90, h * .92, 16), (w * .10, h * .92, 16)]
        else:
            q = [(w * .12, h * .20, 4), (w * .86, h * .20, 4), (w * .86, h * .80, 4), (w * .12, h * .80, 4)]
        m = s.mask(poly(q, 3))
        rim = s.mask(lambda c: (path(c, q, 3), c.set_line_width(2.6), c.stroke()))
        if layer == 'fill':
            p.put((1, 1, 1), s.mask(lambda c: (c.translate(w / 2, h / 2), c.scale(.93, .965) if kind != 'syringe' else c.scale(.985, .90), c.translate(-w / 2, -h / 2), poly(q, 3)(c))))
            return
        if layer == 'back':
            p.put((.06, .065, .075), m * .72)
            if kind != 'bottle':
                caps = [box(w * .02, h * .08, w * .10, h * .84), box(w * .86, h * .08, w * .10, h * .84), box(w * .96, h * .44, w * .04, h * .12)] if kind == 'syringe' else [box(w * .32, 1, w * .36, h * .09), box(w * .86, h * .24, w * .12, h * .06), box(w * .86, h * .72, w * .12, h * .06)]
                for c0 in caps:
                    p.solid(s.mask(poly(c0, 2.5)), 4, 'satin', soft=.8)
            return
        p.put((1, 1, 1), rim * .80)
        if kind == 'syringe':
            p.put((1, 1, 1), m * np.clip(1 - np.abs(y - h * .33) / (h * .07), 0, 1) * .55)
        else:
            p.put((1, 1, 1), m * np.clip(1 - np.abs(x - w * .24) / (w * .06), 0, 1) * np.clip((y - h * .30) / 14, 0, 1) * np.clip((h * .90 - y) / 14, 0, 1) * .50)
            p.put((1, 1, 1), m * np.clip(1 - np.abs(x - w * .82) / (w * .03), 0, 1) * np.clip((y - h * .36) / 14, 0, 1) * np.clip((h * .86 - y) / 14, 0, 1) * .30)
    return d


def facets(outer, inner, lights, joined=True):
    """Cut crystal: every face takes the light its own way"""
    def d(s, p):
        w, h = s.w / s.z, s.h / s.z
        at = lambda q: (q[0] * w, q[1] * h)
        o, i = [at(q) for q in outer], [at(q) for q in inner]
        gx, gy = s.grid()
        n = len(o)
        for k in range(n):
            j = (k + 1) % n
            f = s.mask(poly([o[k], o[j], i[j % len(i)], i[k % len(i)]] if len(i) == n else [o[k], o[j], i[0]], .1))
            fade = .72 + .28 * np.sin(gx * .10 + gy * .07 + k * 1.9)
            p.put((1, 1, 1), f * lights[k % len(lights)] * fade)
        if len(i) == n:
            p.put((1, 1, 1), s.mask(poly(i, .1)) * np.interp((gx + gy) / (w + h), [.2, .45, .5, .8], [.30, .14, .20, .08]).astype(np.float32))

        def lines(c):
            path(c, o, .1)
            if len(i) == n:
                path(c, i, .1)
            for k in range(n):
                c.move_to(*o[k])
                c.line_to(*i[k % len(i)])
            c.set_line_width(1.5)
            c.set_line_join(cairo.LINE_JOIN_ROUND)
            c.stroke()
        e = s.mask(lines)
        p.put((1, 1, 1), np.clip(blur(e, 3.4) * 1.1, 0, 1) * .55)
        p.put((1, 1, 1), e * .92)
    return d


OCTA = ([(.5, .02), (.84, .22), (.98, .50), (.84, .72), (.5, .98), (.16, .72), (.02, .50), (.16, .22)], [(.5, .10), (.70, .40), (.76, .52), (.70, .62), (.5, .66), (.30, .62), (.24, .52), (.30, .40)], (.42, .16, .30, .12, .24, .34, .14, .26))
HEXA = ([(.5, .03), (.91, .265), (.91, .735), (.5, .97), (.09, .735), (.09, .265)], [(.5, .19), (.77, .345), (.77, .655), (.5, .81), (.23, .655), (.23, .345)], (.62, .30, .16, .38, .22, .50))
WEDGE = ([(.26, .03), (.74, .03), (.98, .80), (.90, .97), (.10, .97), (.02, .80)], [(.30, .10), (.70, .10), (.88, .78), (.84, .88), (.16, .88), (.12, .78)], (.55, .20, .34, .28, .34, .30))


def slick(s, p):
    """A drag tyre seen from the corner, in line and light"""
    w, h = s.w / s.z, s.h / s.z

    def oval(cx, cy, rx, ry):
        def d(c):
            c.save()
            c.translate(cx * w, cy * h)
            c.scale(rx * w, ry * h)
            c.new_sub_path()
            c.arc(0, 0, 1, 0, math.tau)
            c.restore()
        return d
    front, back, hole, deep = oval(.62, .5, .32, .46), oval(.36, .5, .32, .46), oval(.62, .5, .17, .27), oval(.55, .5, .15, .245)
    body = np.maximum(np.maximum(s.mask(lambda c: (front(c), c.fill())), s.mask(lambda c: (back(c), c.fill()))), s.mask(poly(box(.36 * w, .04 * h, .26 * w, .92 * h))))
    ho = s.mask(lambda c: (hole(c), c.fill()))
    p.put((.30, .30, .30), body * (1 - ho) * .55)
    face_on = s.mask(lambda c: (front(c), c.fill()))
    tread = body * (1 - face_on)
    x, y = s.grid()
    a = np.arctan2((y - h * .5) / (.46 * h), (x - w * .36) / (.32 * w))
    bars = (np.sin(a * 34 + x * .22) > .1).astype(np.float32)
    p.put((1, 1, 1), blur(bars, .7) * tread * .60)
    lines = s.mask(lambda c: (front(c), hole(c), c.set_line_width(2.4), c.stroke()))
    p.put((1, 1, 1), lines * .95)
    p.put((1, 1, 1), s.mask(lambda c: (deep(c), c.set_line_width(1.6), c.stroke())) * ho * .7)
    p.put((1, 1, 1), s.mask(lambda c: (oval(.62, .5, .245, .365)(c), c.set_line_width(1.2), c.stroke())) * .5)
    rim = np.clip(blur(body, .5) - s.mask(lambda c: (c.translate(w * .49, h * .5), c.scale(.965, .97), c.translate(-w * .49, -h * .5), back(c), front(c), c.fill())), 0, 1)
    p.put((1, 1, 1), rim * .8)


def chevron(s, p):
    w, h = s.w / s.z, s.h / s.z
    for k, a in ((0, 1.0), (1, .8), (2, .6)):
        y = 4 + k * h * .26
        p.put((1, 1, 1), s.mask(poly([(6, y), (w / 2, y + h * .20), (w - 6, y), (w - 6, y + h * .17), (w / 2, y + h * .37), (6, y + h * .17)], .6)) * a)


# ---- Digits ------------------------------------------------------------------------------------------------------------
FONTS = {'text': (46, ''.join(chr(c) for c in range(33, 127)) + 'ÁÂÃÇÉÊÍÓÔÕÚáâãçéêíóôõúº°'), 'speed': (88, '0123456789N.,-'), 'wide': (74, '0123456789N.-xKMHRP'), 'italic': (62, '0123456789N.-xRPM'),
         'muscle': (62, '0123456789N.-xRPM'), 'seg': (84, '0123456789-.')}


def letters(name):
    size, chars = FONTS[name]
    f = ImageFont.truetype(os.path.join(ROOT, 'tools/hud/fonts', name + '.ttf'), size)
    fat = 2 if name == 'wide' else 0
    out = []
    for ch in chars:
        x0, y0, x1, y1 = f.getbbox(ch, stroke_width=fat)
        im = Image.new('L', (x1 - x0 + 4, y1 - y0 + 4), 0)
        ImageDraw.Draw(im).text((2 - x0, 2 - y0), ch, font=f, fill=255, stroke_width=fat)
        out.append((ch, np.array(im), x0 - 2, y0 - 2, f.getlength(ch) + fat))
    top = min(o[3] + 2 for o in out if o[0] == '0')
    bottom = max(o[3] - 2 + o[1].shape[0] for o in out if o[0] == '0')
    return out, top, bottom - top


class Packer:
    def __init__(self, w, h, pad):
        self.rows, self.w, self.h, self.pad = [], w, h, pad

    def add(self, w, h):
        """The tallest go first, so whatever comes next fits in a row that is already there or opens one"""
        w, h = w + self.pad, h + self.pad
        # Inside a row, short pictures pile up in columns
        for row in self.rows:
            for col in row[3]:
                if col[1] >= w and row[1] - col[2] >= h:
                    y = row[0] + col[2]
                    col[2] += h
                    return col[0] + self.pad // 2, y + self.pad // 2
            if row[1] >= h and self.w - row[2] >= w:
                row[3].append([row[2], w, h])
                x = row[2]
                row[2] += w
                return x + self.pad // 2, row[0] + self.pad // 2
        y = sum(r[1] for r in self.rows)
        assert y + h <= self.h, 'the sheet is full'
        self.rows.append([y, h, w, [[0, w, h]]])
        return self.pad // 2, y + self.pad // 2


def spread(rgba):
    """Colour under the transparent pixels too, so the smaller versions have no dark edge"""
    a = rgba[..., 3]
    m = (a < 3).astype(np.uint8)
    if m.any() and not m.all():
        k = blur((a > 2).astype(np.float32), 3)
        c = np.dstack([blur(rgba[..., i].astype(np.float32) * (a > 2), 3) for i in range(3)]) / np.maximum(k, 1e-3)[..., None]
        rgba[..., :3] = np.where((m > 0)[..., None] & (k > 1e-3)[..., None], np.clip(c, 0, 255), rgba[..., :3]).astype(np.uint8)
    return rgba


def main():
    where = {'canvas': [W, H], 'cases': {}, 'parts': {}, 'fonts': {}}
    cases = np.zeros((2048, 2048, 4), np.uint8)
    all_cases = {'prodrag': lambda: pods('satin', 1, True), 'performance': performance, 'race': lambda: dash('race'), 'neo': neo, 'muscle': lambda: pods('chrome', -1, False), 'tuner': tuner, 'lcd': lambda: dash('lcd'), 'hyper': hyper}
    more = {'vtwelve': vtwelve, 'tourer': tourer, 'track': track, 'angular': angular}
    second = np.zeros((1024, 2048, 4), np.uint8)
    for i, (name, make) in enumerate(more.items()):
        im = make().image()
        x, y = 20 + (i % 2) * 1014, 2 + (i // 2) * 510
        second[y:y + im.shape[0], x:x + im.shape[1]] = im
        where['cases'][name] = [x, y, im.shape[1], im.shape[0], 2]
    Image.fromarray(spread(second)).save(os.path.join(ROOT, 'data/assets/hud_cases_2.png'))
    for i, (name, make) in enumerate(all_cases.items()):
        im = make().image()
        x, y = 20 + (i % 2) * 1014, 2 + (i // 2) * 510
        cases[y:y + im.shape[0], x:x + im.shape[1]] = im
        where['cases'][name] = [x, y, im.shape[1], im.shape[0]]
    Image.fromarray(spread(cases)).save(os.path.join(ROOT, 'data/assets/hud_cases.png'))

    parts = np.zeros((2048, 2048, 4), np.uint8)
    pack = Packer(2048, 2048, 12)
    waiting = []

    def place(im, use):
        waiting.append((im, use))

    def settle():
        for im, use in sorted(waiting, key=lambda q: (-q[0].shape[0], -q[0].shape[1])):
            x, y = pack.add(im.shape[1], im.shape[0])
            parts[y:y + im.shape[0], x:x + im.shape[1]] = im
            use([x, y, im.shape[1], im.shape[0]])

    # The ninth housing does not fit with the others
    place(wave().image(), lambda r: where['cases'].__setitem__('wave', r + [1]))
    small = {'face': (420, 420, face('plain')), 'carbon': (420, 420, face('carbon')), 'worn': (420, 420, face('worn')), 'glass': (420, 420, glass_round), 'pane': (640, 360, pane), 'sheen': (420, 240, glass_flat),
             'needle': (300, 24, needle), 'shade': (300, 36, white(poly([(8, 11, 2), (290, 16, 1), (290, 20, 1), (8, 25, 2)], 2), 2.4)), 'hub': (96, 96, hub('black')), 'chromehub': (96, 96, hub('chrome')),
             'led': (48, 48, led(True, 'round')), 'ledoff': (48, 48, led(False, 'round')), 'cell': (44, 32, led(True, 'square')), 'celloff': (44, 32, led(False, 'square')), 'lens': (144, 144, lens), 'dots': (144, 144, dots),
             'window': (96, 64, window('dark')), 'drum': (48, 60, window('drum')), 'telltale': (150, 72, telltale), 'px': (32, 32, white(poly(box(3, 3, 26, 26), 1.0), .5)), 'round': (32, 32, white(poly(box(2, 2, 28, 28), 9))), 'disc': (64, 64, white(circle(32, 32, 30))),
             'bloom': (128, 128, lambda s, p: p.put((1, 1, 1), np.clip(1 - np.hypot(s.grid()[0] - 64, s.grid()[1] - 64) / 62, 0, 1) ** 2.2))}
    for n in ('flame', 'turbo', 'heat', 'tyre', 'clutch', 'warn', 'reticle'):
        small[n] = (72, 72, white(icon(n)))
    small.update({'fire1': (400, 400, fire(3)), 'fire2': (400, 400, fire(11)), 'piston': (132, 140, piston), 'octa': (190, 236, facets(*OCTA)), 'hexa': (180, 200, facets(*HEXA)), 'wedge': (216, 150, facets(*WEDGE)), 'slick': (124, 130, slick), 'chevron': (72, 60, chevron)})
    for k, size in (('bottle', (76, 140)), ('tank', (80, 170)), ('syringe', (250, 56))):
        for layer in ('back', 'fill', 'front'):
            small[k + layer] = (*size, vessel(k, layer))
    for name, (w, h, draw) in small.items():
        place(tile(w, h, draw), lambda r, name=name: where['parts'].__setitem__(name, r))

    def gray(a):
        return np.dstack([np.full(a.shape + (3,), 255, np.uint8), a])

    for name in FONTS:
        glyphs, top, tall = letters(name)
        table = {}
        for ch, a, ox, oy, adv in glyphs:
            # The light round the lit ones: a blurred copy at half the size
            g = cv2.copyMakeBorder(a, 24, 24, 24, 24, cv2.BORDER_CONSTANT, value=0)
            g = cv2.resize(g, ((g.shape[1] + 1) // 2, (g.shape[0] + 1) // 2), interpolation=cv2.INTER_AREA).astype(np.float32)
            g = np.clip(blur(g, 4.2) * 1.5, 0, 255).astype(np.uint8)
            row = table[ch] = [0] * 4 + [round(ox, 2), round(oy - top, 2), round(adv, 2)] + [0] * 4
            place(gray(a), lambda r, row=row: row.__setitem__(slice(0, 4), r))
            if name != 'text' or ch.isdigit() or ch.isupper():
                place(gray(g), lambda r, row=row: row.__setitem__(slice(7, 11), r))
        where['fonts'][name] = {'tall': tall, 'glyphs': table}
    settle()
    Image.fromarray(spread(parts)).save(os.path.join(ROOT, 'data/assets/hud_parts.png'))
    with open(os.path.join(ROOT, 'data/hud.json'), 'w', encoding='utf-8') as f:
        json.dump(where, f, ensure_ascii=False, separators=(',', ':'))
    print('rows used', sum(r[1] for r in pack.rows))


if __name__ == '__main__':
    main()
