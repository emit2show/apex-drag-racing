# O portao aberto: a luz la fora ganha cor e desenho, e o chao nao queima tanto
import cv2, numpy as np
from caminhos import CENARIOS, OUT

i = cv2.imread(OUT + "lobby_aberto.png")[..., :3].astype(np.float32)
h, w = i.shape[:2]
Y, X = np.mgrid[0:h, 0:w].astype(np.float32)
x0, x1, y0, y1 = 376, 1224, 155, 556
d = np.hypot((X - 800) / 520, (Y - 430) / 330)
sky = np.clip(1.10 - 0.42 * d**1.5, 0, 1.1)[..., None]
cool = np.array([255, 238, 214], np.float32)
door = ((X >= x0) & (X < x1) & (Y >= y0) & (Y < y1)).astype(np.float32)
door = cv2.GaussianBlur(door, (0, 0), 1.2)[..., None]
out = i * (1 - door) + np.clip(cool * sky + np.clip(1 - d * 1.6, 0, 1)[..., None] * 60, 0, 255) * door
# asfalto la fora, a brilhar
k = np.clip((Y - 505) / 50, 0, 1)[..., None] * door
out = out * (1 - k * 0.10)
f = (Y >= 556).astype(np.float32)[..., None]
fall = np.clip(1 - (Y - 556) / 344, 0, 1)[..., None]
out = out * (1 - f) + (out * np.array([1.0, 0.94, 0.86], np.float32) * (0.30 + 0.62 * fall**1.2)) * f
top = np.clip((150 - Y) / 150, 0, 1)[..., None]
out *= 1 - 0.45 * top
cv2.imwrite(CENARIOS + "lobby_aberto.png", out.clip(0, 255).astype(np.uint8))
