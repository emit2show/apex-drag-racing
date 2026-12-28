import sys
from sitios import *


def slope_col(rock, grass, lim=0.55, top=None, tz=0.0):
    def f(x, y, z, a, b):
        n = a.cross(b).normalized()
        s = n.z
        if top and z > tz + 14 * noise.noise(Vector((x * 0.02, y * 0.02, 0))):
            return top if s > 0.35 else rock
        k = max(0, min(1, (s - lim) * 4 + 0.6 * noise.noise(Vector((x * 0.03, y * 0.03, 3)))))
        return tuple(r * (1 - k) + g * k for r, g in zip(rock, grass))

    return f


def fuji():
    W = 1500.0
    m = begin(12, W)
    X = 120

    def z(x, y):
        d = math.hypot((x - X), (y - 420) * 0.9)
        c = 236 * math.exp(-d / 235.0) - 26
        c += 7 * ring(x, W, y, 0.012, 5) * min(1, d / 80)
        return max(c, 14 + 20 * ring(x, W, y, 0.004, 9))

    def col(x, y, zz, a, b):
        k = (zz - 124 + 34 * noise.noise(Vector((x * 0.02, y * 0.02, 1))) + 20 * noise.noise(Vector((x * 0.07, y * 0.02, 7)))) / 30
        k = max(0, min(1, k))
        base = (98, 104, 118) if zz > 60 else (74, 94, 74)
        return tuple(r * (1 - k) + g * k for r, g in zip(base, (238, 240, 246)))

    terrain("f", W, 0, 760, z, col, ROCHA, 520, 200).make(m, W, True)
    shot("fuji", "longe", W, -4, 300, 6)
    W = 340.0
    m = begin(13, W)
    h = lambda x, y: max(0, 5 + 12 * ring(x, W, y, 0.010, 2) + y * 0.13)
    terrain("c", W, 0, 130, h, lambda *a: (70, 92, 48), ROCHA).make(m, W, True)
    M = Mesh("p")
    trees(M, W, 330, 6, 128, 9, 17, z=h, kind=pine)
    trees(M, W, 70, 3, 60, 6, 9, z=h, col=(196, 92, 56))
    trees(M, W, 50, 2, 40, 6, 9, z=h, col=(92, 118, 52))
    x = -70
    zz = h(x, 30)
    for i in range(5):
        s = 11 - i * 1.6
        M.box(x - s * 0.62, x + s * 0.62, 30 - s * 0.62, 30 + s * 0.62, zz + i * 6.2 - 3, zz + i * 6.2 + 5, (168, 58, 44), MATE)
        M.roof(x - s, x + s, 30 - s, 30 + s, zz + i * 6.2 + 5, 2.6, (58, 66, 74), TELHA, hip=0.8, over=0.6)
    M.tube(x, 30, zz + 31, zz + 41, 0.35, 0.1, (200, 170, 80), METAL, 8)
    M.make(m, W)
    shot("fuji", "meio", W, -1, 62, 8)
    near_stands("fuji", ground=(92, 116, 60))


def nevada():
    W = 1500.0
    m = begin(14, W)

    def z(x, y):
        r = ridge(x, W, y, 0.0042, 4)
        t = -8 + 58 * r + y * 0.03
        return t if t < 92 else 92 + (t - 92) * 0.22

    def col(x, y, zz, a, b):
        b0 = (math.sin(zz * 0.34 + 2 * noise.noise(Vector((x * 0.01, y * 0.01, 0)))) + 1) / 2
        return tuple(p * (1 - b0) + q * b0 for p, q in zip((150, 84, 56), (204, 146, 104)))

    terrain("r", W, 0, 520, z, col, ROCHA, 560, 170).make(m, W, True)
    shot("nevada", "longe", W, -4, 170, 7, sun=dict(sun=4.6, warm=(255, 226, 190)))
    W = 340.0
    m = begin(15, W)
    h = lambda x, y: max(-1, 1.5 + 4 * ring(x, W, y, 0.012, 2) + y * 0.05)
    terrain("d", W, 0, 72, h, lambda x, y, *a: (196, 160, 118), ROCHA).make(m, W, True)
    M = Mesh("v")
    for i in range(420):
        x = U(-W / 2, W / 2)
        y = U(1, 70)
        s = U(0.5, 1.5)
        M.ball(x, y, h(x, y) + s * 0.4, s, s, s * 0.7, vary(pick((132, 128, 84), (150, 136, 92), (110, 112, 72)), 0.15), FOLHAS, 7, 5, 0.8)
    for i in range(34):  # arvores de Josue
        x = -W / 2 + W * (i + U(0, 1)) / 34
        y = U(4, 64)
        g = h(x, y)
        H = U(4, 8)
        M.tube(x, y, g, g + H * 0.5, 0.28, 0.22, (104, 84, 60), MATE, 7)
        for q in range(pick(4, 5, 6)):
            a = U(0, 6.28)
            r = U(0.8, 2.2)
            p = (x + r * math.cos(a), y + r * math.sin(a), g + H * U(0.7, 1.05))
            M.beam((x, y, g + H * 0.48), p, 0.28, (110, 90, 64), MATE)
            M.ball(*p, 0.75, 0.75, 0.85, vary((110, 124, 64), 0.15), FOLHAS, 9, 6, 0.9)
    for i in range(16):
        x = U(-W / 2, W / 2)
        y = U(20, 66)
        g = h(x, y)
        s = U(3, 8)
        M.ball(x, y, g, s * 1.5, s, s, vary((178, 106, 72), 0.12), ROCHA, 14, 9, 0.7)
    for i in range(9):
        x = -W / 2 + W * (i + 0.5) / 9
        y = 26
        g = h(x, y)
        M.tube(x, y, g, g + 13, 0.2, 0.15, (98, 78, 58), MATE, 7)
        M.box(x - 1.7, x + 1.7, y - 0.1, y + 0.1, g + 11.6, g + 11.9, (98, 78, 58), MATE)
        for q in (-1.5, 0, 1.5):
            for s in range(8):
                f = lambda t: g + 12 - 2.4 * (1 - (2 * t - 1) ** 2)
                t = s / 8
                x2 = x + W / 9
                M.beam((x + W / 9 * t, y, f(t)), (x + W / 9 * (t + 1 / 8), y, f(t + 1 / 8)), 0.07, (40, 40, 42), MATE)
    M.make(m, W)
    shot("nevada", "meio", W, -3, 34, 6, sun=dict(sun=4.6, warm=(255, 226, 190)))
    near_stands("nevada", parts=((-34, -14), (14, 34)), kind=None, rows=5, roof=False, ground=(190, 156, 116))


def miami():
    W = 900.0
    m = begin(16, W)
    M = Mesh("t")
    far_city(M, W, 34, 20, 120, 50, 130, ((236, 234, 228), (222, 226, 230), (230, 214, 196), (206, 216, 222)), step=0.95, glass=0.4)
    M.box(-W / 2, W / 2, -6, 130, -1, 1.2, (214, 200, 166), ROCHA)
    trees(M, W, 80, -4, 16, 9, 14, z=lambda x, y: 1.0, kind=palm)
    M.make(m, W)
    plane(W, -160, 210, 0, water(col=(16, 128, 140), wave=0.3, scale=0.2))
    shot("miami", "longe", W, -16, 140, 6, windows=True)
    W = 300.0
    m = begin(17, W)
    M = Mesh("h")
    pal = ((244, 196, 190), (180, 226, 214), (250, 232, 176), (196, 214, 238), (244, 240, 232), (236, 176, 150))
    x = -W / 2
    while x < W / 2 - 6:
        w = min(U(18, 30), W / 2 - x)
        w = w if W / 2 - x - w > 12 else W / 2 - x
        c = pick(*pal)
        fl = pick(3, 4, 4, 5, 6)
        fh = 3.6
        h = fl * fh
        d = 16
        cx = x + w / 2 - 1
        w2 = w - 4
        y = 14
        t = (250, 250, 246)
        M.box(cx - w2 / 2, cx + w2 / 2, y - d / 2, y + d / 2, 0, h, c, MATE)
        n = int(w2 / 3.4)
        for f in range(fl):
            for i in range(n):
                a = cx - w2 / 2 + (i + 0.5) * w2 / n
                if abs(a - cx) < 1.8:
                    continue
                M.add(
                    [
                        (a - 1.05, y - d / 2 - 0.05, f * fh + 1.0),
                        (a + 1.05, y - d / 2 - 0.05, f * fh + 1.0),
                        (a + 1.05, y - d / 2 - 0.05, f * fh + 2.8),
                        (a - 1.05, y - d / 2 - 0.05, f * fh + 2.8),
                    ],
                    [(0, 1, 2, 3)],
                    vary((60, 86, 102), 0.15),
                    VIDRO,
                    lit(0.5),
                )
                M.box(a - 0.04, a + 0.04, y - d / 2 - 0.12, y - d / 2 - 0.04, f * fh + 1, f * fh + 2.8, t, MATE)
            M.box(cx - w2 / 2 - 0.4, cx + w2 / 2 + 0.4, y - d / 2 - 0.9, y - d / 2, f * fh + 3.05, f * fh + 3.25, t, MATE)
        M.box(cx - 1.7, cx + 1.7, y - d / 2 - 1.2, y, 0, h + 4.5, t, MATE)
        M.box(cx - 0.9, cx + 0.9, y - d / 2 - 1.4, y - d / 2 - 1.2, 1, h + 6.5, vary(pick(*pal)), MATE)
        for q in range(3):
            M.box(
                cx - 1.9 - q * 0.5,
                cx + 1.9 + q * 0.5,
                y - d / 2 - 1.3 - 0.1 * q,
                y - d / 2 - 1.0,
                h + 3.4 - q * 0.9,
                h + 3.7 - q * 0.9,
                pick((80, 220, 230), (250, 110, 170)),
                MATE,
                1.6,
            )
        M.box(cx - w2 / 2, cx + w2 / 2, y - d / 2 - 3, y - d / 2, 3.0, 3.3, pick((230, 90, 90), (60, 170, 170), (240, 190, 80)), MATE)
        x += w
    M.box(-W / 2, W / 2, -12, 30, -1, 0, (196, 184, 160), MATE)
    trees(M, W, 30, -7, 2, 10, 15, kind=palm)
    for i in range(28):
        x = U(-W / 2, W / 2)
        c = vary(pick((230, 230, 232), (200, 40, 44), (40, 90, 170), (250, 200, 60), (30, 32, 36)))
        M.box(x, x + 4.4, -1, 0.8, 0.35, 1.0, c, METAL)
        M.box(x + 1, x + 3.4, -0.9, 0.7, 1.0, 1.5, (40, 50, 60), VIDRO)
    M.make(m, W)
    shot("miami", "meio", W, -2, 40, 7, windows=True)
    near_stands("miami", kind=palm, hk=(8, 12), ground=(120, 140, 76), z1=15.0)


def dubai():
    W = 900.0
    m = begin(18, W)
    M = Mesh("t")
    far_city(M, W, 40, 40, 200, 50, 140, ((196, 200, 204), (206, 196, 178), (150, 170, 186), (222, 216, 204)), step=0.72, glass=0.75)
    x = 90
    h = 0
    for i in range(9):  # torre em degraus
        r = 19 * (1 - i / 9.6)
        H = 20 if i < 6 else 15
        for q in range(3):
            a = q * 2.094 + i * 0.5
            tower(
                M,
                x + r * 0.55 * math.cos(a),
                20 + r * 0.55 * math.sin(a),
                r * 1.0,
                r * 0.9,
                h + H * (0.72 + 0.14 * q),
                a,
                (206, 212, 218),
                glass=(120, 144, 164),
                style=1,
                top=False,
            )
        h += H * 0.78
    M.tube(x, 20, h, h + 30, 1.6, 0.2, (214, 218, 222), METAL, 8)
    M.box(-W / 2, W / 2, -30, 220, -2, 0, (212, 176, 126), ROCHA)
    M.make(m, W)
    shot("dubai", "longe", W, -3, 186, 4, windows=True, sun=dict(sun=4.4, warm=(255, 232, 200)))
    W = 340.0
    m = begin(19, W)

    def z(x, y):
        s = 0
        for k, (f, a) in enumerate(((3, 7.0), (7, 2.6))):
            p = (x / W * f + 0.18 * ring(x, W, y, 0.01, k) + y * 0.012 * (k + 1)) % 1.0
            s += a * (p / 0.72 if p < 0.72 else (1 - p) / 0.28)
        return s * 0.9 + y * 0.03 + 1.0

    terrain("d", W, 0, 170, z, lambda x, y, *a: (220, 172, 112), ROCHA, 520, 200).make(m, W, True)
    M = Mesh("v")
    trees(M, W, 22, 3, 40, 7, 11, z=lambda x, y: z(x, y) - 0.2, kind=palm)
    for i in range(110):
        x = U(-W / 2, W / 2)
        y = U(1, 60)
        s = U(0.3, 0.8)
        M.ball(x, y, z(x, y) + 0.2, s, s, s * 0.7, vary((128, 124, 76), 0.2), FOLHAS, 7, 5, 0.9)
    M.make(m, W)
    shot("dubai", "meio", W, -2, 34, 9, sun=dict(sun=4.4, warm=(255, 232, 200)))
    near_stands("dubai", kind=palm, hk=(8, 11), ground=(206, 168, 118), z1=14.0)


def alpes():
    W = 1500.0
    m = begin(20, W)
    z = lambda x, y: -26 + 118 * ridge(x, W, y, 0.0034, 2) + y * 0.10
    terrain("a", W, 0, 620, z, slope_col((128, 128, 130), (92, 112, 70), 0.62, (214, 214, 212), 205), ROCHA, 560, 210).make(m, W, True)
    shot("alpes", "longe", W, -4, 300, 6)
    W = 340.0
    m = begin(22, W)
    h = lambda x, y: max(0, 4 + 16 * ring(x, W, y, 0.009, 6) + y * 0.19)
    terrain("p", W, 0, 150, h, lambda *a: (108, 140, 64), ROCHA).make(m, W, True)
    M = Mesh("p")
    for i in range(420):
        x = U(-W / 2, W / 2)
        y = U(8, 148)
        if ring(x, W, y, 0.018, 30) > -0.02 + (0.25 if y < 50 else 0):
            pine(M, x, y, h(x, y), U(9, 17))
    for x, y in ((-120, 18), (-78, 34), (-30, 14), (24, 40), (70, 16), (118, 30), (150, 60), (-150, 66)):
        g = h(x, y)
        r = U(-0.4, 0.4)
        at = (x, y, g)
        M.box(-6, 6, -5, 5, -3, 3.2, (226, 222, 212), MATE, 0, r, at)
        M.box(-6.2, 6.2, -5.2, 5.2, 3.2, 7, (128, 84, 50), MATE, 0, r, at)
        M.roof(-6.4, 6.4, -5.4, 5.4, 7, 3.4, (92, 66, 50), TELHA, r, at, over=1.5)
        M.box(-6.2, 6.2, -6.4, -5.2, 3.1, 3.3, (110, 70, 42), MATE, 0, r, at)
        M.box(-6.2, 6.2, -6.4, -6.3, 3.3, 4.2, (140, 92, 54), MATE, 0, r, at)
        for f, zz in ((0, 1.0), (1, 4.3)):
            for q in range(4):
                a = -4.2 + q * 2.8
                M.box(a - 0.55, a + 0.55, -5.32, -5.2, zz, zz + 1.4, (58, 66, 74), VIDRO, lit(0.6), r, at)
                M.box(a - 0.9, a - 0.6, -5.34, -5.2, zz, zz + 1.4, (60, 104, 66), MATE, 0, r, at)
                M.box(a + 0.6, a + 0.9, -5.34, -5.2, zz, zz + 1.4, (60, 104, 66), MATE, 0, r, at)
        for q in range(12):
            M.ball(x - 5.6 + q * 1.0, y - 6.4, g + 4.25, 0.35, 0.3, 0.3, vary((204, 44, 50), 0.1), FOLHAS, 6, 4, 0.5)
    M.make(m, W)
    shot("alpes", "meio", W, -1, 92, 8, windows=True)
    near_stands("alpes", kind=pine, hk=(9, 15), ground=(98, 126, 62), z1=17.5)


def londres():
    W = 900.0
    m = begin(23, W)
    M = Mesh("t")
    far_city(M, W, 40, 40, 190, 28, 95, ((178, 172, 160), (150, 150, 152), (196, 186, 170), (120, 128, 138)), step=0.7, glass=0.5)
    for x, w, h in ((-250, 30, 140), (40, 34, 128), (110, 26, 112), (290, 32, 150)):
        tower(M, x, 110, w, w * 0.8, h, U(-0.5, 0.5), (150, 160, 170), glass=(96, 118, 136), style=1)
    x = -60
    R0 = 52  # roda gigante
    for i in range(40):
        a, b = 6.283 * i / 40, 6.283 * (i + 1) / 40
        M.beam((x + R0 * math.cos(a), 0, 58 + R0 * math.sin(a)), (x + R0 * math.cos(b), 0, 58 + R0 * math.sin(b)), 1.3, (232, 234, 238), METAL)
        M.beam((x, 0, 58), (x + R0 * math.cos(a), 0, 58 + R0 * math.sin(a)), 0.25, (210, 214, 220), METAL)
        if i % 2 == 0:
            M.ball(x + (R0 + 2.6) * math.cos(a), 0, 58 + (R0 + 2.6) * math.sin(a), 2.6, 2, 1.9, (190, 210, 224), VIDRO, 10, 6, 0, 0.8)
    M.beam((x, 0, 58), (x - 22, 6, 0), 2, (232, 234, 238), METAL)
    M.beam((x, 0, 58), (x + 22, 6, 0), 2, (232, 234, 238), METAL)
    M.box(-W / 2, W / 2, -4, 200, -3, 2, (130, 124, 112), ROCHA)
    M.make(m, W)
    shot("londres", "longe", W, -3, 170, 5, windows=True)
    W = 330.0
    m = begin(24, W)
    M = Mesh("a")
    x = -W / 2
    br = ((140, 82, 60), (124, 74, 58), (156, 100, 72), (112, 80, 66))
    while x < W / 2 - 5:
        w = min(U(22, 34), W / 2 - x)
        w = w if W / 2 - x - w > 14 else W / 2 - x
        c = vary(pick(*br))
        fl = pick(4, 5, 5, 6)
        h = fl * 3.8
        y = 22
        cx = x + w / 2
        M.box(x + 0.1, x + w - 0.1, y - 9, y + 9, -3, h, c, MATE)
        n = int(w / 3)
        for i in range(n + 1):
            q = x + 0.1 + (w - 0.2) * i / n
            M.box(q - 0.25, q + 0.25, y - 9.3, y - 9, -3, h, vary(c), MATE)
        for f in range(fl):
            for i in range(n):
                a = x + (i + 0.5) * w / n
                M.box(a - 0.95, a + 0.95, y - 9.08, y - 8.98, f * 3.8 + 0.9, f * 3.8 + 3.0, vary((56, 68, 78), 0.15), VIDRO, lit(0.45))
                M.box(a - 1.05, a + 1.05, y - 9.2, y - 9, f * 3.8 + 3.0, f * 3.8 + 3.3, (196, 184, 160), MATE)
                M.box(a - 0.04, a + 0.04, y - 9.14, y - 9.05, f * 3.8 + 0.9, f * 3.8 + 3.0, (222, 220, 212), MATE)
        if B.R.random() < 0.6:
            M.roof(x + 0.1, x + w - 0.1, y - 9, y + 9, h, 5, (82, 84, 90), TELHA, over=0.2)
        else:
            M.box(x, x + w, y - 9.3, y + 9, h, h + 1, vary((188, 178, 156)), MATE)
        x += w
    M.box(-W / 2, W / 2, -6, 14, -3, 1.0, (136, 128, 114), ROCHA)
    for x in (-128, -40, 52, 136):  # gruas do cais
        c = pick((58, 72, 84), (170, 60, 44))
        H = 26
        for s in (-3, 3):
            for q in (-2, 4):
                M.beam((x + s, q, 1), (x + s * 0.6, q * 0.7 + 0.3, H * 0.55), 0.5, c, METAL)
        for z in (5, 10):
            M.beam((x - 3, -2, z), (x + 3, -2, z + 4), 0.25, c, METAL)
        M.box(x - 2.6, x + 2.6, -2.6, 3, H * 0.55, H * 0.55 + 4.2, c, METAL)
        M.box(x - 1.4, x + 1.4, -2.7, -2.6, H * 0.55 + 1.4, H * 0.55 + 3.2, (60, 76, 90), VIDRO, 0.8)
        tip = (x + 19 * pick(-1, 1), -1, H + 13)
        for o in (-0.9, 0.9):
            M.beam((x, o, H * 0.55 + 4), (tip[0], tip[1], tip[2] + o), 0.42, c, METAL)
        for i in range(9):
            t = i / 9
            t2 = (i + 1) / 9
            f = lambda t, o: (x + (tip[0] - x) * t, o * (1 - t), H * 0.55 + 4 + (tip[2] - H * 0.55 - 4) * t + o * t)
            M.beam(f(t, -0.9), f(t2, 0.9), 0.2, c, METAL)
        M.beam((x, 0, H * 0.55 + 9), tip, 0.14, (40, 42, 46), METAL)
        M.beam(tip, (tip[0], -1, 9), 0.10, (40, 42, 46), METAL)
    for x in (-90, 20, 100):
        M.box(x - 12, x + 12, -20, -14, -0.4, 1.8, pick((40, 60, 90), (120, 40, 36), (50, 80, 60)), MATE)
        M.box(x - 8, x + 9, -19.4, -14.6, 1.8, 3.8, (214, 206, 190), MATE)
        M.box(x - 7, x + 8, -19.5, -19.4, 2.3, 3.2, (50, 60, 70), VIDRO, 0.8)
    M.make(m, W)
    plane(W, -80, 30, 0, water(col=(62, 74, 68), wave=0.3, scale=0.3))
    shot("londres", "meio", W, -9, 56, 8, windows=True)
    near_stands("londres")


def rio():
    W = 1300.0
    m = begin(25, W)
    pk = [(-330, 150, 150, 75), (-210, 190, 96, 95), (60, 170, 205, 62), (140, 230, 120, 110), (330, 200, 150, 90), (520, 180, 110, 100), (-560, 200, 130, 110)]

    def z(x, y):
        s = -6.0
        for a, b, h, r in pk:
            dx = (x - a + W / 2) % W - W / 2
            d = math.hypot(dx, (y - b) * 0.8) / r
            s = max(s, h * max(0, 1 - d**3.2) ** 0.62 - 6)
        return s + (5 * ring(x, W, y, 0.02, 1) if s > 0 else 0)

    terrain("m", W, 0, 420, z, slope_col((124, 112, 100), (56, 86, 48), 0.42), ROCHA, 560, 190).make(m, W, True)
    plane(W, -200, 430, 0, water(col=(22, 84, 110), wave=0.3, scale=0.12))
    shot("rio", "longe", W, -20, 230, 6)
    W = 340.0
    m = begin(26, W)
    M = Mesh("o")
    x = -W / 2
    while x < W / 2 - 5:
        w = min(U(14, 24), W / 2 - x)
        w = w if W / 2 - x - w > 11 else W / 2 - x
        fl = B.R.randint(8, 14)
        h = fl * 3.1
        c = vary(pick((238, 234, 224), (228, 220, 204), (214, 222, 226), (240, 226, 196), (222, 206, 196)))
        y = 24
        M.box(x + 0.2, x + w - 0.2, y - 8, y + 8, 0, h, c, MATE)
        n = max(2, int(w / 4.2))
        for f in range(1, fl):
            M.box(x + 0.4, x + w - 0.4, y - 9.2, y - 8, f * 3.1 - 0.12, f * 3.1 + 0.08, (246, 244, 238), MATE)
            M.box(x + 0.4, x + w - 0.4, y - 9.2, y - 9.12, f * 3.1 + 0.08, f * 3.1 + 1.0, pick((150, 186, 198), (236, 234, 226)), VIDRO)
            for i in range(n):
                a = x + (i + 0.5) * w / n
                M.box(a - 1.5, a + 1.5, y - 8.06, y - 7.98, f * 3.1 + 0.2, f * 3.1 + 2.5, vary((64, 82, 94), 0.15), VIDRO, lit(0.5))
        M.box(x + 0.4, x + w - 0.4, y - 8.1, y - 8, 0.2, 3.0, (70, 60, 50), VIDRO, 0.8)
        M.box(x + w * 0.3, x + w * 0.6, y - 3, y + 3, h, h + 3, c, MATE)
        x += w
    M.box(-W / 2, W / 2, -16, 40, -1, 0, (206, 190, 156), ROCHA)
    for i in range(170):
        M.box(-W / 2 + i * 2, -W / 2 + i * 2 + 1, -6, -2, 0.0, 0.03, (40, 40, 42), MATE)
    trees(M, W, 34, -5, 8, 10, 15, kind=palm)
    for i in range(30):
        x = U(-W / 2, W / 2)
        M.tube(x, -11, 0, 2.1, 0.05, 0.05, (230, 230, 226), MATE, 6)
        M.tube(x, -11, 2.0, 2.8, 1.7, 0.1, vary(pick((226, 60, 50), (250, 200, 50), (40, 130, 200), (60, 170, 90))), MATE, 8)
    M.make(m, W)
    shot("rio", "meio", W, -3, 48, 8, windows=True)
    near_stands("rio", kind=palm, hk=(8, 12), ground=(104, 130, 66), z1=15.0)


def santorini():
    W = 1300.0
    m = begin(27, W)
    z = lambda x, y: -14 + 46 * ring(x, W, y, 0.004, 3) + (26 if 300 < y < 520 else 0) * 1.0 * math.exp(-(((y - 400) / 70) ** 2))
    terrain("i", W, 120, 700, z, lambda *a: (112, 96, 88), ROCHA, 420, 130).make(m, W, True)
    plane(W, -300, 720, 0, water(col=(14, 70, 122), wave=0.3, scale=0.12))
    shot("santorini", "longe", W, -13, 62, 2.6)
    W = 320.0
    m = begin(28, W)
    c = lambda x: 26 + 7 * ring(x, W, 0, 0.012, 8)

    def zc(x, y):
        t = min(1, max(0, (y + 2) / 16))
        return -3 + (c(x) + 3) * (t**0.7) + 4 * ring(x, W, y, 0.05, 2) * min(1, t * 3) * (1 - t) + max(0, y - 14) * 0.22

    terrain(
        "f", W, -3, 90, zc, lambda x, y, z, a, b: (92, 66, 56) if z < c(x) * 0.55 + 4 * noise.noise(Vector((x * 0.05, 0, z * 0.2))) else (142, 112, 92), ROCHA, 520, 120
    ).make(m, W, True)
    M = Mesh("v")
    for i in range(300):
        x = U(-W / 2, W / 2)
        y = U(13, 72)
        g = zc(x, y)
        w = U(4, 8)
        d = U(4, 7)
        h = U(3, 5.5)
        r = U(-0.35, 0.35)
        at = (x, y, g)
        k = pick((244, 243, 238), (244, 243, 238), (244, 243, 238), (240, 226, 200), (236, 206, 186))
        M.box(-w / 2, w / 2, -d / 2, d / 2, -4, h, k, MATE, 0, r, at)
        if B.R.random() < 0.45:
            M.box(-w / 2 - 0.1, w / 2 + 0.1, -d / 2 - 0.1, -d / 2 + 0.2, h, h + 0.6, k, MATE, 0, r, at)
        for q in range(pick(1, 2)):
            a = U(-w * 0.3, w * 0.3)
            M.box(a - 0.45, a + 0.45, -d / 2 - 0.05, -d / 2 + 0.02, 0.5, 2.3, pick((36, 84, 150), (60, 70, 80), (70, 130, 170)), VIDRO, lit(0.6), r, at)
        if B.R.random() < 0.10:
            M.ball(x, y, g + h, 2.3, 2.3, 2.2, (34, 92, 168), MATE, 18, 10)
            M.beam((x, y, g + h + 2), (x, y, g + h + 3.4), 0.12, (244, 243, 238), MATE)
            M.beam((x - 0.5, y, g + h + 2.9), (x + 0.5, y, g + h + 2.9), 0.12, (244, 243, 238), MATE)
        elif B.R.random() < 0.12:
            M.add(
                [(x - w / 2 + w * t / 10, y + dy * d / 2 * 1.0, g + h + 1.5 * math.sin(math.pi * t / 10)) for dy in (-1, 1) for t in range(11)],
                [(t, t + 1, t + 12, t + 11) for t in range(10)] + [tuple(range(10, -1, -1))],
                k,
                MATE,
            )
    for x in (-96, 58):  # moinhos
        y = 40
        g = zc(x, y)
        M.tube(x, y, g - 3, g + 8, 3.2, 2.7, (244, 243, 238), MATE, 20)
        M.tube(x, y, g + 8, g + 11, 3.0, 0.1, (120, 92, 66), TELHA, 20)
        for q in range(8):
            a = q * 0.785
            M.beam((x, y - 3.4, g + 8), (x + 5.4 * math.cos(a), y - 3.4, g + 8 + 5.4 * math.sin(a)), 0.14, (110, 84, 60), MATE)
    trees(M, W, 26, 14, 50, 3, 5, z=zc)
    M.make(m, W)
    plane(W, -80, 4, 0, water(col=(14, 74, 124), wave=0.4, scale=0.3))
    shot("santorini", "meio", W, -9, 62, 9, windows=True)


def detroit():
    W = 900.0
    m = begin(29, W)
    M = Mesh("t")
    far_city(M, W, 36, 60, 200, 40, 120, ((150, 138, 124), (168, 158, 144), (120, 116, 114), (176, 150, 126)), step=0.8, glass=0.25)
    x = 60
    for q in range(5):
        M.tube(
            x + (0 if q == 0 else 26 * math.cos(q * 1.57 + 0.78)),
            110 + (0 if q == 0 else 26 * math.sin(q * 1.57 + 0.78)),
            0,
            150 if q == 0 else 108,
            14 if q == 0 else 11,
            14 if q == 0 else 11,
            (70, 88, 104),
            VIDRO,
            28,
        )
    M.box(-W / 2, W / 2, -4, 220, -3, 0, (110, 106, 98), ROCHA)
    M.make(m, W)
    shot("detroit", "longe", W, -3, 195, 5, windows=True)
    W = 340.0
    m = begin(30, W)
    M = Mesh("f")
    x = -W / 2
    br = ((132, 76, 58), (116, 70, 56), (146, 94, 72), (120, 98, 84))
    while x < W / 2 - 6:
        w = min(U(34, 58), W / 2 - x)
        w = w if W / 2 - x - w > 26 else W / 2 - x
        c = vary(pick(*br))
        fl = pick(2, 3, 3, 4)
        h = fl * 5.0
        y = 24
        M.box(x + 0.1, x + w - 0.1, y - 12, y + 14, 0, h, c, MATE)
        n = int(w / 5)
        for i in range(n + 1):
            q = x + 0.1 + (w - 0.2) * i / n
            M.box(q - 0.4, q + 0.4, y - 12.4, y - 12, 0, h + 0.4, vary(c), MATE)
        for f in range(fl):
            for i in range(n):
                a = x + (i + 0.5) * w / n
                for u in range(4):
                    for v in range(3):
                        M.box(
                            a - 1.7 + u * 0.86,
                            a - 1.7 + u * 0.86 + 0.76,
                            y - 12.06,
                            y - 11.98,
                            f * 5 + 1 + v * 1.05,
                            f * 5 + 1 + v * 1.05 + 0.95,
                            vary(pick((84, 100, 104), (84, 100, 104), (60, 72, 78), (120, 132, 130)), 0.15),
                            VIDRO,
                            lit(0.28),
                        )
        if B.R.random() < 0.6:  # telhado em serra
            k = int(w / 9)
            for i in range(k):
                a = x + w * i / k
                b = x + w * (i + 1) / k
                M.add(
                    [(a, y - 12, h), (b, y - 12, h), (b, y + 14, h), (a, y + 14, h), (a + 0.6, y - 12, h + 4), (a + 0.6, y + 14, h + 4)],
                    [(0, 1, 4), (1, 2, 5, 4), (2, 3, 5), (3, 0, 4, 5)],
                    (116, 112, 108),
                    METAL,
                )
        else:
            M.box(x, x + w, y - 12.5, y + 14, h, h + 0.8, vary((120, 110, 100)), MATE)
            M.box(x + w * 0.4, x + w * 0.6, y - 4, y + 4, h, h + 4, c, MATE)
        x += w
    for x, y, H in ((-140, 48, 58), (-128, 48, 58), (-20, 52, 66), (84, 46, 54), (96, 46, 54), (108, 46, 54)):
        M.tube(x, y, 0, H, 2.4, 1.6, (152, 92, 72), MATE, 20)
        for q in range(4):
            M.tube(x, y, H - 3 - q * 5, H - 1.4 - q * 5, 1.72 + 0.05 * q, 1.7 + 0.05 * q, (222, 216, 206), MATE, 20)
    for x in (-70, 40, 140):
        y = 14
        H = 22
        for sx in (-3, 3):
            for sy in (-3, 3):
                M.beam((x + sx * 1.3, y + sy * 1.3, 0), (x + sx, y + sy, H), 0.4, (96, 72, 58), METAL)
        for z in (6, 13):
            M.beam((x - 3.6, y - 3.6, z), (x + 3.4, y - 3.4, z + 7), 0.18, (96, 72, 58), METAL)
            M.beam((x + 3.6, y - 3.6, z), (x - 3.4, y - 3.4, z + 7), 0.18, (96, 72, 58), METAL)
        M.tube(x, y, H, H + 8, 5, 5, (150, 98, 74), METAL, 24)
        M.tube(x, y, H + 8, H + 11, 5.3, 0.2, (110, 72, 58), METAL, 24)
    for i in range(18):
        x = U(-W / 2, W / 2)
        M.box(x, x + 12, U(2, 6), 8, 0, 2.8, vary(pick((170, 60, 44), (50, 90, 130), (200, 150, 60), (110, 116, 120))), METAL)
    M.box(-W / 2, W / 2, -6, 60, -1, 0, (116, 110, 100), ROCHA)
    M.make(m, W)
    shot("detroit", "meio", W, -2, 70, 7, windows=True)
    near_stands("detroit", ground=(120, 116, 100))


def texas():
    W = 900.0
    m = begin(31, W)
    M = Mesh("t")
    h = lambda x, y: max(0, 3 + 7 * ring(x, W, y, 0.006, 3))
    terrain("g", W, 0, 300, h, lambda *a: (150, 146, 92), ROCHA).make(m, W, True)
    trees(M, W, 150, 2, 150, 10, 18, z=h)
    for x in (-300, 120):
        g = h(x, 60)
        M.tube(x, 60, g, g + 34, 1.6, 1.2, (226, 228, 230), MATE, 14)
        M.ball(x, 60, g + 40, 11, 11, 7.5, (232, 234, 236), METAL, 24, 12)
    far_city(M, 140.0, 5, 230, 270, 60, 110, ((170, 176, 182), (196, 190, 180)), glass=0.8)
    M.make(m, W)
    shot("texas", "longe", W, -2, 120, 5, windows=True)
    W = 300.0
    m = begin(32, W)
    M = Mesh("e")
    M.box(-W / 2, W / 2, -6, 40, -1, 0, (120, 124, 90), ROCHA)
    for a, b in ((-146, -58), (-52, 36)):  # bancadas enormes, dois andares
        stand(M, a, b, 6, 16, False)
        z0 = 9.4
        for r in range(13):
            M.box(a, b, 20 + r * 0.85, 20 + 13 * 0.85, z0 + r * 0.62, z0 + (r + 1) * 0.62, (166, 168, 172), MATE)
        people(M, a + 0.4, b - 0.4, 20.35, z0 + 0.62, rows=13, dy=0.85, dz=0.62, p=0.92, step=0.6)
        M.box(a, b, 19.4, 20, z0 - 1.2, z0 + 1.1, pick((186, 36, 44), (30, 80, 170)), MATE)
        top = z0 + 13 * 0.62
        n = int((b - a) / 9)
        for i in range(n + 1):
            q = a + (b - a) * i / n
            M.box(q - 0.35, q + 0.35, 31, 31.7, 0, top + 8, (116, 122, 130), METAL)
            M.beam((q, 31.3, top + 8), (q, 12, top + 5.4), 0.5, (116, 122, 130), METAL)
        M.box(a - 1, b + 1, 11, 33, top + 6.6, top + 7.1, (220, 224, 228), METAL)
        for i in range(n * 2):
            q = a + (b - a) * (i + 0.5) / n / 2
            M.box(q - 1, q + 1, 12, 12.6, top + 6.1, top + 6.5, (252, 250, 240), MATE, 2.0)
    M.box(52, 84, 10, 24, 0, 16, (214, 216, 218), MATE)  # torre de controlo
    for f in range(4):
        for i in range(12):
            a = 52.6 + i * 2.6
            M.box(a, a + 2.3, 9.9, 10, 1 + f * 3.9, 3.7 + f * 3.9, vary((70, 96, 116), 0.1), VIDRO, lit(0.7))
    M.box(50, 86, 8, 25, 16, 16.8, (186, 36, 44), MATE)
    M.box(60, 76, 10, 22, 16.8, 24, (206, 210, 214), MATE)
    M.box(59, 77, 8.6, 9, 17.6, 23, (70, 96, 116), VIDRO, 0.9)
    M.box(58, 78, 8, 23, 24, 24.6, (40, 44, 52), MATE)
    M.box(96, 132, 14, 15, 4, 19, (34, 38, 44), METAL)
    M.box(97, 131, 13.9, 14, 5, 18, (20, 60, 110), MATE, 0.9)
    M.box(100, 103, 15, 17, 0, 4, (90, 96, 104), METAL)
    M.box(125, 128, 15, 17, 0, 4, (90, 96, 104), METAL)
    for i in range(20):
        x = -W / 2 + W * (i + 0.5) / 20
        M.tube(x, 3.6, 0, 8.6, 0.08, 0.06, (214, 218, 222), METAL, 8)
        M.box(x, x + 2.6, 3.58, 3.62, 7, 8.5, vary(pick((200, 36, 44), (28, 70, 170), (244, 244, 244), (240, 190, 50)), 0.05), MATE)
    M.make(m, W)
    shot("texas", "meio", W, -2, 42, 7, windows=True)
    near_stands("texas", parts=((-42, 42),), kind=None, rows=5, roof=False)


if __name__ == "__main__":
    import traceback

    for k in sys.argv[1:]:
        try:
            globals()[k]()
        except Exception:
            print("ERRO", k)
            traceback.print_exc()
