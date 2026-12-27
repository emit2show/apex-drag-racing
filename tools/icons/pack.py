"""Joins the pictures made by parts.py into data/assets/icons.png and writes data/icons.json.

python3 tools/icons/pack.py <folder with the pictures>
"""
import glob
import json
import os
import sys

import cv2
import numpy as np

CELL = 192
COLUMNS = 12
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")

files = sorted(glob.glob(os.path.join(sys.argv[1], "*.png")))
names = [os.path.basename(f)[:-4] for f in files]
rows = (len(files) + COLUMNS - 1) // COLUMNS
sheet = np.zeros((rows * CELL, COLUMNS * CELL, 4), np.uint8)
for i, path in enumerate(files):
    im = cv2.imread(path, cv2.IMREAD_UNCHANGED).astype(np.float32)
    a = im[..., 3:] / 255.0
    # Shrinks with the colour weighted by the coverage, so the edges do not turn dark
    size = CELL - 6
    rgb = cv2.resize(im[..., :3] * a, (size, size), interpolation=cv2.INTER_AREA)
    a = cv2.resize(a, (size, size), interpolation=cv2.INTER_AREA)[..., None]
    out = np.where(a > 0.004, rgb / np.maximum(a, 0.004), 0)
    # Colour under the transparent pixels, for the smaller versions of the texture
    k = (a > 0.004).astype(np.float32)
    spread = cv2.GaussianBlur(out * k, (0, 0), 7) / np.maximum(cv2.GaussianBlur(k, (0, 0), 7)[..., None], 1e-4)
    out = np.where(a > 0.004, out, spread)
    y, x = i // COLUMNS * CELL + 3, i % COLUMNS * CELL + 3
    sheet[y:y + size, x:x + size] = np.dstack([np.clip(out, 0, 255), np.clip(a * 255, 0, 255)]).astype(np.uint8)
cv2.imwrite(os.path.join(ROOT, "data", "assets", "icons.png"), sheet, [cv2.IMWRITE_PNG_COMPRESSION, 9])
with open(os.path.join(ROOT, "data", "icons.json"), "w", encoding="utf-8") as f:
    json.dump({"cell": CELL, "columns": COLUMNS, "icons": names}, f, indent=1)
    f.write("\n")
print(len(names), "icons,", sheet.shape)
