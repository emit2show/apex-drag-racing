"""Onde ficam as imagens a meio do trabalho e as do jogo."""

import os

AQUI = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(AQUI, "out") + os.sep
OUT_JSON = OUT + "%s.json"
DADOS = os.path.join(AQUI, "..", "..", "data") + os.sep
CENARIOS = os.path.join(DADOS, "assets", "scenery") + os.sep
os.makedirs(OUT, exist_ok=True)
