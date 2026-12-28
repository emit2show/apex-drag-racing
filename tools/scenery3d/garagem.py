import sys
import os
import cv2, numpy as np
import base as B
from caminhos import CENARIOS, OUT
from base import *


# Uma oficina vista de frente: 1280x720, chao a partir de 60% da altura, com sitio para o carro ao meio
def oficina(dyno, lobby=None):
    dw = 4.3 if lobby else 2.9
    aberto = lobby == "aberto"
    B.reset(4)
    B.PERIOD = 60.0
    m = mats()
    M = Mesh("o")
    U = B.R.uniform
    # paredes em chapa escura, viga e portao de lamelas
    for i in range(80):
        x = -14 + i * 0.35
        if aberto and -dw - 0.35 < x < dw:
            M.box(x, x + 0.33, 6, 6.2, 4.1, 6, (52, 58, 70), METAL)
            continue
        M.box(x, x + 0.33, 6 - (0.05 if i % 2 else 0), 6.2, 0, 6, (52, 58, 70), METAL)

    for a, b in (((-14, -dw), (dw, 14)) if aberto else ((-14, 14),)):
        M.box(a, b, 5.9, 6.0, 0, 0.9, (34, 38, 46), MATE)
        M.box(a, b, 5.86, 5.9, 0.88, 0.96, (196, 40, 46) if not dyno else (236, 120, 30), MATE)
    for r in range(0 if aberto else 17):
        M.box(-dw, dw, 5.80 + 0.02 * (r % 2), 5.95, 0.02 + r * 0.235, 0.02 + r * 0.235 + 0.225, (150, 156, 166), METAL)
    M.box(-dw - 0.25, -dw, 5.7, 6, 0, 4.3, (236, 178, 30), MATE)
    M.box(dw, dw + 0.25, 5.7, 6, 0, 4.3, (236, 178, 30), MATE)
    M.box(-dw - 0.25, dw + 0.25, 5.7, 6, 4.05, 4.4, (40, 44, 52), METAL)
    for q in (() if aberto else (-1.45, 0, 1.45)):
        M.box(q - 0.55, q + 0.55, 5.77, 5.8, 2.6, 3.2, (140, 170, 196), VIDRO, 0.10)
    G0 = len(M.v)
    # armario de ferramentas vermelho com gavetas
    for x0 in (-6.6, -5.35):
        M.box(x0, x0 + 1.2, 5.1, 5.8, 0.12, 1.25, (150, 18, 26), METAL)
        for d in range(6):
            z = 0.16 + d * 0.18
            M.box(x0 + 0.04, x0 + 1.16, 5.07, 5.1, z, z + 0.16, (178, 24, 32), METAL)
            M.box(x0 + 0.2, x0 + 1.0, 5.04, 5.07, z + 0.11, z + 0.135, (214, 218, 224), METAL)
        M.box(x0 - 0.02, x0 + 1.22, 5.05, 5.8, 1.25, 1.31, (40, 42, 48), MATE)
    # painel de ferramentas
    M.box(-6.8, -3.9, 5.82, 5.88, 1.6, 3.0, (70, 76, 88), MATE)
    for i in range(17):
        x = -6.65 + i * 0.165
        L = U(0.22, 0.62)
        z = 2.85
        if i % 4 == 3:
            M.box(x - 0.02, x + 0.02, 5.76, 5.80, z - L, z, (170, 120, 60), MATE)
            M.box(x - 0.07, x + 0.07, 5.74, 5.80, z - 0.08, z + 0.02, (150, 154, 162), METAL)
        else:
            M.box(x - 0.018, x + 0.018, 5.77, 5.80, z - L, z, (188, 192, 198), METAL)
            M.ball(x, 5.78, z - L, 0.045, 0.02, 0.05, (188, 192, 198), METAL)
            M.ball(x, 5.78, z, 0.05, 0.02, 0.05, (188, 192, 198), METAL)
    for i in range(9):
        x = -6.6 + i * 0.3
        h = U(0.15, 0.4)
        M.box(x - 0.05, x + 0.05, 5.76, 5.79, 1.75, 1.75 + h, pick((200, 40, 40), (230, 180, 40), (40, 90, 180)), MATE)
    # estante com jantes e pneus
    for x in (3.9, 6.7):
        M.box(x - 0.04, x + 0.04, 5.0, 5.08, 0, 3.4, (60, 66, 78), METAL)
        M.box(x - 0.04, x + 0.04, 5.72, 5.8, 0, 3.4, (60, 66, 78), METAL)
    for z in (0.55, 1.45, 2.35, 3.25):
        M.box(3.86, 6.74, 5.0, 5.8, z, z + 0.05, (84, 92, 106), METAL)

    def tyre(x, y, z, r, w, flat=False, rim=None):
        n = 28
        prof = [(r * 0.62, -w / 2), (r * 0.94, -w / 2), (r, -w * 0.36), (r, w * 0.36), (r * 0.94, w / 2), (r * 0.62, w / 2)]
        v = []
        for i in range(n):
            a = 6.283 * i / n
            for q, s in prof:
                v.append((x + q * math.cos(a), y + q * math.sin(a), z + s) if flat else (x + q * math.cos(a), y + s, z + q * math.sin(a)))
        M.add(
            v,
            [(i * 6 + j, ((i + 1) % n) * 6 + j, ((i + 1) % n) * 6 + j + 1, i * 6 + j + 1) for i in range(n) for j in range(5)],
            vary((26, 26, 28), 0.1),
            FOLHAS if False else MATE,
        )
        if rim:
            for i in range(10):
                a = 6.283 * i / 10
                M.beam((x, y - w * 0.40, z), (x + r * 0.60 * math.cos(a), y - w * 0.42, z + r * 0.60 * math.sin(a)), r * 0.10, rim, METAL)
            v = []
            for i in range(n):
                a = 6.283 * i / n
                v += [
                    (x + r * 0.64 * math.cos(a), y - w * 0.46, z + r * 0.64 * math.sin(a)),
                    (x + r * 0.56 * math.cos(a), y - w * 0.42, z + r * 0.56 * math.sin(a)),
                    (x + r * 0.56 * math.cos(a), y + w * 0.4, z + r * 0.56 * math.sin(a)),
                ]
            M.add(v, [(i * 3 + j, ((i + 1) % n) * 3 + j, ((i + 1) % n) * 3 + j + 1, i * 3 + j + 1) for i in range(n) for j in range(2)], rim, METAL)
            M.ball(x, y - w * 0.44, z, r * 0.12, r * 0.05, r * 0.12, rim, METAL)

    rims = ((196, 200, 206), (196, 150, 70), (60, 64, 72), (226, 228, 232), (150, 30, 34))
    for z in (0.60, 1.50, 2.40):
        for i in range(4):
            tyre(4.25 + i * 0.70, 5.35, z + 0.34, 0.33, 0.24, False, pick(*rims))
    for c in range(3):
        for k in range(4 if c != 1 else 5):
            tyre(7.4 + c * 0.72, 5.2 - 0.2 * (c % 2), 0.12 + k * 0.235, 0.34, 0.225, True)
    # bancada com motor em cima, compressor, macaco, bidoes
    M.box(-9.9, -7.2, 5.0, 5.85, 0.86, 0.94, (150, 110, 70), MATE)
    for x in (-9.8, -7.3):
        M.box(x - 0.05, x + 0.05, 5.05, 5.8, 0, 0.86, (60, 66, 78), METAL)
    M.box(-9.7, -7.4, 5.1, 5.8, 0.2, 0.24, (60, 66, 78), METAL)
    M.box(-9.1, -8.3, 5.15, 5.65, 0.98, 1.36, (140, 146, 154), METAL)
    M.box(-9.05, -8.35, 5.2, 5.6, 1.36, 1.5, (178, 30, 36), METAL)
    M.tube(-8.18, 5.4, 1.05, 1.2, 0.16, 0.16, (60, 64, 70), METAL, 18)
    for i in range(4):
        M.tube(-8.98 + i * 0.2, 5.14, 1.1, 1.16, 0.045, 0.045, (120, 80, 60), METAL, 8)
    for i in range(7):
        M.box(-9.6 + i * 0.33, -9.4 + i * 0.33, 5.2, 5.5, 0.24, 0.24 + U(0.2, 0.42), pick((200, 40, 40), (230, 180, 40), (40, 90, 180), (210, 210, 210)), MATE)
    for x, c in ((-10.7, (30, 80, 160)), (-11.4, (176, 30, 34)), (9.9, (30, 80, 160))):
        M.tube(x, 5.3, 0, 0.92, 0.30, 0.30, c, METAL, 26)
        for z in (0.3, 0.62):
            M.tube(x, 5.3, z - 0.015, z + 0.015, 0.315, 0.315, c, METAL, 26)
    M.tube(-3.55, 5.4, 0.12, 0.75, 0.19, 0.19, (200, 40, 36), METAL, 18)
    if lobby:
        M.v = [v if i < G0 else (v[0] + (1.6 if v[0] > 0 else -1.6), v[1], v[2]) for i, v in enumerate(M.v)]
    # letreiro e lampadas do teto
    for x in (-9.0, -4.5, 0.0, 4.5, 9.0):
        M.box(x - 1.5, x + 1.5, 3.0, 3.3, 4.55, 4.64, (46, 50, 58), METAL)
        M.box(x - 1.45, x + 1.45, 3.03, 3.27, 4.53, 4.55, (255, 252, 244), MATE, 0.02 if aberto else 1.0)
        for q in (-1.2, 1.2):
            M.beam((x + q, 3.15, 4.64), (x + q, 3.15, 7), 0.02, (40, 42, 48), METAL)
    for x in (-12, -6, 0, 6, 12):
        M.beam((x, 6, 5.6), (x, -2, 5.9), 0.22, (46, 52, 64), METAL)
    for y in (3.4, 5.2):
        M.box(-14, 14, y, y + 0.12, 5.5, 5.75, (46, 52, 64), METAL)
    M.make(m)
    # chao de resina polida com juntas
    f = bpy.data.materials.new("chao")
    f.use_nodes = True
    N = f.node_tree.nodes
    L = f.node_tree.links
    b = N["Principled BSDF"]
    tc = N.new("ShaderNodeNewGeometry")
    n = N.new("ShaderNodeTexNoise")
    n.inputs["Scale"].default_value = 0.9
    n.inputs["Detail"].default_value = 9
    L.new(tc.outputs["Position"], n.inputs["Vector"])
    r = N.new("ShaderNodeMapRange")
    r.inputs["From Min"].default_value = 0.35
    r.inputs["From Max"].default_value = 0.68
    r.inputs["To Min"].default_value = 0.10
    r.inputs["To Max"].default_value = 0.32
    L.new(n.outputs["Fac"], r.inputs["Value"])
    L.new(r.outputs[0], b.inputs["Roughness"])
    cr = N.new("ShaderNodeValToRGB")
    cr.color_ramp.elements[0].color = lin((62, 66, 74)) + (1,)
    cr.color_ramp.elements[1].color = lin((92, 96, 104)) + (1,)
    L.new(n.outputs["Fac"], cr.inputs["Fac"])
    L.new(cr.outputs[0], b.inputs["Base Color"])
    plane(30, -12, 6.2, 0, f, 1.0)
    s = bpy.context.scene
    w = bpy.data.worlds.new("w")
    s.world = w
    w.use_nodes = True
    w.node_tree.nodes["Background"].inputs["Color"].default_value = (0.10, 0.13, 0.19, 1)
    w.node_tree.nodes["Background"].inputs["Strength"].default_value = 0.9

    def area(x, y, z, sx, sy, e, c, rot=(0, 0, 0)):
        l = bpy.data.lights.new("a", "AREA")
        l.shape = "RECTANGLE"
        l.size = sx
        l.size_y = sy
        l.energy = e
        l.color = lin(c)
        o = bpy.data.objects.new("a", l)
        o.location = (x, y, z)
        o.rotation_euler = rot
        bpy.context.collection.objects.link(o)

    if not aberto:
        for x in (-9.0, -4.5, 0.0, 4.5, 9.0):
            area(x, 3.15, 4.5, 2.9, 0.24, 150, (255, 246, 232))
    else:
        K = Mesh("fora")
        K.box(-7, 7, 9.5, 9.6, -1, 7, (255, 252, 244), MATE, 1.0)
        K.make(m)
        plane(30, 6.2, 9.6, 0, m[0], 1.0)
        w.node_tree.nodes["Background"].inputs["Strength"].default_value = 0.25
        area(0, 6.6, 2.3, 8.2, 4.0, 5200, (236, 242, 255), (math.radians(90), 0, 0))
    ac = (60, 150, 255) if not dyno else (255, 120, 40)
    area(0, 5.6, 0.05, 26, 0.05, 60, ac, (math.pi, 0, 0))
    area(0, 5.55, 4.6, 6.0, 0.06, 40, ac, (math.radians(20), 0, 0))
    if dyno:
        K = Mesh("d")
        for x in (-3.6, 3.6):
            K.box(x - 0.9, x + 0.9, 4.9, 5.7, 0.9, 2.2, (26, 30, 38), METAL)
            K.box(x - 0.82, x + 0.82, 4.86, 4.9, 1.0, 2.1, (10, 22, 26), VIDRO)
            [K.box(x - 0.7 + q * 0.155, x - 0.62 + q * 0.155, 4.84, 4.86, 1.12, 1.12 + 0.75 * math.sin(0.35 + q * 0.17), (255, 150, 60), MATE, 0.10) for q in range(9)]
        K.make(m)
    for q in m:
        q.node_tree.nodes["noite"].inputs[1].default_value = 6.0
    # camara: a linha do chao com a parede fica a 60%
    c = bpy.data.cameras.new("c")
    c.lens = 30
    c.sensor_width = 36
    c.dof.use_dof = True
    c.dof.focus_distance = 9.0
    c.dof.aperture_fstop = 1.6
    o = bpy.data.objects.new("c", c)
    o.location = (0 if lobby else 1.3, -7.6, 1.75)
    o.rotation_euler = (math.radians(90 - 1.2), 0, 0)
    bpy.context.collection.objects.link(o)
    s.camera = o
    s.render.resolution_x = 1600
    s.render.resolution_y = 900
    c.shift_y = -0.022
    name = ("lobby_" + lobby if lobby else "dyno" if dyno else "garagem") + ".png"
    B.render(OUT + name, int(os.environ.get("AM", "96")), 0.2, "AgX - Medium High Contrast")
    if not aberto:  # esse ainda passa por aberto.py
        img = cv2.imread(OUT + name)[..., :3].astype(np.int16)
        cv2.imwrite(CENARIOS + name, np.minimum(255, (img + 1) // 3 * 3).astype(np.uint8), [cv2.IMWRITE_PNG_COMPRESSION, 9])


pick = lambda *a: B.R.choice(a)
a = sys.argv[1:]
oficina("dyno" in a, "aberto" if "aberto" in a else "fechado" if "fechado" in a else None)
