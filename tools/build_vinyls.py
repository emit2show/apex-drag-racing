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
CELL, COLS, SPREAD, S = 160, 16, 7, 5  # S = pontos de desenho por pixel da celula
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

# ==== V0.8: mais desenhos em cada categoria ======================================================================================
def rot(q, deg, c=(.5, .5)):
    a = math.radians(deg); s, k = math.sin(a), math.cos(a)
    return [(c[0] + (x - c[0]) * k - (y - c[1]) * s, c[1] + (x - c[0]) * s + (y - c[1]) * k) for x, y in q]


def band(p, f, w, x0=0.0, x1=1.0, n=60, on=1):
    """Fita ao longo de uma curva y = f(x); w e a largura, numero ou funcao de x."""
    g = w if callable(w) else (lambda x: w)
    q = [x0 + (x1 - x0) * i / n for i in range(n + 1)]
    p.poly([(x, f(x) - g(x) / 2) for x in q] + [(x, f(x) + g(x) / 2) for x in q[::-1]], on)


# ---- Riscas
@shape("stripes", "pinline", "Filete", M, .05)
def _(p): p.rect(0, .15, 1, .85)
@shape("stripes", "quad", "Quatro filetes", M, .32)
def _(p):
    for k in range(4): p.rect(0, .02 + .27 * k, 1, .13 + .27 * k)
@shape("stripes", "grow", "Filetes a crescer", M, .40)
def _(p):
    y = 0
    for k in range(5): h = .05 + .048 * k; p.rect(0, y, 1, y + h); y += h + .066
@shape("stripes", "wedge", "Cunha dupla", 3.4, .34)
def _(p): p.poly([(0, .42), (1, 0), (1, .42)]); p.poly([(.10, .58), (1, .58), (1, 1)])
@shape("stripes", "broken", "Faixa partida", M, .22)
def _(p):
    for a, b in ((0, .30), (.35, .55), (.60, .72), (.77, .85), (.90, .94)): p.poly([(a + .025, 0), (b + .025, 0), (b, 1), (a, 1)])
@shape("stripes", "kink", "Faixa com degrau", 3.6, .56)
def _(p): p.poly([(0, .02), (.52, .02), (.64, .56), (1, .56), (1, .82), (.58, .82), (.46, .28), (0, .28)]); p.poly([(0, .40), (.42, .40), (.54, .94), (1, .94), (1, 1), (.51, 1), (.39, .48), (0, .48)])
@shape("stripes", "converge", "Riscas convergentes", 3.2, .60)
def _(p):
    for k in range(6): y = .03 + .188 * k; p.poly([(0, y - .03), (0, y + .06), (1, .5 + (k - 2.5) * .03 + .008), (1, .5 + (k - 2.5) * .03 - .008)])
@shape("stripes", "retro", "Curva dos anos 70", 3.6, .70)
def _(p):
    for k in range(4): band(p, lambda x, k=k: .13 + .17 * k + .24 / (1 + math.exp(-(x - .56) * 16)), .105)
@shape("stripes", "rally3", "Três cortes", .90, .60)
def _(p):
    for k, w in enumerate((.30, .20, .10)): x = (0, .38, .68)[k]; p.poly([(x + .22, 0), (x + .22 + w, 0), (x + w, 1), (x, 1)])
@shape("stripes", "zigzag", "Ziguezague", 2.8, .30)
def _(p): q = [(i / 14, .82 if i % 2 else .18) for i in range(15)]; p.line(q, .036); p.rect(-.05, -.05, 0, 1.05, 0); p.rect(1, -.05, 1.05, 1.05, 0)
@shape("stripes", "ribbon", "Fita torcida", 3.4, .40)
def _(p):
    for s in (1, -1): band(p, lambda x: .5 + s * .30 * math.sin(x * 12.566), lambda x: .10 + .16 * abs(math.cos(x * 12.566)))
@shape("stripes", "slashfade", "Cortes a desvanecer", 2.6, .36)
def _(p):
    for k in range(12): w = .062 * (1 - k / 13); x = k / 12.4; p.poly([(x + .06, 0), (x + .06 + w, 0), (x + w, 1), (x, 1)])
@shape("stripes", "edge", "Faixa serrada", M, .24)
def _(p): p.poly([(0, 0), (1, 0), (1, .55)] + [(1 - (i + 1) / 40, 1.0 if i % 2 == 0 else .55) for i in range(40)])
@shape("stripes", "hood", "Faixa de capô", 1.5, .44)
def _(p): p.poly([(0, .10), (1, 0), (1, .30), (0, .34)]); p.poly([(0, .66), (1, .70), (1, 1), (0, .90)]); p.poly([(.05, .46), (1, .44), (1, .56), (.05, .54)])

# ---- Corrida
@shape("race", "flagpair", "Bandeiras cruzadas", .80, .56)
def _(p):
    for m in (0, 1):
        f = lambda u, v: ((1 - (.46 + .54 * u - .10 * v)) if m else (.46 + .54 * u - .10 * v), .04 + .50 * v + .10 * u + .05 * math.sin(u * 6 + v))
        for i in range(5):
            for j in range(4):
                if (i + j) % 2 == 0: p.poly([f(i / 5, j / 4), f((i + 1) / 5, j / 4), f((i + 1) / 5, (j + 1) / 4), f(i / 5, (j + 1) / 4)])
        p.line([(.54, .03) if m else (.46, .03), (.80, .97) if m else (.20, .97)], .034)
@shape("race", "podium", "Pódio", .60, .44)
def _(p):
    p.rect(.35, .30, .65, 1); p.rect(.0, .50, .33, 1); p.rect(.67, .62, 1, 1); p.poly(star(5, .145, .06, c=(.5, .145)))
    words(p, "1", (.45, .40, .55, .76), "speed", 0); words(p, "2", (.10, .60, .23, .88), "speed", 0); words(p, "3", (.77, .70, .90, .94), "speed", 0)
@shape("race", "trophy", "Taça", .38, .48)
def _(p):
    p.poly([(.22, 0), (.78, 0), (.74, .36), (.60, .56), (.56, .62), (.56, .78), (.44, .78), (.44, .62), (.40, .56), (.26, .36)]); p.rect(.28, .80, .72, .88); p.rect(.20, .90, .80, 1)
    for s in (-1, 1): p.line(spline([(.5 + s * .26, .08), (.5 + s * .44, .10), (.5 + s * .42, .30), (.5 + s * .24, .42)]), .055)
    p.poly(star(5, .10, .042, c=(.5, .22)), 0)
@shape("race", "stopwatch", "Cronómetro", .40, .48)
def _(p):
    p.disc(.5, .58, .42); p.disc(.5, .58, .345, 0); p.rect(.43, .02, .57, .18); p.rect(.36, 0, .64, .07); p.poly(rot([(.46, .10), (.54, .10), (.54, .20), (.46, .20)], 42, (.5, .58)))
    for k in range(12): p.poly(rot([(.488, .265), (.512, .265), (.512, .32 if k % 3 else .36), (.488, .32 if k % 3 else .36)], 30 * k, (.5, .58)))
    p.poly([(.5, .58), (.5, .30), (.74, .44)]); p.disc(.5, .58, .05)
@shape("race", "tyre", "Pneu", .50)
def _(p):
    p.disc(.5, .5, .5)
    for k in range(28): p.poly(rot([(.485, -.01), (.515, -.01), (.53, .07), (.47, .07)], 360 / 28 * k), 0)
    p.disc(.5, .5, .335, 0); p.disc(.5, .5, .30)
    for k in range(5): p.poly(rot([(.45, .23), (.55, .23), (.535, .40), (.465, .40)], 72 * k), 0)
    p.disc(.5, .5, .055, 0)
@shape("race", "helmet", "Capacete", .50, .42)
def _(p):
    p.poly(spline([(.05, .62), (.08, .28), (.34, .04), (.64, .04), (.90, .26), (.97, .58), (.92, .70)]) + spline([(.92, .70), (.93, .90), (.80, .98), (.55, .95), (.30, .95), (.10, .90), (.05, .62)]))
    p.poly(spline([(.98, .36), (.66, .32), (.52, .44), (.56, .62), (.80, .66), (.98, .62)]), 0); p.line([(.10, .60), (.48, .74), (.90, .78)], .025, 0)
@shape("race", "gauge", "Manómetro", .46)
def _(p):
    p.disc(.5, .5, .5); p.disc(.5, .5, .42, 0)
    for k in range(9): p.poly(rot([(.485, .10), (.515, .10), (.515, .20), (.485, .20)], -120 + 30 * k))
    p.poly(rot([(.47, .55), (.53, .55), (.505, .16), (.495, .16)], 62)); p.disc(.5, .5, .065); p.rect(.36, .72, .64, .80)
@shape("race", "sparkplug", "Vela", .24, .60)
def _(p):
    p.rect(.40, 0, .60, .07); p.poly([(.36, .07), (.64, .07), (.67, .38), (.33, .38)])
    for y in (.13, .20, .27): p.rect(.30, y, .70, y + .035)
    p.poly([(.18, .38), (.82, .38), (.82, .52), (.18, .52)]); p.rect(.28, .52, .72, .82)
    for y in (.57, .64, .71): p.poly([(.24, y), (.76, y + .02), (.76, y + .045), (.24, y + .025)])
    p.rect(.46, .82, .54, .90); p.poly([(.28, .82), (.36, .82), (.36, .95), (.60, .95), (.60, 1), (.28, 1)])
@shape("race", "crank", "Cambota", 1.0, .34)
def _(p):
    p.rect(0, .44, 1, .56)
    for k in range(4):
        x = .16 + .20 * k; s = -1 if k in (0, 3) else 1; p.rect(x - .055, .18 if s < 0 else .38, x - .025, .62 if s < 0 else .82); p.rect(x + .025, .18 if s < 0 else .38, x + .055, .62 if s < 0 else .82)
        p.rect(x - .055, .10 if s < 0 else .72, x + .055, .28 if s < 0 else .90); p.rect(x - .024, .40, x + .024, .60, 0)
    p.rect(.90, .24, 1, .76, r=.02); p.rect(0, .34, .05, .66)
@shape("race", "shiftgate", "Grelha da caixa", .34, .34)
def _(p):
    p.rect(0, 0, 1, 1, r=.16)
    for x in (.22, .5, .78): p.line([(x, .20), (x, .80)], .075, 0)
    p.line([(.22, .5), (.78, .5)], .075, 0)
@shape("race", "startlight", "Semáforo", .26, .70)
def _(p):
    p.rect(.40, 0, .60, 1)
    for k in range(5): y = .10 + .175 * k; p.rect(.06, y - .075, .94, y + .075, r=.07); [ring(p, x, y, .058, .37, 1, 0) for x in (.26, .74)]
@shape("race", "medal", "Medalha", .34, .50)
def _(p): p.poly([(.14, 0), (.42, 0), (.60, .46), (.34, .50)]); p.poly([(.86, 0), (.58, 0), (.52, .14), (.68, .50), (.72, .42)]); p.disc(.5, .70, .30); p.disc(.5, .70, .235, 0); p.poly(star(5, .20, .085, c=(.5, .70)))
@shape("race", "arrowbars", "Seta com riscas", 1.1, .36)
def _(p):
    for k in range(4): p.poly([(.115 * k, .30), (.115 * k + .075, .30), (.115 * k + .075, .70), (.115 * k, .70)])
    p.poly([(.47, .30), (.66, .30), (.66, .02), (1, .5), (.66, .98), (.66, .70), (.47, .70)])

# ---- Fogo e tribal
@shape("fire", "flames_curl", "Chamas enroladas", 2.2, .60)
def _(p):
    p.rect(.94, .04, 1, .96)
    for k, (y, l, s) in enumerate(((.14, .72, 1), (.32, .95, -1), (.50, .66, 1), (.68, .98, -1), (.86, .74, 1))):
        p.blade([(1, y), (1 - l * .35, y - .07 * s), (1 - l * .75, y + .03 * s), (1 - l, y - .04 * s)], .175, .0); p.blade([(1 - l * .42, y + .01), (1 - l * .60, y + .11 * s), (1 - l * .50, y + .15 * s)], .05, .0)
@shape("fire", "flames_split", "Chamas em leque", 2.0, .76)
def _(p):
    for k in range(9): t = k / 8; p.blade([(1, .42 + .16 * t), (.70, .30 + .40 * t), (.36 + .10 * abs(t - .5), .14 + .72 * t), (.02 + .5 * abs(t - .5), .0 + 1.0 * t)], .115, .0)
@shape("fire", "flame_ring", "Aro em chamas", .56)
def _(p):
    q = []
    for k in range(16): a = math.radians(22.5 * k); q += [(.5 + .31 * math.cos(a), .5 + .31 * math.sin(a)), (.5 + (.50 if k % 2 else .42) * math.cos(a + .30), .5 + (.50 if k % 2 else .42) * math.sin(a + .30))]
    p.poly(q); p.disc(.5, .5, .25, 0)
@shape("fire", "embers", "Brasas", 1.8, .70)
def _(p):
    r = random.Random(44)
    for _i in range(80):
        x = r.random() ** .7; y = r.uniform(.04, .96); q = .006 + .030 * x * r.random(); p.poly([(x - q, y), (x, y - q * 2.1), (x + q, y), (x, y + q * 1.3)])
@shape("fire", "tribal_d", "Tribal asa", 1.8, .62)
def _(p):
    for k in range(5): p.blade([(.98 - .04 * k, .74 - .03 * k), (.74 - .07 * k, .56 - .02 * k), (.52 - .09 * k, .22 + .09 * k), (.30 - .07 * k, .02 + .15 * k)], .105, .0)
    p.blade([(1, .84), (.66, .92), (.30, .84), (.06, .96)], .09, .0)
@shape("fire", "tribal_e", "Tribal nó", 1.4, .60)
def _(p):
    for s in (1, -1):
        g = lambda q: [(x, .5 + s * (y - .5)) for x, y in q]
        p.blade(g([(.5, .44), (.72, .10), (.96, .24), (.80, .46), (.66, .36)]), .12, .01); p.blade(g([(.5, .44), (.28, .10), (.04, .24), (.20, .46), (.34, .36)]), .12, .01); p.blade(g([(.5, .34), (.56, .14), (.5, 0)]), .07, .0)
    p.poly([(.5, .28), (.60, .5), (.5, .72), (.40, .5)]); p.poly([(.5, .40), (.545, .5), (.5, .60), (.455, .5)], 0)
@shape("fire", "tribal_f", "Tribal dragão", 2.3, .62)
def _(p):
    p.blade([(1, .40), (.80, .16), (.56, .44), (.34, .70), (.12, .52), (0, .62)], .17, .0)
    for x, y, u, v in ((.90, .26, .84, -.01), (.76, .20, .62, .02), (.62, .36, .44, .14), (.46, .56, .28, .30), (.30, .68, .12, .30)): p.blade([(x, y), ((x + u) / 2, (y + v) / 2 - .03), (u, v)], .075, .0)
    for x, y, u, v in ((.80, .26, .74, .54), (.62, .46, .60, .84), (.44, .66, .40, .98), (.24, .64, .16, .92)): p.blade([(x, y), ((x + u) / 2 + .04, (y + v) / 2), (u, v)], .07, .0)
@shape("fire", "thorns", "Arame farpado", 2.4, .22)
def _(p):
    band(p, lambda x: .5 + .10 * math.sin(x * 40), .11); band(p, lambda x: .5 - .10 * math.sin(x * 40), .11)
    for k in range(6): x = .08 + .168 * k; p.poly([(x - .028, .02), (x + .004, .42), (x + .028, .98), (x - .004, .58)]); p.poly([(x + .028, .02), (x + .004, .58), (x - .028, .98), (x - .004, .42)])
@shape("fire", "lava", "Lava a escorrer", 1.8, .70)
def _(p):
    r = random.Random(19); q = [(0, 0), (1, 0), (1, .22)]
    for k in range(9): x = 1 - (k + .5) / 9; h = r.uniform(.40, .98); q += spline([(x + .052, .20), (x + .034, h * .7), (x + .030, h - .02), (x, h), (x - .030, h - .02), (x - .034, h * .7), (x - .052, .20)], 6)
    p.poly(q + [(0, .22)])
@shape("fire", "slashx", "Golpe cruzado", .80, .60)
def _(p):
    for s in (0, 1): p.blade([(s, .04), (.5, .46), (1 - s, .98)], .13, .0); p.blade([(1 - s, .98), (.5, .54), (s, .04)], .05, .0)
@shape("fire", "bite", "Dentes afiados", 1.5, .56)
def _(p):
    for s in (1, -1):
        g = lambda y: .5 - s * (.5 - y); f = lambda x: .22 - .16 * math.sin(x * math.pi)
        p.poly([(x / 40, g(f(x / 40) - .055)) for x in range(41)] + [(x / 40, g(f(x / 40) + .02)) for x in range(40, -1, -1)])
        for k in range(8): x = .10 + .114 * k; p.poly([(x - .054, g(f(x - .054))), (x + .054, g(f(x + .054))), (x, g(f(x) + (.36 if k in (1, 6) else .22)))])
@shape("fire", "bolts", "Relâmpago ramificado", 2.2, .60)
def _(p):
    def go(q, w):
        for a, b in zip(q, q[1:]): p.poly([(a[0], a[1] - w), (b[0], b[1] - w * .8), (b[0], b[1] + w * .8), (a[0], a[1] + w)])
    go([(1, .30), (.80, .46), (.84, .52), (.58, .50), (.62, .60), (.34, .54), (.38, .66), (0, .72)], .045); go([(.80, .46), (.62, .24), (.66, .20), (.40, .08)], .028); go([(.60, .56), (.46, .82), (.50, .84), (.28, .98)], .026); go([(.36, .60), (.20, .40), (.22, .36), (.06, .26)], .02)

# ---- Laterais
@shape("side", "ondachoque", "Onda de choque", 2.8, .62)
def _(p):
    for k in range(7):
        x = .92 - .135 * k; w = .060 - .006 * k; h = .50 - .02 * k
        p.poly([(x - .10 * math.cos(t) , .5 + h * math.sin(t)) for t in (math.radians(-90 + 6 * i) for i in range(31))][::-1] + [(x - w - .10 * math.cos(t), .5 + h * math.sin(t)) for t in (math.radians(-90 + 6 * i) for i in range(31))])
@shape("side", "prisma", "Prisma", 2.8, .64)
def _(p):
    p.poly([(.62, .06), (.80, .94), (.46, .94)]); p.poly([(.625, .22), (.735, .84), (.52, .84)], 0); p.poly([(1, .30), (1, .37), (.70, .52), (.685, .47)])
    for k in range(6): p.poly([(.55, .50 + .035 * k), (.55, .52 + .035 * k), (0, .16 + .165 * k), (0, .06 + .165 * k)])
@shape("side", "asa", "Asa aberta", 2.7, .66)
def _(p):
    for k in range(8): t = k / 7; p.blade([(.98, .82 - .10 * t), (.76 - .02 * k, .62 - .20 * t), (.44 - .02 * k, .52 - .26 * t + .28 * (1 - t)), (.02 + .055 * k, .94 - .92 * t)], .10, .0)
@shape("side", "marca", "Marca de travagem", 2.9, .44)
def _(p):
    r = random.Random(3)
    for y in (.20, .72):
        for k in range(4): band(p, lambda x, y=y, k=k: y + .055 * k + .03 * math.sin(x * 5 + y * 9), lambda x: .034 * min(1, .25 + x * 1.4), .02 * k, 1 - .015 * k)
        for _i in range(60): x = r.random() ** 1.5 * .8; v = y - .03 + r.random() * .22; p.rect(x, v, x + r.uniform(.01, .035), v + .010, 0)
@shape("side", "fita", "Fita ao vento", 2.8, .60)
def _(p):
    for k in range(3): band(p, lambda x, k=k: .22 + .26 * k + (.13 + .02 * k) * math.sin(x * 7.2 + k * .9) * (1.15 - x * .5), lambda x, k=k: (.19 - .035 * k) * abs(math.sin(x * 3.6 + .5 + k * .45)) ** .7 + .012)
@shape("side", "hexaflow", "Hexágonos em fuga", 2.8, .62)
def _(p):
    r = random.Random(50); k = 2.8 / .62
    for i in range(18):
        for j in range(6):
            x, y = .03 + i * .0555, .10 + j * .175 + (.0875 if i % 2 else 0); q = .105 * (x ** .75)
            if r.random() < .35 + x * .75 and q > .012: p.poly([(x + (a - .5) * q / .5 / k, y + (b - .5) * q / .5) for a, b in ngon(6, .5, 0)])
            if q > .07 and r.random() < .4: p.poly([(x + (a - .5) * q * .55 / .5 / k, y + (b - .5) * q * .55 / .5) for a, b in ngon(6, .5, 0)], 0)
@shape("side", "lamina", "Lâmina larga", 3.0, .52)
def _(p): p.poly([(0, .74), (.30, .40), (.70, .20), (1, 0), (1, .52), (.74, .66), (.40, .72)]); p.poly([(.06, .84), (.42, .80), (.76, .76), (1, .62), (1, .74), (.70, .90), (.34, 1)]); p.poly([(.36, .56), (.80, .34), (.96, .28), (.70, .52)], 0)
@shape("side", "recorte", "Recorte técnico", 2.8, .56)
def _(p):
    p.poly([(0, .30), (.18, .30), (.24, .12), (.62, .12), (.68, .30), (1, .30), (1, .56), (.74, .56), (.68, .74), (.30, .74), (.24, .56), (0, .56)]); p.poly([(.27, .22), (.59, .22), (.64, .38), (.71, .47), (.65, .64), (.33, .64), (.28, .48), (.21, .38)], 0)
    for k in range(6): p.poly([(.33 + .05 * k, .30), (.355 + .05 * k, .30), (.325 + .05 * k, .56), (.30 + .05 * k, .56)])
    p.rect(0, .84, .20, .92); p.rect(.24, .84, .90, .92); p.rect(.94, .84, 1, .92)
@shape("side", "serpente", "Serpente", 2.8, .60)
def _(p):
    f = lambda x: .5 + .27 * math.sin(x * 12.0 + .4) * (1.05 - .35 * x); band(p, f, lambda x: .05 + .16 * min(1, x * 1.6), 0, .90, 90)
    for i in range(30): x = .05 + .028 * i; h = (.03 + .10 * min(1, x * 1.6)) * .55; p.poly([(x - .010, f(x)), (x, f(x) - h), (x + .010, f(x)), (x, f(x) + h)], 0)
    y = f(.90); p.poly([(.88, y - .13), (.95, y - .11), (1, y), (.95, y + .11), (.88, y + .13)]); p.disc(.945, y - .035, .010, 0)
@shape("side", "batimento", "Batimento", 3.0, .50)
def _(p):
    q = [(0, .56), (.20, .56), (.24, .42), (.28, .56), (.38, .56), (.415, .70), (.46, .06), (.51, .96), (.555, .44), (.585, .56), (.70, .56), (.745, .38), (.79, .56), (1, .56)]
    for a, b in zip(q, q[1:]): p.poly([(a[0] - .006, a[1] - .035), (a[0] + .006, a[1] - .035), (b[0] + .006, b[1] - .035), (b[0] + .006, b[1] + .035), (b[0] - .006, b[1] + .035), (a[0] - .006, a[1] + .035)])
@shape("side", "grelhaviva", "Grelha a desfazer", 2.8, .62)
def _(p):
    r = random.Random(61)
    for i in range(24):
        for j in range(7):
            x, y = i / 24, j / 7
            if r.random() < .12 + x * .95: s = .5 + .4 * x; o = (1 - x) * .06; a, b = x + r.uniform(-o, o) * .3, min(.86, max(0, y + r.uniform(-o, o) * 1.6)); p.poly([(a + .012, b), (a + .012 + .036 * s, b), (a + .036 * s, b + .13 * s), (a, b + .13 * s)])
@shape("side", "gume", "Gume triplo", 3.0, .46)
def _(p):
    for k in range(3): y = .02 + .33 * k; p.poly([(.10 * k, y + .16), (.24 + .08 * k, y + .02), (1, y), (.95 - .02 * k, y + .15), (.62, y + .13), (.58, y + .27), (.40, y + .15)])
@shape("side", "vortice", "Vórtice", 2.8, .66)
def _(p):
    for k in range(9): a = k / 9; p.blade([(.98, .5 + .46 * math.cos(a * 6.283)), (.74, .5 + .40 * math.cos(a * 6.283 + .9)), (.44, .5 + .26 * math.cos(a * 6.283 + 1.9)), (.02, .5 + .05 * math.cos(a * 6.283 + 3))], .075, .008)

# ---- Padroes
@shape("wrap", "scales", "Escamas", 2.4, .90)
def _(p):
    for j in range(12, -1, -1):
        for i in range(-1, 13):
            x, y = i / 12 + (.0417 if j % 2 else 0), j / 12; p.disc(x, y, .068, 0); p.disc(x, y, .054)
@shape("wrap", "zebra", "Zebra", 2.8, .90)
def _(p):
    y, x = np.mgrid[0:W, 0:W] / W; f = np.sin(34 * x + 5 * np.sin(5 * y + 2 * x) + 1.4 * np.sin(13 * y + 9 * x)); p.im.paste(Image.fromarray(((f > .08) * 255).astype(np.uint8)), (PAD, PAD))
@shape("wrap", "leopard", "Leopardo", 2.4, .90)
def _(p):
    r = random.Random(15)
    for i in range(9):
        for j in range(8):
            x, y = (i + .5 + r.uniform(-.2, .2)) / 9, (j + .5 + r.uniform(-.2, .2)) / 8; q = r.uniform(.036, .050); a0 = r.uniform(0, 6)
            for k in range(3): a = a0 + 2.09 * k; p.line([(x + q * math.cos(a + t * .5), y + q * math.sin(a + t * .5)) for t in range(3)], .022)
@shape("wrap", "giraffe", "Girafa", 2.4, .90)
def _(p):
    r = np.random.RandomState(8); pt = r.rand(46, 2) * 1.2 - .1; y, x = np.mgrid[0:W, 0:W] / W; d = np.sort(np.stack([np.hypot(x - a, (y - b)) for a, b in pt]), 0); p.im.paste(Image.fromarray((((d[1] - d[0]) > .026) * 255).astype(np.uint8)), (PAD, PAD))
@shape("wrap", "splinter", "Camuflado de cortes", 2.4, .90)
def _(p):
    r = random.Random(33)
    for _i in range(24): x, y, a, l = r.uniform(0, 1), r.uniform(0, 1), r.choice((-.5, .5, .15)) + r.uniform(-.1, .1), r.uniform(.14, .30); w = r.uniform(.03, .08); c, s = math.cos(a), math.sin(a); p.poly([(x, y), (x + l * c, y + l * s), (x + l * c * .8 - w * s, y + l * s * .8 + w * c), (x - w * s * .4, y + w * c * 1.4)])
@shape("wrap", "digital", "Camuflado digital", 2.4, .90)
def _(p):
    r = np.random.RandomState(4); g = nd.gaussian_filter(r.rand(40, 40), 2.1, mode="wrap") + nd.gaussian_filter(r.rand(40, 40), .8, mode="wrap") * .16; g = g > np.percentile(g, 56)
    for j, i in np.argwhere(g): p.rect(i / 40, j / 40, (i + 1) / 40 + .002, (j + 1) / 40 + .002)
@shape("wrap", "carbon", "Carbono entrançado", 2.2, .80)
def _(p):
    for i in range(20):
        for j in range(20):
            if (i + j) % 4 < 2: p.rect(i / 20 + .004, j / 20 + .004, (i + 1) / 20 - .004, (j + 1) / 20 - .004)
@shape("wrap", "plaid", "Xadrez escocês", 2.4, .90)
def _(p):
    for k in range(5): a = .03 + .2 * k; p.rect(a, 0, a + .07, 1); p.rect(a + .11, 0, a + .125, 1)
    for k in range(5):
        a = .03 + .2 * k
        for i in range(60):
            if i % 2: p.rect(i / 60, a, (i + 1) / 60, a + .07)
        p.rect(0, a + .11, 1, a + .125)
@shape("wrap", "dots", "Bolinhas", 2.2, .80)
def _(p):
    for i in range(12):
        for j in range(11): p.disc((i + .5) / 12, (j + (.25 if i % 2 else .75)) / 11, .030)
@shape("wrap", "triangles", "Triângulos soltos", 2.4, .90)
def _(p):
    r = random.Random(71)
    for i in range(14):
        for j in range(8):
            if r.random() < .15 + .75 * i / 13: x, y = i / 14, j / 8; g = .008; p.poly([(x + g, y + .125 - g), (x + .0714 - g, y + .125 - g), (x + .0357, y + g)] if (i + j) % 2 else [(x + g, y + g), (x + .0714 - g, y + g), (x + .0357, y + .125 - g)])
@shape("wrap", "clouds", "Nuvens", M, .56)
def _(p):
    r = random.Random(2); p.rect(0, .80, 1, 1)
    for k in range(34): x = k / 33; p.disc(x, .82 - .10 * math.sin(x * 9) ** 2, r.uniform(.05, .10))
    for _i in range(9): x, y = r.uniform(.05, .95), r.uniform(.12, .50); [p.disc(x + .035 * q, y + .02 * abs(q), .042 - .008 * abs(q)) for q in (-2, -1, 0, 1, 2)]
@shape("wrap", "grid80", "Horizonte dos anos 80", 2.8, .80)
def _(p):
    p.disc(.5, .46, .30); p.rect(0, .50, 1, 1, 0)
    for k in range(4): p.rect(.1, .30 + .055 * k, .9, .312 + .055 * k + .004 * k, 0)
    p.rect(0, .50, 1, .515)
    for k in range(7): y = .515 + .485 * (k / 6.6) ** 1.8; p.rect(0, y, 1, y + .006 + .002 * k)
    for k in range(-12, 13): x = .5 + .035 * k; u = .5 + .20 * k; p.poly([(x - .002, .51), (x + .002, .51), (u + .007, 1), (u - .007, 1)])
@shape("wrap", "brick", "Tijolos", 2.4, .80)
def _(p):
    for j in range(9):
        for i in range(-1, 8): x = (i + (.5 if j % 2 else 0)) / 7; p.rect(max(0, x + .007), j / 9 + .010, max(0, min(1, x + 1 / 7 - .007)), (j + 1) / 9 - .010, r=.008) if min(1, x + 1 / 7 - .007) - max(0, x + .007) > .02 else None
@shape("wrap", "inkdrops", "Tinta atirada", 2.8, .90)
def _(p):
    r = random.Random(90)
    for _i in range(11):
        x, y, q = r.uniform(.05, .95), r.uniform(.1, .9), r.uniform(.03, .10); p.disc(x, y, q)
        for _j in range(9): a = r.uniform(0, 6.28); l = q * r.uniform(1.2, 2.2); p.blade([(x + q * .7 * math.cos(a), y + q * .7 * math.sin(a)), (x + l * .9 * math.cos(a), y + l * .9 * math.sin(a)), (x + l * math.cos(a), y + l * math.sin(a))], q * .35, q * .10); p.disc(x + l * math.cos(a), y + l * math.sin(a), q * r.uniform(.06, .16))

# ---- Formas
for sid, name, fn in (
        ("octagon", "Octógono", lambda p: p.poly(ngon(8, .53, 22.5))), ("heptagon", "Heptágono", lambda p: p.poly(ngon(7))), ("star6", "Estrela de seis", lambda p: p.poly(star(6, .5, .29))), ("star8", "Estrela de oito", lambda p: p.poly(star(8, .5, .24))),
        ("ringthin", "Aro fino", lambda p: (p.disc(.5, .5, .5), p.disc(.5, .5, .455, 0))), ("hexframe", "Aro hexagonal", lambda p: (p.poly(ngon(6)), p.poly(ngon(6, .39), 0))), ("triframe", "Aro triangular", lambda p: (p.poly([(.5, .03), (1, .93), (0, .93)]), p.poly([(.5, .25), (.81, .81), (.19, .81)], 0))),
        ("diamondframe", "Aro em losango", lambda p: (p.poly([(.5, 0), (1, .5), (.5, 1), (0, .5)]), p.poly([(.5, .18), (.82, .5), (.5, .82), (.18, .5)], 0))), ("starframe", "Aro em estrela", lambda p: (p.poly(star(5)), p.poly(star(5, .33, .135), 0))),
        ("xmark", "Cruz em X", lambda p: (p.poly(rot([(.36, -.12), (.64, -.12), (.64, 1.12), (.36, 1.12)], 45)), p.poly(rot([(-.12, .36), (1.12, .36), (1.12, .64), (-.12, .64)], 45)))),
        ("pill", "Cápsula", lambda p: p.rect(0, .22, 1, .78, r=.28)), ("shield", "Escudo", lambda p: p.poly(spline([(.04, .06), (.5, .0), (.96, .06)]) + spline([(.96, .06), (.94, .55), (.5, 1)]) + spline([(.5, 1), (.06, .55), (.04, .06)]))),
        ("arch", "Arco", lambda p: (p.disc(.5, .5, .5), p.rect(0, .5, 1, 1), p.disc(.5, .5, .30, 0), p.rect(.20, .5, .80, 1.05, 0))), ("leaf", "Folha", lambda p: p.poly(spline([(0, 1), (.04, .40), (.46, .04), (1, 0)]) + spline([(1, 0), (.96, .54), (.60, .96), (0, 1)]))),
        ("notch", "Retângulo cortado", lambda p: p.poly([(0, .15), (.82, .15), (1, .40), (1, .85), (.18, .85), (0, .60)])), ("blob", "Mancha", lambda p: p.poly(spline([(.5, .02), (.80, .10), (.98, .38), (.82, .62), (.86, .90), (.52, .98), (.24, .84), (.03, .62), (.16, .34), (.20, .10), (.5, .02)])))):
    shape("shapes", sid, name, .40)(fn)

# ---- Icones
@shape("icons", "wolf", "Lobo", .46)
def _(p):
    h = [(.5, 1), (.36, .84), (.30, .66), (.06, .54), (.14, .34), (.10, .0), (.34, .20), (.5, .25)]; p.poly(h + [(1 - x, y) for x, y in h[::-1]])
    for s in (0, 1): f = lambda q: [(1 - x if s else x, y) for x, y in q]; p.poly(f([(.24, .44), (.42, .52), (.40, .58), (.28, .54)]), 0); p.poly(f([(.16, .10), (.27, .22), (.19, .32)]), 0); p.poly(f([(.33, .67), (.45, .72), (.46, .84), (.38, .80)]), 0)
    p.poly([(.44, .84), (.56, .84), (.5, .92)], 0)
@shape("icons", "bull", "Touro", .56, .44)
def _(p):
    h = [(.5, .98), (.40, .94), (.36, .70), (.27, .52), (.10, .52), (.20, .40), (.30, .34), (.16, .30), (.03, .06), (.20, .18), (.40, .20), (.5, .24)]; p.poly(h + [(1 - x, y) for x, y in h[::-1]])
    for s in (-1, 1): p.poly([(.5 + s * .16, .46), (.5 + s * .07, .54), (.5 + s * .15, .56)], 0); p.disc(.5 + s * .05, .84, .022, 0)
@shape("icons", "eagle", "Águia", .90, .50)
def _(p):
    for s in (0, 1):
        f = lambda q: [(1 - x if s else x, y) for x, y in q]
        for k in range(6): p.blade(f([(.54, .36 + .04 * k), (.76 - .02 * k, .20 + .09 * k), (1.0 - .06 * k, .02 + .14 * k)]), .115, .0)
    p.poly([(.5, .08), (.58, .20), (.60, .56), (.66, .98), (.5, .84), (.34, .98), (.40, .56), (.42, .20)]); p.poly([(.5, .20), (.545, .27), (.5, .30)], 0)
@shape("icons", "spider", "Aranha", .46)
def _(p):
    p.disc(.5, .60, .17); p.disc(.5, .36, .105)
    for s in (-1, 1):
        for a, b, c in (((.10, .32), (.28, .16), (.34, -.0)), ((.10, .38), (.34, .32), (.46, .14)), ((.10, .42), (.36, .56), (.46, .80)), ((.10, .46), (.26, .70), (.30, .99))): p.line([(.5 + s * a[0] * .6, a[1]), (.5 + s * b[0], b[1]), (.5 + s * c[0], c[1])], .035)
    p.poly([(.5, .50), (.54, .58), (.5, .66), (.46, .58)], 0)
@shape("icons", "scorpion", "Escorpião", .50)
def _(p):
    for k in range(5): p.disc(.44 + .015 * k, .84 - .105 * k, .115 - .008 * k)
    p.blade([(.50, .42), (.62, .22), (.80, .16), (.92, .30), (.86, .46)], .13, .06); p.poly([(.80, .42), (.93, .44), (.82, .58)])
    for s in (-1, 1): p.line([(.44 + s * .08, .84), (.44 + s * .26, .92), (.44 + s * .24, 1.0)], .045); p.disc(.44 + s * .30, .92, .075) ; p.poly([(.44 + s * .30, .94), (.44 + s * .40, .86), (.44 + s * .40, .98)], 0)
    for k in range(3):
        for s in (-1, 1): y = .74 - .10 * k; p.line([(.46 + s * .08, y), (.46 + s * .24, y - .05), (.46 + s * .30, y + .05)], .025)
@shape("icons", "shark", "Tubarão", .90, .40)
def _(p):
    p.poly(spline([(0, .16), (.14, .46), (.40, .30), (.70, .34), (1, .56)]) + spline([(1, .56), (.80, .74), (.50, .78), (.20, .62), (.02, .92)]) + [(.09, .54)]); p.poly([(.46, .34), (.50, .0), (.64, .34)]); p.poly([(.56, .72), (.44, 1), (.68, .74)])
    p.disc(.88, .50, .014, 0)
    for k in range(4): p.line([(.70 + .024 * k, .48), (.685 + .024 * k, .64)], .011, 0)
@shape("icons", "rose", "Rosa", .36, .46)
def _(p):
    p.disc(.5, .30, .30); p.blade([(.5, .58), (.52, .80), (.48, 1)], .06, .04); p.poly(spline([(.52, .82), (.72, .64), (.92, .68)]) + spline([(.92, .68), (.78, .84), (.52, .82)])); p.poly(spline([(.50, .74), (.30, .60), (.12, .66)]) + spline([(.12, .66), (.26, .80), (.50, .74)]))
    c = [(.5 + (.03 + .023 * k) * math.cos(k * .72), .30 + (.03 + .023 * k) * math.sin(k * .72)) for k in range(12)]; p.line(spline(c, 8), .024, 0)
@shape("icons", "dice", "Dado", .34)
def _(p):
    p.rect(.04, .04, .96, .96, r=.16)
    for x, y in ((.27, .27), (.73, .27), (.5, .5), (.27, .73), (.73, .73)): p.disc(x, y, .085, 0)
@shape("icons", "clover", "Trevo", .36, .44)
def _(p):
    for a in (45, 135, 225, 315): x, y = .5 + .20 * math.cos(math.radians(a)), .36 + .20 * math.sin(math.radians(a)); p.disc(x, y, .175)
    p.blade([(.5, .40), (.54, .74), (.66, 1)], .03, .07)
    for a in (45, 135, 225, 315): p.line([(.5, .36), (.5 + .24 * math.cos(math.radians(a)), .36 + .24 * math.sin(math.radians(a)))], .014, 0)
@shape("icons", "anchor", "Âncora", .36, .44)
def _(p):
    p.disc(.5, .12, .12); p.disc(.5, .12, .055, 0); p.rect(.455, .22, .545, .92); p.rect(.28, .30, .72, .38, r=.02)
    p.poly([(.5 + .44 * math.cos(math.radians(a)), .52 + .46 * math.sin(math.radians(a))) for a in range(8, 173, 6)] + [(.5 + .32 * math.cos(math.radians(a)), .52 + .33 * math.sin(math.radians(a))) for a in range(172, 7, -6)])
    for s in (-1, 1): p.poly([(.5 + s * .50, .70), (.5 + s * .42, .46), (.5 + s * .26, .64)])
@shape("icons", "rooster", "Galo", .42, .50)
def _(p):
    p.poly(spline([(.66, .20), (.60, .40), (.40, .50), (.24, .36), (.20, .14), (.06, .10), (.04, .40), (.20, .72), (.46, .82), (.70, .72), (.82, .50), (.84, .26), (.80, .14), (.70, .13), (.66, .20)])); p.poly([(.84, .18), (1, .24), (.84, .28)])
    for x, y in ((.68, .09), (.75, .06), (.82, .10)): p.disc(x, y, .045)
    p.disc(.86, .34, .035); p.disc(.77, .19, .018, 0); p.blade([(.32, .50), (.46, .66), (.64, .62)], .07, .0, 0)
    for x in (.42, .56): p.line([(x, .80), (x, .95)], .03); p.line([(x - .05, .97), (x + .08, .97)], .03)
@shape("icons", "katana", "Espadas cruzadas", .70, .60)
def _(p):
    for m in (0, 1):
        f = lambda q: [(1 - x if m else x, y) for x, y in q]
        p.blade(f([(.80, .76), (.52, .42), (.16, .02)]), .055, .012); p.poly(f([(.73, .78), (.85, .67), (.88, .71), (.76, .82)])); p.poly(f([(.80, .78), (.84, .74), (1.0, .93), (.95, .98)]))
        for k in range(3): p.line(f([(.855 + .04 * k, .845 + .045 * k), (.885 + .04 * k, .815 + .045 * k)]), .012, 0)
@shape("icons", "rocket", "Foguetão", .36, .56)
def _(p):
    p.poly(spline([(.5, 0), (.70, .24), (.70, .60), (.62, .76)]) + spline([(.38, .76), (.30, .60), (.30, .24), (.5, 0)])); p.poly([(.70, .46), (.92, .72), (.90, .88), (.66, .74)]); p.poly([(.30, .46), (.08, .72), (.10, .88), (.34, .74)]); p.disc(.5, .32, .085, 0); p.poly([(.42, .80), (.58, .80), (.54, .90), (.5, 1), (.46, .90)])
@shape("icons", "smile", "Sorriso maroto", .36)
def _(p):
    p.disc(.5, .5, .5); p.disc(.33, .40, .062, 0); p.poly(rot([(.56, .37), (.76, .37), (.76, .43), (.56, .43)], -10, (.66, .40)), 0)
    p.poly(spline([(.20, .56), (.34, .74), (.56, .80), (.80, .60)]) + spline([(.80, .60), (.58, .69), (.38, .65), (.20, .56)]), 0)
@shape("icons", "compass", "Rosa dos ventos", .44)
def _(p):
    p.poly(star(4, .5, .085)); p.poly(rot(star(4, .34, .07), 45)); p.disc(.5, .5, .36); p.disc(.5, .5, .325, 0); p.poly(star(4, .5, .085)); p.poly(rot(star(4, .30, .07), 45)); p.disc(.5, .5, .035, 0)

# ---- Autocolantes: marcas inventadas
@shape("stickers", "st_trovao", "Trovão Escapes", .95, .28)
def _(p): p.poly([(.06, 0), (1, 0), (.94, 1), (0, 1)]); words(p, "TROVÃO", (.12, .08, .72, .66), "muscle", 0); words(p, "ESCAPES", (.12, .74, .56, .92), "text", 0); p.poly([(.88, .08), (.76, .54), (.83, .54), (.78, .94), (.93, .42), (.85, .42), (.92, .08)], 0)
@shape("stickers", "st_lince", "Lince Óleos", .60, .46)
def _(p):
    p.poly(spline([(.5, 0), (.78, .30), (.90, .58), (.76, .90), (.5, 1), (.24, .90), (.10, .58), (.22, .30), (.5, 0)])); words(p, "LINCE", (.22, .46, .78, .70), "speed", 0); words(p, "ÓLEOS", (.34, .75, .66, .87), "text", 0); p.poly([(.36, .40), (.38, .20), (.46, .30), (.54, .30), (.62, .20), (.64, .40)], 0)
@shape("stickers", "st_vulcao", "Vulcão Travões", .90, .30)
def _(p): p.poly([(0, .96), (.12, .30), (.20, .30), (.32, .96)]); p.poly([(.10, .20), (.13, .02), (.16, .14), (.19, .0), (.22, .20)]); words(p, "VULCÃO", (.36, .04, 1, .62), "wide"); words(p, "TRAVÕES", (.36, .72, .74, .96), "text"); p.rect(.78, .80, 1, .88)
@shape("stickers", "st_nove", "Nove Mil Rpm", .60, .34)
def _(p): words(p, "9000", (0, .04, 1, .70), "italic"); p.rect(0, .80, .30, .90); words(p, "RPM OU NADA", (.34, .77, 1, .97), "text")
@shape("stickers", "st_foca", "Foca Injeção", .74, .26)
def _(p): p.rect(0, 0, 1, 1, r=.30); p.rect(.022, .06, .978, .94, 0, r=.26); words(p, "FOCA", (.08, .18, .50, .82), "speed"); words(p, "INJEÇÃO", (.55, .20, .92, .48), "text"); words(p, "ELETRÓNICA", (.55, .58, .92, .80), "text")
@shape("stickers", "st_rebenta", "Rebenta a Reta", .90, .34)
def _(p): p.poly([(.5 + .5 * math.cos(math.radians(a * 7.5)) * (1 if a % 2 else .86), .5 + .5 * math.sin(math.radians(a * 7.5)) * (1 if a % 2 else .76)) for a in range(48)]); words(p, "REBENTA", (.16, .20, .84, .52), "muscle", 0); words(p, "A RETA", (.28, .58, .72, .78), "muscle", 0)
@shape("stickers", "st_diesel", "Fumo Negro", .80, .30)
def _(p):
    words(p, "FUMO", (.30, .04, 1, .52), "wide"); words(p, "NEGRO", (.30, .58, 1, .98), "wide")
    for x, y, q in ((.06, .84, .05), (.09, .66, .075), (.15, .46, .10), (.13, .22, .12), (.21, .30, .075)): p.disc(x, y, q)
@shape("stickers", "st_tdi", "Binário em Baixo", .74, .26)
def _(p): p.poly([(0, .12), (1, 0), (1, .88), (0, 1)]); words(p, "BINÁRIO", (.06, .20, .60, .74), "italic", 0); words(p, "EM BAIXO", (.64, .20, .95, .44), "text", 0); words(p, "1900 RPM", (.64, .54, .95, .74), "text", 0)
@shape("stickers", "st_garagem", "Garagem da Avó", .66, .40)
def _(p):
    p.poly([(.5, 0), (1, .36), (1, 1), (0, 1), (0, .36)]); p.poly([(.5, .10), (.93, .41), (.93, .93), (.07, .93), (.07, .41)], 0); words(p, "GARAGEM", (.15, .44, .85, .62), "muscle"); words(p, "DA AVÓ", (.28, .69, .72, .84), "muscle")
@shape("stickers", "st_vidro", "Frágil", .46, .32)
def _(p): p.rect(0, 0, 1, 1, r=.06); words(p, "FRÁGIL", (.08, .10, .92, .48), "text", 0); words(p, "BINÁRIO", (.08, .56, .60, .70), "text", 0); words(p, "A MAIS", (.08, .78, .52, .90), "text", 0); p.poly([(.70, .58), (.90, .58), (.87, .74), (.815, .78), (.815, .88), (.87, .92), (.73, .92), (.785, .88), (.785, .78), (.73, .74)], 0)
@shape("stickers", "st_peso", "Sem Peso", .52, .22)
def _(p): words(p, "SEM PESO", (0, .02, 1, .52), "speed"); words(p, "NEM RÁDIO, NEM BANCOS", (0, .64, 1, .84), "text"); p.rect(0, .92, 1, 1)
@shape("stickers", "st_kaminari", "Relâmpago 73", .50, .50)
def _(p): p.poly(ngon(8, .53, 22.5)); p.poly(ngon(8, .47, 22.5), 0); p.poly(ngon(8, .44, 22.5)); words(p, "73", (.24, .24, .76, .62), "speed", 0); words(p, "RELÂMPAGO", (.20, .70, .80, .80), "text", 0)
@shape("stickers", "st_qr", "Código quadrado", .28)
def _(p):
    r = random.Random(402)
    for i in range(17):
        for j in range(17):
            if r.random() < .5: p.rect(i / 17, j / 17, (i + 1) / 17 + .003, (j + 1) / 17 + .003)
    for x, y in ((0, 0), (10 / 17, 0), (0, 10 / 17)): p.rect(x - .003, y - .003, x + 8 / 17, y + 8 / 17, 0); p.rect(x, y, x + 7 / 17, y + 7 / 17); p.rect(x + 1 / 17, y + 1 / 17, x + 6 / 17, y + 6 / 17, 0); p.rect(x + 2 / 17, y + 2 / 17, x + 5 / 17, y + 5 / 17)
@shape("stickers", "st_combustivel", "Só Gasóleo", .34, .40)
def _(p):
    p.rect(.04, .02, .66, .74, r=.06); p.rect(.13, .11, .57, .34, 0, r=.03); p.line([(.66, .30), (.78, .30), (.78, .60), (.90, .60), (.90, .20), (.76, .08)], .055); words(p, "SÓ", (.24, .42, .46, .54), "text", 0); words(p, "GASÓLEO", (.0, .82, 1, 1), "wide")


FONT = os.path.join(ROOT, "data/assets/fonts")
CATEGORIES = [("stripes", "Riscas"), ("race", "Corrida"), ("fire", "Fogo e tribal"), ("side", "Laterais"), ("wrap", "Padrões"), ("shapes", "Formas"), ("icons", "Ícones"), ("stickers", "Autocolantes"), ("text", "Letras e números")]


def main():
    fonts = [os.path.join(d, f) for d, _, fs in os.walk(os.path.join(ROOT, "data/assets")) for f in fs if f.lower().endswith((".ttf", ".otf"))]
    for ch in "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ":
        shape("text", "char_" + ch, ch, .30, .40)(lambda p, ch=ch: p.text(ch, fonts[0]))
    # Algarismos de corrida, inclinados, e os sinais que faltavam
    race = os.path.join(ROOT, "tools/hud/fonts/italic.ttf")
    for ch in "0123456789":
        shape("text", "race_" + ch, ch + " de corrida", .30, .40)(lambda p, ch=ch: p.text(ch, race))
    for sid, ch, name in (("hash", "#", "Cardinal"), ("amp", "&", "E comercial"), ("excl", "!", "Exclamação"), ("quest", "?", "Interrogação"), ("percent", "%", "Percentagem"), ("plus", "+", "Mais"), ("slash", "/", "Barra"), ("euro", "€", "Euro"), ("at", "@", "Arroba")):
        shape("text", "sign_" + sid, name, .30, .40)(lambda p, ch=ch: p.text(ch, fonts[0]))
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
