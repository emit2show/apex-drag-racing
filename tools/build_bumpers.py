#!/usr/bin/env python3
"""Draws the 20 front pieces and the 20 diffusers seen from the side, with the pen of the spoilers, into the first 40 cells of
data/assets/aero_parts.png (the skirts and exhausts that follow are left as they are).

Everything is in metres. (0, 0) is on the lower edge of the bumper, 25 cm behind the nose on the front pieces and 20 cm ahead
of the tail on the rear ones; x grows towards the front of the car and y upwards.
Needs: pip install skia-python pillow numpy
"""
import json
import os

import skia
from PIL import Image

import build_spoilers as art

CELL_W, CELL_H, COLUMNS = 360, 240, 10
SPAN_M = 0.78                        # render/car_renderer_hd.cpp draws them this wide
AY = 0.80
ANCHOR_X = {"front": 0.425, "rear": 0.575}
art.MATERIALS["kevlar"] = ((150, 134, 74), (98, 86, 44), 80)
art.MATERIALS["rubber"] = ((40, 41, 44), (24, 25, 27), 34)
INK = 0.0050


class Pen(art.Pen):
    def __init__(self, group):
        art.SPAN_M, art.AX, art.AY, art.K = SPAN_M, ANCHOR_X[group], AY, CELL_W * art.FINE / SPAN_M
        super().__init__()

    def shape(self, pts, material, round_r=0.0, line=INK, shade=1.0):
        path = self.path(pts, round_r=round_r)
        self.fill(path, material, line, shade)
        if material == "kevlar":
            self.c.save()
            self.c.clipPath(path, True)
            self.weave(path.computeTightBounds())
            self.c.restore()
            self.outline(path, line)
        return path

    def hole(self, pts, mesh=True, round_r=0.006):
        """An opening: black, with the shade of its upper edge and a grille inside."""
        path = self.path(pts, round_r=round_r)
        b = path.computeTightBounds()
        paint = skia.Paint(AntiAlias=True)
        paint.setShader(skia.GradientShader.MakeLinear([(0, b.bottom()), (0, b.top())], [skia.Color(6, 6, 8), skia.Color(24, 25, 29)]))
        self.c.drawPath(path, paint)
        if mesh:
            self.c.save()
            self.c.clipPath(path, True)
            wire = skia.Paint(AntiAlias=True, Style=skia.Paint.kStroke_Style, StrokeWidth=0.0013, Color=skia.Color(96, 99, 108, 150))
            x = b.left() - b.height()
            while x < b.right() + b.height():
                self.c.drawLine(x, b.top(), x + b.height(), b.bottom(), wire)
                self.c.drawLine(x + b.height(), b.top(), x, b.bottom(), wire)
                x += 0.0085
            self.c.restore()
        self.outline(path, INK * 0.8)
        return path

    def rod(self, x0, y0, x1, y1, width=0.0085, material="alu"):
        """Threaded support rod with its two eyes."""
        dx, dy = x1 - x0, y1 - y0
        n = max(1e-6, (dx * dx + dy * dy) ** 0.5)
        ux, uy = dx / n, dy / n
        ox, oy = -uy * width / 2, ux * width / 2
        self.shape([(x0 + ox, y0 + oy), (x1 + ox, y1 + oy), (x1 - ox, y1 - oy), (x0 - ox, y0 - oy)], material, line=INK * 0.7)
        for t in (0.34, 0.66):
            cx, cy = x0 + dx * t, y0 + dy * t
            self.line([(cx + ox, cy + oy), (cx - ox, cy - oy)], INK * 0.5)
        for x, y in ((x0, y0), (x1, y1)):
            self.c.drawCircle(x, y, 0.0088, skia.Paint(AntiAlias=True, Color=skia.Color(12, 12, 14)))
            self.c.drawCircle(x, y, 0.0060, skia.Paint(AntiAlias=True, Color=self.tone((176, 178, 184))))
            self.c.drawCircle(x, y, 0.0024, skia.Paint(AntiAlias=True, Color=skia.Color(24, 24, 28)))

    def tube(self, pts, width, material="alu"):
        """A bent tube: outline, body and the light along it."""
        path = self.path(pts, closed=False)
        top, low, _ = art.MATERIALS[material]
        if material == "alu":
            top, low = (196, 198, 204), (112, 115, 122)
        def stroke(w, color, dy=0.0, blur=0.0):
            paint = skia.Paint(AntiAlias=True, Style=skia.Paint.kStroke_Style, StrokeWidth=w, StrokeCap=skia.Paint.kRound_Cap, StrokeJoin=skia.Paint.kRound_Join, Color=color)
            if blur > 0.0:
                paint.setMaskFilter(skia.MaskFilter.MakeBlur(skia.kNormal_BlurStyle, blur))
            self.c.save()
            self.c.translate(0.0, dy)
            self.c.drawPath(path, paint)
            self.c.restore()
        stroke(width + INK * 1.7, skia.Color(9, 9, 11))
        stroke(width, self.tone(low))
        stroke(width * 0.62, self.tone(top), width * 0.10, width * 0.10)
        stroke(width * 0.16, skia.Color(255, 255, 255, int(150 * self.dim)), width * 0.24, width * 0.05)

    def bolts(self, pts):
        for x, y in pts:
            self.bolt(x, y, 0.0030)


# ---- Front -----------------------------------------------------------------------------------------------------------

def splitter(p, material, nose=0.300, tail=-0.185, y=-0.012, thick=0.013, fence=0.050):
    """The flat blade under the bumper, with the upturned end ahead of the wheel."""
    p.shape([(tail, y - thick), (tail, y), (nose - 0.05, y), ("q", nose, y, nose, y - thick * 0.55), ("q", nose - 0.01, y - thick, nose - 0.06, y - thick)], material)
    p.line([(tail + 0.01, y - thick * 0.22), (nose - 0.05, y - thick * 0.22)], INK * 0.3, (255, 255, 255, 60))
    if fence > 0.0:
        p.shape([(tail, y - thick * 0.3), (tail - 0.004, y + fence), ("q", tail + 0.030, y + fence, tail + 0.060, y + fence * 0.45), ("q", tail + 0.095, y + 0.002, tail + 0.135, y)], material)
        p.bolts([(tail + 0.014, y + fence * 0.30), (tail + 0.050, y + fence * 0.22)])


def lip(p, material, height=0.052, nose=0.292, kick=0.020):
    """A soft lip that hugs the bumper from the wheel to the nose."""
    p.shape([(-0.190, -0.022), (-0.192, height * 0.72), ("q", -0.06, height * 0.60, 0.06, height * 0.62), ("q", 0.18, height * 0.66, 0.250, height),
             ("q", nose - 0.012, height * 0.70, nose, kick * 0.3), ("q", nose - 0.012, -0.018, nose - 0.060, -0.022)], material, 0.006)
    p.line([(-0.186, 0.004), ("q", 0.06, 0.000, nose - 0.020, 0.008)], INK * 0.55)


def canard(p, x, y, size, material, rise=0.046):
    """A curved fin on the corner of the bumper: a point at the front, swept up and wider towards the wheel."""
    p.shape([(x, y), ("q", x - size * 0.50, y - 0.004, x - size, y + rise * 0.70), (x - size - 0.010, y + rise + 0.022), ("q", x - size * 0.50, y + 0.030, x - 0.020, y + 0.014)], material, 0.003, INK * 0.9)
    p.line([(x - size * 0.06, y + 0.008), ("q", x - size * 0.48, y + 0.016, x - size * 0.95, y + rise * 0.92)], INK * 0.34, (255, 255, 255, 84))
    p.line([(x - size * 0.10, y + 0.002), ("q", x - size * 0.48, y + 0.004, x - size * 0.95, y + rise * 0.76)], INK * 0.5, (0, 0, 0, 150))


def mount(p, x0, x1, y0, y1, material):
    """The thin plate a set of canards is screwed to, following the corner of the bumper."""
    p.shape([(x0, y0), (x0 - 0.006, y1), ("q", (x0 + x1) / 2, y1 - 0.004, x1 - 0.02, y1 - 0.03), ("q", x1, (y0 + y1) / 2, x1, y0)], material, 0.008, INK * 0.7, 0.86)
    p.bolts([(x0 + 0.010, y0 + 0.012), (x0 + 0.006, y1 - 0.014), (x1 - 0.014, y0 + 0.012)])


def dam(p, material, height=0.150, crease=True, bolts=False, opening=True, mesh=True):
    """Lower half of a bumper: slim behind, a cheek around the corner opening and a chin that juts out."""
    h = height
    p.shape([(-0.196, -0.022), (-0.192, 0.084), ("q", -0.110, 0.050, -0.010, 0.050), ("q", 0.040, 0.052, 0.070, h * 0.92), ("q", 0.092, h + 0.004, 0.130, h),
             ("q", 0.200, h - 0.004, 0.226, h - 0.022), ("q", 0.256, h * 0.56, 0.258, 0.050), ("q", 0.292, 0.040, 0.294, 0.012), ("q", 0.288, -0.020, 0.236, -0.022)], material, 0.006)
    if opening:
        p.hole([(0.090, 0.026), (0.112, h - 0.030), (0.204, h - 0.044), (0.230, 0.030)], mesh)
        p.line([(0.084, 0.022), (0.107, h - 0.025), (0.206, h - 0.039)], INK * 0.4, (255, 255, 255, 60))
    # The chin: a step along the whole piece, with its light and its shade
    p.line([(-0.192, 0.014), ("q", 0.02, 0.012, 0.150, 0.014), ("q", 0.230, 0.018, 0.290, 0.020)], INK * 0.7)
    p.line([(-0.190, 0.009), ("q", 0.02, 0.007, 0.150, 0.009), ("q", 0.230, 0.013, 0.286, 0.014)], INK * 0.45, (255, 255, 255, 78))
    if crease:
        p.line([(-0.188, 0.058), ("q", -0.090, 0.034, 0.066, 0.034)], INK * 0.4, (0, 0, 0, 130))
    if bolts:
        p.bolts([(-0.180, 0.066), (-0.130, 0.049), (-0.076, 0.039), (-0.020, 0.037), (0.034, 0.041), (0.076, h * 0.72), (0.096, h - 0.014), (0.146, h - 0.012), (0.198, h - 0.020)] + [(-0.176 + i * 0.066, -0.007) for i in range(7)])


def cooler(p, twin=False):
    p.hole([(0.045, 0.012), (0.045, 0.150), (0.215, 0.146), (0.240, 0.018)], mesh=False)
    p.shape([(0.090, 0.020), (0.090, 0.140), (0.214, 0.136), (0.226, 0.024)], "alu", 0.004)
    for i in range(12):
        y = 0.031 + i * 0.0086
        p.line([(0.112, y), (0.204, y - 0.001)], INK * 0.55, (40, 42, 48, 230))
        p.line([(0.112, y + 0.0032), (0.204, y + 0.0022)], INK * 0.30, (255, 255, 255, 150))
    p.line([(0.108, 0.022), (0.106, 0.139)], INK * 0.6)
    p.line([(0.208, 0.024), (0.200, 0.136)], INK * 0.6)
    p.tube([(-0.130, 0.036), ("c", -0.05, 0.030, -0.01, 0.052, 0.088, 0.052)], 0.034)
    if twin:
        p.tube([(-0.130, 0.104), ("c", -0.05, 0.122, 0.00, 0.108, 0.088, 0.112)], 0.034)
    for x, y in ((0.066, 0.052),) + (((0.066, 0.112),) if twin else ()):
        p.shape([(x - 0.007, y - 0.022), (x - 0.007, y + 0.022), (x + 0.007, y + 0.022), (x + 0.007, y - 0.022)], "red" if twin else "matte", 0.002, INK * 0.7)


def front(p, style):
    if style == 10:
        lip(p, "matte")
    elif style == 11:
        splitter(p, "carbon")
        p.rod(0.215, -0.006, 0.170, 0.105)
        p.rod(0.262, -0.006, 0.226, 0.088)
    elif style == 12:
        splitter(p, "carbon", nose=0.285, fence=0.036)
        mount(p, -0.150, 0.090, 0.045, 0.215, "carbon")
        canard(p, 0.165, 0.055, 0.300, "carbon")
        canard(p, 0.140, 0.125, 0.265, "carbon")
    elif style == 13:
        cooler(p)
        lip(p, "matte", height=0.036)
    elif style == 14:
        dam(p, "carbon", height=0.128)
        splitter(p, "carbon", nose=0.290, fence=0.0)
    elif style == 15:
        dam(p, "matte", height=0.145)
    elif style == 16:
        splitter(p, "carbon", nose=0.420, thick=0.014, fence=0.062)
        p.rod(0.330, -0.006, 0.215, 0.110)
    elif style == 17:
        dam(p, "forged", height=0.150)
        p.shape([(0.080, 0.040), (0.120, 0.082), (0.234, 0.072), (0.238, 0.058), (0.128, 0.064), (0.096, 0.034)], "forged")
        splitter(p, "forged", nose=0.305, fence=0.040)
    elif style == 18:
        dam(p, "alu", height=0.150, bolts=True, mesh=False)
        splitter(p, "alu", nose=0.300, thick=0.010, fence=0.0)
    elif style == 19:
        splitter(p, "carbon", nose=0.310, fence=0.060)
        for i in range(3):
            canard(p, 0.180 - i * 0.022, 0.040 + i * 0.062, 0.310 - i * 0.030, "carbon", 0.050)
    elif style == 20:
        dam(p, "forged", height=0.185)
        for width, color in ((0.0120, (255, 236, 190, 90)), (0.0055, (255, 250, 232, 255))):
            p.line([(0.112, 0.171), (0.214, 0.152)], width, color)
        splitter(p, "forged", nose=0.300, fence=0.046)
    elif style == 21:
        dam(p, "alu", height=0.130, bolts=True)
        splitter(p, "alu", nose=0.315, thick=0.010, fence=0.0)
        p.rod(0.220, -0.008, 0.186, 0.112)
        p.rod(0.278, -0.008, 0.238, 0.094)
    elif style == 22:
        dam(p, "kevlar", height=0.150)
        canard(p, 0.110, 0.034, 0.270, "carbon")
        canard(p, 0.096, 0.090, 0.240, "carbon")
        splitter(p, "carbon", nose=0.298, fence=0.0)
    elif style == 23:
        splitter(p, "carbon", nose=0.330, y=-0.016, fence=0.0)
        splitter(p, "carbon", nose=0.292, y=0.040, thick=0.011, fence=0.056)
        for x in (-0.120, 0.060, 0.230):
            p.rod(x, -0.012, x - 0.016, 0.032, 0.013)
    elif style == 24:
        dam(p, "carbon", height=0.205)
        canard(p, 0.070, 0.050, 0.225, "carbon")
        canard(p, 0.060, 0.120, 0.205, "carbon")
        splitter(p, "carbon", nose=0.305, fence=0.0)
    elif style == 25:
        dam(p, "matte", height=0.142)
        for r, color in ((0.0250, (10, 10, 12)), (0.0205, (150, 156, 168)), (0.0165, (226, 232, 240)), (0.0070, (255, 252, 236))):
            p.c.drawCircle(0.160, 0.066, r, skia.Paint(AntiAlias=True, Color=skia.Color(*color)))
    elif style == 26:
        splitter(p, "carbon", nose=0.420, fence=0.055)
        p.shape([(-0.150, -0.024), (0.300, -0.024), (0.286, -0.058), (-0.140, -0.050)], "rubber", 0.003)
        for i in range(10):
            p.line([(-0.110 + i * 0.041, -0.026), (-0.112 + i * 0.041, -0.050)], INK * 0.4)
    elif style == 27:
        cooler(p, twin=True)
        splitter(p, "carbon", nose=0.300, fence=0.034)
    elif style == 28:
        splitter(p, "carbon", nose=0.350, fence=0.080)
        p.shape([(-0.185, 0.020), (-0.200, 0.250), ("q", -0.110, 0.244, -0.080, 0.200), ("q", -0.050, 0.110, 0.020, 0.040), (0.060, 0.004), (-0.140, 0.000)], "carbon", 0.008)
        canard(p, 0.200, 0.030, 0.300, "carbon", 0.040)
        canard(p, 0.170, 0.088, 0.275, "carbon", 0.040)
        canard(p, 0.120, 0.146, 0.230, "carbon", 0.040)
        p.bolts([(-0.176, 0.050), (-0.182, 0.130), (-0.186, 0.215)])
    elif style == 29:
        dam(p, "forged", height=0.165)
        for i in range(4):
            x = 0.096 + i * 0.032
            p.shape([(x, 0.026), (x + 0.012, 0.070), (x + 0.026, 0.026)], "forged", line=INK * 0.7)
        splitter(p, "forged", nose=0.312, fence=0.060)
        canard(p, 0.056, 0.070, 0.215, "forged")


# ---- Rear ------------------------------------------------------------------------------------------------------------

def tray(p, material, tail=-0.240, rise=0.050, height=0.070, nose=0.140):
    """Outer wall of a diffuser: slim ahead, sweeping up towards the tail."""
    p.shape([(nose, -0.020), (nose - 0.004, 0.034), ("q", 0.06, 0.040, -0.030, height * 0.84), ("q", -0.110, height * 1.12, tail + 0.012, height + rise * 0.72),
             (tail, height + rise * 0.30), (tail + 0.018, rise * 0.86), ("q", -0.080, 0.002, 0.030, -0.019)], material, 0.005)
    p.line([(nose - 0.010, -0.002), ("q", 0.04, 0.000, -0.030, 0.022), ("q", -0.120, 0.052, tail + 0.016, rise * 1.06)], INK * 0.6)
    p.line([(nose - 0.010, 0.003), ("q", 0.04, 0.005, -0.030, 0.027), ("q", -0.120, 0.057, tail + 0.016, rise * 1.06 + 0.005)], INK * 0.4, (255, 255, 255, 74))


def fins(p, n, material, depth=0.070, length=0.120, step=0.034, start=-0.060, top=0.062):
    """The blades under the tail, one behind the other: the further ones reach out more and are in the shade."""
    for i in range(n - 1, -1, -1):
        keep = p.dim
        p.dim = keep * (1.0 - 0.13 * i)
        back = -0.205 - i * step * 0.55 - length * 0.10
        p.shape([(0.075 - i * 0.030, -0.018), (back + 0.044, -0.026 + i * 0.004), (back + 0.006, 0.004 + i * 0.006), (back, top + 0.018 + i * 0.004), (-0.060, top - 0.010)], material, 0.004, INK * 0.9)
        p.line([(0.040 - i * 0.030, -0.012), (back + 0.044, -0.020 + i * 0.004)], INK * 0.35, (255, 255, 255, 60))
        p.dim = keep


def bar(p, wheel=True, material="alu", reach=-0.310):
    """Wheelie bar, from the axle to its little wheel."""
    p.tube([(0.150, 0.092), (reach + 0.030, 0.000)], 0.014, material)
    p.tube([(0.150, 0.018), (reach + 0.030, -0.016)], 0.014, material)
    for t in (0.30, 0.55, 0.78):
        x = 0.150 + (reach - 0.120) * t
        p.tube([(x, 0.092 - 0.092 * t), (x - 0.030, 0.020 - 0.036 * t)], 0.008, material)
    if wheel:
        p.c.drawCircle(reach, -0.020, 0.0360, skia.Paint(AntiAlias=True, Color=skia.Color(10, 10, 12)))
        p.c.drawCircle(reach, -0.020, 0.0315, skia.Paint(AntiAlias=True, Color=skia.Color(44, 45, 49)))
        p.c.drawCircle(reach, -0.020, 0.0165, skia.Paint(AntiAlias=True, Color=p.tone((186, 188, 194))))
        p.c.drawCircle(reach, -0.020, 0.0060, skia.Paint(AntiAlias=True, Color=skia.Color(24, 24, 28)))


def chute(p, x, y, size, pack="rubber"):
    """Parachute pack on its bracket, with the release strap."""
    w, h = 0.120 * size, 0.140 * size
    p.tube([(x + 0.150, y + h * 0.30), (x, y + h * 0.30)], 0.013)
    p.tube([(x + 0.150, y - h * 0.30), (x, y - h * 0.30)], 0.013)
    p.tube([(x + 0.120, y - h * 0.28), (x + 0.020, y + h * 0.28)], 0.009)
    p.shape([(x + 0.006, y - h * 0.50), (x + 0.010, y + h * 0.50), ("q", x - w * 0.55, y + h * 0.58, x - w, y + h * 0.34), ("q", x - w * 1.10, y, x - w, y - h * 0.38), ("q", x - w * 0.50, y - h * 0.58, x + 0.006, y - h * 0.50)], pack, 0.010)
    p.line([(x - w * 0.30, y + h * 0.50), ("q", x - w * 0.38, y, x - w * 0.30, y - h * 0.50)], INK * 0.7)
    p.line([(x - w * 0.66, y + h * 0.44), ("q", x - w * 0.76, y, x - w * 0.66, y - h * 0.46)], INK * 0.7)
    p.shape([(x - w * 1.00, y + h * 0.12), (x - w * 0.86, y + h * 0.12), (x - w * 0.92, y - h * 0.80), (x - w * 1.08, y - h * 0.78)], "red", 0.003, INK * 0.8)


def rear(p, style):
    if style not in (13, 14, 19, 22, 25, 26, 29):
        p.c.translate(0.0, -0.042)               # what belongs to the bodywork hangs from its lower edge
    if style == 10:
        p.shape([(0.140, -0.020), (0.137, 0.050), ("q", 0.02, 0.060, -0.200, 0.072), ("q", -0.236, 0.060, -0.232, 0.020), ("q", -0.10, -0.018, 0.04, -0.020)], "carbon", 0.007)
        p.line([(0.128, 0.012), ("q", -0.02, 0.012, -0.222, 0.040)], INK * 0.5)
    elif style == 11:
        fins(p, 2, "carbon", 0.066, 0.110)
        tray(p, "carbon")
    elif style == 12:
        fins(p, 4, "carbon", 0.086, 0.130)
        tray(p, "carbon", tail=-0.255, rise=0.060)
        p.shape([(-0.080, 0.050), (-0.150, 0.180), (-0.225, 0.186), (-0.262, 0.060), (-0.200, 0.030)], "carbon", 0.006)
        p.bolts([(-0.112, 0.070), (-0.232, 0.080)])
    elif style == 13:
        chute(p, -0.130, 0.120, 1.0)
    elif style == 14:
        bar(p, reach=-0.300)
        chute(p, -0.130, 0.215, 0.72)
        chute(p, -0.130, 0.105, 0.72)
    elif style == 15:
        fins(p, 3, "carbon", 0.076, 0.130)
        tray(p, "carbon", tail=-0.290, rise=0.055)
        p.rod(-0.230, 0.090, -0.110, 0.185)
    elif style == 16:
        tray(p, "matte", tail=-0.160, rise=0.030, height=0.050)
        p.tube([(0.140, 0.180), (-0.215, 0.180), ("q", -0.245, 0.180, -0.245, 0.150), (-0.245, 0.080), ("q", -0.245, 0.050, -0.215, 0.050), (0.140, 0.050)], 0.020, "matte")
        p.tube([(-0.110, 0.180), (-0.110, 0.050)], 0.016, "matte")
    elif style == 17:
        fins(p, 4, "forged", 0.082, 0.130)
        tray(p, "forged", tail=-0.270, rise=0.075, height=0.080)
        p.hole([(-0.050, 0.070), (-0.066, 0.040), (-0.210, 0.076), (-0.216, 0.108)], mesh=True)
    elif style == 18:
        tray(p, "alu", tail=-0.280, rise=0.040, height=0.105)
        p.bolts([(-0.262, 0.118), (-0.215, 0.120), (-0.160, 0.116), (-0.100, 0.106), (-0.045, 0.092), (0.010, 0.070), (0.066, 0.044), (-0.250, 0.056), (-0.190, 0.040), (-0.130, 0.026), (-0.070, 0.012), (0.000, -0.002), (0.080, -0.010)])
    elif style == 19:
        bar(p)
    elif style == 20:
        fins(p, 6, "carbon", 0.078, 0.120, 0.040, -0.030)
        tray(p, "carbon", height=0.056)
    elif style == 21:
        fins(p, 3, "alu", 0.066, 0.110)
        tray(p, "alu", rise=0.055, height=0.084)
        for i in range(6):
            x = -0.030 - i * 0.022
            p.hole([(x, 0.030 + i * 0.003), (x - 0.010, 0.066 + i * 0.003), (x - 0.018, 0.066 + i * 0.003), (x - 0.008, 0.030 + i * 0.003)], mesh=False, round_r=0.002)
    elif style == 22:
        p.tube([(0.150, 0.170), (-0.230, 0.170), (-0.255, 0.050), (0.150, 0.040)], 0.018, "titanium")
        p.tube([(-0.060, 0.170), (-0.150, 0.046)], 0.012, "titanium")
        p.tube([(-0.150, 0.170), (-0.060, 0.044)], 0.012, "titanium")
        for r, color in ((0.030, (12, 12, 14)), (0.026, (196, 40, 36)), (0.0135, (12, 12, 14))):
            p.c.drawCircle(-0.282, 0.046, r, skia.Paint(AntiAlias=True, Color=skia.Color(*color)))
        p.c.drawCircle(-0.282, 0.046, 0.0105, skia.Paint(AntiAlias=True, BlendMode=skia.BlendMode.kClear))
    elif style == 23:
        fins(p, 3, "carbon", 0.076, 0.120)
        tray(p, "carbon", tail=-0.230, height=0.050, rise=0.040)
        tray(p, "carbon", tail=-0.285, height=0.084, rise=0.060, nose=0.040)
        p.rod(-0.240, 0.110, -0.140, 0.205)
        p.rod(-0.190, 0.100, -0.090, 0.195)
    elif style == 24:
        fins(p, 4, "carbon", 0.084, 0.130)
        tray(p, "carbon", tail=-0.260, rise=0.065)
        p.shape([(-0.206, 0.074), (-0.206, 0.100), (-0.262, 0.106), (-0.264, 0.082)], "matte", 0.004)
        for width, color in ((0.018, (255, 40, 30, 90)), (0.0085, (255, 74, 58, 255))):
            p.line([(-0.216, 0.088), (-0.254, 0.093)], width, color)
    elif style == 25:
        chute(p, -0.140, 0.130, 1.0)
        p.tube([(0.100, 0.018), (-0.080, 0.018)], 0.012)
        for i in range(8):
            p.line([(0.070 - i * 0.017, 0.004), (0.062 - i * 0.017, 0.036)], 0.0062, (196, 38, 34, 255))
    elif style == 26:
        bar(p, material="matte")
        p.shape([(0.150, 0.004), (0.120, 0.088), (0.060, 0.074), (0.040, 0.006)], "carbon", 0.006)
        p.bolts([(0.118, 0.070), (0.128, 0.020), (0.062, 0.022)])
    elif style == 27:
        fins(p, 3, "kevlar", 0.074, 0.120)
        tray(p, "kevlar", rise=0.055)
        p.shape([(0.010, 0.040), (0.000, 0.150), (-0.040, 0.150), (-0.090, 0.050)], "alu", 0.006)
        p.hole([(-0.014, 0.062), (-0.018, 0.112), (-0.050, 0.064)], mesh=False)
        p.bolts([(-0.018, 0.136), (0.000, 0.050), (-0.074, 0.056)])
    elif style == 28:
        fins(p, 4, "forged", 0.082, 0.130)
        tray(p, "forged", tail=-0.270, rise=0.060)
        p.rod(-0.090, 0.090, -0.180, 0.190, 0.016)
        p.shape([(-0.120, 0.196), (-0.120, 0.208), ("q", -0.200, 0.212, -0.270, 0.244), (-0.276, 0.230), ("q", -0.200, 0.196, -0.120, 0.196)], "forged")
    elif style == 29:
        bar(p, reach=-0.300)
        chute(p, -0.130, 0.170, 0.90, "carbon")


def main():
    data = os.path.join(art.ROOT, "data")
    json_path, png_path = os.path.join(data, "aero_parts.json"), os.path.join(data, "assets", "aero_parts.png")
    with open(json_path, encoding="utf-8") as f:
        sheet = json.load(f)
    atlas = Image.open(png_path).convert("RGBA")
    if (sheet["cell_w"], sheet["cell_h"]) != (CELL_W, CELL_H):
        rows = atlas.size[1] // sheet["cell_h"]
        atlas = atlas.resize((CELL_W * COLUMNS, CELL_H * rows), Image.LANCZOS)
        sheet["cell_w"], sheet["cell_h"] = CELL_W, CELL_H
    for group, draw in (("front", front), ("rear", rear)):
        for item in sheet["groups"][group]:
            pen = Pen(group)
            draw(pen, item["style"])
            item["ax"], item["ay"] = ANCHOR_X[group], AY
            atlas.paste(pen.image(), (item["cell"] % COLUMNS * CELL_W, item["cell"] // COLUMNS * CELL_H))
    atlas.save(png_path, optimize=True)
    with open(json_path, "w", encoding="utf-8") as f:
        json.dump(sheet, f, ensure_ascii=False, indent=1)


if __name__ == "__main__":
    main()
