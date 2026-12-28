import sys
import base as B
from base import *
import json, cv2
from caminhos import OUT

TILE = 1450.0
WHITE = (222, 220, 212)
CONC = (150, 150, 148)


def begin(seed, W):
    reset(seed)
    B.PERIOD = W
    return mats()


# ---------------------------------------------------------------- muros, junto a pista
def wall(kind, W=36.0):
    m = begin(7, W)
    M = Mesh("muro")
    e = W / 2
    lamps = []
    if kind == "pista":  # betao, paineis, rede e torres
        M.box(-e, e, 0, 0.5, 0, 1.05, (168, 168, 164), MATE)
        M.box(-e, e, -0.06, 0.02, 0.02, 0.10, (120, 120, 118), MATE)
        M.box(-e, e, -1.6, 0, -0.05, 0.0, (92, 94, 98), MATE)
        cols = [(196, 30, 40), (24, 92, 196), (214, 146, 22), (110, 40, 170)]
        names = ["APEX TURBO", "NITRO LABS", "DYNO PRO", "402 STREET"]
        for i in range(4):
            x = -e + W * (i + 0.5) / 4
            M.box(x - 3.7, x + 3.7, -0.05, 0.0, 0.14, 0.94, cols[i], MATE)
            for q in (-1.75, 1.75):
                text(names[i], x + q, -0.07, 0.54, 0.62, (246, 246, 248), 0)
        for i in range(12):
            x = -e + W * (i + 0.5) / 12
            M.box(x - 0.05, x + 0.05, 0.2, 0.3, 1.0, 3.3, (120, 126, 134), METAL)
            M.beam((x, 0.25, 3.25), (x, -0.45, 3.75), 0.08, (120, 126, 134), METAL)
        for z in (1.35, 1.7, 2.05, 2.4, 2.75, 3.1):
            M.box(-e, e, 0.24, 0.26, z - 0.012, z + 0.012, (170, 174, 180), METAL)
        for i in range(int(W / 0.3)):
            x = -e + i * 0.3
            M.box(x - 0.006, x + 0.006, 0.245, 0.255, 1.05, 3.2, (150, 154, 160), METAL)
        x = -e + 6
        M.tube(x, 0.9, 0, 8.2, 0.13, 0.09, (96, 102, 112), METAL, 10)
        M.box(x - 1.1, x + 1.1, 0.7, 1.0, 8.0, 8.5, (60, 64, 72), METAL)
        for q in range(4):
            M.box(x - 0.98 + q * 0.5, x - 0.56 + q * 0.5, 0.66, 0.70, 8.06, 8.44, (252, 250, 240), MATE, 2.0)
        lamps = [(x, 8.25)]
    elif kind == "pedra":  # muro de cantaria, passeio e candeeiros antigos
        for r in range(3):
            q = -e - (r % 2) * 0.45
            while q < e:
                w = B.R.uniform(0.7, 1.2)
                w = min(w, e - q) if e - q < 1.5 else w
                M.box(q + 0.012, q + w - 0.012, 0.02 + B.R.uniform(-0.015, 0.015), 0.5, 0.30 * r + 0.012, 0.30 * r + 0.288, vary((158, 146, 124), 0.10), ROCHA)
                q += w
        M.box(-e, e, 0.06, 0.5, 0, 0.92, (96, 90, 80), MATE)
        q = -e
        while q < e - 0.01:
            w = min(1.5, e - q)
            M.box(q + 0.01, q + w - 0.01, -0.06, 0.56, 0.92, 1.06, vary((184, 174, 154), 0.06), MATE)
            q += w
        for i in range(int(W / 0.9)):
            M.box(-e + i * 0.9 + 0.012, -e + i * 0.9 + 0.888, -1.7, 0, -0.05, 0.0, vary((158, 150, 136), 0.06), MATE)
        M.box(-e, e, -1.9, -1.7, -0.16, 0.01, (174, 168, 156), MATE)
        for x in (-e + 7, -e + 25):
            M.tube(x, -0.75, 0, 0.5, 0.17, 0.11, (30, 34, 38), METAL, 12)
            M.tube(x, -0.75, 0.5, 3.9, 0.055, 0.045, (30, 34, 38), METAL, 10)
            M.tube(x, -0.75, 3.86, 3.96, 0.13, 0.13, (30, 34, 38), METAL, 12)
            M.tube(x, -0.75, 3.96, 4.42, 0.11, 0.19, (250, 240, 214), MATE, 8, 2.0)
            M.tube(x, -0.75, 4.42, 4.62, 0.23, 0.03, (30, 34, 38), METAL, 8)
            lamps.append((x, 4.2))
    elif kind == "branco":  # muro caiado com flores
        M.box(-e, e, 0, 0.45, 0, 1.0, (236, 234, 226), MATE)
        M.box(-e, e, -0.05, 0.5, 1.0, 1.08, (248, 246, 240), MATE)
        M.box(-e, e, -1.8, 0, -0.05, 0, (196, 186, 168), MATE)
        for i in range(5):
            x = -e + W * (i + 0.5) / 5 + B.R.uniform(-1, 1)
            M.tube(x, -0.5, 0, 0.5, 0.18, 0.26, (176, 96, 62), MATE, 12)
            for _ in range(16):
                M.ball(
                    x + B.R.uniform(-0.35, 0.35),
                    -0.5 + B.R.uniform(-0.2, 0.2),
                    0.55 + B.R.uniform(0, 0.5),
                    0.13,
                    0.13,
                    0.11,
                    vary(B.R.choice([(206, 40, 120), (220, 60, 140), (60, 104, 46)]), 0.15),
                    FOLHAS,
                    6,
                    4,
                    0.5,
                )
        for x in (-e + 9, -e + 27):
            M.tube(x, 0.2, 1.0, 3.6, 0.05, 0.04, (40, 70, 130), METAL, 8)
            M.ball(x, 0.2, 3.8, 0.2, 0.2, 0.2, (252, 244, 220), MATE, 12, 8, 0, 2.0)
            lamps.append((x, 3.8))
    else:  # rail de estrada
        M.box(-e, e, -1.9, 0.6, -0.05, 0, (150, 134, 108) if kind == "rail" else (96, 104, 70), ROCHA)
        for i in range(9):
            x = -e + W * (i + 0.5) / 9
            M.box(x - 0.07, x + 0.07, 0.05, 0.2, 0, 0.95, (120, 112, 104), METAL)
        for z0, y in ((0.42, 0.0), (0.50, -0.07), (0.58, 0.0), (0.66, -0.07), (0.74, 0.0)):
            M.box(-e, e, y - 0.02, 0.04, z0, z0 + 0.08, (184, 188, 192), METAL)
        for i in range(60 if kind == "rail" else 260):
            x = B.R.uniform(-e, e)
            h = B.R.uniform(0.08, 0.3)
            M.ball(x, B.R.uniform(-1.7, 0.5), h * 0.4, h * 0.8, h * 0.7, h * 0.7, vary((150, 130, 84) if kind == "rail" else (78, 104, 48), 0.25), FOLHAS, 6, 4, 0.7)
        x = -e + 8
        M.tube(x, 0.8, 0, 6.6, 0.10, 0.08, (110, 94, 76) if kind == "rail" else (96, 102, 112), METAL, 8)
        M.beam((x, 0.8, 6.5), (x, -0.6, 6.8), 0.09, (96, 102, 112), METAL)
        M.box(x - 0.2, x + 0.2, -1.1, -0.5, 6.72, 6.84, (240, 236, 220), MATE, 2.0)
        lamps = [(x, 6.7)]
    M.make(m, W)
    light()
    z1 = 9.2 if kind == "pista" else 5.2 if kind != "rail" and kind != "relva" else 7.4
    camera(W, -0.2, z1, 7)
    render(OUT + f"muro_{kind}.png", 48, 0.25)
    json.dump({"W": W, "z0": -0.2, "z1": z1, "lamps": lamps}, open(OUT + f"muro_{kind}.json", "w"))


if __name__ == "__main__":
    for k in sys.argv[1:]:
        wall(k)
