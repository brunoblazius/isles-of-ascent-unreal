"""Vela, lacos e cabos do veleiro pequeno, sobre o casco SM_Veleiro_Pequeno (proa em +X, metros). Rode dentro do Blender.
SM_Veleiro_Vela gira no mastro com o vento: a origem fica na amura e o eixo e o do mastro. SM_Veleiro_Cabos fica parado."""
import bpy, bmesh, math
import numpy as np
from mathutils import Vector
OUT = bpy.path.abspath('//Export/')
AXIS = lambda z: Vector((1.44 - .283 * (z - 2.2), 0, z))         # eixo do mastro na altura z
R = .185                                                          # do eixo ate a vela
TACK, HEAD, CLEW = AXIS(2.42) + Vector((-R, 0, 0)), AXIS(4.62) + Vector((-R, 0, 0)), Vector((-2.42, 0, 2.62))
UT, UH, UC = [Vector((x / 2048, 1 - y / 2048)) for x, y in ((1900, 1880), (1500, 130), (130, 1690))]
def material(name, base, normal, rough):
    m = bpy.data.materials.get(name) or bpy.data.materials.new(name); m.use_nodes = True; nt = m.node_tree; nt.nodes.clear()
    o, b = nt.nodes.new('ShaderNodeOutputMaterial'), nt.nodes.new('ShaderNodeBsdfPrincipled'); nt.links.new(b.outputs[0], o.inputs[0]); b.inputs['Roughness'].default_value = rough
    for f, cs in ((base, 'sRGB'), (normal, 'Non-Color')):
        t = nt.nodes.new('ShaderNodeTexImage'); t.image = bpy.data.images.load(OUT + f, check_existing=True); t.image.reload(); t.image.colorspace_settings.name = cs
        if cs == 'sRGB': nt.links.new(t.outputs[0], b.inputs['Base Color'])
        else: n = nt.nodes.new('ShaderNodeNormalMap'); nt.links.new(t.outputs[0], n.inputs['Color']); nt.links.new(n.outputs[0], b.inputs['Normal'])
    m.use_backface_culling = False; return m
cloth = material('M_Veleiro_Vela', 'T_Veleiro_Vela_BaseColor.png', 'T_Veleiro_Vela_Normal.png', .92)
rope = material('M_Corda', 'T_Corda_BaseColor.png', 'T_Corda_Normal.png', .9)
def point(b, c):
    """b: subindo pelo mastro, c: em direcao a popa. A barriga da vela vai para +Y."""
    a = 1 - b - c; p = TACK * a + HEAD * b + CLEW * c
    p.y += .50 * max(27 * a * b * c, 0) ** .8 * .62 + .13 * math.sin(math.pi * b) * c * 1.4 + .10 * (4 * a * c) * (1 - b)
    p += Vector((.57, 0, -.82)) * .40 * b * c   # valuma levemente concava
    p.z -= .28 * a * c                                    # esteira com um pouco de barriga para baixo
    return p
def tube(bm, pts, r, mat, uvl, uv=None, sides=8, closed=False, turns=1 / .16):
    n = len(pts); rings = []; d = 0; up = None
    for i, p in enumerate(pts):
        t = ((pts[(i + 1) % n] if closed or i < n - 1 else p) - (pts[i - 1] if closed or i else p)).normalized()
        if up is None: up = t.orthogonal().normalized()
        up = (up - t * up.dot(t)).normalized(); s = t.cross(up)
        if i: d += (p - pts[i - 1]).length
        rr = r(i / (n - 1)) if callable(r) else r
        rings.append(([bm.verts.new(p + (up * math.cos(k * 2 * math.pi / sides) + s * math.sin(k * 2 * math.pi / sides)) * rr) for k in range(sides)], d, i / (n - 1)))
    if closed: rings.append((rings[0][0], d + (pts[0] - pts[-1]).length, 1))
    for (A, da, fa), (B, db, fb) in zip(rings, rings[1:]):
        for k in range(sides):
            f = bm.faces.new((A[k], A[(k + 1) % sides], B[(k + 1) % sides], B[k])); f.material_index = mat; f.smooth = True
            for l, (dd, ff, kk) in zip(f.loops, ((da, fa, k), (da, fa, k + 1), (db, fb, k + 1), (db, fb, k))): l[uvl].uv = uv(ff, kk / sides) if uv else (dd * turns / 3, kk / sides)
    if not closed:
        for (ring, _, ff), flip in ((rings[0], True), (rings[-1], False)):
            f = bm.faces.new(ring[::-1] if flip else ring); f.material_index = mat
            for l in f.loops: l[uvl].uv = uv(ff, 0) if uv else (0, 0)
def coil(bm, center, axis, r, wire, uvl, wraps=1, seg=20, tilt=0):
    axis = axis.normalized(); u = axis.orthogonal().normalized(); v = axis.cross(u)
    for w in range(wraps): tube(bm, [center + axis * ((w - (wraps - 1) / 2) * wire * 1.9 + tilt * math.cos(2 * math.pi * i / seg)) + (u * math.cos(2 * math.pi * i / seg) + v * math.sin(2 * math.pi * i / seg)) * r for i in range(seg)], wire, 1, uvl, closed=True, sides=7)
def obj(name, build):
    old = bpy.data.objects.get(name)
    if old: bpy.data.objects.remove(old)
    bm = bmesh.new(); uvl = bm.loops.layers.uv.new('UVMap'); build(bm, uvl); me = bpy.data.meshes.new(name); bm.to_mesh(me); bm.free()
    for m in (cloth, rope): me.materials.append(m)
    o = bpy.data.objects.new(name, me); bpy.context.collection.objects.link(o); return o
def sail(bm, uvl):
    N = 34; G = {}
    side = {}
    for i in range(N + 1):
        for j in range(N + 1 - i):
            b, c = i / N, j / N; e = 1e-3; p = point(b, c); q = min(max(c, 0), 1 - b - 0)
            nb = (point(b + e, c) - point(b - e, c)); nc = (point(b, c + e) - point(b, c - e)); nn = nc.cross(nb).normalized()
            for s in (1, -1): side[i, j, s] = bm.verts.new(p + nn * .007 * s)
    uv = lambda i, j: UT * (1 - (i + j) / N) + UH * (i / N) + UC * (j / N)
    for s in (1, -1):
        for i in range(N):
            for j in range(N - i):
                tris = [((i, j), (i, j + 1), (i + 1, j))] + ([((i, j + 1), (i + 1, j + 1), (i + 1, j))] if j < N - i - 1 else [])
                for t in tris:
                    t = t if s == 1 else t[::-1]; f = bm.faces.new([side[a, b, s] for a, b in t]); f.smooth = True
                    for l, (a, b) in zip(f.loops, t): l[uvl].uv = uv(a, b)
    # bainha enrolada na esteira e na valuma, e cabo costurado junto ao mastro
    line = lambda A, B, w: (lambda f, k: tuple(((A * (1 - f) + B * f) + w * (.018 * math.cos(k * 2 * math.pi)))))
    tube(bm, [point(0, t) for t in np.linspace(0, 1, 34)], .036, 0, uvl, line(UT, UC, Vector((0, .02))))
    tube(bm, [point(1 - t, t) for t in np.linspace(0, 1, 34)], .028, 0, uvl, line(UH, UC, Vector((.02, 0))))
    tube(bm, [point(t, 0) for t in np.linspace(0, 1, 24)], .022, 1, uvl)
    ax = (HEAD - TACK).normalized()
    for t in np.linspace(.07, .93, 6): coil(bm, AXIS(2.42 + 2.2 * t) , ax, R + .012, .019, uvl, 2, 22, .02)    # lacos no mastro
    for t in np.linspace(.12, .90, 7): coil(bm, point(0, t) + Vector((0, 0, .012)), point(0, t + .01) - point(0, t - .01), .052, .012, uvl, 2, 12)
    for t in np.linspace(.12, .90, 7): coil(bm, point(1 - t, t), point(.99 - t, t + .01) - point(1.01 - t, t - .01), .042, .010, uvl, 2, 12)
    coil(bm, CLEW, Vector((1, .1, .15)), .058, .017, uvl, 3, 14); coil(bm, HEAD + Vector((.0, 0, -.03)), Vector((.25, 0, 1)), .05, .016, uvl, 3, 14); coil(bm, TACK + Vector((-.02, 0, .03)), Vector((1, 0, .2)), .055, .016, uvl, 3, 14)
def sag(a, b, s, n=26): return [a.lerp(b, t) - Vector((0, 0, s * 4 * t * (1 - t))) for t in np.linspace(0, 1, n)]
def lines(bm, uvl):
    bow, top = Vector((3.10, 0, 1.70)), AXIS(4.72) + Vector((.13, 0, 0))
    tube(bm, sag(bow, top, .05), .024, 1, uvl); coil(bm, Vector((3.09, 0, 1.60)), Vector((.12, 0, 1)), .19, .026, uvl, 3, 20)
    post = Vector((-2.93, 0, 1.93)); tube(bm, sag(CLEW + Vector((-.05, 0, -.02)), post, .05), .019, 1, uvl)
s = obj('SM_Veleiro_Vela', sail); obj('SM_Veleiro_Cabos', lines)
print('tris', {o.name: sum(len(p.vertices) - 2 for p in o.data.polygons) for o in bpy.data.objects if o.name.startswith('SM_Vel')})
