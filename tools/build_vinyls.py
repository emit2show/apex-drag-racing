#!/usr/bin/env python3
"""Desenha o catalogo de vinis: data/assets/vinyls.png (campos de distancia, nitidos a qualquer tamanho) e data/vinyls.json.
Uso: python3 tools/build_vinyls.py [--preview ficheiro.png]   (precisa de numpy, scipy e pillow)"""
import json
import math
import os
import random
import sys
import numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy import ndimage as nd

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CELL, COLS, SPREAD, S = 160, 12, 7, 5  # S = pontos de desenho por pixel da celula
N = CELL * S
PAD = 9 * S
W = N - 2 * PAD


class Pen:
    """Desenha em coordenadas 0..1 dentro da celula; on=0 recorta."""

    def __init__(self):
        self.im = Image.new("L", (N, N), 0)
        self.d = ImageDraw.Draw(self.im)

    def at(self, p):
        return PAD + p[0] * W, PAD + p[1] * W

    def poly(self, pts, on=1):
        self.d.polygon([self.at(p) for p in pts], fill=255 * on)

    def rect(self, x0, y0, x1, y1, on=1, r=0):
        a, b = self.at((x0, y0)), self.at((x1, y1))
        self.d.rounded_rectangle([a, b], radius=r * W, fill=255 * on)

    def disc(self, x, y, r, on=1):
        c = self.at((x, y))
        self.d.ellipse([c[0] - r * W, c[1] - r * W, c[0] + r * W, c[1] + r * W], fill=255 * on)

    def line(self, pts, w, on=1):
        q = [self.at(p) for p in pts]
        self.d.line(q, fill=255 * on, width=int(w * W), joint="curve")
        for x, y in (q[0], q[-1]):
            self.d.ellipse([x - w * W / 2, y - w * W / 2, x + w * W / 2, y + w * W / 2], fill=255 * on)

    def blade(self, pts, w0, w1=0.0, on=1):
        """Traco que afila: largura w0 no inicio, w1 no fim."""
        c = spline(pts)
        up, dn = [], []
        for i, (x, y) in enumerate(c):
            t = i / (len(c) - 1)
            a, b = c[max(0, i - 1)], c[min(len(c) - 1, i + 1)]
            l = math.hypot(b[0] - a[0], b[1] - a[1]) or 1
            nx, ny = -(b[1] - a[1]) / l, (b[0] - a[0]) / l
            w = (w0 + (w1 - w0) * t) / 2 * min(1, t * 7 + .25)
            up.append((x + nx * w, y + ny * w))
            dn.append((x - nx * w, y - ny * w))
        self.poly(up + dn[::-1], on)

    def text(self, s, font):
        f = ImageFont.truetype(font, int(W * 1.18))
        b = f.getbbox(s)
        w, h = b[2] - b[0], b[3] - b[1]
        g = Image.new("L", (w + 4, h + 4), 0)
        ImageDraw.Draw(g).text((2 - b[0], 2 - b[1]), s, fill=255, font=f)
        k = min(W / w, W / h)
        g = g.resize((int(w * k), int(h * k)), Image.LANCZOS)
        self.im.paste(g, ((N - g.width) // 2, (N - g.height) // 2))


def spline(p, n=18):
    q = [p[0]] + list(p) + [p[-1]]
    out = []
    for i in range(1, len(q) - 2):
        for k in range(n):
            t = k / n
            out.append(tuple(.5 * (2 * q[i][a] + (q[i + 1][a] - q[i - 1][a]) * t + (2 * q[i - 1][a] - 5 * q[i][a] + 4 * q[i + 1][a] - q[i + 2][a]) * t * t
                                   + (3 * q[i][a] - q[i - 1][a] - 3 * q[i + 1][a] + q[i + 2][a]) * t ** 3) for a in (0, 1)))
    return out + [p[-1]]


def ngon(n, r=.5, rot=-90, c=(.5, .5)):
    return [(c[0] + r * math.cos(math.radians(rot + 360 * i / n)), c[1] + r * math.sin(math.radians(rot + 360 * i / n))) for i in range(n)]


def star(n, r0=.5, r1=.21, rot=-90, c=(.5, .5)):
    return [(c[0] + (r1 if i % 2 else r0) * math.cos(math.radians(rot + 180 * i / n)), c[1] + (r1 if i % 2 else r0) * math.sin(math.radians(rot + 180 * i / n))) for i in range(2 * n)]


def flames(p, tongues, base, seed, lean=.10):
    """Linguas de fogo da esquerda (ponta) para a direita (raiz)."""
    rnd = random.Random(seed)
    for i in range(tongues):
        y = (i + .5) / tongues
        l = rnd.uniform(.55, 1.0)
        h = .95 / tongues
        x1 = 1.0
        tip = (x1 - l, y + rnd.uniform(-.3, .3) * h - lean * .3)
        up = spline([(x1, y - h * .55), (x1 - l * .35, y - h * .62), (x1 - l * .62, y - h * .10), tip])
        dn = spline([tip, (x1 - l * .52, y + h * .22), (x1 - l * .30, y + h * .20), (x1 - base * .5, y + h * .55), (x1, y + h * .55)])
        p.poly(up + dn)
    p.rect(1 - base * .5, .02, 1, .98)


SHAPES = []


def shape(cat, sid, name, w=.30, h=None):
    """w e h: tamanho com que aparece no carro, em metros."""
    def wrap(fn):
        SHAPES.append((cat, sid, name, w, h if h is not None else w, fn))
        return fn
    return wrap


M = 4.4  # comprimento tipico de um carro, para as riscas de ponta a ponta

# ---------------------------------------------------------------- riscas
@shape("stripes", "bar", "Faixa", M, .16)
def _(p): p.rect(0, 0, 1, 1)
@shape("stripes", "twin", "Faixa dupla", M, .30)
def _(p): p.rect(0, .02, 1, .38); p.rect(0, .62, 1, .98)
@shape("stripes", "triple", "Faixa tripla", M, .34)
def _(p):
    for k in range(3): p.rect(0, .02 + .36 * k, 1, .26 + .36 * k)
@shape("stripes", "thinthick", "Grossa e fina", M, .28)
def _(p): p.rect(0, 0, 1, .58); p.rect(0, .78, 1, 1)
@shape("stripes", "taper", "Faixa afilada", 3.4, .22)
def _(p): p.poly([(0, .5), (1, 0), (1, 1)])
@shape("stripes", "needle", "Agulha", 3.6, .16)
def _(p): p.poly([(0, .5), (.5, 0), (1, .5), (.5, 1)])
@shape("stripes", "steps", "Degraus de rali", 2.2, .42)
def _(p):
    for k in range(4): p.poly([(.10 + .22 * k, 1), (.30 + .22 * k, 0), (.42 + .22 * k, 0), (.22 + .22 * k, 1)])
@shape("stripes", "hockey", "Stick", 3.0, .52)
def _(p): p.poly([(0, .0), (.80, .52), (1, .52), (1, .74), (.78, .74), (0, .16)]); p.poly([(.30, .52), (.72, .84), (1, .84), (1, .92), (.70, .92)])
@shape("stripes", "wave", "Onda", 3.4, .42)
def _(p): [p.poly([(i / 40, f(i / 40) - .5 * w(i / 40)), ((i + 1) / 40, f((i + 1) / 40) - .5 * w((i + 1) / 40)), ((i + 1) / 40, f((i + 1) / 40) + .5 * w((i + 1) / 40)), (i / 40, f(i / 40) + .5 * w(i / 40))]) for f, w in [(lambda t: .5 - .26 * math.sin(t * 6.283), lambda t: .42 * (1 - t) + .02)] for i in range(40)]
@shape("stripes", "swoosh", "Curva rápida", 3.0, .60)
def _(p): p.blade([(1, .10), (.72, .62), (.40, .86), (0, .52)], .04, .02); p.blade([(1, .12), (.70, .74), (.34, .92), (0, .50)], .34, .0)
@shape("stripes", "bolt", "Faixa relâmpago", 3.2, .55)
def _(p): p.poly([(0, .60), (.42, .18), (.40, .42), (.72, .14), (.70, .34), (1, .22), (.60, .66), (.62, .46), (.30, .82), (.33, .56)])
@shape("stripes", "speed", "Linhas de velocidade", 2.6, .52)
def _(p):
    for y, a, b in ((.06, .30, 1), (.22, 0, .86), (.38, .18, 1), (.54, .05, .74), (.70, .34, 1), (.86, .12, .90)): p.poly([(a, y + .03), (b, y - .035), (b, y + .095)])
@shape("stripes", "slashes", "Diagonais", 1.2, .50)
def _(p):
    for k in range(5): p.poly([(.20 * k, 1), (.20 * k + .12, 0), (.20 * k + .20, 0), (.20 * k + .08, 1)])
@shape("stripes", "dashes", "Tracejado", 3.2, .10)
def _(p):
    for k in range(6): p.rect(k / 6 + .012, .1, k / 6 + .115, .9)
@shape("stripes", "halftone", "Pontos a desvanecer", 1.8, .60)
def _(p):
    for i in range(11):
        for j in range(9): p.disc((i + .5) / 11, (j + (.5 if i % 2 else 1.0)) / 9.6, .046 * (i + 1.2) / 12)
@shape("stripes", "fadebars", "Barras a desvanecer", 1.8, .45)
def _(p):
    for k in range(8): p.rect(k / 8 + .125 * (1 - (k + 1) / 9) / 2, 0, k / 8 + .125 * (1 + (k + 1) / 9) / 2, 1)

# ---------------------------------------------------------------- corrida
@shape("race", "numberdisc", "Disco de número", .62)
def _(p): p.disc(.5, .5, .5)
@shape("race", "ring", "Aro", .66)
def _(p): p.disc(.5, .5, .5); p.disc(.5, .5, .41, 0)
@shape("race", "plate", "Placa", .80, .50)
def _(p): p.rect(0, .0, 1, 1, r=.14)
@shape("race", "checker", "Xadrez", 1.3, .46)
def _(p):
    for i in range(8):
        for j in range(8):
            if (i + j) % 2 == 0: p.rect(i / 8, j / 8, (i + 1) / 8, (j + 1) / 8)
@shape("race", "checkerfade", "Xadrez a desvanecer", 1.7, .50)
def _(p):
    for i in range(9):
        for j in range(8):
            if (i + j) % 2 == 0:
                k = min(1, (i + 1.5) / 8) / 18
                p.rect((i + .5) / 9 - k, (j + .5) / 8 - k * 1.12, (i + .5) / 9 + k, (j + .5) / 8 + k * 1.12)
@shape("race", "flag", "Bandeira de xadrez", .70, .55)
def _(p):
    def f(u, v): return (.10 + .90 * u, .10 + .62 * v + .09 * math.sin(u * 6.0))
    for i in range(7):
        for j in range(5):
            if (i + j) % 2 == 0: p.poly([f(i / 7, j / 5), f((i + .5) / 7, j / 5), f((i + 1) / 7, j / 5), f((i + 1) / 7, (j + 1) / 5), f((i + .5) / 7, (j + 1) / 5), f(i / 7, (j + 1) / 5)])
    p.line([(.07, .06), (.07, .97)], .045)
@shape("race", "chevrons", "Setas", 1.3, .40)
def _(p):
    for k in range(4): p.poly([(.24 * k, 0), (.24 * k + .12, 0), (.24 * k + .27, .5), (.24 * k + .12, 1), (.24 * k, 1), (.24 * k + .15, .5)])
@shape("race", "arrow", "Seta", .80, .36)
def _(p): p.poly([(0, .32), (.58, .32), (.58, .02), (1, .5), (.58, .98), (.58, .68), (0, .68)])
@shape("race", "laurel", "Louros", .56)
def _(p):
    for m in (0, 1):
        for k in range(8):
            a = math.radians(100 + 19 * k)
            x, y = .5 + .40 * math.cos(a), .52 + .40 * math.sin(a)
            for s in (-1, 1):
                b = a + math.pi / 2 + s * .62
                q = [(x, y), (x + .065 * math.cos(b) - .026 * math.sin(b), y + .065 * math.sin(b) + .026 * math.cos(b)), (x + .15 * math.cos(b), y + .15 * math.sin(b)), (x + .065 * math.cos(b) + .026 * math.sin(b), y + .065 * math.sin(b) - .026 * math.cos(b))]
                p.poly([(1 - u if m else u, v) for u, v in q])
@shape("race", "crown", "Coroa", .46, .36)
def _(p):
    p.poly([(.06, .22), (.28, .52), (.5, .08), (.72, .52), (.94, .22), (.86, .78), (.14, .78)]); p.rect(.14, .84, .86, .95)
    for x, y in ((.06, .18), (.5, .06), (.94, .18)): p.disc(x, y, .055)
@shape("race", "gear", "Roda dentada", .46)
def _(p):
    p.disc(.5, .5, .37)
    for k in range(10):
        a = math.radians(36 * k); c, s = math.cos(a), math.sin(a)
        p.poly([(.5 + r * c - t * s, .5 + r * s + t * c) for r, t in ((.33, .085), (.5, .06), (.5, -.06), (.33, -.085))])
    p.disc(.5, .5, .17, 0)
@shape("race", "piston", "Pistões", .50)
def _(p):
    for m in (0, 1):
        def q(x, y):
            a = math.radians(-40 if m else 40); x -= .5; y -= .5
            return (.5 + x * math.cos(a) - y * math.sin(a), .5 + x * math.sin(a) + y * math.cos(a))
        p.poly([q(.33, -.06), q(.67, -.06), q(.67, .26), q(.33, .26)])
        for y in (.02, .09): p.poly([q(.33, y), q(.67, y), q(.67, y + .025), q(.33, y + .025)], 0)
        p.poly([q(.44, .24), q(.56, .24), q(.55, .80), q(.45, .80)])
        x, y = q(.5, .88); p.disc(x, y, .115); p.disc(x, y, .055, 0)
@shape("race", "turbo", "Turbo", .48)
def _(p):
    c = [(.5 + (.17 + .030 * k) * math.cos(math.radians(30 * k)), .5 + (.17 + .030 * k) * math.sin(math.radians(30 * k))) for k in range(11)]
    p.disc(.5, .5, .36); p.blade(c[3:] + [(1.0, .10)], .10, .22); p.rect(.80, .02, 1.0, .20); p.disc(.5, .5, .20, 0)
    for k in range(7): p.blade([(.5, .5), (.5 + .10 * math.cos(math.radians(51.4 * k)), .5 + .10 * math.sin(math.radians(51.4 * k))), (.5 + .175 * math.cos(math.radians(51.4 * k + 34)), .5 + .175 * math.sin(math.radians(51.4 * k + 34)))], .05, .04)
    p.disc(.5, .5, .045)
@shape("race", "wrench", "Chaves cruzadas", .50)
def _(p):
    for m in (0, 1):
        f = lambda x, y: (1 - x if m else x, y)
        p.line([f(.24, .24), f(.80, .80)], .11)
        x, y = f(.18, .18); p.disc(x, y, .17); p.poly([f(-.02, .06), f(.06, -.02), f(.24, .16), f(.16, .24)], 0)
        x, y = f(.84, .84); p.disc(x, y, .13); p.disc(x, y, .06, 0)

# ---------------------------------------------------------------- fogo e tribal
@shape("fire", "flames", "Chamas", 1.7, .52)
def _(p): flames(p, 4, .34, 5)
@shape("fire", "flames_long", "Chamas longas", 2.6, .46)
def _(p): flames(p, 3, .20, 11)
@shape("fire", "flames_wild", "Chamas bravas", 2.0, .62)
def _(p): flames(p, 6, .26, 23)
@shape("fire", "flame", "Chama", .36, .46)
def _(p):
    p.poly(spline([(.52, 0), (.60, .22), (.82, .42), (.90, .68), (.74, .94), (.5, 1), (.24, .93), (.10, .68), (.20, .44), (.30, .56), (.36, .30), (.52, 0)]))
    p.poly(spline([(.52, .48), (.66, .68), (.64, .86), (.5, .93), (.36, .85), (.36, .70), (.44, .72), (.52, .48)]), 0)
@shape("fire", "tribal_a", "Tribal lâmina", 1.9, .52)
def _(p):
    p.blade([(1, .52), (.70, .30), (.36, .36), (0, .06)], .20, .0); p.blade([(.92, .56), (.64, .58), (.34, .78), (.06, .62)], .17, .0)
    p.blade([(.80, .44), (.62, .14), (.44, .02)], .11, .0); p.blade([(.72, .62), (.56, .88), (.30, .98)], .12, .0); p.blade([(.52, .40), (.30, .56), (.16, .44)], .09, .0)
@shape("fire", "tribal_b", "Tribal espinhos", 2.0, .46)
def _(p):
    p.blade([(1, .5), (.7, .44), (.35, .58), (0, .48)], .16, .0)
    for x, s in ((.86, -1), (.70, 1), (.55, -1), (.40, 1), (.26, -1)): p.blade([(x, .5), (x - .08, .5 + s * .24), (x - .22, .5 + s * .46)], .11, .0)
@shape("fire", "tribal_c", "Tribal gancho", 1.3, .66)
def _(p):
    p.blade([(.98, .30), (.72, .08), (.38, .16), (.26, .46), (.46, .62), (.62, .48)], .17, .02); p.blade([(.96, .40), (.80, .70), (.46, .92), (.02, .84)], .17, .0)
    p.blade([(.30, .22), (.12, .20), (0, .34)], .10, .0); p.blade([(.62, .82), (.44, .72), (.18, .66)], .08, .0)
@shape("fire", "claws", "Garras", 1.0, .60)
def _(p):
    for k in range(4): p.blade([(.62 + .12 * k, .02 + .05 * k), (.42 + .13 * k, .40 + .04 * k), (.02 + .15 * k, .92 + .02 * k)], .115, .0)
@shape("fire", "rip", "Rasgão", 1.5, .42)
def _(p): p.poly([(0, .52), (.10, .34), (.16, .46), (.27, .20), (.34, .40), (.47, .08), (.55, .34), (.66, .16), (.75, .38), (.86, .26), (1, .48), (.90, .62), (.80, .56), (.70, .86), (.61, .62), (.50, .94), (.42, .66), (.30, .84), (.22, .60), (.12, .72)])
@shape("fire", "splat", "Salpico", .80)
def _(p):
    r = random.Random(8); p.poly(spline([(.5 + q * math.cos(a), .5 + q * math.sin(a)) for a, q in ((math.radians(i * 15), r.uniform(.17, .25) if i % 2 else r.uniform(.24, .44)) for i in range(24))] + [(.72, .5)], 8))
    for _i in range(14):
        a, q = r.uniform(0, 6.28), r.uniform(.36, .48); p.disc(.5 + q * math.cos(a), .5 + q * math.sin(a), r.uniform(.012, .035))
@shape("fire", "spray", "Pingos", 1.3, .55)
def _(p):
    r = random.Random(3)
    for _i in range(70):
        x = r.random() ** .6; p.disc(x, .5 + r.gauss(0, .17) * (1.25 - x * .6), .008 + .040 * r.random() ** 2 * x + .012 * x)
@shape("fire", "lightning", "Raio", .34, .60)
def _(p): p.poly([(.62, 0), (.12, .56), (.44, .56), (.30, 1), (.88, .38), (.54, .38), (.78, 0)])
@shape("fire", "smoke", "Fumo", 1.4, .55)
def _(p):
    for x, y, q in ((.88, .62, .12), (.74, .50, .17), (.58, .62, .16), (.46, .42, .15), (.32, .56, .12), (.22, .40, .09), (.12, .52, .07), (.04, .44, .04)): p.disc(x, y, q)
    for x, y, q in ((.76, .54, .09), (.55, .60, .08), (.42, .44, .07)): p.disc(x, y, q, 0); p.disc(x + .03, y + .03, q * .8)

# ---------------------------------------------------------------- formas
for sid, name, fn in (
        ("square", "Quadrado", lambda p: p.rect(0, 0, 1, 1)), ("rounded", "Quadrado redondo", lambda p: p.rect(0, 0, 1, 1, r=.2)), ("frame", "Moldura", lambda p: (p.rect(0, 0, 1, 1), p.rect(.12, .12, .88, .88, 0))),
        ("circle", "Círculo", lambda p: p.disc(.5, .5, .5)), ("halfdisc", "Meio círculo", lambda p: (p.disc(.5, .5, .5), p.rect(0, .5, 1, 1.05, 0))), ("quarter", "Quarto de círculo", lambda p: p.poly([(0, 1)] + [(math.sin(a * math.pi / 60), 1 - math.cos(a * math.pi / 60)) for a in range(31)])),
        ("triangle", "Triângulo", lambda p: p.poly([(.5, .03), (1, .93), (0, .93)])), ("right", "Triângulo reto", lambda p: p.poly([(0, 0), (1, 1), (0, 1)])), ("diamond", "Losango", lambda p: p.poly([(.5, 0), (1, .5), (.5, 1), (0, .5)])),
        ("slant", "Paralelogramo", lambda p: p.poly([(.28, .1), (1, .1), (.72, .9), (0, .9)])), ("trapeze", "Trapézio", lambda p: p.poly([(.22, .12), (.78, .12), (1, .88), (0, .88)])), ("pentagon", "Pentágono", lambda p: p.poly(ngon(5))),
        ("hexagon", "Hexágono", lambda p: p.poly(ngon(6))), ("cross", "Cruz", lambda p: (p.rect(.34, 0, .66, 1), p.rect(0, .34, 1, .66))), ("drop", "Gota", lambda p: p.poly(spline([(.5, 0), (.70, .34), (.84, .62), (.76, .88), (.5, 1), (.24, .88), (.16, .62), (.30, .34), (.5, 0)]))),
        ("moon", "Lua", lambda p: (p.disc(.5, .5, .5), p.disc(.72, .40, .42, 0))), ("star5", "Estrela", lambda p: p.poly(star(5))), ("star4", "Brilho", lambda p: p.poly(star(4, .5, .11))), ("burst", "Explosão", lambda p: p.poly(star(12, .5, .33)))):
    shape("shapes", sid, name, .40)(fn)
@shape("shapes", "sun", "Raios de sol", 1.2, .80)
def _(p):
    for k in range(16):
        a, b = math.radians(22.5 * k), math.radians(22.5 * k + 11.25)
        p.poly([(.5, .5), (.5 + .5 * math.cos(a), .5 + .5 * math.sin(a)), (.5 + .5 * math.cos(b), .5 + .5 * math.sin(b))])
    p.disc(.5, .5, .20)

# ---------------------------------------------------------------- icones
@shape("icons", "skull", "Caveira", .42)
def _(p):
    p.disc(.5, .40, .39); p.rect(.28, .56, .72, .93, r=.07); p.disc(.33, .43, .115, 0); p.disc(.67, .43, .115, 0); p.poly([(.5, .54), (.56, .66), (.44, .66)], 0)
    for x in (.39, .5, .61): p.rect(x - .012, .76, x + .012, .93, 0)
@shape("icons", "wings", "Asas", 1.1, .42)
def _(p):
    for m in (0, 1):
        for k in range(4):
            q = [(.56, .34 + .09 * k), (.74, .27 + .125 * k), (1.0 - .09 * k, .06 + .185 * k)]
            p.blade([(1 - x if m else x, y) for x, y in q], .10, .012)
    p.poly([(.5, .16), (.60, .42), (.5, .92), (.40, .42)])
@shape("icons", "sakura", "Flor de cerejeira", .34)
def _(p):
    for k in range(5):
        a = math.radians(72 * k - 90); x, y = .5 + .27 * math.cos(a), .5 + .27 * math.sin(a); p.disc(x, y, .185)
        p.poly([(.5 + .52 * math.cos(a), .5 + .52 * math.sin(a)), (.5 + .38 * math.cos(a) - .05 * math.sin(a), .5 + .38 * math.sin(a) + .05 * math.cos(a)), (.5 + .38 * math.cos(a) + .05 * math.sin(a), .5 + .38 * math.sin(a) - .05 * math.cos(a))], 0)
    for k in range(5):
        a = math.radians(72 * k - 54); p.line([(.5 + .14 * math.cos(a), .5 + .14 * math.sin(a)), (.5 + .42 * math.cos(a), .5 + .42 * math.sin(a))], .014, 0)
    p.disc(.5, .5, .075, 0); p.disc(.5, .5, .035)
@shape("icons", "heart", "Coração", .34)
def _(p): p.poly([(.5 + .5 * (16 * math.sin(t) ** 3) / 16.5, .46 - .5 * (13 * math.cos(t) - 5 * math.cos(2 * t) - 2 * math.cos(3 * t) - math.cos(4 * t)) / 16.5) for t in (i * 2 * math.pi / 120 for i in range(120))])
@shape("icons", "paw", "Pata", .36)
def _(p):
    p.poly(spline([(.5, .48), (.74, .66), (.80, .88), (.62, .94), (.5, .88), (.38, .94), (.20, .88), (.26, .66), (.5, .48)]))
    for x, y in ((.12, .44), (.34, .20), (.66, .20), (.88, .44)): p.disc(x, y, .115)
@shape("icons", "palm", "Palmeira", .44)
def _(p):
    p.blade([(.52, .30), (.50, .60), (.42, .98)], .05, .10)
    for q in ([(.5, .30), (.30, .14), (.04, .30)], [(.5, .30), (.26, .30), (.12, .52)], [(.5, .30), (.42, .08), (.24, .02)], [(.5, .30), (.66, .06), (.86, .08)], [(.5, .30), (.76, .18), (.98, .36)], [(.5, .30), (.70, .34), (.82, .58)]): p.blade(q, .11, .0)
@shape("icons", "mountain", "Montanhas", .90, .42)
def _(p): p.poly([(0, .92), (.30, .26), (.44, .56), (.62, .12), (1, .92)]); p.poly([(.62, .12), (.70, .29), (.64, .36), (.59, .29), (.54, .32)], 0); p.poly([(.30, .26), (.37, .41), (.31, .46), (.26, .40), (.23, .42)], 0)
@shape("icons", "ghost", "Fantasma", .34)
def _(p):
    p.disc(.5, .42, .38); p.rect(.12, .42, .88, .86)
    for x in (.247, .5, .753): p.disc(x, .86, .127)
    for x in (.373, .627): p.poly([(x - .10, 1.02), (x, .80), (x + .10, 1.02)], 0)
    p.disc(.36, .42, .075, 0); p.disc(.64, .42, .075, 0)
@shape("icons", "bolt_nut", "Parafuso", .32)
def _(p): p.poly(ngon(6, rot=0)); p.disc(.5, .5, .24, 0)
@shape("icons", "spade", "Espada de cartas", .34)
def _(p): p.poly(spline([(.5, 0), (.70, .26), (.96, .52), (.88, .76), (.68, .78), (.53, .66)]) + spline([(.47, .66), (.32, .78), (.12, .76), (.04, .52), (.30, .26), (.5, 0)])); p.poly([(.5, .52), (.64, 1), (.36, 1)])
@shape("icons", "eye", "Olho", .60, .36)
def _(p): p.poly(spline([(0, .5), (.25, .24), (.5, .16), (.75, .24), (1, .5)]) + spline([(1, .5), (.75, .76), (.5, .84), (.25, .76), (0, .5)])); p.disc(.5, .5, .24, 0); p.disc(.5, .5, .15); p.disc(.55, .45, .045, 0)
@shape("icons", "target", "Alvo", .36)
def _(p): p.disc(.5, .5, .5); p.disc(.5, .5, .38, 0); p.disc(.5, .5, .26); p.disc(.5, .5, .13, 0)

# ---------------------------------------------------------------- padroes: grandes, para pintar um carro inteiro
@shape("wrap", "sweep", "Vaga", M, .90)
def _(p): p.poly([(0, 1)] + spline([(0, .10), (.22, .06), (.50, .34), (.76, .70), (1, .82)]) + [(1, 1)])
@shape("wrap", "brush", "Pincelada", 2.4, .80)
def _(p):
    r = random.Random(12); p.rect(0, .04, .42, .96)
    for k in range(22):
        y = .04 + .92 * k / 22; p.poly([(.30, y - .012), (.30, y + .054), (r.uniform(.50, 1.0), y + .030), (r.uniform(.46, .72), y - .004)])
    for _i in range(9): y = r.uniform(.08, .9); a = r.uniform(.46, .60); p.poly([(a - .2, y), (a + .25, y + .008), (a - .16, y + .016)], 0)
@shape("wrap", "shards", "Estilhaços", 2.6, .90)
def _(p):
    r = random.Random(41)
    for _i in range(26):
        x, y = r.uniform(.05, .98), r.uniform(.05, .95); q = .05 + .13 * x; a = r.uniform(-.5, .1)
        p.poly([(x, y), (x - q * 2.2 * math.cos(a), y - q * 2.0 * math.sin(a) + q * .3), (x - q * .9, y + q * r.uniform(.7, 1.3))])
@shape("wrap", "camo", "Camuflado", 2.4, .90)
def _(p):
    r = random.Random(77); y, x = np.mgrid[0:W, 0:W]; f = np.zeros((W, W))
    for _i in range(16): f += np.sin(x / W * r.choice((-1, 1)) * r.uniform(9, 26) + y / W * r.uniform(-17, 17) + r.uniform(0, 6.28))
    p.im.paste(Image.fromarray(((f > 1.3) * 255).astype(np.uint8)), (PAD, PAD))
@shape("wrap", "tiger", "Tigre", 2.8, .90)
def _(p):
    r = random.Random(5)
    for k in range(9):
        x = .04 + .115 * k; s = r.uniform(-.05, .05)
        p.blade([(x + .06, -.02), (x + s, .22), (x + .045, .40), (x + .01, .56 + s)], .085, .0); p.blade([(x + .02, 1.02), (x + .08 + s, .84), (x + .03, .70), (x + .075, .52 + s)], .075, .0)
@shape("wrap", "honey", "Favos", 2.2, .90)
def _(p):
    for i in range(11):
        for j in range(10):
            q = .054 * min(1, (i + 1.5) / 9); p.poly(ngon(6, q, 0, ((i + .55) * .091, (j + (.35 if i % 2 else .85)) * .1005)))
@shape("wrap", "mud", "Lama", M, .60)
def _(p):
    r = random.Random(9); p.poly([(0, 1)] + spline([(k / 26, .80 + r.uniform(-.09, .09)) for k in range(27)]) + [(1, 1)])
    for _i in range(170):
        h = r.random() ** 2.2; p.disc(r.uniform(.02, .98), .84 - .80 * h, .006 + .024 * (1 - h) * r.random())
    for _i in range(26): x = r.uniform(.04, .9); h = r.uniform(.3, .7); p.blade([(x, .86), (x - .03, .86 - h * .5), (x - .08, .86 - h)], .030, .004)
@shape("wrap", "topo", "Curvas de nível", 2.6, .90)
def _(p):
    r = random.Random(21); y, x = np.mgrid[0:W, 0:W]; f = np.zeros((W, W))
    for _i in range(7): f += np.sin(x / W * r.uniform(-8, 8) + y / W * r.uniform(-6, 6) + r.uniform(0, 6.28))
    gy, gx = np.gradient(f); g = np.hypot(gx, gy) + 1e-4
    p.im.paste(Image.fromarray(((np.abs((f / .75 + .5) % 1 - .5) * .75 / g < W * .0068) * 255).astype(np.uint8)), (PAD, PAD))
@shape("wrap", "seawaves", "Ondas de leque", 2.6, .70)
def _(p):
    R = .125
    for j in range(11):
        for i in range(-1, 6):
            c = (i * 2 * R + (R if j % 2 else 0), .06 + j * R * .80 + .06)
            for q, on in ((1, 0), (.93, 1), (.72, 0), (.56, 1), (.34, 0), (.18, 1)): p.disc(c[0], c[1], R * q, on)
@shape("wrap", "circuit", "Circuito", 2.4, .80)
def _(p):
    r = random.Random(31)
    for k in range(13):
        y = .05 + .9 * k / 12; x = r.uniform(.1, .35); pts = [(0, y), (x, y)]
        for _j in range(2):
            d = r.choice((-1, 1)) * r.choice((.075, .15)); x2 = x + abs(d); y2 = min(.97, max(.03, y + d)); pts += [(x2, y2)]; x = min(.93, x2 + r.uniform(.08, .28)); y = y2; pts += [(x, y)]
        p.line(pts, .017); p.disc(x, y, .026); p.disc(x, y, .011, 0)
@shape("wrap", "pixels", "Pixéis", 2.2, .80)
def _(p):
    r = random.Random(14)
    for i in range(20):
        for j in range(16):
            if r.random() < (i / 19) ** 1.25: p.rect(i / 20, j / 16, (i + 1) / 20, (j + 1) / 16)
@shape("wrap", "cut", "Corte diagonal", 2.6, 1.0)
def _(p): p.poly([(0, 0), (.72, 0), (1, 1), (0, 1)])
@shape("wrap", "arcs", "Arcos", 1.8, .90)
def _(p):
    for k in range(5): p.disc(0, 1, 1 - .19 * k); p.disc(0, 1, .89 - .19 * k, 0)
@shape("wrap", "pines", "Pinhal", M, .46)
def _(p):
    r = random.Random(17); p.rect(0, .84, 1, 1)
    for k in range(15):
        x = .03 + .94 * k / 14 + r.uniform(-.012, .012); h = r.uniform(.45, .92); w = .042
        for q in range(4): p.poly([(x, 1 - h + q * h * .17), (x - w * (.45 + .2 * q), 1 - h + (q + 1.75) * h * .17), (x + w * (.45 + .2 * q), 1 - h + (q + 1.75) * h * .17)])
        p.rect(x - .004, .7, x + .004, .9)
@shape("wrap", "skyline", "Cidade", M, .46)
def _(p):
    r = random.Random(6); x = 0
    while x < 1:
        w = r.uniform(.025, .065); h = r.uniform(.30, .92); p.rect(x, 1 - h, min(1, x + w), 1)
        if h > .7: p.rect(x + w * .45, 1 - h - .07, x + w * .55, 1 - h)
        for i in range(2):
            for j in range(int(h / .10) - 1):
                if r.random() < .55 and x + w < 1: a = x + w * (.18 + .38 * i); p.rect(a, 1 - h + .04 + .1 * j, a + w * .24, 1 - h + .08 + .1 * j, 0)
        x += w
@shape("wrap", "crack", "Fendas", 2.6, .90)
def _(p):
    r = random.Random(28)
    def go(x, y, a, w, n):
        for _i in range(n):
            x2, y2 = x + .085 * math.cos(a), y + .085 * math.sin(a); p.poly([(x - w * math.sin(a), y + w * math.cos(a)), (x + w * math.sin(a), y - w * math.cos(a)), (x2 + w * .8 * math.sin(a), y2 - w * .8 * math.cos(a)), (x2 - w * .8 * math.sin(a), y2 + w * .8 * math.cos(a))])
            if w > .006 and r.random() < .75: go(x2, y2, a + r.choice((-1, 1)) * r.uniform(.6, 1.1), w * .62, max(2, n - 3))
            x, y, w, a = x2, y2, w * .86, a * .55 + r.uniform(-.75, .75)
    for y in (.22, .55, .85): go(0, y, 0, .026, 11)
@shape("wrap", "fan", "Leque de luz", 2.6, .90)
def _(p):
    for k in range(8): a, b = math.radians(-90 + 12 * k), math.radians(-90 + 12 * k + 6.5); p.poly([(0, 1), (1.5 * math.cos(a), 1 + 1.5 * math.sin(a)), (1.5 * math.cos(b), 1 + 1.5 * math.sin(b))])

# ---- Laterais: um grafico grande, da roda de tras a da frente ----------------------------------------------------------------
@shape("side", "sabres", "Sabres", 2.8, .62)
def _(p):
    for k in range(6): p.blade([(1 - .07 * k, .16 + .13 * k), (.66 - .06 * k, .10 + .14 * k), (.30 - .03 * k, .26 + .13 * k), (.02 + .05 * k, .20 + .15 * k)], .085, .0)
@shape("side", "chicote", "Chicote", 2.9, .60)
def _(p):
    p.blade([(1, .22), (.78, .58), (.52, .62), (.30, .30), (.06, .30)], .19, .01)
    p.blade([(.90, .46), (.70, .84), (.44, .80), (.22, .54), (0, .62)], .10, .0); p.blade([(.58, .56), (.42, .36), (.28, .10), (.10, .06)], .09, .0)
    p.blade([(.36, .44), (.22, .74), (.08, .92)], .08, .0); p.blade([(.98, .16), (.84, .06), (.66, .20)], .05, .0)
@shape("side", "dentada", "Dentada", 2.8, .60)
def _(p):
    r = random.Random(9); up = [(0, .34), (.30, .24), (.62, .30), (1, .06)]; dn = []; x = 1.0
    while x > .03: q = r.uniform(.045, .075); dn += [(x, .30 + .34 * (1 - x) ** .6), (x - q * .35, .30 + .34 * (1 - x) ** .6 + r.uniform(.16, .34)), (x - q, .30 + .34 * (1 - x) ** .6)]; x -= q
    p.poly(up + dn); p.blade([(.96, .02), (.60, .16), (.28, .12), (.02, .18)], .05, .0)
@shape("side", "foice", "Foice", 2.6, .66)
def _(p):
    p.blade([(1, .30), (.80, .78), (.46, .90), (.16, .66), (.04, .20)], .24, .01); p.blade([(.84, .26), (.70, .56), (.48, .62), (.30, .44), (.24, .12)], .13, .0)
    p.blade([(.66, .22), (.58, .38), (.47, .38), (.42, .20)], .07, .0); p.blade([(.40, .90), (.20, .98), (0, .86)], .07, .0)
@shape("side", "plumas", "Plumas", 2.8, .66)
def _(p):
    for k in range(9): t = k / 8; p.blade([(.98 - .10 * t, .50 + .04 * t), (.74 - .14 * t, .30 + .42 * t), (.42 - .16 * t, .06 + .86 * t), (.10 + .20 * abs(t - .4) , .02 + .94 * t)], .055 + .03 * math.sin(t * 3.14), .0)
@shape("side", "farpas", "Farpas", 2.8, .62)
def _(p):
    p.blade([(1, .50), (.74, .36), (.46, .56), (.20, .42), (0, .52)], .11, .0)
    for x, y, s in ((.88, .42, -1), (.76, .40, 1), (.60, .48, -1), (.48, .54, 1), (.34, .48, -1), (.22, .44, 1)):
        p.blade([(x, y), (x - .05, y + s * .20), (x - .15, y + s * .30), (x - .24, y + s * .26)], .085, .0); p.blade([(x - .03, y + s * .06), (x - .01, y + s * .20), (x + .05, y + s * .30)], .045, .0)
@shape("side", "remoinho", "Remoinho", 2.6, .66)
def _(p):
    def curl(cx, cy, q, a0, turn, w):
        pts = [(cx + q * (1 - t) * math.cos(a0 + turn * t) * .52, cy + q * (1 - t) * math.sin(a0 + turn * t)) for t in (i / 26 * .86 for i in range(27))]
        for i in range(26): p.line([pts[i], pts[i + 1]], w * (1 - i / 32))
    curl(.72, .48, .46, -.3, 7.0, .085); curl(.40, .60, .34, .4, -6.6, .07); curl(.16, .36, .24, -.2, 6.4, .055)
    p.blade([(1, .30), (.90, .10), (.60, .06), (.30, .20), (.02, .04)], .09, .0); p.blade([(.96, .62), (.80, .94), (.46, .98), (.10, .84)], .08, .0)
@shape("side", "enxame", "Enxame", 2.8, .62)
def _(p):
    r = random.Random(23)
    for _i in range(46):
        t = r.random() ** .8; x, y = .02 + .94 * t, .5 + (r.random() - .5) * (1.0 - .62 * t); q = .016 + .055 * t
        p.poly([(x + q, y), (x - q * .8, y - q * 1.5), (x - q * .25, y), (x - q * .8, y + q * 1.5)])
@shape("side", "dobras", "Dobras de papel", 2.8, .66)
def _(p):
    for q in ([(0, .50), (.24, .16), (.34, .52)], [(.26, .12), (.52, .30), (.37, .50)], [(.55, .28), (.70, .04), (.78, .40)], [(.73, .02), (1, .20), (.81, .38)], [(.03, .56), (.34, .58), (.20, .92)], [(.38, .56), (.56, .92), (.24, .94)],
              [(.40, .52), (.54, .34), (.60, .84)], [(.57, .34), (.76, .44), (.63, .80)], [(.79, .46), (.98, .26), (.90, .70)], [(.76, .50), (.86, .74), (.66, .84)]): p.poly(q)
@shape("side", "cometa", "Cometa", 2.9, .56)
def _(p):
    r = random.Random(31); p.disc(.86, .46, .13)
    for k in range(13): y = .20 + .52 * k / 12; p.blade([(.88, .36 + .20 * k / 12), (.60, y), (r.uniform(.0, .30), y + r.uniform(-.10, .10))], .06, .0)
    for _i in range(12): p.disc(r.uniform(.06, .66), r.uniform(.06, .94), r.uniform(.006, .017))

# ---- Linhas da pista: coisas de uma prova de arranques, ao comprido ----------------------------------------------------------
def ring(p, x, y, r, k, fill, on=1):
    """Circulo redondo no carro: k = comprimento / altura do vinil; fill = parte cheia do meio, o resto e um aro"""
    e = lambda q: [(x + q / k * math.cos(t / 24), y + q * math.sin(t / 24)) for t in range(151)]
    p.poly(e(r), on)
    if fill < 1: p.poly(e(r * .84), 1 - on); p.poly(e(r * fill), on)
@shape("side", "partida", "Semáforo de partida", 2.8, .46)
def _(p):
    k = 2.8 / .46
    p.rect(0, .47, .97, .53); p.rect(.30, .30, .80, .335); p.rect(.30, .665, .80, .70)
    for i, r in enumerate((.13, .17, .22, .28, .35)): x = .10 + .125 * i + .011 * i * i; ring(p, x, .5, r + .06, k, 1, 0); ring(p, x, .5, r, k, 1 if i < 3 else .62)
    ring(p, .915, .5, .49, k, 1, 0); ring(p, .915, .5, .47, k, .66)
@shape("side", "borracha", "Borracha no asfalto", 3.0, .52)
def _(p):
    r = random.Random(12); mid = lambda x, o: o + .13 * math.sin(x * 11.5) * (1 - x) ** 1.3
    for o in (.27, .73):
        up, dn = [], []
        for i in range(121):
            x = i / 120; w = .115 * min(1, .35 + x * 1.5) * (1 if x < .9 else max(.0, (1 - x) / .1) ** .5); up.append((x, mid(x, o) - w - r.uniform(0, .012))); dn.append((x, mid(x, o) + w + r.uniform(0, .012)))
        p.poly(up + dn[::-1])
        for g in (-.055, 0, .055): p.poly([(i / 60, mid(i / 60, o) + g - .008) for i in range(61)] + [(i / 60, mid(i / 60, o) + g + .008) for i in range(60, -1, -1)], 0)
        for _k in range(150):
            x = r.random() ** 1.7 * .8; y = mid(x, o) + r.uniform(-.11, .11); l = r.uniform(.006, .035) * (1.2 - x); p.poly([(x, y), (x + l, y - .009), (x + l * 1.5, y), (x + l, y + .009)], 0)
@shape("side", "rotacoes", "Conta-rotações", 2.8, .56)
def _(p):
    arc = lambda x, d=0: .80 - .55 * math.sin(x * math.pi / 2) ** 1.2 + d
    for i in range(21):
        x = .02 + .73 * i / 20; big = i % 4 == 0; h = (.25 if big else .13) * (.6 + .6 * x); w = .010 if big else .0062
        p.poly([(x - w, arc(x) - h), (x + w, arc(x) - h), (x + w, arc(x)), (x - w, arc(x))])
    p.poly([(i / 60 * .78, arc(i / 60 * .78, .035)) for i in range(61)] + [(i / 60 * .78, arc(i / 60 * .78, .075)) for i in range(60, -1, -1)])
    q = [.80 + .20 * i / 20 for i in range(21)]; p.poly([(x, arc(x) - .20) for x in q] + [(x, arc(x, .075)) for x in q[::-1]])
    p.poly([(.30, .985), (.31, .93), (.905, .16), (.915, .20), (.33, .995)]); ring(p, .315, .945, .055, 5, 1)
@shape("side", "potencia", "Banco de potência", 2.8, .60)
def _(p):
    hp = spline([(0, .93), (.18, .84), (.36, .66), (.55, .38), (.74, .12), (.86, .06), (1, .17)]); nm = spline([(0, .80), (.16, .56), (.34, .40), (.52, .37), (.74, .47), (.88, .62), (1, .80)])
    at = lambda c, x: min(c, key=lambda q: abs(q[0] - x))[1]
    for i in range(19): x = .03 + .94 * i / 18; p.rect(x - .0075, at(hp, x) + .02, x + .0075, .97)
    p.rect(0, .955, 1, 1)
    for c, w in ((nm, .022), (hp, .050)): p.poly([(x, y - w - .035) for x, y in c] + [(x, y + w + .035) for x, y in c[::-1]], 0); p.poly([(x, y - w) for x, y in c] + [(x, y + w) for x, y in c[::-1]])
    ring(p, .86, .085, .085, 2.8 / .60, 1, 0); ring(p, .86, .085, .072, 2.8 / .60, 1)
@shape("side", "metros", "402 metros", 3.2, .34)
def _(p):
    p.rect(0, .56, 1, .68)
    for i in range(41): x = .008 + .984 * i / 40; h = .30 if i % 10 == 0 else (.20 if i % 5 == 0 else .11); p.rect(x - .0055, .74, x + .0055, .74 + h * .86)
    for x, s, w in ((.045, "18", .045), (.50, "201", .068), (.860, "402", .085)): p.rect(x - w * .5 - .012, .0, x + w * .5 + .012, .46, r=.012); p.poly([(x - .014, .45), (x + .014, .45), (x, .56)]); words(p, s, (x - w * .5, .09, x + w * .5, .37), "speed", 0)
    for i in range(12): c, y = i // 3, i % 3; (c + y) % 2 == 0 and p.rect(.928 + .018 * c, .01 + .155 * y, .946 + .018 * c, .165 + .155 * y)
@shape("side", "passagens", "Passagens de caixa", 3.0, .50)
def _(p):
    x, top = 0.0, []
    for i, l in enumerate((.10, .145, .19, .245, .32)):
        lo = .92 - .115 * i; top += [(x + l * t / 14, lo - (lo - .10) * (t / 14) ** .62) for t in range(15)]; x += l
    p.poly([(a, b - .055) for a, b in top] + [(a, b + .055) for a, b in top[::-1]])
    for i in range(len(top) - 1):
        if top[i + 1][1] - top[i][1] > .1: a = top[i][0]; p.rect(a - .006, top[i][1] - .055, a + .006, top[i + 1][1] + .055); ring(p, a, .10, .10, 6, 1, 0); ring(p, a, .10, .078, 6, 1)
    p.rect(0, .975, 1, 1)

# ---- Autocolantes de marcas inventadas ------------------------------------------------------------------------------------------
def words(p, s, box, font, on=1):
    """Letras esticadas para encher uma caixa da celula"""
    f = ImageFont.truetype(os.path.join(ROOT, "tools/hud/fonts", font + ".ttf"), 260); b = f.getbbox(s)
    g = Image.new("L", (b[2] - b[0] + 8, b[3] - b[1] + 8), 0); ImageDraw.Draw(g).text((4 - b[0], 4 - b[1]), s, fill=255, font=f)
    (x0, y0), (x1, y1) = p.at(box[:2]), p.at(box[2:])
    g = g.resize((int(x1 - x0), int(y1 - y0)), Image.LANCZOS); p.im.paste(255 * on, (int(x0), int(y0)), g)
@shape("stickers", "st_octana", "Octana Cem", .95, .26)
def _(p): p.rect(0, 0, 1, 1, r=.12); words(p, "OCTANA", (.06, .14, .68, .86), "italic", 0); p.rect(.73, .10, .96, .90, 0, r=.08); words(p, "100", (.755, .24, .935, .76), "speed")
@shape("stickers", "st_mola", "Mola Baixa", .90, .24)
def _(p):
    words(p, "MOLA BAIXA", (.20, .10, 1, .74), "wide"); p.rect(.20, .86, 1, .96)
    for k in range(5): p.poly([(.0, .06 + .18 * k), (.15, .0 + .18 * k), (.15, .08 + .18 * k), (.0, .14 + .18 * k)])
@shape("stickers", "st_faisca", "Faísca", .70, .28)
def _(p): p.poly([(0, .5), (.12, 0), (1, 0), (.88, .5), (1, 1), (.12, 1)]); words(p, "FAÍSCA", (.16, .12, .82, .84), "muscle", 0)
@shape("stickers", "st_raposa", "Raposa Pneus", .90, .30)
def _(p):
    p.poly([(.02, .06), (.10, .30), (.17, .30), (.25, .06), (.25, .58), (.135, .96), (.02, .58)]); p.poly([(.065, .46), (.115, .54), (.075, .56)], 0); p.poly([(.205, .46), (.155, .54), (.195, .56)], 0)
    words(p, "RAPOSA", (.31, .06, 1, .60), "speed"); words(p, "PNEUS", (.31, .70, .72, .94), "wide"); p.rect(.76, .78, 1, .86)
@shape("stickers", "st_norte", "Turbo Norte", .60, .44)
def _(p):
    p.disc(.5, .5, .5); p.disc(.5, .5, .455, 0); p.disc(.5, .5, .43); p.poly([(.5, .13), (.56, .36), (.44, .36)], 0); p.rect(.0, .40, 1, .68, 0); p.rect(.0, .425, 1, .655)
    words(p, "TURBO NORTE", (.04, .46, .96, .62), "wide", 0); words(p, "402", (.40, .73, .60, .85), "speed", 0)
@shape("stickers", "st_oficina", "Oficina 9", .62, .34)
def _(p): p.rect(0, 0, 1, 1, r=.10); p.rect(.03, .05, .97, .95, 0, r=.08); p.rect(.06, .10, .94, .90, r=.06); words(p, "OFICINA", (.11, .20, .62, .52), "muscle", 0); words(p, "ABERTA DE NOITE", (.11, .64, .62, .80), "text", 0); words(p, "9", (.68, .16, .88, .84), "speed", 0)
@shape("stickers", "st_barras", "Código de barras", .46, .28)
def _(p):
    r = random.Random(5); x = .02
    while x < .97: w = r.choice((.012, .02, .034)); p.rect(x, 0, min(.985, x + w), .74); x += w + r.choice((.012, .02, .03))
    words(p, "4 0 2 1 2 7 2 0 2 6", (.06, .82, .94, 1), "text")
@shape("stickers", "st_aviso", "Aviso", .34, .40)
def _(p): p.poly([(.5, .02), (.98, .94), (.02, .94)]); p.poly([(.5, .16), (.87, .88), (.13, .88)], 0); p.poly([(.5, .20), (.84, .86), (.16, .86)]); p.poly([(.45, .40), (.55, .40), (.53, .68), (.47, .68)], 0); p.disc(.5, .77, .038, 0)
@shape("stickers", "st_reboque", "Gancho de reboque", .30, .26)
def _(p): p.poly([(0, .34), (.52, .34), (.52, .06), (1, .5), (.52, .94), (.52, .66), (0, .66)]); words(p, "TOW", (.08, .41, .50, .59), "speed", 0)
@shape("stickers", "st_corte", "Corta-corrente", .30, .36)
def _(p): p.poly([(.5, 0), (1, 1), (0, 1)]); p.poly([(.5, .12), (.91, .94), (.09, .94)], 0); p.poly([(.58, .30), (.34, .64), (.49, .64), (.42, .88), (.68, .54), (.53, .54)])
@shape("stickers", "st_devagar", "Baixo e Devagar", .85, .22)
def _(p): words(p, "BAIXO", (0, 0, .45, .72), "italic"); words(p, "DEVAGAR", (.48, .28, 1, 1), "italic"); p.rect(0, .84, .44, .92); p.rect(.50, .06, 1, .14)
@shape("stickers", "st_clube", "Clube da Reta", .56, .42)
def _(p):
    p.poly([(.5, 0), (.94, .14), (.94, .56), (.5, 1), (.06, .56), (.06, .14)]); p.poly([(.5, .06), (.89, .18), (.89, .54), (.5, .93), (.11, .54), (.11, .18)], 0); p.poly([(.5, .10), (.86, .21), (.86, .53), (.5, .88), (.14, .53), (.14, .21)])
    words(p, "CLUBE DA", (.27, .24, .73, .34), "text", 0); words(p, "RETA", (.20, .39, .80, .58), "wide", 0)
    for k in range(6): p.rect(.32 + .06 * k, .64 + .05 * (k % 2), .38 + .06 * k, .69 + .05 * (k % 2), 0)
@shape("stickers", "st_fita", "Fita de ferramenta", .50, .30)
def _(p):
    r = random.Random(3); e = lambda x0: [(x0 + r.uniform(-.018, .018), k / 9) for k in range(10)]; p.poly(e(.03) + e(.97)[::-1])
    for k in range(4): p.rect(.10, .18 + .2 * k, .90, .20 + .2 * k, 0)
@shape("stickers", "st_equipa", "Equipa Madrugada", 1.0, .24)
def _(p): p.poly([(.05, 0), (1, 0), (.95, 1), (0, 1)]); words(p, "MADRUGADA", (.24, .16, .93, .84), "italic", 0); p.poly([(.135 + .072 * math.cos(t / 8), .5 + .30 * math.sin(t / 8)) for t in range(51)], 0); p.poly([(.165 + .064 * math.cos(t / 8), .43 + .267 * math.sin(t / 8)) for t in range(51)])

FONT = os.path.join(ROOT, "data/assets/fonts")
CATEGORIES = [("stripes", "Riscas"), ("race", "Corrida"), ("fire", "Fogo e tribal"), ("side", "Laterais"), ("wrap", "Padrões"), ("shapes", "Formas"), ("icons", "Ícones"), ("stickers", "Autocolantes"), ("text", "Letras e números")]


def main():
    fonts = [os.path.join(d, f) for d, _, fs in os.walk(os.path.join(ROOT, "data/assets")) for f in fs if f.lower().endswith((".ttf", ".otf"))]
    for ch in "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ":
        shape("text", "char_" + ch, ch, .30, .40)(lambda p, ch=ch: p.text(ch, fonts[0]))
    rows = math.ceil(len(SHAPES) / COLS)
    atlas = np.zeros((rows * CELL, COLS * CELL), np.uint8)
    out = []
    for i, (cat, sid, name, w, h, fn) in enumerate(SHAPES):
        pen = Pen()
        fn(pen)
        m = np.array(pen.im) > 127
        if cat == "wrap":  # nada passa para a celula do lado
            keep = np.zeros_like(m)
            keep[PAD:PAD + W, PAD:PAD + W] = m[PAD:PAD + W, PAD:PAD + W]
            m = keep
        if cat == "text":  # as letras nao enchem a celula: guarda-se a largura certa
            xs, ys = np.where(m.any(0))[0], np.where(m.any(1))[0]
            w = round(h * (xs[-1] - xs[0]) / (ys[-1] - ys[0]), 3)
            g = Image.fromarray((m[ys[0]:ys[-1] + 1, xs[0]:xs[-1] + 1] * 255).astype(np.uint8)).resize((W, W), Image.BILINEAR)
            m = np.zeros_like(m)
            m[PAD:PAD + W, PAD:PAD + W] = np.array(g) > 127
        d = nd.distance_transform_edt(m) - nd.distance_transform_edt(~m)
        d = d.reshape(CELL, S, CELL, S).mean((1, 3)) / S
        y, x = divmod(i, COLS)
        atlas[y * CELL:(y + 1) * CELL, x * CELL:(x + 1) * CELL] = np.clip(127.5 + d / SPREAD * 127.5, 0, 255).round().astype(np.uint8)
        out.append({"id": sid, "name": name, "category": cat, "cell": i, "width_m": round(w, 3), "height_m": round(h, 3)})
    Image.fromarray(atlas, "L").save(os.path.join(ROOT, "data/assets/vinyls.png"), optimize=True)
    json.dump({"cell": CELL, "columns": COLS, "rows": rows, "margin": 9, "categories": [{"id": a, "name": b} for a, b in CATEGORIES], "shapes": out},
              open(os.path.join(ROOT, "data/vinyls.json"), "w", encoding="utf-8"), ensure_ascii=False, indent=1)
    print(len(out), "vinis,", atlas.shape, os.path.getsize(os.path.join(ROOT, "data/assets/vinyls.png")) // 1024, "KB")
    if len(sys.argv) > 2:
        Image.fromarray((np.clip((atlas.astype(np.float32) / 255 - .5) * SPREAD * 2 + .5, 0, 1) * 255).astype(np.uint8)).save(sys.argv[2])


if __name__ == "__main__":
    main()
