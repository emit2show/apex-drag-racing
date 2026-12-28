# Asfalto da pista: pedra miuda com relevo, borracha entranhada e manchas. Em cima parado, em baixo a passar depressa.
import sys, numpy as np, cv2

out = sys.argv[1]
W, H = 1024, 512
rng = np.random.default_rng(7)


def blur(a, sx, sy):
    k = np.tile(a, (3, 3))
    k = cv2.GaussianBlur(k, (0, 0), sigmaX=sx, sigmaY=sy)
    return k[H : 2 * H, W : 2 * W]


def unit(a):
    a = a - a.mean()
    return a / a.std()


n = lambda sx, sy: unit(blur(rng.random((H, W)).astype(np.float32), sx, sy))
stones = unit(np.maximum(n(1.5, 0.9), 0.2) + 0.5 * np.maximum(n(2.6, 1.5), 0.4))
light = unit(np.roll(stones, -1, 0) * -1 + np.roll(stones, 1, 0) + 0.5 * (np.roll(stones, 1, 1) - np.roll(stones, -1, 1)))
grain = 0.55 * light + 0.35 * n(0.7, 0.6) + 0.25 * stones
sparkle = np.clip(n(0.8, 0.7) - 2.6, 0, 1.2) * 2.2
blot = 0.55 * n(60, 16) + 0.45 * n(22, 6)
tar = -np.clip(n(34, 3.2) - 1.7, 0, 1) * 1.5
still = 0.115 * grain + 0.12 * sparkle + 0.055 * blot + 0.16 * tar
run = np.tile(still, (1, 3))
run = cv2.blur(run, (241, 1))[:, W : 2 * W]
run = 0.75 * unit(run) * 0.085 + 0.05 * blot + 0.10 * unit(cv2.blur(np.tile(tar, (1, 3)).astype(np.float32), (181, 1))[:, W : 2 * W]) * 0.3


def rgba(v):
    v = np.clip(v, -0.8, 0.8)
    im = np.zeros((H, W, 4), np.uint8)
    pale = v > 0
    im[..., 0] = np.where(pale, 226, 8)
    im[..., 1] = np.where(pale, 222, 6)
    im[..., 2] = np.where(pale, 214, 6)  # BGR
    im[..., 3] = (np.abs(v) * 255).astype(np.uint8)
    return im


cv2.imwrite(out, np.vstack([rgba(still), rgba(run)]))
