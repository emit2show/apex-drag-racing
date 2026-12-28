#!/usr/bin/env python3
"""Passa folhas em PNG sem fundo (carros, kits e jantes) para o formato que tools/build_sheet_art.py le: fundo verde liso,
e nos kits uma linha por carro com os quatro kits seguidos.
Uso: python3 tools/sheets_from_png.py <pasta com os png>   (a lista de folhas esta em SHEETS)"""
import glob
import os
import re
import sys
import cv2
import numpy as np

OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "art/sheets/")
# numero no nome do ficheiro -> (tipo, primeiro carro, ultimo carro, kit)
SHEETS = {2: ("carros", 116, 121, 0), 3: ("carros", 122, 127, 0), 4: ("carros", 128, 133, 0), 5: ("carros", 134, 134, 0),
          10: ("jantes", 116, 121, 0), 11: ("jantes", 122, 127, 0), 12: ("jantes", 128, 133, 0), 13: ("jantes", 134, 134, 0),
          6: ("kits", 116, 121, 1), 7: ("kits", 116, 121, 2), 8: ("kits", 116, 121, 3), 9: ("kits", 116, 121, 4),
          14: ("kits", 122, 127, 1), 15: ("kits", 122, 127, 2), 16: ("kits", 122, 127, 3), 17: ("kits", 122, 127, 4),
          18: ("kits", 128, 133, 1), 19: ("kits", 128, 133, 2), 20: ("kits", 128, 133, 3), 21: ("kits", 128, 133, 4),
          22: ("kits", 134, 134, 0),
          # Um carro por folha: ficam no lugar dos de cima
          23: ("kits", 121, 121, 0), 24: ("kits", 123, 123, 0), 25: ("kits", 125, 125, 0), 26: ("kits", 122, 122, 0),
          27: ("kits", 126, 126, 0), 28: ("kits", 129, 129, 0), 29: ("kits", 131, 131, 0)}
WIDTH = 2688  # largura das folhas; as que vierem mais pequenas sao aumentadas
BASE_FROM_KIT = {122: (26, 0), 123: (24, 0), 126: (14, 4), 129: (18, 1)}  # carros cujo desenho de origem e o de um kit: (folha do kit, lugar na folha)
GROUND_LINE = (4, 14, 18, 27)  # folhas que trazem a linha do chao desenhada
GREEN = np.array([0, 255, 0], np.float32)


def on_green(im):
    a = im[..., 3:].astype(np.float32) / 255
    return (im[..., :3] * a + GREEN * (1 - a)).round().astype(np.uint8)


def cells(im):
    """As celulas da folha, pela ordem de leitura: cada uma tem duas rodas azuis, que ficam lisas (algumas trazem desenhos)."""
    i = im[..., :3].astype(np.int16)
    blue = ((i[..., 0] - np.maximum(i[..., 1], i[..., 2]) > 45) & (im[..., 3] > 200)).astype(np.uint8)
    blue = cv2.morphologyEx(cv2.morphologyEx(blue, cv2.MORPH_OPEN, np.ones((5, 5), np.uint8)), cv2.MORPH_CLOSE, np.ones((21, 21), np.uint8))
    n, lab, st, c = cv2.connectedComponentsWithStats(blue)
    wheels = []
    for k in range(1, n):
        if st[k][4] > 4000 and .8 < st[k][2] / st[k][3] < 1.3:
            radius = np.sqrt(st[k][4] / np.pi)
            wheels.append((c[k][1], c[k][0], radius))
            cv2.circle(im, (int(round(c[k][0])), int(round(c[k][1]))), int(round(radius)), (255, 0, 0, 255), -1, cv2.LINE_AA)
    wheels.sort()
    rows, cur = [], [wheels[0]]
    for w in wheels[1:]:
        if w[0] - cur[-1][0] > 90:
            rows.append(cur)
            cur = []
        cur.append(w)
    rows.append(cur)
    assert all(len(r) == 4 for r in rows), [len(r) for r in rows]
    return [sorted(r, key=lambda w: w[1])[k:k + 2] for r in rows for k in (0, 2)]


def read(path):
    im = cv2.imread(path, cv2.IMREAD_UNCHANGED)
    if im.shape[1] < WIDTH:
        im = cv2.resize(im, None, fx=WIDTH / im.shape[1], fy=WIDTH / im.shape[1], interpolation=cv2.INTER_CUBIC)
    return im


def wipe_ground(im, pair):
    """Apaga a linha do chao: as filas de pixeis escuras de uma roda a outra, por baixo do carro. O que e pneu fica."""
    hub = int(np.mean([w[0] for w in pair]))
    a, b = int(pair[0][1]), int(pair[1][1])
    win = im[hub + 60:hub + 112, a:b]
    dark = (win[..., :3].max(2) < 90) & (win[..., 3] > 25)
    rows = [k for k in range(len(dark)) if dark[k].mean() > .8]
    rows = [k for k in rows if k > rows[-1] - 12]  # so a mais baixa: por cima ainda ha embaladeiras
    if not rows:
        return
    top, low = hub + 60 + rows[0] - 2, hub + 60 + rows[-1] + 3
    x0, x1 = max(0, a - 330), min(im.shape[1], b + 330)
    y, x = np.mgrid[top:low, x0:x1]
    tyre = np.zeros(y.shape, bool)
    for w in pair:
        tyre |= np.hypot(y - w[0], x - w[1]) < max(w[2], top + 4 - hub)
    im[top:low, x0:x1][~tyre] = 0


def load(png, n):
    im = read(png[n])
    if n in GROUND_LINE:
        for pair in cells(im):
            wipe_ground(im, pair)
    return im


def paste_kit(im, pair, kits, place):
    """Poe um kit no lugar de um carro: o pneu desenhado passa a fazer parte da roda azul, como nas folhas dos carros."""
    source = cells(kits)[place]
    sy, sx = np.mean([w[0] for w in source]), np.mean([w[1] for w in source])
    ty, tx = np.mean([w[0] for w in pair]), np.mean([w[1] for w in pair])
    a, b, up, down = 660, 660, 300, 115
    tile = kits[int(sy) - up:int(sy) + down, max(0, int(sx) - a):int(sx) + b].copy()
    left = int(sx) - max(0, int(sx) - a)
    _, lab = cv2.connectedComponents((tile[..., 3] > 25).astype(np.uint8))
    own = {lab[int(w[0]) - int(sy) + up, int(w[1]) - int(sx) + left] for w in source}
    tile[~np.isin(lab, list(own))] = 0
    for w in source:
        cv2.circle(tile, (int(w[1]) - int(sx) + left, int(w[0]) - int(sy) + up), int(w[2] * 1.24), (255, 0, 0, 255), -1, cv2.LINE_AA)
    # Do tamanho do carro que la estava
    k = abs(pair[1][1] - pair[0][1]) / abs(source[1][1] - source[0][1])
    tile = cv2.resize(tile, None, fx=k, fy=k, interpolation=cv2.INTER_AREA)
    up, left = int(up * k), int(left * k)
    y, x = int(ty) - up, int(tx) - left
    y0, y1 = int(ty) - 330, int(ty) + 125
    im[y0:y1, max(0, int(tx) - 640):int(tx) + 640] = 0  # o carro que la estava
    area = im[y:y + tile.shape[0], max(0, x):x + tile.shape[1]]
    area[:] = tile[:area.shape[0], max(0, -x):max(0, -x) + area.shape[1]]


def main():
    png = {int(re.search(r"\((\d+)\)", f).group(1)): f for f in glob.glob(os.path.join(sys.argv[1], "*.png"))}
    os.makedirs(OUT, exist_ok=True)
    kits = {}
    for n, (kind, first, last, kit) in SHEETS.items():
        im = load(png, n)
        if n == 5:  # um so carro, desenhado ao dobro do tamanho dos outros
            im = cv2.copyMakeBorder(cv2.resize(im, None, fx=.5, fy=.5, interpolation=cv2.INTER_AREA), 0, 40, 0, 40, cv2.BORDER_CONSTANT, value=(0, 0, 0, 0))
        if kind == "carros" and n != 5:
            for car, (sheet, place) in BASE_FROM_KIT.items():
                if first <= car <= last:
                    paste_kit(im, cells(im)[car - first], load(png, sheet), place)
        if kind != "kits":
            cv2.imwrite(OUT + "%s_%03d-%03d.jpg" % (kind, first, last), on_green(im), [cv2.IMWRITE_JPEG_QUALITY, 97])
            continue
        # So a tinta: os letreiros por baixo dos carros ficam para tras
        for k, pair in enumerate(cells(im)):
            car, which = (first, k + 1) if kit == 0 else (first + k, kit)
            kits.setdefault(car, {})[which] = (im, pair)
    for car, four in sorted(kits.items()):
        board = np.zeros((760, 4 * 1400, 4), np.uint8)
        for which, (im, pair) in four.items():
            cy, cx = np.mean([w[0] for w in pair]), np.mean([w[1] for w in pair])
            x0, y0 = int(cx) - 690, int(cy) - 560
            x1, y1 = x0 + 1380, y0 + 700
            a, b, c, d = max(0, x0), max(0, y0), min(im.shape[1], x1), min(im.shape[0], y1)
            tile = np.zeros((700, 1380, 4), np.uint8)
            tile[b - y0:d - y0, a - x0:c - x0] = im[b:d, a:c]
            # Fica so a peca a que pertencem as rodas
            _, lab = cv2.connectedComponents((tile[..., 3] > 25).astype(np.uint8))
            own = {lab[int(w[0]) - y0, int(w[1]) - x0] for w in pair}
            tile[~np.isin(lab, list(own))] = 0
            board[30:730, (which - 1) * 1400 + 10:(which - 1) * 1400 + 1390] = tile
        cv2.imwrite(OUT + "kits_%03d-%03d.jpg" % (car, car), on_green(board), [cv2.IMWRITE_JPEG_QUALITY, 97])
    print(len(SHEETS), "folhas,", len(kits), "carros com kits")


if __name__ == "__main__":
    main()
