import sys
from lugares import *


# cada camada: W metros, altura vista z0..z1, inclinacao da camara, onde assenta no ecra e a que velocidade passa
def shot(pid, nome, W, z0, z1, pitch, sun=None, windows=False, samples=36, exposure=0.25, haze=0.0):
    import os

    if os.environ.get("SO") and nome not in os.environ["SO"].split():
        clear()
        return
    light(**(sun or {}))
    camera(W, z0, z1, pitch)
    f = f"{OUT}{pid}_{nome}"
    render(f + ".png", samples, exposure)
    if windows:
        night(f + "_luz.png")
    clear()


def U(a, b):
    return B.R.uniform(a, b)


def pick(*a):
    return B.R.choice(a)


def trees(M, W, n, y0, y1, h0, h1, z=lambda x, y: 0.0, kind=tree, **k):
    for i in range(n):
        x = -W / 2 + W * (i + U(0.1, 0.9)) / n
        y = U(y0, y1)
        kind(M, x, y, z(x, y), U(h0, h1), **k)


def grass(W, y0, y1, z, m, col=(92, 112, 58)):
    M = Mesh("chao")
    M.box(-W / 2, W / 2, y0, y1, z - 1, z, col, ROCHA)
    M.make(m, W)


def far_city(M, W, n, y0, y1, h0, h1, cols, glass=0.45, w0=16, w1=30, step=0.9):
    x = -W / 2
    while x < W / 2 - 8:
        w = U(w0, w1)
        h = U(h0, h1)
        h *= pick(1, 1, 1, 1.35)
        tower(
            M,
            x + w / 2,
            U(y0, y1),
            w,
            w * U(0.7, 1.0),
            h,
            U(-0.6, 0.6),
            vary(pick(*cols)),
            glass=vary(pick((70, 92, 112), (84, 104, 116), (60, 80, 104), (104, 118, 126)), 0.1),
            style=1 if B.R.random() < glass else 0,
        )
        x += w * step


def near_stands(pid, W=92.0, parts=((-40, -8), (6, 40)), kind=tree, green=True, roof=True, rows=7, hk=None, ground=(96, 112, 64), z1=11.0):
    m = begin(21, W)
    M = Mesh("perto")
    M.box(-W / 2, W / 2, -3, 16, -1, 0, ground, ROCHA)
    for a, b in parts:
        stand(M, a, b, 3.0, rows, roof)
    people(M, -W / 2, W / 2, 0.3, 0, step=0.62, p=0.72)
    people(M, -W / 2, W / 2, 1.0, 0, step=0.7, p=0.5)
    h = hk or (6, 9.5)
    if kind:
        trees(M, W, 14, 9.5, 14, h[0], h[1], kind=kind)
    gaps = [(parts[i][1], parts[(i + 1) % len(parts)][0] + (W if i == len(parts) - 1 else 0)) for i in range(len(parts))]
    for a, b in gaps:
        for q in range(3):
            x = (a + b) / 2 + (q - 1) * 2.6
            x = (x + W / 2) % W - W / 2
            M.tube(x, 3, 0, 7.2, 0.05, 0.04, (210, 214, 220), METAL, 8)
            M.box(x, x + 1.9, 2.98, 3.02, 5.8, 7.1, vary(pick((200, 36, 44), (28, 90, 190), (236, 180, 40), (240, 240, 240)), 0.05), MATE)
        x = ((a + b) / 2 + 4.6 + W / 2) % W - W / 2
        M.box(x - 2.1, x + 2.1, 4, 7, 0, 2.6, vary(pick((226, 226, 222), (196, 60, 50))), MATE)
        M.box(x - 1.6, x + 1.6, 3.9, 4, 1.0, 2.0, (52, 46, 40), VIDRO, 0.9)
        M.box(x - 2.3, x + 2.3, 3.2, 7, 2.6, 2.8, (206, 60, 52), MATE)
    M.make(m, W)
    shot(pid, "perto", W, -0.5, z1, 7, windows=True)


def porto():
    # longe: colinas com casas pequenas
    W = 620.0
    m = begin(5, W)
    hz = lambda x, y: max(0, 9 + 30 * ring(x, W, y, 0.006, 3) + y * 0.13)
    T = terrain("mt", W, 0, 260, hz, lambda x, y, z, a, b: (84, 98, 64), ROCHA)
    T.make(m, W, True)
    M = Mesh("casas")
    for i in range(520):
        x = U(-W / 2, W / 2)
        y = U(8, 230)
        z = hz(x, y)
        w = U(8, 15)
        house(
            M,
            x,
            y,
            w,
            w * 0.8,
            U(7, 13),
            vary(pick((226, 220, 206), (232, 206, 150), (208, 140, 110), (214, 214, 216), (196, 180, 160))),
            3,
            rot=U(-0.5, 0.5),
            balcony=False,
            z=z - 1,
        )
    trees(M, W, 150, 4, 220, 7, 13, z=hz)
    M.make(m, W)
    shot("porto", "longe", W, -6, 122, 9, windows=True)
    # meio: Ribeira em socalcos, ponte de ferro e o rio
    W = 330.0
    m = begin(11, W)
    M = Mesh("ribeira")
    cols = (
        (196, 160, 84),
        (146, 74, 58),
        (196, 188, 172),
        (122, 142, 154),
        (212, 204, 188),
        (176, 116, 84),
        (124, 62, 54),
        (206, 184, 132),
        (134, 150, 136),
        (186, 178, 164),
        (168, 152, 130),
    )
    L0, L1 = -W / 2, W / 2
    gap = (28, 142)  # vao do rio, por baixo da ponte

    def row(y, z, h0, h1, a, b):
        x = a
        while x < b - 4:
            w = U(6.2, 10)
            w = min(w, b - x) if b - x < 12 else w
            h = U(h0, h1)
            house(
                M, x + w / 2, y + U(-0.4, 0.4), w - 0.05, 11, h, vary(pick(*cols), 0.08), max(3, int(h / 3.1)), z=z, shutter=pick(None, None, (60, 90, 70), (110, 50, 40))
            )
            x += w

    for k, (y, z, h0, h1) in enumerate(((10, 2.4, 12, 17), (30, 13, 11, 16), (50, 24, 10, 15), (70, 35, 9, 14))):
        ins = k * 9
        M.box(gap[1] + ins, L1 + gap[0] - L0 + 1 - ins if False else L1, y - 8, y + 16, -3, z, vary((146, 132, 108)), ROCHA)
        M.box(L0, gap[0] - ins, y - 8, y + 16, -3, z, vary((146, 132, 108)), ROCHA)
        row(y, z, h0, h1, L0, gap[0] - ins - 4)
        row(y, z, h0, h1, gap[1] + ins + 4, L1)
        for a, b in ((L0, gap[0] - ins), (gap[1] + ins, L1)):
            for q in range(int((b - a) / 14)):
                tree(M, U(a + 3, b - 3), y - 7, z, U(5, 8))
    M.box(L0, gap[0] + 4, -3, 3, -3, 2.4, (162, 150, 126), ROCHA)
    M.box(gap[1] - 4, L1, -3, 3, -3, 2.4, (162, 150, 126), ROCHA)
    for q in range(26):
        x = L0 + W * (q + 0.5) / 26
        if gap[0] < x < gap[1]:
            continue
        M.tube(x, -1, 2.4, 4.8, 0.05, 0.05, (220, 220, 216), MATE, 6)
        M.tube(x, -1, 4.7, 5.5, 1.9, 0.1, pick((236, 232, 222), (196, 64, 52), (236, 232, 222)), MATE, 8)
    # a ponte: arco em trelica entre dois tabuleiros
    a, b = gap[0] - 2, gap[1] + 2
    c = (a + b) / 2
    half = (b - a) / 2
    iron = (74, 88, 104)
    n = 30
    lo = lambda x: 6 + 38 * (1 - ((x - c) / half) ** 2)
    hi = lambda x: lo(x) + 3.4 + 5.0 * ((x - c) / half) ** 2
    for y in (18, 24):
        P = [a + (b - a) * i / n for i in range(n + 1)]
        for i in range(n):
            x0, x1 = P[i], P[i + 1]
            M.beam((x0, y, lo(x0)), (x1, y, lo(x1)), 0.9, iron, METAL)
            M.beam((x0, y, hi(x0)), (x1, y, hi(x1)), 0.9, iron, METAL)
            M.beam((x0, y, lo(x0)), (x0, y, hi(x0)), 0.45, iron, METAL)
            M.beam((x0, y, lo(x0)), (x1, y, hi(x1)), 0.4, iron, METAL)
            M.beam((x0, y, hi(x0)), (x1, y, lo(x1)), 0.4, iron, METAL)
        for x0, x1, z, t in ((a - 34, b + 34, 50.5, 2.6), (a - 4, b + 4, 7.2, 1.8)):
            k = int((x1 - x0) / 4)
            M.beam((x0, y, z), (x1, y, z), 0.55, iron, METAL)
            M.beam((x0, y, z + t), (x1, y, z + t), 0.55, iron, METAL)
            for i in range(k):
                u = x0 + (x1 - x0) * i / k
                v = x0 + (x1 - x0) * (i + 1) / k
                M.beam((u, y, z), (v, y, z + t), 0.28, iron, METAL)
                M.beam((u, y, z + t), (v, y, z), 0.28, iron, METAL)
        for x in (a - 2, b + 2, a - 26, b + 26):
            for s in (-2.4, 2.4):
                M.beam((x + s * 1.7, y, 3), (x + s * 0.6, y, 50.5), 0.7, iron, METAL)
            for i in range(7):
                z0 = 3 + i * 6.7
                w0 = 2.4 * (1.7 - 1.1 * i / 7)
                w1 = 2.4 * (1.7 - 1.1 * (i + 1) / 7)
                M.beam((x - w0, y, z0), (x + w1, y, z0 + 6.7), 0.3, iron, METAL)
                M.beam((x + w0, y, z0), (x - w1, y, z0 + 6.7), 0.3, iron, METAL)
        for x in (c - half * 0.5, c, c + half * 0.5):
            M.beam((x, y, hi(x)), (x, y, 50.5), 0.5, iron, METAL)
            M.beam((x, y, 8), (x, y, lo(x)), 0.25, iron, METAL)
    M.box(a - 34, b + 34, 17, 25, 53.1, 53.6, (120, 122, 126), MATE)
    M.box(a - 4, b + 4, 17, 25, 8.9, 9.3, (120, 122, 126), MATE)
    for x in (a - 2, b + 2):
        M.box(x - 5, x + 5, 15, 27, -3, 6, (176, 164, 140), ROCHA)
    for i in range(5):
        u = c - 26 + i * 10.4
        M.box(u, u + 10, 19, 22, 53.7, 57, (222, 196, 60), METAL)
        M.box(u + 0.6, u + 9.4, 18.9, 19, 55, 56.4, (40, 50, 60), VIDRO, 0.9)
    M.make(m, W)
    # barcos rabelos
    K = Mesh("barcos")
    for x, y in ((-96, -14), (-20, -22), (62, -17), (150, -12)):
        hull = []
        nn = 14
        for i in range(nn + 1):
            t = i / nn * 2 - 1
            w = 1.7 * (1 - abs(t) ** 2.4) + 0.04
            z = 0.55 + 1.5 * abs(t) ** 3
            hull += [(x + t * 8.2, y - w, z), (x + t * 7.6, y - w * 0.55, -0.35), (x + t * 7.6, y + w * 0.55, -0.35), (x + t * 8.2, y + w, z)]
        K.add(
            hull,
            [(4 * i + j, 4 * i + j + 4, 4 * i + j + 5, 4 * i + j + 1) for i in range(nn) for j in range(3)]
            + [(4 * i, 4 * i + 3, 4 * i + 7, 4 * i + 4) for i in range(nn)],
            (92, 58, 36),
            MATE,
        )
        for i in range(5):
            K.tube(x - 1.4 + i * 1.05, y, 0.5, 1.5, 0.42, 0.42, vary((120, 78, 44)), MATE, 10)
        K.tube(x + 1.8, y, 0.4, 11, 0.13, 0.07, (96, 66, 42), MATE, 8)
        K.beam((x + 1.8 - 4, y, 9), (x + 1.8 + 4, y, 9.6), 0.12, (96, 66, 42), MATE)
        K.beam((x + 1.8, y, 11), (x - 8, y, 2), 0.05, (60, 50, 40), MATE)
        K.beam((x + 1.8, y, 11), (x + 8, y, 2), 0.05, (60, 50, 40), MATE)
        K.beam((x + 7, y, 1.4), (x + 14, y, -0.3), 0.16, (110, 76, 48), MATE)
        for q in (-1, 1):
            K.box(x + 4.0, x + 5.8, y + q * 1.0 - 0.05, y + q * 1.0 + 0.05, 0.6, 2.9, (96, 66, 42), MATE)
        K.box(x + 3.8, x + 6, y - 1.2, y + 1.2, 2.9, 3.05, (120, 84, 54), MATE)
    K.make(m, W)
    plane(W, -70, 40, 0, water(col=(40, 70, 74), wave=0.35, scale=0.35))
    shot("porto", "meio", W, -9.5, 72, 10, windows=True)


def toquio():
    W = 900.0
    m = begin(8, W)
    M = Mesh("cidade")
    g = ((190, 192, 194), (150, 146, 140), (98, 104, 114), (206, 202, 194), (120, 126, 134))
    far_city(M, W, 40, 60, 200, 60, 150, g, step=0.62)
    far_city(M, W, 40, 0, 50, 35, 90, g, step=0.8)
    # torre de trelica vermelha e branca
    x = -210
    Hh = 140
    f = lambda t: 26 * (1 - t) ** 2.1 + 2.0
    for i in range(24):
        t0, t1 = i / 24, (i + 1) / 24
        c = (206, 62, 40) if (i // 3) % 2 == 0 else (232, 230, 226)
        for s in (-1, 1):
            for q in (-1, 1):
                M.beam((x + s * f(t0), 30 + q * f(t0), Hh * t0), (x + s * f(t1), 30 + q * f(t1), Hh * t1), 2.0 * (1 - t0) + 0.7, c, METAL)
            M.beam((x - s * f(t0), 30 - f(t0), Hh * t0), (x + s * f(t1), 30 - f(t1), Hh * t1), 0.9 * (1 - t0) + 0.4, c, METAL)
            M.beam((x - f(t0), 30 - f(t0), Hh * t0), (x + f(t0), 30 - f(t0), Hh * t0), 0.8 * (1 - t0) + 0.4, c, METAL)
    M.box(x - 12, x + 12, 20, 42, Hh * 0.50, Hh * 0.56, (232, 230, 226), METAL, 0.7)
    M.box(x - 5, x + 5, 26, 35, Hh * 0.8, Hh * 0.83, (232, 230, 226), METAL, 0.7)
    M.tube(x, 30, Hh, Hh + 24, 1.2, 0.4, (206, 62, 40), METAL, 8)
    M.make(m, W)
    shot("toquio", "longe", W, -2, 150, 5, windows=True)
    # meio: ponte suspensa sobre a baia
    W = 420.0
    m = begin(9, W)
    M = Mesh("ponte")
    w = (222, 224, 226)
    T = (-W / 4, W / 4)
    dz = 22.0
    top = 76.0
    for x in T:
        for s in (-5, 5):
            M.box(x - 2.2, x + 2.2, 18 + s - 1.6, 18 + s + 1.6, -4, top, w, METAL)
        for z in (30, 52, 72):
            M.box(x - 1.8, x + 1.8, 13, 23, z, z + 2.6, w, METAL)
        M.box(x - 9, x + 9, 8, 28, -4, 4, (170, 170, 166), MATE)
    M.box(-W / 2, W / 2, 12, 24, dz - 1.2, dz + 1.0, (190, 194, 198), METAL)
    M.box(-W / 2, W / 2, 11.6, 12, dz + 1, dz + 2.0, (206, 208, 212), METAL)
    cab = lambda x: dz + 4 + (top - dz - 4) * (((x - T[0]) % (W / 2)) / (W / 2) * 2 - 1) ** 2
    n = 84
    for i in range(n):
        x0 = -W / 2 + W * i / n
        x1 = x0 + W / n
        for y in (13, 23):
            M.beam((x0, y, cab(x0)), (x1, y, cab(x1)), 0.75, w, METAL)
            M.beam((x0, y, dz), (x0, y, cab(x0)), 0.16, w, METAL)
        M.beam((x0, 12, dz - 1), (x1, 12, dz - 4.6), 0.4, w, METAL)
        M.beam((x0, 12, dz - 4.6), (x1, 12, dz - 1), 0.4, w, METAL)
        if i % 6 == 0:
            M.box(x0 - 0.4, x0 + 0.4, 11.4, 11.8, dz + 4.4, dz + 4.9, (255, 250, 240), MATE, 2.0)
            M.beam((x0, 11.8, dz + 1), (x0, 11.8, dz + 4.6), 0.14, w, METAL)
    M.beam((-W / 2, 12, dz - 4.6), (W / 2, 12, dz - 4.6), 0.5, w, METAL)
    for i in range(46):
        x = U(-W / 2, W / 2)
        c = vary(pick((220, 220, 222), (40, 44, 52), (180, 40, 40), (60, 90, 150)))
        L = pick(4.4, 4.4, 9)
        M.box(x, x + L, 14, 16, dz + 1.2, dz + 1.2 + (1.5 if L < 5 else 3.2), c, METAL)
    for x, y in ((-60, -8), (120, -16)):
        M.box(x - 13, x + 13, y - 3, y + 3, -0.5, 2.6, (232, 234, 236), METAL)
        M.box(x - 9, x + 7, y - 2.4, y + 2.4, 2.6, 5, (240, 240, 242), METAL)
        M.box(x - 8.6, x + 6.6, y - 2.5, y - 2.4, 3.2, 4.4, (40, 52, 64), VIDRO, 0.9)
        M.box(x - 4, x + 3, y - 1.8, y + 1.8, 5, 7, (240, 240, 242), METAL)
    M.make(m, W)
    plane(W, -90, 64, 0, water(col=(26, 60, 76), wave=0.4, scale=0.22))
    shot("toquio", "meio", W, -13, 82, 7, windows=True)
    near_stands("toquio")


if __name__ == "__main__":
    for k in sys.argv[1:]:
        globals()[k]()
