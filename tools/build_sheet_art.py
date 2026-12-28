#!/usr/bin/env python3
"""Transforma as folhas de art/sheets (fundo verde, rodas marcadas a azul) nas imagens que o jogo usa:
  data/assets/cars/<id>_{paint,trim,mask}.png   paint: tom e contorno da chapa | trim: tudo o que nao leva tinta
                                                 mask: R=vidro, G=asa de origem
  data/assets/cars/<id>_kit<1..4>_*.png          o mesmo para os kits, recortados na posicao do carro de origem
  data/assets/wheels.png + data/wheels.json      as jantes, uma por carro
  data/car_anchors.json e o visual_profile de data/cars.json (rodas, altura e pontos de encaixe)
Uso: python3 tools/build_sheet_art.py [--preview pasta]   (precisa de numpy, scipy, pillow e opencv-python)
"""
import glob
import json
import multiprocessing
import os
import re
import sys
import cv2
import numpy as np
from PIL import Image
from scipy import ndimage as nd

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SHEETS = os.path.join(ROOT, "art/sheets/")
OUT = os.path.join(ROOT, "data/assets/")

# Numero na folha -> numero do carro no jogo (os que nao aparecem sao iguais)
RENUMBER = {21: 76, 22: 77, 23: 78, 24: 79, 25: 80, 26: 81, 27: 82, 28: 83, 29: 21, 30: 22, 31: 23, 32: 24, 33: 25, 34: 26,
            35: 27, 36: 28, 37: 29, 38: 30, 39: 31, 40: 32, 41: 33, 42: 34, 43: 35, 44: 88, 45: 89, 46: 90, 47: 106, 48: 107,
            49: 108, 50: 109, 51: 110, 52: 111, 53: 112, 54: 113, 55: 114, 56: 115, 57: 36, 58: 37, 59: 38, 60: 39, 61: 40,
            62: 41, 63: 42, 64: 43, 65: 44, 66: 45, 67: 46, 68: 47, 69: 48, 70: 49, 71: 50, 72: 61, 73: 62, 74: 63, 75: 64,
            76: 65, 77: 66, 78: 67, 79: 68, 80: 69, 81: 70, 82: 71, 83: 72, 84: 73, 85: 51, 86: 52, 87: 53, 88: 54, 89: 55,
            90: 56, 91: 57, 92: 58, 93: 59, 94: 60, 95: 91, 96: 92, 97: 93, 98: 94, 99: 95, 100: 96, 101: 97, 102: 98,
            103: 99, 104: 100, 105: 101, 106: 102, 107: 103, 108: 104, 109: 105, 110: 87, 111: 74, 112: 75, 113: 84, 114: 85, 115: 86}

# As marcacoes abaixo usam o numero da folha. Coordenadas em pixeis das vistas de detalhe (ver front_view / rear_view).
# Farois, cromados e refletores: caixas a volta de cada peca, na vista da frente (celula 400x231)
FRONT_PARTS = {
    1: [(195, 65, 300, 125)], 2: [(240, 72, 300, 118)], 3: [(65, 38, 285, 130)], 4: [(193, 62, 302, 126), (258, 148, 298, 180)],
    5: [(135, 80, 300, 140)], 6: [(240, 101, 305, 147)], 8: [(230, 84, 275, 121)], 9: [(160, 69, 265, 123)], 10: [(150, 54, 275, 121)],
    11: [(168, 73, 280, 120)], 12: [(130, 53, 268, 116)], 14: [(170, 86, 285, 138)], 15: [(148, 90, 292, 150)],
    16: [(190, 89, 292, 145)], 17: [(178, 65, 296, 119)], 19: [(80, 42, 280, 125)], 21: [(150, 71, 252, 121)], 22: [(175, 81, 288, 128)],
    23: [(155, 161, 315, 201)], 24: [(208, 186, 315, 231), (110, 0, 200, 61)], 25: [(222, 181, 300, 228), (105, 0, 195, 61)],
    26: [(170, 73, 262, 135)], 27: [(188, 65, 260, 137)], 29: [(275, 135, 340, 190)], 31: [(185, 139, 330, 184)],
    32: [(130, 92, 272, 139), (228, 184, 298, 214)], 34: [(295, 149, 330, 194)], 35: [(185, 79, 295, 126)],
    37: [(115, 38, 260, 105)], 39: [(272, 148, 326, 195)],
    43: [(235, 80, 295, 145)], 45: [(185, 65, 272, 148)], 46: [(228, 147, 320, 194)],
    48: [(200, 77, 300, 144)], 49: [(150, 162, 222, 197)], 50: [(165, 64, 285, 124)], 
    53: [(168, 123, 338, 228), (260, 38, 310, 173)], 54: [(218, 53, 288, 213)], 55: [(198, 66, 290, 126), (115, 138, 190, 166)],
    56: [(258, 145, 335, 225)], 59: [(165, 85, 285, 142)], 60: [(162, 75, 305, 135)], 
    63: [(250, 61, 285, 121)], 64: [(150, 71, 295, 131)], 65: [(195, 61, 285, 146)], 66: [(160, 67, 290, 147)], 
    69: [(202, 63, 270, 131)], 71: [(185, 29, 240, 126)], 
    74: [(224, 84, 280, 156)], 79: [(224, 85, 282, 153)], 
    81: [(190, 80, 275, 150)], 83: [(220, 85, 305, 148)], 
    91: [(130, 53, 305, 168)], 
    93: [(183, 76, 262, 130)], 95: [(222, 73, 298, 136), (228, 156, 318, 193)], 
    99: [(160, 47, 225, 109)], 100: [(160, 59, 222, 107)], 
    104: [(125, 61, 212, 101)], 105: [(170, 66, 262, 114)], 106: [(168, 50, 250, 110)],
    107: [(140, 55, 222, 115), (195, 145, 262, 205)], 109: [(135, 60, 218, 107)],
    110: [(155, 85, 210, 165), (180, 135, 250, 225), (55, 43, 98, 73)], 111: [(250, 64, 272, 164)], 112: [(252, 72, 328, 164)],
    113: [(190, 79, 278, 144)], 114: [(190, 99, 325, 159)], 
}
# Farois sem contorno escuro completo: desenhados a mao, nas mesmas vistas
FRONT_POLY = {
    13: [(246, 120), (306, 120), (306, 141), (246, 141)], 33: [(212, 132), (232, 88), (262, 78), (280, 92), (292, 132)],
    36: [(258, 228), (264, 162), (322, 157), (330, 168), (298, 228)], 38: [(42, 38), (70, 32), (140, 66), (225, 92), (175, 94), (100, 76)],
    42: [(112, 60), (145, 55), (185, 80), (240, 112), (205, 114), (140, 90)], 44: [(280, 155), (330, 160), (305, 229), (262, 229)],
    49: [(205, 74), (258, 72), (280, 120), (222, 121)], 51: [(170, 118), (180, 77), (270, 77), (288, 115)],
    58: [(198, 110), (212, 90), (245, 80), (270, 88), (272, 122), (230, 128), (205, 122)],
    62: [(224, 80), (234, 70), (254, 74), (270, 100), (270, 124), (256, 130), (236, 116), (224, 98)],
    67: [(182, 90), (205, 81), (244, 80), (262, 118), (260, 127), (195, 124)], 70: [(217, 62), (234, 60), (247, 114), (229, 116)],
    72: [(188, 85), (200, 74), (225, 73), (252, 90), (266, 128), (230, 126), (200, 110)],
    73: [(177, 90), (205, 84), (244, 94), (270, 136), (258, 142), (208, 136)], 76: [(207, 94), (254, 88), (272, 140), (224, 142)],
    80: [(243, 94), (278, 91), (289, 145), (253, 146)], 84: [(215, 100), (232, 92), (255, 92), (269, 125), (265, 147), (235, 143), (218, 128)],
    85: [(90, 30), (110, 25), (168, 60), (212, 107), (198, 110), (128, 84)], 86: [(192, 76), (222, 80), (285, 132), (262, 134), (196, 98)],
    87: [(82, 31), (145, 50), (272, 114), (205, 98), (140, 78), (100, 60)], 89: [(130, 70), (205, 76), (262, 127), (222, 122), (165, 92)],
    90: [(128, 50), (158, 58), (237, 107), (208, 109), (142, 74)], 92: [(166, 45), (200, 53), (291, 113), (262, 114), (180, 75)],
    96: [(240, 87), (284, 85), (290, 130), (238, 132)], 97: [(130, 76), (165, 70), (212, 77), (222, 107), (158, 106)],
    98: [(104, 66), (122, 63), (198, 64), (212, 96), (138, 97)], 101: [(144, 92), (156, 58), (204, 59), (218, 92)],
    102: [(128, 68), (162, 61), (210, 64), (222, 97), (158, 96)], 103: [(160, 102), (170, 68), (210, 63), (222, 102)],
    108: [(186, 84), (190, 74), (240, 71), (247, 106), (190, 108)],
    116: [(209, 114), (212, 105), (371, 139), (352, 179), (237, 170)],
    117: [(206, 122), (250, 106), (290, 107), (400, 140), (400, 182), (340, 177), (275, 152)],
    118: [(59, 79), (65, 73), (150, 76), (240, 96), (332, 141), (312, 171), (220, 159), (175, 149), (125, 114), (100, 99)],
    119: [(137, 110), (370, 131), (375, 149), (362, 181), (320, 190), (270, 184), (200, 131), (155, 125)],
    120: [(240, 173), (250, 148), (265, 113), (295, 109), (320, 118), (345, 140), (365, 180), (285, 178)],
    121: [(262, 180), (275, 125), (285, 113), (317, 115), (332, 138), (340, 175)],
    122: [(175, 102), (200, 101), (280, 112), (332, 140), (339, 181), (300, 168), (230, 146)],
    123: [(120, 90), (200, 95), (300, 114), (345, 128), (342, 152), (325, 174), (262, 168), (275, 188), (321, 200), (300, 213), (220, 201), (172, 150)],
    124: [(255, 165), (265, 154), (305, 148), (345, 148), (357, 160), (372, 210), (367, 222), (280, 226), (267, 220)],
    125: [(234, 122), (340, 121), (355, 150), (367, 182), (377, 210), (290, 195), (265, 175)],
    126: [(190, 151), (215, 136), (250, 131), (342, 146), (342, 236), (223, 236)],
    127: [(276, 247), (400, 242), (400, 282), (385, 294), (285, 292)],
    128: [(242, 170), (250, 143), (280, 143), (332, 153), (350, 180), (255, 179)],
    129: [(235, 95), (270, 91), (325, 115), (370, 152), (350, 150), (305, 130)],
    130: [(365, 295), (400, 292), (400, 358), (340, 352)],
    131: [(140, 49), (180, 52), (300, 102), (350, 139), (340, 147), (265, 132), (215, 109)],
    132: [(235, 82), (242, 75), (295, 82), (317, 100), (325, 120), (317, 135), (270, 135), (250, 107)],
    133: [(175, 97), (185, 82), (205, 82), (235, 105), (260, 140), (257, 162), (245, 167), (215, 150), (185, 120)],
    134: [(267, 254), (282, 236), (320, 231), (355, 232), (372, 249), (385, 286), (340, 296), (300, 289), (275, 271)],
}
# Nestes, as marcas da frente sao so para-choques cromados
CHROME_ONLY = (23, 24, 25, 29, 31, 34, 36, 39, 44, 46, 53, 55, 127, 130)
REAR_POLY = {46: [(5, 153), (33, 151), (34, 196), (20, 194), (6, 172)]}
# Emblemas de marca a apagar da chapa, em fracoes do comprimento
BADGES = {86: [(0.668, 0.094, 0.704, 0.136)], 87: [(0.679, 0.107, 0.701, 0.136)]}
# Para-choques cromados na vista de tras (celula 392x235)
REAR_PARTS = {
    23: [(2, 188, 151, 225)], 25: [(2, 178, 72, 218)], 29: [(4, 120, 36, 170)], 31: [(2, 149, 38, 194)],
    34: [(4, 134, 49, 169)], 36: [(2, 99, 45, 174)], 39: [(6, 122, 30, 166)], 40: [(4, 104, 82, 204)], 44: [(4, 135, 66, 205)],
    52: [(3, 128, 94, 150)], 53: [(2, 90, 101, 190)], 54: [(4, 80, 39, 170)], 56: [(2, 110, 55, 175)],
    110: [(6, 170, 80, 230)],
}
# Pecas cromadas ou pretas inteiras, em fracoes do comprimento do carro (x0, y0, x1, y1 a partir do canto superior esquerdo)
FULL_PARTS = {54: [(0.352, 0.231, 0.60, 0.275), (0.595, 0.214, 0.703, 0.275), (0.0, 0.156, 0.019, 0.232), (0.966, 0.175, 1.0, 0.237), (0.225, 0.0, 0.305, 0.072)], 24: [(0.0, 0.215, 0.084, 0.255)],
              111: [(0.950, 0.290, 1.0, 0.37), (0.0, 0.290, 0.058, 0.36)], 115: [(0.930, 0.203, 1.0, 0.245), (0.0, 0.198, 0.054, 0.238)]}
# Capotas e tejadilhos pretos, em fracoes do comprimento: ai o cinzento escuro nao e tinta
DARK_TOP = {8: [(0.18, 0.0, 0.52, 0.125)], 12: [(0.18, 0.0, 0.52, 0.115)], 13: [(0.32, 0.0, 0.74, 0.10)], 18: [(0.18, 0.0, 0.42, 0.10)],
            37: [(0.28, 0.0, 0.60, 0.075)], 113: [(0.02, 0.02, 0.36, 0.145)]}
# Linha da mala por baixo da asa de origem, na vista de tras: o que esta acima sai quando se monta outra asa
WING = {
    1: [(15, 60), (138, 58)], 2: [(30, 63), (110, 62), (160, 50)], 3: [(30, 54), (115, 52), (155, 45)],
    4: [(40, 72), (66, 86), (160, 88), (168, 66)], 6: [(25, 60), (45, 68), (143, 62), (168, 38)], 7: [(20, 60), (50, 75), (165, 72)],
    11: [(30, 58), (48, 60), (130, 60), (148, 46)], 14: [(18, 72), (45, 80), (130, 78), (158, 66)], 15: [(15, 78), (40, 85), (125, 84), (160, 72)],
    16: [(20, 80), (55, 88), (150, 80), (182, 70)], 17: [(25, 45), (45, 56), (130, 50), (170, 40)], 18: [(33, 64), (112, 62)],
    21: [(25, 60), (42, 64), (90, 52)], 22: [(28, 50), (38, 55), (100, 54), (128, 42)], 23: [(16, 98), (28, 108), (66, 86)],
    27: [(35, 84), (55, 88), (165, 86), (178, 66)], 28: [(33, 36), (58, 42), (190, 32)], 30: [(30, 68), (40, 70), (92, 50)],
    32: [(20, 40), (50, 62), (108, 66)], 33: [(33, 84), (60, 84), (180, 60)], 34: [(14, 84), (25, 86), (80, 58)],
    35: [(20, 58), (110, 58), (165, 46)], 38: [(12, 42), (95, 44), (130, 26)], 40: [(35, 66), (70, 66), (142, 42)],
    42: [(5, 96), (100, 98), (180, 80)], 45: [(38, 60), (110, 63), (155, 48)], 57: [(16, 78), (95, 80), (160, 72)],
    63: [(8, 98), (30, 98), (130, 58)], 65: [(10, 92), (130, 92), (158, 70)], 71: [(38, 60), (90, 62), (205, 50)],
    78: [(24, 95), (45, 100), (100, 72)], 82: [(14, 92), (30, 104), (72, 84)], 85: [(10, 100), (40, 120), (118, 104), (130, 80), (165, 45)],
    86: [(8, 72), (105, 72), (162, 78)], 88: [(5, 50), (80, 80), (165, 66), (180, 60)], 98: [(24, 60), (40, 68), (95, 62)],
    100: [(18, 60), (85, 62), (98, 48)], 103: [(24, 58), (75, 60), (80, 50)], 108: [(28, 62), (75, 64), (110, 52)],
    112: [(30, 68), (60, 74), (145, 62)], 114: [(45, 60), (60, 76), (210, 78), (220, 60)],
}
# Aberturas por onde se ve o fundo (nao sao vidro), em fracoes do comprimento
SEE_THROUGH = {130: [(0.0, 0.05, 0.12, 0.30), (0.0, 0.17, 0.19, 0.30)], 54: [(0.20, 0.0, 0.32, 0.10)], 67: [(0.05, 0.0, 0.19, 0.075)], 94: [(0.0, 0.0, 0.30, 0.09)]}


# Folhas de kits (kits_*.jpg): quatro por carro, uma linha por carro.
# Kits de heroi: so a quarta coluna destas folhas. (folha, linha) -> (numero na folha dos carros, kit: 5 = cinema, 6 = jogo)
# herois_1, linha 2, e um Mustang GT de 2005, que ainda nao existe no jogo.
HERO_KITS = {(1, 0): (58, 6), (1, 2): (37, 6), (2, 0): (1, 6), (2, 1): (19, 6), (2, 2): (6, 6),
             (3, 0): (6, 5), (3, 1): (19, 5), (3, 2): (15, 5), (4, 0): (4, 5), (4, 1): (29, 5), (4, 2): (1, 5)}
# Kits que sao o proprio carro de origem
WRONG_KITS = {122: (1,), 123: (1,)}
KIT_SPAN = (.18, 1.08, 1.22)  # a tela do kit vai de -0.18 a 1.08 comprimentos e ate 1.22 alturas do carro


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def reading_order(items, tol):
    items = sorted(items, key=lambda t: t[1])
    lines, cur = [], [items[0]]
    for t in items[1:]:
        if t[1] - cur[-1][1] > tol:
            lines.append(cur)
            cur = [t]
        else:
            cur.append(t)
    lines.append(cur)
    return [t for line in lines for t in sorted(line, key=lambda t: t[0])]


def greenness(im):
    i = im.astype(np.int16)
    return i[..., 1] - np.maximum(i[..., 0], i[..., 2])


def fit_circle(mask):
    ys, xs = np.where(mask)
    cn, _ = cv2.findContours(mask.astype(np.uint8), cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_NONE)
    p = max(cn, key=len)[:, 0].astype(np.float64)
    if ys.max() - ys.min() < (xs.max() - xs.min()) * .95:  # o guarda-lamas tapa o topo da roda
        p = p[p[:, 1] > ys.min() + (ys.max() - ys.min()) * .35]
    sol = np.linalg.lstsq(np.c_[2 * p, np.ones(len(p))], (p ** 2).sum(1), rcond=None)[0]
    return sol[0], sol[1], float(np.sqrt(sol[2] + sol[0] ** 2 + sol[1] ** 2))


def find_cars(im):
    i = im.astype(np.int16)
    blue = ((i[..., 0] - np.maximum(i[..., 1], i[..., 2])) > 90).astype(np.uint8)
    blue = cv2.morphologyEx(blue, cv2.MORPH_OPEN, np.ones((5, 5), np.uint8))
    n, disc_lab, st, _ = cv2.connectedComponentsWithStats(blue)
    n2, car_lab, st2, _ = cv2.connectedComponentsWithStats((greenness(im) < 90).astype(np.uint8))
    cars = {}
    for j in range(1, n):
        if st[j][4] > 2000:
            cx, cy = int(st[j][0] + st[j][2] / 2), int(st[j][1] + st[j][3] / 2)
            cars.setdefault(car_lab[cy, cx], []).append((cx, j))
    found = [(st2[c][0] + st2[c][2] / 2, st2[c][1] + st2[c][3], st2[c][:4], c, [j for _, j in sorted(d)]) for c, d in cars.items()]
    assert all(len(f[4]) == 2 for f in found), "cada carro precisa de duas rodas azuis"
    return disc_lab, car_lab, reading_order(found, 90)


class Car:
    """Um carro recortado da folha: cor sem verde, opacidade, vidros, vaos das rodas e silhueta."""

    def __init__(self, im, disc_lab, car_lab, item, num):
        self.num = num
        x, y, w, h = (int(v) for v in item[2])
        pad = 12
        y0, x0 = max(0, y - pad), max(0, x - pad)
        win = (slice(y0, min(im.shape[0], y + h + pad)), slice(x0, min(im.shape[1], x + w + pad)))
        rgb = im[win].astype(np.float32)
        green = rgb[..., 1] - np.maximum(rgb[..., 0], rgb[..., 2])
        self.discs = [fit_circle(disc_lab[win] == j) for j in item[4]]
        blue = nd.binary_dilation(np.isin(disc_lab[win], item[4]), iterations=2)
        alpha = np.clip((165 - green) / 130, 0, 1)
        alpha[~nd.binary_dilation(car_lab[win] == item[3], iterations=5)] = 0
        self._colours(rgb, green)

        sil = nd.binary_fill_holes(nd.binary_closing(np.pad(alpha > .42, 6), iterations=2))[6:-6, 6:-6]
        sil = self._largest(sil)
        solid = nd.binary_opening(sil, np.ones((1, 9)))
        sil = self._largest(sil & ~(sil & ~nd.binary_dilation(solid, iterations=3)))  # antenas
        self.sil = sil
        ys, xs = np.where(sil)
        self.x0, self.x1, self.y0 = int(xs.min()), int(xs.max()) + 1, int(ys.min())
        self.width = self.x1 - self.x0
        self._separate(blue, alpha)

    def _colours(self, rgb, green):
        self.r = float(np.mean([d[2] for d in self.discs]))
        rgb[..., 1] = np.minimum(rgb[..., 1], np.maximum(rgb[..., 0], rgb[..., 2]) + 4)
        self.green = green
        self.rgb, self.lum, self.sat = rgb, rgb.mean(2), rgb.max(2) - rgb.min(2)

    def _separate(self, blue, alpha):
        if self.num in BADGES:
            spot = self._fraction_boxes(BADGES[self.num]).astype(np.uint8)
            self.rgb = cv2.inpaint(u8(self.rgb), spot, 5, cv2.INPAINT_TELEA).astype(np.float32)
            self.lum, self.sat = self.rgb.mean(2), self.rgb.max(2) - self.rgb.min(2)
        self._wells(blue)
        self.wing = self._wing_mask()
        self._glass(alpha)
        body = self.sil & (self.glass < .05) & ~self.well & (self.sat < 30) & (self.lum > 70)
        self.ref = float(np.median(self.lum[body]))
        self._materials()

    @staticmethod
    def _largest(mask):
        lab, n = nd.label(mask)
        return lab == 1 + int(np.argmax(nd.sum(mask, lab, range(1, n + 1))))

    def _wells(self, blue):
        yy, xx = np.mgrid[0:blue.shape[0], 0:blue.shape[1]]
        black = ((self.lum < 34) & (self.sat < 40)) | blue
        zone = np.zeros_like(blue)
        for cx, cy, r in self.discs:
            zone |= (xx - cx) ** 2 + (yy - cy) ** 2 < (r * 1.45) ** 2
        well = nd.binary_propagation(blue, mask=black & zone)
        self.well = nd.binary_dilation(nd.binary_opening(well) | blue)
        reach = []
        for cx, cy, r in self.discs:
            rr = np.hypot(xx - cx, yy - cy)
            m = self.well & (yy < cy) & (rr < r * 1.45)
            reach.append(float(np.percentile(rr[m], 97)) if m.any() else r)
        self.arch = max(reach)

    def _see_through(self, box, pane):
        return self.through[box][pane].mean() > .5

    # Vistas de detalhe onde foram marcadas as pecas
    def front_view(self):
        a, b = self.x1 - int(self.width * .205), self.x1 + 4
        return a, int(np.where(self.sil[:, a:b].any(1))[0][0]), 2600 / 2002 / 2.6

    def rear_view(self):
        a, b = max(0, self.x0 - 3), self.x0 + int(self.width * .215)
        return a, int(np.where(self.sil[:, a:b].any(1))[0][0]), 2000 / 1960 / 1.6

    def _wing_mask(self):
        m = np.zeros_like(self.sil)
        if self.num in WING:
            a, u, k = self.rear_view()
            px, py = [a + p[0] * k for p in WING[self.num]], [u + p[1] * k for p in WING[self.num]]
            cols = np.arange(m.shape[1])
            deck = np.interp(cols, px, py)
            m = (np.arange(m.shape[0])[:, None] < deck[None, :]) & (cols <= px[-1])[None, :]
        return m

    def _fraction_boxes(self, boxes):
        m = np.zeros_like(self.sil)
        for bx0, by0, bx1, by1 in boxes:
            m[int(self.y0 + by0 * self.width):int(self.y0 + by1 * self.width), int(self.x0 + bx0 * self.width):int(self.x0 + bx1 * self.width)] = True
        return m

    def _glass(self, alpha):
        inner = nd.distance_transform_edt(self.sil)
        see = np.maximum((1 - alpha) * (inner > 2.5), np.clip((self.green - 14) / 30, 0, 1) * (inner > 5))
        holes = see > .35
        self.through = self.wing | self._fraction_boxes(SEE_THROUGH.get(self.num, []))
        glass = np.zeros(self.sil.shape, np.float32)
        opacity = np.where(inner > 2.5, 1, alpha) * self.sil
        lab, _ = nd.label(nd.binary_dilation(holes))
        tone = self.lum / np.median(self.lum[self.sil & (self.lum > 90)])
        shaded = self.sil & (tone > .27) & (tone < .80) & (self.sat < 34) & ~self.well
        self.frame = np.zeros_like(self.sil)
        self.pillars, self.dark_pillars = self._pillars(lab, holes, tone)
        for i, box in enumerate(nd.find_objects(lab), 1):
            box = tuple(slice(max(0, b.start - 44), b.stop + 44) for b in box)
            pane = lab[box] == i
            if (holes[box] & pane).sum() < 60:
                continue
            if self._see_through(box, pane):
                opacity[box] = np.where(pane, alpha[box], opacity[box])
                continue
            glass[box] = np.maximum(glass[box], np.where(pane, see[box], 0))
            # Bancos do desenho: sombras escuras dentro do contorno do vidro. O jogo desenha o interior.
            q = np.pad(pane, 4).astype(np.uint8)
            cn, _ = cv2.findContours(q, cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_NONE)
            hull = np.zeros_like(q)
            cv2.fillPoly(hull, [cv2.convexHull(max(cn, key=len))], 1)
            hull = hull[4:-4, 4:-4] > 0
            along = np.linspace(0, 1, pane.shape[1])[None, :]
            # O sombreado cinzento do vidro faz parte dele; o que sai do contorno e pilar ou moldura
            grown = nd.binary_propagation(pane, mask=pane | (shaded[box] & nd.binary_dilation(pane, iterations=26)))
            soft = hull & self.sil[box] & (tone[box] > .27) & (tone[box] < .92) & (self.sat[box] < 34)
            tint = nd.binary_propagation(pane, mask=pane | (soft & nd.binary_dilation(pane, iterations=26)))
            glass[box] = np.maximum(glass[box], (tint & hull).astype(np.float32))
            grown |= tint
            cell = self._window_cell(box, pane, hull, tone[box])
            if cell is not None:
                glass[box] = np.maximum(glass[box], cell.astype(np.float32))
                grown |= cell
            self.frame[box] |= grown & ~hull
            dark = hull & ~pane & ~grown & (along < .74) & ((self.lum[box] < 118) | (self.sat[box] > 40)) & self.sil[box]
            dl, _ = nd.label(dark)
            for j, sub in enumerate(nd.find_objects(dl), 1):
                m = dl[sub] == j
                if m.sum() < 120 or min(m.shape) < 9:
                    continue
                t = np.zeros_like(pane)
                t[sub] = m
                glass[box] = np.maximum(glass[box], (nd.binary_dilation(t, iterations=2) & hull).astype(np.float32))
        self.glass = glass * ~self.well
        self.alpha = opacity * ~self.well

    def _window_cell(self, box, pane, hull, tone):
        """O vidro inteiro: tudo o que esta dentro da linha preta que contorna a janela, incluindo o sombreado dos cantos."""
        line = nd.binary_dilation(tone < .25) & ~pane
        inside = self.sil[box] & ~self.well[box] & ~line & (tone < .76) & (self.sat[box] < 40) & ~self.pillars[box]
        cell = nd.binary_propagation(pane, mask=pane | (inside & nd.binary_dilation(pane, iterations=42)))
        cell = nd.binary_opening(cell, iterations=2) | pane
        cell = nd.binary_propagation(pane, mask=cell)
        if cell.sum() > (hull | pane).sum() * 1.75 + 250:
            return None  # saiu da janela por uma falha da linha
        cell = cv2.medianBlur(nd.binary_dilation(cell).astype(np.uint8), 9) > 0
        return (cell & ~self.pillars[box]) | pane

    @staticmethod
    def _pillars(lab, holes, tone):
        """Pilares entre janelas vizinhas: uma faixa ao meio do intervalo, linha a linha, para o vidro nao os tapar."""
        out, black = np.zeros(lab.shape, bool), np.zeros(lab.shape, bool)
        panes = [(b, i) for i, b in enumerate(nd.find_objects(lab), 1) if (holes[b] & (lab[b] == i)).sum() >= 60]
        panes.sort(key=lambda p: p[0][1].start)
        for (ba, ia), (bb, ib) in zip(panes, panes[1:]):
            top, bottom = max(ba[0].start, bb[0].start), min(ba[0].stop, bb[0].stop)
            rows, mids, gaps = [], [], []
            for y in range(top, bottom):
                left, right = np.where(lab[y] == ia)[0], np.where(lab[y] == ib)[0]
                if len(left) and len(right) and right[0] > left[-1]:
                    rows.append(y), mids.append((left[-1] + right[0]) / 2), gaps.append(right[0] - left[-1])
            if len(rows) < 12 or not 5 < np.median(gaps) < 90:
                continue
            half = max(4.5, .17 * float(np.median(gaps)))
            slope, start = np.polyfit(rows, mids, 1)
            ys = np.arange(max(0, top - 30), min(lab.shape[0], bottom + 30))
            xs = np.arange(lab.shape[1])[None, :]
            out[ys] |= np.abs(xs - (start + slope * ys)[:, None]) < half
            # Pilar pintado ou preto? Decide-se pelo tom do meio; um preto e preto de cima a baixo
            between = np.zeros(lab.shape, bool)
            for y in rows:
                left, right = np.where(lab[y] == ia)[0][-1], np.where(lab[y] == ib)[0][0]
                between[y, left + 1:right] = True
            if np.median(tone[between]) < .66:
                black |= nd.binary_dilation(between, structure=np.array([[0, 1, 0]] * 3, bool), iterations=12)
        return out, black

    def _enclosed(self, view, boxes):
        """Peca delimitada por linhas escuras dentro de cada caixa."""
        a, u, k = view
        out = np.zeros_like(self.sil)
        local = cv2.GaussianBlur(self.lum, (0, 0), 4)
        line = (self.lum < self.ref * .62) | (self.lum < local - 12)
        for bx0, by0, bx1, by1 in boxes:
            win = (slice(max(0, int(u + by0 * k)), int(u + by1 * k)), slice(max(0, int(a + bx0 * k)), int(a + bx1 * k)))
            free = ~line[win] | ~self.sil[win]
            edge = np.zeros_like(free)
            edge[0], edge[-1], edge[:, 0], edge[:, -1] = True, True, True, True
            inside = ~nd.binary_propagation(edge & free, mask=free) & self.sil[win]
            inside = nd.binary_opening(np.pad(inside, 4), iterations=2)[4:-4, 4:-4]
            if inside.mean() < .22:
                print('  folha', self.num, 'peca pouco delimitada', (bx0, by0, bx1, by1), round(float(inside.mean()), 2))
            out[win] |= inside
        return out

    def _dark(self, tone):
        return 1 - smooth(.40, .56, tone)

    def _marked_parts(self):
        full = self._fraction_boxes(FULL_PARTS.get(self.num, [])) & self.sil
        parts = self._enclosed(self.front_view(), FRONT_PARTS.get(self.num, []))
        self.lamp = None if self.num in CHROME_ONLY else parts.copy()
        parts |= self._enclosed(self.rear_view(), REAR_PARTS.get(self.num, []))
        for view, poly in ((self.front_view, FRONT_POLY), (self.rear_view, REAR_POLY)):
            if self.num in poly:
                a, u, k = view()
                shape = np.zeros(self.sil.shape, np.uint8)
                cv2.fillPoly(shape, [np.int32([(a + px * k, u + py * k) for px, py in poly[self.num]])], 1)
                parts |= (shape > 0) & self.sil
                if poly is FRONT_POLY and self.num not in CHROME_ONLY:
                    self.lamp = (shape > 0) & self.sil
        return parts | full

    def _materials(self):
        tone = self.lum / self.ref
        colored = smooth(32, 60, self.sat)
        dark = self._dark(tone)
        near_glass = nd.binary_dilation(self.glass > .3, iterations=9)
        dark = np.where(near_glass, np.maximum(dark, 1 - smooth(.62, .74, tone)), dark)
        dark = np.maximum(dark, self._fraction_boxes(DARK_TOP.get(self.num, [])) * (1 - smooth(.74, .84, tone)))
        dark = np.maximum(dark, cv2.GaussianBlur((self.frame & ~(self.glass > .5)).astype(np.float32), (0, 0), .7))
        trim = np.maximum(colored, dark)
        parts = self._marked_parts()
        # Farolins: as celulas brancas ficam dentro do contorno das vermelhas
        lab, _ = nd.label(nd.binary_closing((self.sat > 45) & self.sil, iterations=2))
        for i, box in enumerate(nd.find_objects(lab), 1):
            if box[1].start > self.x0 + self.width * .13:
                continue
            m = np.pad(lab[box] == i, 1).astype(np.uint8)
            if m.sum() < 90:
                continue
            cn, _ = cv2.findContours(m, cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_NONE)
            hull = np.zeros_like(m)
            cv2.fillPoly(hull, [cv2.convexHull(max(cn, key=len))], 1)
            parts[box] |= hull[1:-1, 1:-1] > 0
        self.parts = parts
        self.trim = np.maximum(trim, cv2.GaussianBlur(parts.astype(np.float32), (0, 0), .8))
        self._clean_window_frames(tone)

    def _clean_window_frames(self, tone):
        """A volta dos vidros so leva tinta o que pertence mesmo a chapa: restos presos entre a borracha e o vidro ficam pretos."""
        zone = cv2.dilate((self.glass > .5).astype(np.uint8), cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (75, 75))) > 0
        paint = self.sil & (self.trim < .75) & (self.glass < .5) & ~self.well
        solid = nd.binary_opening(paint, iterations=2)
        lab, n = nd.label(solid)
        index = range(1, n + 1)
        area = nd.sum(solid, lab, index)
        bright = nd.median(tone, lab, index) if n else []
        # Os espelhos ficam a frente das janelas e tambem levam tinta
        xs = np.where((self.glass > .5).any(0))[0]
        front = xs[0] + (xs[-1] - xs[0]) * .56 if len(xs) else 0
        where = [c[1] for c in nd.center_of_mass(solid, lab, index)] if n else []
        keep = [i for i, a, b, x in zip(index, area, bright, where) if a > area.max() * .03 or (a > 70 and b > .95) or (a > 90 and x > front and b > .55)]
        kept = nd.binary_dilation(np.isin(lab, keep), iterations=2)
        far = cv2.dilate((self.glass > .5).astype(np.uint8), cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (131, 131))) > 0
        stray = paint & ~kept & ((zone & (tone < .90)) | (far & (tone < .70)))
        stray |= self.dark_pillars & paint & (tone < .93)
        self.trim = np.maximum(self.trim, cv2.GaussianBlur(stray.astype(np.float32), (0, 0), .6) * 1.25).clip(0, 1)
        self.trim[stray] = 1
        # Os restos encostados ao vidro, dentro da borracha, sao vidro mais claro
        lab, n = nd.label(nd.binary_opening(stray & ~self.pillars & ~self.dark_pillars))
        touch = nd.binary_dilation(self.glass > .5, iterations=5)
        for i, box in enumerate(nd.find_objects(lab), 1):
            m = lab[box] == i
            if m.sum() > 40 and touch[box][m].any():
                self.glass[box] = np.where(nd.binary_dilation(m, iterations=2) & stray[box] | m, 1, self.glass[box])
        # Borrachas e pilares sem tinta: pretos, como num carro, em vez do cinzento do desenho
        black = cv2.GaussianBlur((zone & (self.trim > .8) & (self.glass < .5) & (self.sat < 40) & (tone < .9)).astype(np.float32), (0, 0), .7)
        self.rgb = self.rgb * (1 - .62 * black[..., None])


class Kit(Car):
    """Um kit, trazido para a posicao e a escala do carro de origem: assim as pecas ja marcadas nele servem tambem aqui."""

    def __init__(self, sheet, item, base):
        im, disc_lab, car_lab = sheet
        self.num, self.base = base.num, base
        self.mx, self.my = int(base.width * .21), int(base.sil.shape[0] * .32)
        shape = (base.sil.shape[0] + self.my + 16, base.sil.shape[1] + 2 * self.mx)
        src = [fit_circle(disc_lab == j) for j in item[4]]
        self.discs = [(d[0] + self.mx, d[1] + self.my, d[2]) for d in base.discs]
        self.scale = k = (self.discs[1][0] - self.discs[0][0]) / (src[1][0] - src[0][0])
        m = np.float32([[k, 0, self.discs[0][0] - k * src[0][0]], [0, k, np.mean([d[1] for d in self.discs]) - k * np.mean([d[1] for d in src])]])

        def bring(a, flags):
            return cv2.warpAffine(a, m, (shape[1], shape[0]), flags=flags, borderValue=(0, 255, 0) if a.ndim == 3 else 0)

        rgb = bring(im, cv2.INTER_CUBIC).astype(np.float32)
        green = rgb[..., 1] - np.maximum(rgb[..., 0], rgb[..., 2])
        blue = nd.binary_dilation(self._tyres(green, src[0][2] * k) | (bring(np.isin(disc_lab, item[4]).astype(np.uint8), cv2.INTER_NEAREST) > 0), iterations=2)
        own = bring((car_lab == item[3]).astype(np.uint8), cv2.INTER_NEAREST) > 0
        alpha = np.clip((165 - green) / 130, 0, 1)
        # Sombra no chao: verde escuro ou preto, abaixo da carroçaria
        hub, r = np.mean([d[1] for d in self.discs]), self.tyre_r
        yy = np.arange(shape[0])[:, None]
        shade = np.clip((.62 - green / np.maximum(rgb[..., 1], 1)) / .35, 0, 1)
        alpha = np.where(yy > hub + r * .30, np.minimum(alpha, shade), alpha)
        black = rgb.max(2) < 58
        ground = black & (yy > hub + r * .84)
        alpha[cv2.dilate(ground.astype(np.uint8), np.ones((3, 3))) > 0] = 0
        line = cv2.morphologyEx((black & (yy > hub + r * .55)).astype(np.uint8), cv2.MORPH_OPEN, np.ones((1, 45), np.uint8))
        n, lab, st, _ = cv2.connectedComponentsWithStats(line)
        flat = [i for i in range(1, n) if st[i][1] + st[i][3] > hub + r * .90 and st[i][3] < r * .42]
        alpha[cv2.dilate(np.isin(lab, flat).astype(np.uint8), np.ones((9, 25))) > 0] = 0
        alpha[~nd.binary_dilation(own, iterations=5)] = 0
        self._colours(rgb, green)
        self.r = max(r, self.r)

        def moved(a):
            out = np.zeros(shape, a.dtype)
            out[self.my:self.my + a.shape[0], self.mx:self.mx + a.shape[1]] = a
            return out

        self.base_lum, self.base_parts = moved(base.lum), moved(base.parts)
        self.base_lamp = None if base.lamp is None else moved(base.lamp)
        self.base_glass = nd.binary_dilation(moved(base.glass) > .4, iterations=4)
        self.base_sil = nd.binary_dilation(moved(base.sil & ~base.wing), iterations=4)
        self.x0, self.y0, self.width = base.x0 + self.mx, base.y0 + self.my, base.width
        sil = nd.binary_fill_holes(nd.binary_closing(np.pad(alpha > .42, 6), iterations=2))[6:-6, 6:-6]
        thin = sil & ~nd.binary_dilation(nd.binary_opening(sil, np.ones((1, 9))), iterations=3)
        thin[:, :self.x0 + int(self.width * .22)] = False  # os apoios do aileron ficam, as antenas saem
        self.sil = self._largest(sil & ~thin)
        self._separate(blue, alpha)

    def _tyres(self, green, r):
        """Algumas folhas trazem o pneu desenhado a volta do disco azul: mede-o por baixo da roda, ate ao verde."""
        reach = []
        for cx, cy, _ in self.discs:
            for a in np.deg2rad(np.arange(60, 121, 4)):
                t = np.arange(r * 1.0, r * 1.36)
                ys, xs = (cy + t * np.sin(a)).astype(int).clip(0, green.shape[0] - 1), (cx + t * np.cos(a)).astype(int)
                out = np.where(green[ys, xs] > 25)[0]
                reach.append(t[out[0]] if len(out) else t[-1])
        self.tyre_r = float(np.median(reach))
        yy, xx = np.mgrid[0:green.shape[0], 0:green.shape[1]]
        ring = np.zeros(green.shape, bool)
        if self.tyre_r > r * 1.07:
            for cx, cy, _ in self.discs:
                ring |= np.hypot(xx - cx, yy - cy) < self.tyre_r + 4
        return ring

    def _dark(self, tone):
        # Carbono: os kits trazem pecas cinzento-escuras; fora da carroçaria de origem o limite sobe mais
        added = cv2.GaussianBlur((~self.base_sil).astype(np.float32), (0, 0), 1.5)
        lift = .30 if self.num >= 116 else .13  # nas folhas 116 a 134 o carbono e mais claro
        return 1 - smooth(.45 + lift * added, .61 + lift * added, tone)

    def _see_through(self, box, pane):
        return self.base_glass[box][pane].mean() < .25

    def _wing_mask(self):
        return np.zeros_like(self.sil)

    def _marked_parts(self):
        out = np.zeros_like(self.sil)
        self.lamp = None if self.base_lamp is None else out.copy()
        lab, _ = nd.label(self.base_parts)
        for i, (sy, sx) in enumerate(nd.find_objects(lab), 1):
            pad, reach = 8, 15
            y0, y1, x0, x1 = sy.start - pad, sy.stop + pad, sx.start - pad, sx.stop + pad
            area = self.lum[max(0, y0 - reach):y1 + reach, max(0, x0 - reach):x1 + reach]
            patch = self.base_lum[y0:y1, x0:x1]
            if min(area.shape[0] - patch.shape[0], area.shape[1] - patch.shape[1]) < reach:
                continue
            score = cv2.matchTemplate(area.astype(np.float32), patch.astype(np.float32), cv2.TM_CCOEFF_NORMED)
            _, best, _, at = cv2.minMaxLoc(score)
            part = lab == i
            lamp = self.lamp is not None and (part & self.base_lamp).any()
            if best < (.35 if lamp else .65):
                continue
            dx, dy = at[0] + max(0, x0 - reach) - x0, at[1] + max(0, y0 - reach) - y0
            part = np.roll(part, (dy, dx), (0, 1)) & self.sil
            out |= part
            if lamp:
                self.lamp |= part
        return out


def bleed(rgb, solid, reach):
    """Estende a cor para fora do contorno para a filtragem nao criar orlas."""
    dist, idx = nd.distance_transform_edt(~solid, return_indices=True)
    out = rgb[idx[0], idx[1]]
    out[dist > reach] = 0
    return out


def u8(a):
    return a.round().clip(0, 255).astype(np.uint8)


def save_layers(base, tone, color, alpha, trim, glass, wing, size=None):
    """Grava as tres camadas. O ruido da compressao das folhas e alisado: nao se nota e poupa metade do tamanho."""
    layers = [np.dstack([tone, alpha * 255]), np.dstack([color, trim * alpha * 255]), np.dstack([glass * 255, wing * 255, glass * 0])]
    if size is not None:
        layers = [cv2.resize(a.astype(np.float32), size, interpolation=cv2.INTER_AREA) for a in layers]
    paint, trims, mask = (u8(a) for a in layers)
    paint[..., 0] = cv2.bilateralFilter(paint[..., 0], 5, 9, 2)
    trims[..., :3] = cv2.bilateralFilter(trims[..., :3].copy(), 5, 12, 2)
    trims[trims[..., 3] < 5] = 0
    Image.fromarray(paint, "LA").save(base + "_paint.png", optimize=True)
    Image.fromarray(trims[..., [2, 1, 0, 3]], "RGBA").quantize(256, Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE).save(base + "_trim.png", optimize=True)
    Image.fromarray(mask, "RGB").save(base + "_mask.png", optimize=True)


def lamp_points(car, lamp, sat, rgb, sil, width, height, x_off=0):
    """Centro do farol e do farolim, em fracoes do carro."""
    head, tail = [], []
    if lamp is not None:
        lab, n = nd.label(lamp)
        big = [i for i in range(1, n + 1) if (lab == i).sum() > 60]
        if big:
            top = min(big, key=lambda i: nd.center_of_mass(lab == i)[0])
            cy, cx = nd.center_of_mass(lab == top)
            head = [round(float(((cx + np.where(lab == top)[1].max()) / 2 - x_off) / width), 4), round(float(1 - cy / height), 4)]
    cols = np.arange(sil.shape[1]) - x_off
    red = (sat > 60) & (rgb[..., 2] > rgb[..., 1] * 1.5) & sil & ((cols < width * .12) & (cols > -width * .02))[None, :]
    lab, n = nd.label(nd.binary_closing(red, iterations=2))
    if n:
        cy, cx = nd.center_of_mass(lab == 1 + int(np.argmax(nd.sum(red, lab, range(1, n + 1)))))
        tail = [round(float((cx - x_off) / width), 4), round(float(1 - cy / height), 4)]
    return head, tail


def window_span(glass):
    """Limites das janelas; os restos pequenos de verde noutros sitios nao contam."""
    lab, n = nd.label(glass > .5)
    area = nd.sum(glass > .5, lab, range(1, n + 1))
    keep = np.isin(lab, [i + 1 for i in range(n) if area[i] > area.max() * .12])
    return np.where(keep.any(0))[0], np.where(keep.any(1))[0]


def export_kit(kit, path, origin, preview):
    """Recorta o kit na tela [-0.18, 1.08] x 1.22 do carro de origem e devolve os pontos de encaixe que mudam."""
    base, width, height = kit.base, kit.base.width, kit.base.height
    left, up = int(round(KIT_SPAN[0] * width)), int(round(KIT_SPAN[2] * height))
    x0, x1 = kit.x0 - left, kit.x0 + int(round(KIT_SPAN[1] * width))
    y1 = base.y1 + kit.my
    y0 = y1 - up
    pads = [(max(0, -y0), max(0, y1 - kit.sil.shape[0])), (max(0, -x0), max(0, x1 - kit.sil.shape[1]))]

    def cut(a):
        a = np.pad(a, pads + [(0, 0)] * (a.ndim - 2))
        return a[y0 + pads[0][0]:y1 + pads[0][0], x0 + pads[1][0]:x1 + pads[1][0]]

    alpha, glass, trim, rgb, lum, sil, sat = (cut(a) for a in (kit.alpha, kit.glass, kit.trim, kit.rgb, kit.lum, kit.sil, kit.sat))
    lost = kit.sil.sum() - sil.sum()
    if lost > 40:
        print("  %s: %d pixeis fora da tela" % (os.path.basename(path), lost))
    tone = bleed((lum / kit.ref * 140)[..., None], alpha > .6, 6)[..., 0]
    color = bleed(rgb, (trim * alpha) > .05, 3)
    k = min(1.0, 1 / kit.scale)
    save_layers(path, tone, color, alpha, trim, glass, glass * 0, (int(sil.shape[1] * k), int(sil.shape[0] * k)))
    head, tail = lamp_points(kit, None if kit.lamp is None else cut(kit.lamp), sat, rgb, sil, width, up, left)
    out = {"arch": round(kit.arch / base.tyre, 3)}
    if head:
        out["head"] = [head[0], round(head[1] * KIT_SPAN[2], 4)]
    if tail:
        out["tail"] = [tail[0], round(tail[1] * KIT_SPAN[2], 4)]
    col = sil[:, left + width // 2 - 1:left + width // 2 + 2].any(1)
    out["sill"] = round(float(col[::-1].argmax()) / height, 4)
    gx, gy = window_span(glass)
    out["glass"] = [round(float(v), 4) for v in ((gx[0] - left) / width, (gx[-1] - left) / width, (up - gy[-1]) / height, (up - gy[0]) / height)]
    if preview:
        kit.preview = compose(tone, alpha, trim, rgb, glass, (30, 40, 205) if origin["number"] % 2 else (205, 110, 30))
    return out


def export_car(car, entry, preview):
    vis, chassis = entry["visual_profile"], entry["chassis"]
    x0, x1, y0, width = car.x0, car.x1, car.y0, car.width
    scale = vis["length_m"] / width
    tyre = float(np.clip(chassis["tire_radius_m"] / scale, car.r * 1.03, min(car.r * 1.24, car.arch * .95)))
    hub = float(np.mean([d[1] for d in car.discs]))
    y1 = int(round(hub + tyre))
    win = (slice(y0, y1), slice(x0, x1))
    pad = max(0, y1 - car.sil.shape[0])

    def cut(a):
        a = a[win]
        return np.pad(a, ((0, pad),) + ((0, 0),) * (a.ndim - 1)) if pad else a

    alpha, glass, wing, trim, rgb, lum, sil = (cut(a) for a in (car.alpha, car.glass, car.wing, car.trim, car.rgb, car.lum, car.sil))
    height = alpha.shape[0]
    tone = lum / car.ref * 140  # 140 = chapa a direito
    tone = bleed(tone[..., None], alpha > .6, 6)[..., 0]
    color = bleed(rgb, (trim * alpha) > .05, 3)
    car.height, car.y1, car.tyre = height, y1, tyre
    wing_soft = cv2.GaussianBlur(wing.astype(np.float32), (0, 0), .8)
    save_layers(OUT + "cars/" + entry["id"], tone, color, alpha, trim, glass, wing_soft)

    vis["rear_axle_x"], vis["front_axle_x"] = (round((d[0] - x0) / width, 4) for d in car.discs)
    vis["wheel_radius_m"] = round(tyre * scale, 4)
    vis["height_m"] = round(height * scale, 4)

    body = sil & ~wing

    def edge(n, top):
        x = min(width - 1, max(0, int(n * width)))
        col = body[:, max(0, x - 1):x + 2].any(1)
        if not col.any():
            return 0.0
        return round(float(height - col.argmax() if top else col[::-1].argmax()) / height, 4)

    profile = [edge(i / 50, True) for i in range(51)]
    profile[0], profile[50] = edge(.006, True), edge(.994, True)
    fine = nd.uniform_filter1d(np.array([edge(i / 200, True) for i in range(201)]), 5)
    hood = max((fine[i - 9] - 2 * fine[i] + fine[i + 9], i / 200) for i in range(118, 172))[1]
    head, tail = lamp_points(car, None if car.lamp is None else cut(car.lamp), cut(car.sat), rgb, sil, width, height)
    gx, gy = window_span(glass)
    if preview:
        car.preview = compose(tone, alpha, trim, rgb, glass, (30, 40, 205) if entry["number"] % 2 else (205, 110, 30))
    return {
        "top": profile, "hood_x0": round(hood + .012, 4),
        "front_bottom": edge(.965, False), "rear_bottom": edge(.03, False), "sill": edge(.5, False),
        "arch": round(car.arch / tyre, 3), "head": head, "tail": tail,
        "glass": [round(float(v), 4) for v in (gx[0] / width, gx[-1] / width, 1 - gy[-1] / height, 1 - gy[0] / height)],
        "wing": bool((wing & sil).sum() > 60),
    }


def compose(tone, alpha, trim, rgb, glass, bgr):
    n = tone[..., None] / 140
    c = np.array(bgr, np.float32) * np.minimum(n, 1.25) + 140 * smooth(1.12, 1.6, n)
    c = c * (1 - trim[..., None]) + rgb * trim[..., None]
    c = c * (1 - glass[..., None]) + np.array([40, 34, 30], np.float32) * glass[..., None]
    return u8(c * alpha[..., None] + 70 * (1 - alpha[..., None]))


CELL, RIM_PX, COLS = 128, 60, 16
# Raio da jante / raio do pneu quando a transicao nao se ve bem na imagem
RIM_RATIO = {30: .80, 51: .66}


def find_wheels(im):
    m = cv2.morphologyEx((greenness(im) < 90).astype(np.uint8), cv2.MORPH_CLOSE, np.ones((3, 3), np.uint8))
    _, _, st, _ = cv2.connectedComponentsWithStats(m)
    found = [(s[0] + s[2] / 2, s[1] + s[3] / 2, max(s[2], s[3]) / 2) for s in st[1:] if s[2] > 200 and abs(s[2] / s[3] - 1) < .1]
    return reading_order(found, 90)


def cut_wheel(im, cx, cy, r, num):
    size = 480
    k = size / 2 / r
    m = np.float32([[k, 0, size / 2 - cx * k], [0, k, size / 2 - cy * k]])
    w = cv2.warpAffine(im, m, (size, size), flags=cv2.INTER_CUBIC).astype(np.float32)
    green = w[..., 1] - np.maximum(w[..., 0], w[..., 2])
    alpha = np.clip((165 - green) / 130, 0, 1)
    w[..., 1] = np.minimum(w[..., 1], np.maximum(w[..., 0], w[..., 2]) + 4)
    lum = w.mean(2)
    yy, xx = np.mgrid[0:size, 0:size]
    rad = np.hypot(xx - size / 2 + .5, yy - size / 2 + .5) / (size / 2)
    prof = np.array([np.median(lum[(rad >= a) & (rad < a + .008)]) for a in np.arange(.5, .92, .004)])
    prof = nd.gaussian_filter1d(prof, 1.6)
    drop = prof[:-5] - prof[5:]
    rim = RIM_RATIO.get(num, .5 + .004 * (int(np.argmax(drop)) + 3))
    # Emblemas: a tampa do cubo fica lisa
    cap = rad < rim * .115
    w[cap] = cv2.GaussianBlur(w, (0, 0), 14)[cap]
    inside = rad < rim * .93
    metal = float(np.percentile(lum[inside & (alpha > .9)], 65))
    if metal > 72:  # nas jantes claras, os vazios pretos deixam ver o travao
        hole = nd.binary_opening((lum < 26) & inside & (rad > rim * .22), iterations=2)
        alpha = np.minimum(alpha, 1 - cv2.GaussianBlur(nd.binary_dilation(hole).astype(np.float32), (0, 0), 1.2))
    alpha *= np.clip((rim - rad) * size / 2 + .5, 0, 1)
    w = bleed(w, alpha > .6, 30)
    s = RIM_PX / (rim * size / 2)
    small = cv2.GaussianBlur(np.dstack([w * alpha[..., None], alpha * 255]), (0, 0), .45 / s)
    m = np.float32([[s, 0, CELL / 2 - size / 2 * s], [0, s, CELL / 2 - size / 2 * s]])
    small = cv2.warpAffine(small, m, (CELL, CELL), flags=cv2.INTER_LINEAR)
    a = small[..., 3:] / 255
    color = small[..., :3] / np.maximum(a, .02)
    keep = a[..., 0] > .9
    return np.dstack([color, a * 255]), metal, color[keep].mean(0)[::-1], rim


def load_sheet(path):
    im = cv2.imread(path)
    disc_lab, car_lab, items = find_cars(im)
    return (im, disc_lab, car_lab), items


def first_number(path):
    return int(re.search(r"_(\d+)-", path).group(1))


def build_cars(job):
    """Uma folha de carros e as folhas de kits desses carros."""
    path, by_number, preview, only = job
    sheet, items = load_sheet(path)
    kits = {first_number(p): p for p in glob.glob(SHEETS + "kits_*.jpg")}
    loaded, out = {}, []
    for i, item in enumerate(items):
        num = first_number(path) + i
        entry = by_number.get(RENUMBER.get(num, num))
        if entry is None or (only and num not in only):
            continue
        car = Car(*sheet, item, num)
        anchors = export_car(car, entry, preview)
        shots = [(entry["number"], 0, car.preview)] if preview else []
        found = []
        start = max((n for n in kits if n <= num), default=None)
        if start is not None:
            if start not in loaded:
                loaded = {start: load_sheet(kits[start])}
            row = (num - start) * 4
            found = [(n, loaded[start][0], it) for n, it in enumerate(loaded[start][1][row:row + 4], 1) if n not in WRONG_KITS.get(num, ())]
        for (sheet_id, row), (car_num, n) in HERO_KITS.items():
            if car_num == num:
                hero_sheet, hero_items = load_sheet(SHEETS + "herois_%d.jpg" % sheet_id)
                found.append((n, hero_sheet, hero_items[row * 4 + 3]))
        anchors["kits"] = {}
        for n, kit_sheet, kit_item in sorted(found, key=lambda f: f[0]):
            kit = Kit(kit_sheet, kit_item, car)
            anchors["kits"][n] = export_kit(kit, OUT + "cars/%s_kit%d" % (entry["id"], n), entry, preview)
            if preview:
                shots.append((entry["number"], n, kit.preview))
        out.append((entry, anchors, shots))
    print(os.path.basename(path), len(out), "carros", flush=True)
    return out


def save_kit_boards(folder, shots):
    rows = sorted({n for n, _, _ in shots})
    for s in range(0, len(rows), 6):
        board = np.full((6 * 330, 6 * 1050, 3), 70, np.uint8)
        for n, k, p in shots:
            if k and n in rows[s:s + 6]:
                y, x = rows[s:s + 6].index(n) * 330, (k - 1) * 1050
                p = p[:326, :1046]
                board[y:y + p.shape[0], x:x + p.shape[1]] = p
                cv2.putText(board, "%d k%d" % (n, k), (x + 4, y + 24), 0, .8, (255, 255, 255), 2)
        cv2.imwrite(os.path.join(folder, "kits%02d.jpg" % (s // 6)), board)


def main():
    preview = sys.argv[2] if len(sys.argv) > 2 and sys.argv[1] == "--preview" else None
    only = {int(v) for v in sys.argv[3:]}  # so alguns numeros da folha, para experimentar
    os.makedirs(OUT + "cars", exist_ok=True)
    path = os.path.join(ROOT, "data/cars.json")
    db = json.load(open(path, encoding="utf-8"))
    by_number = {c["number"]: c for c in db["cars"]}
    anchors, shots = {}, []
    with multiprocessing.Pool() as pool:
        for done in pool.imap(build_cars, [(p, by_number, preview, only) for p in sorted(glob.glob(SHEETS + "carros_*.jpg"))]):
            for entry, spots, pictures in done:
                by_number[entry["number"]]["visual_profile"] = entry["visual_profile"]
                anchors[entry["id"]] = spots
                shots += pictures
    if preview:
        save_kit_boards(preview, shots)
    if only:
        return
    shots = [(n, p) for n, k, p in shots if k == 0]
    count = max(by_number)
    atlas = np.zeros((CELL * int(np.ceil(count / COLS)), CELL * COLS, 4), np.float32)
    wheels = []
    for sheet in sorted(glob.glob(SHEETS + "jantes_*.jpg")):
        im = cv2.imread(sheet)
        first = int(re.search(r"_(\d+)-", sheet).group(1))
        for i, (cx, cy, r) in enumerate(find_wheels(im)):
            number = RENUMBER.get(first + i, first + i)
            if number not in by_number:
                continue
            tile, metal, avg, rim = cut_wheel(im, cx, cy, r, first + i)
            y, x = divmod(number - 1, COLS)
            atlas[y * CELL:(y + 1) * CELL, x * CELL:(x + 1) * CELL] = tile
            wheels.append({"car": number, "metal": round(metal / 255, 3), "average": [int(v) for v in avg]})
            print(first + i, round(rim, 3), end="  ")
    Image.fromarray(u8(atlas[..., [2, 1, 0, 3]]), "RGBA").save(OUT + "wheels.png")
    json.dump({"cell": CELL, "columns": COLS, "rim_px": RIM_PX, "wheels": sorted(wheels, key=lambda w: w["car"])},
              open(os.path.join(ROOT, "data/wheels.json"), "w"), indent=1)
    json.dump({"cars": anchors}, open(os.path.join(ROOT, "data/car_anchors.json"), "w"), separators=(",", ":"))
    json.dump(db, open(path, "w", encoding="utf-8"), ensure_ascii=False, indent=2)
    print("\n", len(anchors), "carros,", len(wheels), "jantes,", sum(a["wing"] for a in anchors.values()), "asas de origem")
    if preview:
        shots.sort(key=lambda s: s[0])
        for s in range(0, len(shots), 20):
            board = np.full((5 * 265, 4 * 830, 3), 70, np.uint8)
            for k, (n, p) in enumerate(shots[s:s + 20]):
                y, x = (k // 4) * 265, (k % 4) * 830
                p = p[:262, :826]
                board[y:y + p.shape[0], x:x + p.shape[1]] = p
                cv2.putText(board, str(n), (x + 4, y + 24), 0, .8, (255, 255, 255), 2)
            cv2.imwrite(os.path.join(preview, "carros%d.png" % (s // 20)), board)
        cv2.imwrite(os.path.join(preview, "jantes.png"), u8(atlas[..., :3] * atlas[..., 3:] / 255 + np.array([150, 60, 90]) * (1 - atlas[..., 3:] / 255)))


if __name__ == "__main__":
    main()
