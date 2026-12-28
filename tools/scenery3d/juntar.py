import cv2, numpy as np, json, sys
from caminhos import OUT as O, CENARIOS as D, OUT_JSON

TILE = 1450.0


def load(f, w=2048):
    i = cv2.imread(O + f + ".png", -1)
    assert i is not None, f
    a = i[..., 3:].astype(np.float32) / 255
    h = i.shape[0]
    # as cores por baixo do que e transparente vem dos vizinhos, para nao haver fio escuro
    k = (a[..., 0] > 0.02).astype(np.float32)
    c = i[..., :3].astype(np.float32)
    f0 = c * k[..., None]
    n = k.copy()
    for _ in range(3):
        fb = cv2.blur(f0, (5, 5))
        nb = cv2.blur(n, (5, 5))
        e = (n == 0) & (nb > 0)
        f0[e] = fb[e] / nb[e][..., None]
        n[e] = 1
    return np.dstack([f0, i[..., 3]]).clip(0, 255).astype(np.uint8)


def smear(img, k):
    f = img.astype(np.float32)
    a = f[..., 3:] / 255
    p = np.dstack([f[..., :3] * a, a])
    p = np.concatenate([p[:, -k:], p, p[:, :k]], 1)
    p = cv2.blur(p, (k, 1))
    p = cv2.blur(p, (k // 2, 1))[:, k:-k]
    return np.dstack([p[..., :3] / np.maximum(p[..., 3:], 1e-3), p[..., 3] * 255]).clip(0, 255).astype(np.uint8)


def leve(i):
    # de quatro em quatro tons: nao se ve e o ficheiro fica em metade
    o = i.copy()
    o[..., :3] = np.minimum(255, (o[..., :3].astype(np.int16) + 2) // 4 * 4)
    if o.shape[2] == 4:
        o[o[..., 3] == 0] = 0
    return o


def place(pid, strips, wall, haze=(226, 212, 198)):
    """strips: (nome, fundo no ecra, velocidade, nevoa, luzes?, esbater?)"""
    rows = []
    lights = []
    L = []
    y = 0
    ly = 0

    def put(img):
        nonlocal y
        rows.append(img)
        rows.append(np.zeros((4, 2048, 4), np.uint8))
        r = y
        y += img.shape[0] + 4
        return r

    for nome, base, sp, hz, lit, fast in strips:
        i = load(f"{pid}_{nome}")
        c = i[..., :3].astype(np.float32)
        i[..., :3] = (c * (1 - hz) + np.array(haze) * hz).clip(0, 255).astype(np.uint8)
        h = round(i.shape[0] * TILE / 2048, 1)
        e = {"src": [put(i), i.shape[0]], "y": round(base - h, 1), "h": h, "speed": sp}
        if fast:
            e["fast"] = put(smear(i, fast))
        if lit:
            g = cv2.imread(O + f"{pid}_{nome}_luz.png", -1)
            g = g[..., :3].astype(np.float32) * (g[..., 3:] / 255.0)
            bl = cv2.GaussianBlur(g, (0, 0), 5)
            g = (g * 1.0 + bl * 0.55).clip(0, 255).astype(np.uint8)
            g = cv2.resize(g, (1024, g.shape[0] // 2), interpolation=cv2.INTER_AREA)
            e["light"] = [ly, g.shape[0]]
            ly += g.shape[0] + 2
            lights += [g, np.zeros((2, 1024, 3), np.uint8)]
        L.append(e)
    w = load("muro_" + wall)
    j = json.load(open(O + f"muro_{wall}.json"))
    k = 2048 / j["W"]
    h = round(w.shape[0] * TILE / 2048, 1)
    L.append({"src": [put(w), w.shape[0]], "y": round(365 - h, 1), "h": h, "speed": 64, "fast": put(smear(w, 151))})
    lamps = [[round((x + j["W"] / 2) * k, 1), round(w.shape[0] - (z - j["z0"]) * k * 0.99, 1)] for x, z in j["lamps"]]
    sheet = leve(np.vstack(rows))
    cv2.imwrite(D + f"{pid}_camadas.png", sheet, [cv2.IMWRITE_PNG_COMPRESSION, 9])
    cv2.imwrite(D + f"{pid}_luzes.png", np.vstack(lights), [cv2.IMWRITE_PNG_COMPRESSION, 9])
    json.dump({"tile": TILE, "layers": L, "lamps": lamps}, open(OUT_JSON % pid, "w"))
    print(pid, sheet.shape)


P = {"porto": ([("longe", 306, 3.0, 0.28, 1, 0), ("meio", 334, 9.5, 0.05, 1, 0)], "pedra")}
S = lambda *a: ([("longe", a[0], 3.0, a[1], 1, 0), ("meio", a[2], 9.0, a[3], 1, 0), ("perto", 340, 27.0, 0.0, 1, 61)], a[4])
P["toquio"] = S(296, 0.30, 318, 0.08, "pista")
N = lambda *a: ([("longe", a[0], 3.0, a[1], 0, 0), ("meio", a[2], 9.0, a[3], a[5], 0), ("perto", 354 if a[4] != "pista" else 340, 27.0, 0.0, 1, 61)], a[4])
P.update(
    fuji=N(300, 0.24, 316, 0.04, "relva", 0),
    nevada=N(306, 0.20, 318, 0.03, "rail", 0),
    miami=S(306, 0.20, 318, 0.03, "pista"),
    dubai=([("longe", 304, 3.0, 0.34, 1, 0), ("meio", 318, 9.0, 0.04, 0, 0), ("perto", 340, 27.0, 0.0, 1, 61)], "pista"),
    alpes=N(302, 0.24, 316, 0.04, "relva", 1),
    londres=S(302, 0.30, 318, 0.06, "pista"),
    rio=N(300, 0.24, 318, 0.04, "pista", 1),
    detroit=S(300, 0.30, 316, 0.06, "pista"),
    texas=S(300, 0.28, 318, 0.03, "pista"),
)
P["santorini"] = ([("longe", 306, 3.0, 0.26, 0, 0), ("meio", 334, 9.5, 0.03, 1, 0)], "branco")
if __name__ == "__main__":
    for p in sys.argv[1:]:
        place(p, *P[p])
