"""Pecas para montar os sitios em 3D. X = ao longo da pista, Y = para longe, Z = para cima. Tudo repete ao fim de W metros."""

import bpy, math, random, numpy as np, os, time
from mathutils import noise, Vector
from caminhos import DADOS

R = random.Random(1)


def reset(seed):
    global R
    bpy.ops.wm.read_factory_settings(use_empty=True)
    R = random.Random(seed)
    noise.seed_set(seed)


def lin(c):
    return tuple(((v / 255) / 12.92 if v / 255 <= 0.04045 else (((v / 255) + 0.055) / 1.055) ** 2.4) for v in c)


def vary(c, a=0.08):
    k = 1 + R.uniform(-a, a)
    return tuple(max(0, min(255, v * k * (1 + R.uniform(-a, a) * 0.35))) for v in c)


class Mesh:
    """junta muitas pecas numa so malha: cor por face, material por face, e quanto cada janela brilha de noite"""

    def __init__(s, name):
        s.n = name
        s.v = []
        s.f = []
        s.c = []
        s.m = []
        s.l = []
        s.k = 0

    def add(s, vs, fs, col, mat=0, lit=0.0, rot=None, at=(0, 0, 0)):
        if rot is not None:
            ca, sa = math.cos(rot), math.sin(rot)
            vs = [(x * ca - y * sa, x * sa + y * ca, z) for x, y, z in vs]
        s.v += [(x + at[0], y + at[1], z + at[2]) for x, y, z in vs]
        s.f += [tuple(i + s.k for i in f) for f in fs]
        s.k += len(vs)
        c = lin(col)
        s.c += [c] * len(fs)
        s.m += [mat] * len(fs)
        s.l += [lit] * len(fs)

    def box(s, x0, x1, y0, y1, z0, z1, col, mat=0, lit=0.0, rot=None, at=(0, 0, 0)):
        v = [(x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0), (x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)]
        s.add(v, [(0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7), (4, 5, 6, 7), (3, 2, 1, 0)], col, mat, lit, rot, at)

    def beam(s, a, b, t, col, mat=0):
        a = Vector(a)
        b = Vector(b)
        d = b - a
        if d.length < 1e-6:
            return
        u = d.normalized()
        w = u.cross(Vector((0, 1, 0)))
        w = w.normalized() if w.length > 0.01 else Vector((1, 0, 0))
        q = u.cross(w).normalized()
        h = t / 2
        v = [tuple(p + w * i * h + q * j * h) for p in (a, b) for i, j in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
        s.add(v, [(0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7), (4, 5, 6, 7), (3, 2, 1, 0)], col, mat)

    def tube(s, x, y, z0, z1, r0, r1, col, mat=0, n=12, lit=0.0):
        v = []
        for z, r in ((z0, r0), (z1, r1)):
            v += [(x + r * math.cos(2 * math.pi * i / n), y + r * math.sin(2 * math.pi * i / n), z) for i in range(n)]
        s.add(v, [(i, (i + 1) % n, n + (i + 1) % n, n + i) for i in range(n)] + [tuple(range(n, 2 * n))], col, mat, lit)

    def ball(s, x, y, z, rx, ry, rz, col, mat=0, n=8, m=6, rough=0.0, lit=0.0):
        v = []
        off = R.uniform(0, 99)
        for j in range(m + 1):
            t = math.pi * j / m
            for i in range(n):
                a = 2 * math.pi * i / n
                p = Vector((math.sin(t) * math.cos(a), math.sin(t) * math.sin(a), math.cos(t)))
                k = 1 + rough * noise.noise(p * 2.1 + Vector((off, 0, 0)))
                v.append((x + rx * p.x * k, y + ry * p.y * k, z + rz * p.z * k))
        s.add(v, [(j * n + i, (j + 1) * n + i, (j + 1) * n + (i + 1) % n, j * n + (i + 1) % n) for j in range(m) for i in range(n)], col, mat, lit)

    def roof(s, x0, x1, y0, y1, z, h, col, mat=0, rot=None, at=(0, 0, 0), hip=0.0, over=0.3):
        x0 -= over
        x1 += over
        y0 -= over
        y1 += over
        ym = (y0 + y1) / 2
        i = (x1 - x0) * hip / 2
        s.add(
            [(x0, y0, z), (x1, y0, z), (x1, y1, z), (x0, y1, z), (x0 + i, ym, z + h), (x1 - i, ym, z + h)],
            [(0, 1, 5, 4), (2, 3, 4, 5), (1, 2, 5), (3, 0, 4)],
            col,
            mat,
            0,
            rot,
            at,
        )

    def make(s, mats, W=0.0, smooth=False):
        me = bpy.data.meshes.new(s.n)
        me.from_pydata(s.v, [], s.f)
        for m in mats:
            me.materials.append(m)
        me.polygons.foreach_set("material_index", s.m)
        n = np.array([len(f) for f in s.f])
        c = np.repeat(np.c_[np.array(s.c), np.ones(len(s.c))], n, 0).astype(np.float32)
        l = np.repeat(np.array(s.l), n)
        me.color_attributes.new("cor", "FLOAT_COLOR", "CORNER").data.foreach_set("color", c.ravel())
        me.color_attributes.new("luz", "FLOAT_COLOR", "CORNER").data.foreach_set("color", np.c_[l, l, l, np.ones_like(l)].astype(np.float32).ravel())
        if smooth:
            me.polygons.foreach_set("use_smooth", [True] * len(me.polygons))
        me.update()
        o = bpy.data.objects.new(s.n, me)
        bpy.context.collection.objects.link(o)
        if W:
            for k in (-1, 1):
                d = bpy.data.objects.new(s.n + str(k), me)
                d.location.x = k * W
                bpy.context.collection.objects.link(d)
        return o


PERIOD = 300.0


def around(N, L, scale=(1, 1, 1)):
    """posicao no mundo enrolada em X, para o ruido repetir ao fim de PERIOD"""
    g = N.new("ShaderNodeNewGeometry")
    sp = N.new("ShaderNodeSeparateXYZ")
    L.new(g.outputs["Position"], sp.inputs[0])

    def op(k, a, b=None):
        m = N.new("ShaderNodeMath")
        m.operation = k
        L.new(a, m.inputs[0])
        if b is not None:
            m.inputs[1].default_value = b
        return m.outputs[0]

    a = op("MULTIPLY", sp.outputs["X"], 2 * math.pi / PERIOD)
    r = PERIOD / (2 * math.pi) * scale[0]
    cb = N.new("ShaderNodeCombineXYZ")
    L.new(op("MULTIPLY", op("COSINE", a), r), cb.inputs[0])
    L.new(op("MULTIPLY", op("SINE", a), r), cb.inputs[1])
    L.new(op("MULTIPLY", sp.outputs["Z"], scale[2]), cb.inputs[2])
    return cb.outputs[0], op("MULTIPLY", sp.outputs["Y"], scale[1])


def noise4(N, L, vec, w, scale, detail):
    n = N.new("ShaderNodeTexNoise")
    n.noise_dimensions = "4D"
    n.inputs["Scale"].default_value = scale
    n.inputs["Detail"].default_value = detail
    L.new(vec, n.inputs["Vector"])
    k = N.new("ShaderNodeMath")
    k.operation = "MULTIPLY"
    k.inputs[1].default_value = 1.0
    L.new(w, k.inputs[0])
    L.new(k.outputs[0], n.inputs["W"])
    return n


def material(name, rough=0.8, metal=0.0, dirt=0.25, scale=0.6, spec=0.5, windows=False, bump=0.0, noise_z=1.0):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    t = m.node_tree
    N = t.nodes
    L = t.links
    b = N["Principled BSDF"]
    b.inputs["Roughness"].default_value = rough
    b.inputs["Metallic"].default_value = metal
    b.inputs["Specular IOR Level"].default_value = spec
    a = N.new("ShaderNodeVertexColor")
    a.layer_name = "cor"
    g = N.new("ShaderNodeNewGeometry")
    vec, wy = around(N, L, (1, 1, noise_z))
    n = noise4(N, L, vec, wy, scale, 7)
    r = N.new("ShaderNodeMapRange")
    r.inputs["From Min"].default_value = 0.3
    r.inputs["From Max"].default_value = 0.7
    r.inputs["To Min"].default_value = 1 - dirt
    r.inputs["To Max"].default_value = 1 + dirt * 0.6
    L.new(n.outputs["Fac"], r.inputs["Value"])
    x = N.new("ShaderNodeMix")
    x.data_type = "RGBA"
    x.blend_type = "MULTIPLY"
    x.inputs["Factor"].default_value = 1
    L.new(a.outputs["Color"], x.inputs[6])
    cb = N.new("ShaderNodeCombineColor")
    [L.new(r.outputs[0], cb.inputs[i]) for i in range(3)]
    L.new(cb.outputs[0], x.inputs[7])
    L.new(x.outputs[2], b.inputs["Base Color"])
    if bump > 0:
        n2 = noise4(N, L, vec, wy, scale * 7, 5)
        bu = N.new("ShaderNodeBump")
        bu.inputs["Strength"].default_value = bump
        bu.inputs["Distance"].default_value = 0.4 / scale * 0.2
        L.new(n2.outputs["Fac"], bu.inputs["Height"])
        L.new(bu.outputs[0], b.inputs["Normal"])
    l = N.new("ShaderNodeVertexColor")
    l.layer_name = "luz"
    # a cor da luz muda de janela para janela
    h = N.new("ShaderNodeValToRGB")
    e = h.color_ramp.elements
    e[0].color = (1, 0.42, 0.12, 1)
    e[1].color = (0.62, 0.80, 1, 1)
    e.new(0.80).color = (1, 0.62, 0.28, 1)
    w = N.new("ShaderNodeTexWhiteNoise")
    sn = N.new("ShaderNodeVectorMath")
    sn.operation = "SNAP"
    sn.inputs[1].default_value = (3, 3, 3)
    L.new(g.outputs["Position"], sn.inputs[0])
    L.new(sn.outputs[0], w.inputs["Vector"])
    L.new(w.outputs["Value"], h.inputs["Fac"])
    L.new(h.outputs["Color"], b.inputs["Emission Color"])
    s = N.new("ShaderNodeMath")
    s.operation = "MULTIPLY"
    s.inputs[1].default_value = 0
    s.name = "noite"
    L.new(l.outputs["Color"], s.inputs[0])
    L.new(s.outputs[0], b.inputs["Emission Strength"])
    return m


def water(name="agua", col=(18, 52, 66), wave=0.25, scale=0.5):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    t = m.node_tree
    N = t.nodes
    L = t.links
    b = N["Principled BSDF"]
    b.inputs["Base Color"].default_value = lin(col) + (1,)
    b.inputs["Roughness"].default_value = 0.12
    b.inputs["Specular IOR Level"].default_value = 0.6
    vec, wy = around(N, L, (0.45, 1, 1))
    n = noise4(N, L, vec, wy, scale, 8)
    u = N.new("ShaderNodeBump")
    u.inputs["Strength"].default_value = wave
    u.inputs["Distance"].default_value = 0.6
    L.new(n.outputs["Fac"], u.inputs["Height"])
    L.new(u.outputs[0], b.inputs["Normal"])
    return m


def mats():
    return [
        material("mate", 0.85, dirt=0.22),
        material("vidro", 0.10, dirt=0.35, scale=0.09, spec=0.9),
        material("metal", 0.38, 0.7, dirt=0.2),
        material("folhas", 0.75, dirt=0.55, scale=1.6, spec=0.2, bump=0.6),
        material("telha", 0.8, dirt=0.45, scale=2.2, bump=0.5),
        material("rocha", 0.95, dirt=0.5, scale=0.05, spec=0.1, bump=0.9, noise_z=2.5),
    ]


MATE, VIDRO, METAL, FOLHAS, TELHA, ROCHA = range(6)


def lit(p=0.45):
    return R.uniform(0.35, 1.0) if R.random() < p else 0.0


# ------------------------------------------------ construcoes
def tower(M, x, y, w, d, h, rot, col, glass=(70, 92, 112), floor=3.6, bay=2.4, style=0, top=True):
    """predio alto: lajes, montantes e vidros que se veem um a um"""
    at = (x, y, 0)
    if style == 0:  # caixa de vidro com lajes
        M.box(-w / 2, w / 2, -d / 2, d / 2, 0, h, col, MATE, 0, rot, at)
        nf = int(h / floor)
        e = 0.12
        for side in range(3):
            L = w if side == 0 else d
            nb = max(2, int(L / bay))
            bw = L / nb
            for f in range(nf):
                z0 = f * floor + 0.9
                z1 = (f + 1) * floor - 0.25
                tone = vary(glass, 0.10)
                run = R.random() < 0.12
                for b in range(nb):
                    a0 = -L / 2 + b * bw + 0.18
                    a1 = a0 + bw - 0.36
                    li = lit(0.8 if run else 0.38)
                    if side == 0:
                        v = [(a0, -d / 2 - e, z0), (a1, -d / 2 - e, z0), (a1, -d / 2 - e, z1), (a0, -d / 2 - e, z1)]
                    elif side == 1:
                        v = [(w / 2 + e, a0, z0), (w / 2 + e, a1, z0), (w / 2 + e, a1, z1), (w / 2 + e, a0, z1)]
                    else:
                        v = [(-w / 2 - e, a1, z0), (-w / 2 - e, a0, z0), (-w / 2 - e, a0, z1), (-w / 2 - e, a1, z1)]
                    M.add(v, [(0, 1, 2, 3)], vary(tone, 0.12), VIDRO, li, rot, at)
    else:  # pano de vidro
        M.box(-w / 2, w / 2, -d / 2, d / 2, 0, h, glass, VIDRO, 0, rot, at)
        nf = int(h / floor)
        nb = max(2, int(w / bay))
        for f in range(nf + 1):
            M.box(-w / 2 - 0.15, w / 2 + 0.15, -d / 2 - 0.15, d / 2 + 0.15, f * floor - 0.16, f * floor + 0.16, col, METAL, 0, rot, at)
        for side in range(3):
            L = w if side == 0 else d
            n = max(2, int(L / bay))
            for f in range(nf):
                run = R.random() < 0.10
                for b in range(n):
                    li = lit(0.85 if run else 0.22)
                    if li == 0:
                        continue
                    a0 = -L / 2 + b * L / n + 0.1
                    a1 = a0 + L / n - 0.2
                    z0 = f * floor + 0.3
                    z1 = z0 + floor - 0.6
                    e = 0.06
                    if side == 0:
                        v = [(a0, -d / 2 - e, z0), (a1, -d / 2 - e, z0), (a1, -d / 2 - e, z1), (a0, -d / 2 - e, z1)]
                    elif side == 1:
                        v = [(w / 2 + e, a0, z0), (w / 2 + e, a1, z0), (w / 2 + e, a1, z1), (w / 2 + e, a0, z1)]
                    else:
                        v = [(-w / 2 - e, a1, z0), (-w / 2 - e, a0, z0), (-w / 2 - e, a0, z1), (-w / 2 - e, a1, z1)]
                    M.add(v, [(0, 1, 2, 3)], glass, VIDRO, li, rot, at)
    if top:
        M.box(-w * 0.32, w * 0.25, -d * 0.3, d * 0.3, h, h + R.uniform(2, 5), vary((120, 122, 126)), MATE, 0, rot, at)
        for _ in range(3):
            M.box(
                *(lambda a, b: (a, a + R.uniform(1, 3), b, b + R.uniform(1, 3)))(R.uniform(-w * 0.45, w * 0.3), R.uniform(-d * 0.45, d * 0.3)),
                h,
                h + R.uniform(1, 2),
                vary((150, 152, 156)),
                METAL,
                0,
                rot,
                at
            )
        if h > 90 and R.random() < 0.6:
            M.tube(x, y, h, h + R.uniform(8, 22), 0.35, 0.1, (170, 60, 50), METAL, 6)


def house(M, x, y, w, d, h, col, floors, roof=(140, 82, 60), rot=0.0, balcony=True, arches=False, z=0.0, flat=False, shutter=None):
    """casa de cidade velha: caixilhos, varandas e telhado"""
    at = (x, y, z)
    M.box(-w / 2, w / 2, -d / 2, d / 2, -4, h, col, MATE, 0, rot, at)
    n = max(2, int(w / 2.1))
    fh = h / floors
    f0 = -d / 2
    trim = vary((214, 206, 190), 0.05)
    M.box(-w / 2 - 0.1, w / 2 + 0.1, f0 - 0.18, f0, h - 0.35, h, trim, MATE, 0, rot, at)
    for f in range(floors):
        door = f == 0
        for i in range(n):
            c = -w / 2 + (i + 0.5) * w / n
            ww = min(1.05, w / n * 0.5)
            z0 = f * fh + (0.05 if door else fh * 0.18)
            z1 = f * fh + fh * 0.82
            M.box(c - ww / 2 - 0.14, c + ww / 2 + 0.14, f0 - 0.10, f0, z0 - 0.1, z1 + 0.14, trim, MATE, 0, rot, at)
            M.add(
                [(c - ww / 2, f0 - 0.12, z0), (c + ww / 2, f0 - 0.12, z0), (c + ww / 2, f0 - 0.12, z1), (c - ww / 2, f0 - 0.12, z1)],
                [(0, 1, 2, 3)],
                vary((70, 44, 34), 0.2) if door and R.random() < 0.5 else vary((58, 70, 82), 0.15),
                VIDRO,
                lit(0.5),
                rot,
                at,
            )
            M.box(c - 0.03, c + 0.03, f0 - 0.16, f0 - 0.11, z0, z1, trim, MATE, 0, rot, at)
            if shutter and not door:
                for q in (-1, 1):
                    M.box(c + q * (ww / 2 + 0.24) - 0.2, c + q * (ww / 2 + 0.24) + 0.2, f0 - 0.14, f0 - 0.05, z0, z1, shutter, MATE, 0, rot, at)
        if balcony and f > 0 and R.random() < 0.7:
            zz = f * fh + fh * 0.16
            M.box(-w / 2 + 0.25, w / 2 - 0.25, f0 - 0.75, f0, zz - 0.12, zz, trim, MATE, 0, rot, at)
            M.box(-w / 2 + 0.25, w / 2 - 0.25, f0 - 0.75, f0 - 0.70, zz + 0.85, zz + 0.92, (34, 36, 40), METAL, 0, rot, at)
            for q in range(int((w - 0.5) / 0.32)):
                px = -w / 2 + 0.25 + q * 0.32
                M.box(px, px + 0.05, f0 - 0.74, f0 - 0.70, zz, zz + 0.88, (34, 36, 40), METAL, 0, rot, at)
    if flat:
        M.box(-w / 2, w / 2, -d / 2, d / 2, h, h + 0.5, vary(col), MATE, 0, rot, at)
    else:
        M.roof(-w / 2, w / 2, -d / 2, d / 2, h, d * 0.22, vary(roof, 0.12), TELHA, rot, at, hip=0.15)
        if R.random() < 0.7:
            q = R.uniform(-w * 0.3, w * 0.3)
            M.box(q - 0.4, q + 0.4, -0.4, 0.4, h, h + d * 0.22 + 1.1, vary((150, 120, 100)), MATE, 0, rot, at)


def tree(M, x, y, z, h, col=(62, 88, 40), trunk=(86, 66, 48)):
    M.tube(x, y, z, z + h * 0.5, h * 0.035, h * 0.02, trunk, MATE, 6)
    for _ in range(9):
        a = R.uniform(0, 6.28)
        r = R.uniform(0, 0.26) * h
        s = R.uniform(0.15, 0.25) * h
        M.ball(x + r * math.cos(a), y + r * math.sin(a), z + h * R.uniform(0.45, 0.85), s, s, s * 0.8, vary(col, 0.22), FOLHAS, 9, 6, 0.55)


def pine(M, x, y, z, h, col=(34, 60, 40)):
    M.tube(x, y, z, z + h * 0.3, h * 0.03, h * 0.02, (74, 56, 42), MATE, 6)
    k = 6
    for i in range(k):
        t = i / k
        r = h * 0.24 * (1 - t) * R.uniform(0.88, 1.12)
        z0 = z + h * (0.14 + 0.78 * t)
        n = 11
        v = [
            (x + r * (1 if q % 2 else 0.72) * math.cos(6.283 * q / n + i), y + r * (1 if q % 2 else 0.72) * math.sin(6.283 * q / n + i), z0 - h * 0.03 * (q % 2))
            for q in range(n)
        ] + [(x, y, z0 + h * 0.26)]
        M.add(v, [(q, (q + 1) % n, n) for q in range(n)], vary(col, 0.16), FOLHAS)


def palm(M, x, y, z, h):
    lean = R.uniform(-0.12, 0.12) * h
    p = [(x + lean * (i / 7) ** 2, y, z + h * i / 7) for i in range(8)]
    for i in range(7):
        M.beam(p[i], p[i + 1], h * 0.045 * (1 - 0.06 * i), vary((128, 108, 84), 0.1), MATE)
    cx, cy, cz = p[-1]
    for q in range(15):
        a = 6.283 * q / 15 + R.uniform(-0.2, 0.2)
        L = h * R.uniform(0.30, 0.40)
        up = R.uniform(0.15, 0.75)
        pts = []
        for i in range(7):
            t = i / 6
            pts.append((cx + math.cos(a) * L * t, cy + math.sin(a) * L * t, cz + L * (up * t - 1.05 * t * t)))
        side = Vector((-math.sin(a), math.cos(a), 0))
        col = vary((74, 104, 46), 0.2)
        v = []
        for i, pp in enumerate(pts):
            w = h * 0.052 * math.sin(math.pi * min(1, 0.12 + i / 6 * 0.95))
            v += [tuple(Vector(pp) + side * w - Vector((0, 0, w * 0.7))), pp, tuple(Vector(pp) - side * w - Vector((0, 0, w * 0.7)))]
        M.add(v, [(3 * i, 3 * i + 1, 3 * i + 4, 3 * i + 3) for i in range(6)] + [(3 * i + 1, 3 * i + 2, 3 * i + 5, 3 * i + 4) for i in range(6)], col, FOLHAS)


def people(M, x0, x1, y, z, step=0.55, p=0.9, rows=1, dy=0.8, dz=0.45):
    cl = [(180, 40, 44), (40, 70, 140), (226, 226, 222), (34, 36, 42), (230, 170, 40), (60, 120, 80), (120, 70, 130), (200, 110, 60), (150, 160, 172), (90, 140, 190)]
    for r in range(rows):
        x = x0 + R.uniform(0, step)
        while x < x1:
            if R.random() < p:
                c = vary(R.choice(cl), 0.15)
                h = R.uniform(0.55, 0.72)
                q = x + R.uniform(-0.1, 0.1)
                yy = y + r * dy
                zz = z + r * dz
                M.box(q - 0.2, q + 0.2, yy - 0.13, yy + 0.13, zz, zz + h, c, MATE)
                M.ball(q, yy, zz + h + 0.13, 0.115, 0.115, 0.14, vary(R.choice([(214, 170, 140), (180, 130, 100), (120, 80, 60), (60, 44, 36)]), 0.08), MATE, 6, 4)
                if R.random() < 0.12:
                    M.beam((q + 0.2, yy, zz + h * 0.9), (q + 0.36, yy - 0.05, zz + h + 0.5), 0.09, c)
            x += step


def stand(M, x0, x1, y, rows, roof=True, z=0.0, col=(196, 200, 206), seats=None):
    """bancada cheia de gente"""
    for r in range(rows):
        M.box(x0, x1, y + r * 0.8, y + rows * 0.8, z + r * 0.45, z + (r + 1) * 0.45, vary((150, 152, 156), 0.04), MATE)
    people(M, x0 + 0.4, x1 - 0.4, y + 0.35, z + 0.45, rows=rows, p=0.93)
    top = z + rows * 0.45
    M.box(x0, x1, y - 0.1, y - 0.02, z, z + 1.0, col, MATE)
    if roof:
        n = max(2, int((x1 - x0) / 7))
        d = rows * 0.8
        for i in range(n + 1):
            q = x0 + (x1 - x0) * i / n
            M.beam((q, y + d, z), (q, y + d, top + 3.6), 0.22, (110, 116, 126), METAL)
            M.beam((q, y + d, top + 3.4), (q, y - 0.4, top + 3.0), 0.18, (110, 116, 126), METAL)
        M.box(x0 - 0.5, x1 + 0.5, y - 0.8, y + d + 0.4, top + 3.4, top + 3.6, (206, 210, 216), METAL)
        for i in range(n):
            q = x0 + (x1 - x0) * (i + 0.5) / n
            M.box(q - 0.9, q + 0.9, y - 0.3, y + 0.1, top + 3.2, top + 3.38, (250, 250, 240), MATE, 1.6)


def terrain(name, W, y0, y1, fn, col, mat, nx=260, ny=60, wrapmat=None):
    """terreno com altura fn(x,y), que fecha em anel"""
    M = Mesh(name)
    vs = []
    fs = []
    cs = []
    # a primeira fila desce para a frente, para nao se ver ceu por baixo do monte
    for i in range(nx + 1):
        x = -W / 2 + W * i / nx
        vs.append((x, y0 - 70, fn(x, y0) - 52))
    for j in range(ny + 1):
        for i in range(nx + 1):
            x = -W / 2 + W * i / nx
            y = y0 + (y1 - y0) * j / ny
            vs.append((x, y, fn(x, y)))
    ny += 1
    k = nx + 1
    M.v = vs
    M.k = len(vs)
    f = [(j * k + i, j * k + i + 1, (j + 1) * k + i + 1, (j + 1) * k + i) for j in range(ny) for i in range(nx)]
    M.f = f
    M.c = [lin(col(*vs[a[0]], Vector(vs[a[1]]) - Vector(vs[a[0]]), Vector(vs[a[3]]) - Vector(vs[a[0]]))) for a in f]
    M.m = [mat] * len(f)
    M.l = [0.0] * len(f)
    return M


def ring(x, W, y, scale, off=0.0, oct=6, h=0.9):
    """ruido que da a volta ao fim de W"""
    a = 2 * math.pi * x / W
    r = W / (2 * math.pi) * scale
    return noise.fractal(Vector((math.cos(a) * r + off, math.sin(a) * r, y * scale)), h, 2.05, oct, noise_basis="PERLIN_ORIGINAL")


def ridge(x, W, y, scale, off=0.0, oct=7):
    a = 2 * math.pi * x / W
    r = W / (2 * math.pi) * scale
    return noise.ridged_multi_fractal(Vector((math.cos(a) * r + off, math.sin(a) * r, y * scale)), 1.0, 2.1, oct, 1.0, 2.0, noise_basis="PERLIN_ORIGINAL")


def plane(W, y0, y1, z, m, extra=1.5):
    me = bpy.data.meshes.new("p")
    e = W * extra
    me.from_pydata([(-e, y0, z), (e, y0, z), (e, y1, z), (-e, y1, z)], [], [(0, 1, 2, 3)])
    me.materials.append(m)
    o = bpy.data.objects.new("p", me)
    bpy.context.collection.objects.link(o)
    return o


# ------------------------------------------------ luz e camara
def light(sun=4.0, angle=(50, 0, -38), sky=1.0, warm=(255, 240, 220)):
    s = bpy.context.scene
    w = bpy.data.worlds.new("w")
    s.world = w
    w.use_nodes = True
    N = w.node_tree.nodes
    L = w.node_tree.links
    bg = N["Background"]
    # ceu simples: claro no horizonte, azul em cima, para dar cor as sombras e aos vidros
    tc = N.new("ShaderNodeTexCoord")
    sp = N.new("ShaderNodeSeparateXYZ")
    L.new(tc.outputs["Generated"], sp.inputs[0])
    r = N.new("ShaderNodeValToRGB")
    e = r.color_ramp.elements
    e[0].color = lin((120, 124, 128)) + (1,)
    e[0].position = 0.0
    e[1].color = lin((92, 140, 210)) + (1,)
    e[1].position = 1.0
    e.new(0.50).color = lin((212, 220, 228)) + (1,)
    e.new(0.62).color = lin((160, 190, 226)) + (1,)
    m = N.new("ShaderNodeMapRange")
    m.inputs["From Min"].default_value = -1
    L.new(sp.outputs["Z"], m.inputs["Value"])
    L.new(m.outputs[0], r.inputs["Fac"])
    # nuvens largas so para os reflexos
    n = N.new("ShaderNodeTexNoise")
    n.inputs["Scale"].default_value = 2.2
    n.inputs["Detail"].default_value = 6
    L.new(tc.outputs["Generated"], n.inputs["Vector"])
    cr = N.new("ShaderNodeMapRange")
    cr.inputs["From Min"].default_value = 0.5
    cr.inputs["From Max"].default_value = 0.72
    L.new(n.outputs["Fac"], cr.inputs["Value"])
    mx = N.new("ShaderNodeMix")
    mx.data_type = "RGBA"
    L.new(cr.outputs[0], mx.inputs["Factor"])
    L.new(r.outputs[0], mx.inputs[6])
    mx.inputs[7].default_value = (0.95, 0.95, 0.97, 1)
    L.new(mx.outputs[2], bg.inputs["Color"])
    bg.inputs["Strength"].default_value = sky
    l = bpy.data.lights.new("sol", "SUN")
    l.energy = sun
    l.angle = math.radians(1.2)
    l.color = lin(warm)
    o = bpy.data.objects.new("sol", l)
    o.rotation_euler = [math.radians(a) for a in angle]
    bpy.context.collection.objects.link(o)
    return o


def camera(W, z0, z1, pitch, rx=2048, dist=900):
    """ortografica: vista de lado, um pouco de cima. z0..z1 = o que fica entre o fundo e o cimo da imagem em y=0"""
    s = bpy.context.scene
    c = bpy.data.cameras.new("c")
    c.type = "ORTHO"
    p = math.radians(pitch)
    H = z1 - z0
    ry = int(round(rx * H / W / 2) * 2)
    c.ortho_scale = W if rx >= ry else H
    c.clip_end = 5000
    o = bpy.data.objects.new("c", c)
    zc = (z0 + z1) / 2
    # eixo de cima da imagem quase vertical: em y=0, z sobe cos(p)
    o.location = (0, -dist * math.cos(p), zc + dist * math.sin(p))
    o.rotation_euler = (math.pi / 2 - p, 0, 0)
    bpy.context.collection.objects.link(o)
    s.camera = o
    s.render.resolution_x = rx
    s.render.resolution_y = ry
    return ry


def render(path, samples=40, exposure=0.0, look="AgX - Base Contrast"):
    s = bpy.context.scene
    s.render.engine = "CYCLES"
    c = s.cycles
    c.device = "CPU"
    c.samples = samples
    c.use_adaptive_sampling = True
    c.adaptive_threshold = 0.03
    c.use_denoising = True
    c.denoiser = "OPENIMAGEDENOISE"
    c.max_bounces = 0 if samples < 8 else 4
    c.diffuse_bounces = 2
    c.glossy_bounces = 2
    c.transmission_bounces = 0
    c.caustics_reflective = False
    c.caustics_refractive = False
    s.render.film_transparent = True
    s.render.image_settings.file_format = "PNG"
    s.render.image_settings.color_mode = "RGBA"
    s.render.threads_mode = "AUTO"
    s.view_settings.view_transform = "AgX" if look else "Standard"
    s.view_settings.look = look or "None"
    s.view_settings.exposure = exposure
    s.render.filepath = path
    s.render.use_persistent_data = True
    t = time.time()
    bpy.ops.render.render(write_still=True)
    print("   ", os.path.basename(path), "%.0fs" % (time.time() - t), flush=True)


def night(path, strength=0.85, samples=6):
    """so as luzes, em fundo preto, para somar por cima"""
    s = bpy.context.scene
    s.world.node_tree.nodes["Background"].inputs["Strength"].default_value = 0
    for o in bpy.data.objects:
        if o.type == "LIGHT":
            o.hide_render = True
    for m in bpy.data.materials:
        n = m.node_tree.nodes.get("noite") if m.use_nodes else None
        if n:
            n.inputs[1].default_value = strength
    s.cycles.max_bounces = 0
    render(path, samples, 0.0, None)


def clear():
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o, do_unlink=True)
    for b in (bpy.data.meshes, bpy.data.lights, bpy.data.cameras, bpy.data.worlds):
        for x in list(b):
            b.remove(x)


def text(t, x, y, z, size, col, mat):
    """letras num painel, viradas para a pista"""
    c = bpy.data.curves.new("t", "FONT")
    c.body = t
    c.size = size
    c.align_x = "CENTER"
    c.align_y = "CENTER"
    c.extrude = 0.01
    try:
        c.font = bpy.data.fonts.load(DADOS + "assets/fonts/ui_font.ttf", check_existing=True)
    except Exception:
        pass
    k = bpy.data.materials.new("tx")
    k.use_nodes = True
    k.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = lin(col) + (1,)
    c.materials.append(k)
    o = bpy.data.objects.new("t", c)
    o.location = (x, y, z)
    o.rotation_euler = (math.pi / 2, 0, 0)
    bpy.context.collection.objects.link(o)
