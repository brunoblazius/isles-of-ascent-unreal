"""Veleiro grande da aguia (Reference/Veleiro_Grande), proa em +X, boreste em -Y, metros. Rode dentro do Blender em blender/Itens/Veleiro_Grande_Aguia.blend.
O casco SM_VeleiroG_Casco vem do Meshy; mastro, velas, flamula, cabos, timao, leme e escadas sao montados aqui. P(px, py) converte um pixel de
REF_Boreste em posicao do barco. Conves em z 2.3, tombadilho em 2.72, lampioes ate 4.8. Depois de veleiro_grande_texturas.py."""
import bpy, bmesh, math, re
import numpy as np
from mathutils import Vector, Matrix
from mathutils.bvhtree import BVHTree
D = bpy.data.objects; OUT = bpy.path.abspath('//Export/')
def load(f, names):
    s = open(bpy.path.abspath('//../scripts/' + f), encoding='utf-8').read()
    for n in names:
        a = s.index('def ' + n + '('); m = re.search(r'\n(?=[^\s])', s[a:]); exec(s[a:a + m.start()], globals())
load('veleiro_vela.py', ('material', 'tube', 'coil', 'sag')); load('veleiro_jogo.py', ('drop', 'mesh_obj', 'loft', 'box')); load('veleiro_novo.py', ('spar', 'sheet'))
casco = D['SM_VeleiroG_Casco']
# ---- texturas do casco, e as tabuas das pecas no tom dele
def pixels(i): a = np.empty(i.size[0] * i.size[1] * 4, np.float32); i.pixels.foreach_get(a); return a.reshape(i.size[1], i.size[0], 4)
nt = casco.data.materials[0].node_tree; bsdf = next(n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED')
for n in [n for n in nt.nodes if n.type == 'TEX_IMAGE']:
    todo = [l.to_node for l in n.outputs[0].links]; kind = 'BaseColor' if bsdf in todo else 'Normal' if any(t.type == 'NORMAL_MAP' for t in todo) else 'ORM'
    n.image.filepath_raw = OUT + f'T_VeleiroG_{kind}.png'; n.image.file_format = 'PNG'; n.image.save()
    if kind == 'BaseColor': base = pixels(n.image)[..., :3].reshape(-1, 3)
w = bpy.data.images.load(OUT + 'T_Veleiro_Tabuas_BaseColor.png'); a = pixels(w); c = base[(base[:, 0] > base[:, 2] * 1.5) & (base.sum(1) > .6) & (base.sum(1) < 1.5)]
k = np.median(c, 0) / a[int(.3 * a.shape[0]):, :, :3].reshape(-1, 3).mean(0); y = int(.235 * a.shape[0]); g = a[:y, :, :3].mean(2, keepdims=True).copy()
a[..., :3] = np.clip(a[..., :3] * k, 0, 1); a[:y, :, :3] = np.clip(g / g.mean() * np.array((.17, .20, .25)), 0, 1)
i = bpy.data.images.new('tmp', a.shape[1], a.shape[0]); i.pixels.foreach_set(a.astype(np.float32).ravel()); i.filepath_raw = OUT + 'T_VeleiroG_Tabuas_BaseColor.png'; i.file_format = 'PNG'; i.save(); bpy.data.images.remove(i)
cloth = material('M_VeleiroG_Vela', 'T_VeleiroG_Vela_BaseColor.png', 'T_VeleiroG_Vela_Normal.png', .92)
wood = material('M_VeleiroG_Tabuas', 'T_VeleiroG_Tabuas_BaseColor.png', 'T_Veleiro_Tabuas_Normal.png', .75); rope = material('M_Corda', 'T_Corda_BaseColor.png', 'T_Corda_Normal.png', .9)
MATS = (cloth, rope, wood); WOOD, METAL = (0, .27, 1, .98), (.02, .03, .5, .22)
S = 14.18 / 713; MX, MY, LIFT = .20, .02, .50; UP = Vector((0, 0, 1)); AX = lambda z: Vector((MX, MY, z))
P = lambda x, y, side=0: Vector((MX - (415 - x) * S, MY + side, 2.35 + LIFT + (470 - y) * S))
TOP = P(410, 88).z; MR = lambda z: .30 + (.185 - .30) * max(0, min(1, (z - 2.6) / (TOP - 2.6)))
iron = lambda f, k: (.02 + .48 * k, .05 + .15 * f)
bm = bmesh.new(); bm.from_mesh(casco.data); bmesh.ops.delete(bm, geom=[v for v in bm.verts if v.co.z > 2.98 and math.hypot(v.co.x - MX, v.co.y - MY) < .5], context='VERTS'); bm.to_mesh(casco.data); bm.free()
bpy.context.view_layer.update(); T = BVHTree.FromObject(casco, bpy.context.evaluated_depsgraph_get())
def ring(bm, uvl, z, h=.13, bolt=True):
    r = MR(z); tube(bm, [AX(z + d) for d in (-h, -h, -h * .8, h * .8, h, h)], lambda f: r + (0, .035, .05, .05, .035, 0)[round(f * 5)], 2, uvl, iron, 20)
    if bolt:
        for s in (1, -1): tube(bm, [AX(z) + Vector((0, s * (r + d), 0)) for d in (.03, .065, .085)], lambda f: (.045, .042, .02)[round(f * 2)], 2, uvl, lambda f, k: (.5 + .1 * k, .8), 10)
# ---- mastro, estai e ovens: parados
STAY1, STAY0 = P(424, 116), P(706, 412); STAY0.z = 4.12; STAY0.x = 6.35; STAY0.y = 0
BOOM, GAFF = P(400, 390).z, P(400, 178).z
def mast(bm, uvl):
    zs = np.linspace(2.5, TOP, 22); tube(bm, [AX(z) for z in zs], lambda f: MR(2.5 + f * (TOP - 2.5)), 2, uvl, lambda f, k: (f, .3 + .6 * k), 18)
    tube(bm, [AX(TOP + z) for z in (0, .05, .08, .10, .16, .24, .30, .33)], lambda f: (.20, .20, .15, .09, .125, .125, .07, .01)[round(f * 7)], 2, uvl, lambda f, k: (f * .15, .3 + .5 * k), 16)
    for z in (P(0, 135).z, P(0, 92).z): ring(bm, uvl, z, .11 if z < TOP - .5 else .05, z < TOP - .5)
    coil(bm, STAY1 - Vector((STAY1.x - MX, 0, 0)), UP, MR(STAY1.z) + .02, .03, uvl, 3, 22); coil(bm, AX(P(0, 150).z), UP, MR(9) + .015, .022, uvl, 2, 22)
    tube(bm, sag(STAY0, STAY1, .05), .034, 1, uvl); coil(bm, STAY0 + Vector((.0, 0, -.06)), Vector((1, 0, .28)), .185, .032, uvl, 4, 18)
    for s in (1, -1):
        h = T.ray_cast(Vector((.45, s * 1.9, 5)), -UP)[0]; b = Vector((.45, s * 1.84, (h.z if h else 2.9) + .04)); a_ = AX(P(0, 160).z) + Vector((0, s * .2, 0))
        tube(bm, sag(a_, b, 0), .028, 1, uvl); coil(bm, b, Vector((1, 0, 0)), .10, .026, uvl, 4, 14)
mesh_obj('SM_VeleiroG_Mastro', mast, MATS)
# ---- vela grande com retranca e carangueja; gira no mastro
LE = np.array(((133, 115), (160, 142), (185, 153), (225, 156), (262, 150), (300, 133), (330, 108), (348, 88)), float); FT = np.array(((88, 348), (150, 346), (200, 347), (260, 357), (330, 374), (409, 388)), float)
def smooth(A, n=60):
    t = np.r_[0, np.cumsum(np.linalg.norm(np.diff(A, axis=0), axis=1))]; t /= t[-1]; q = np.polynomial.polynomial.polyfit(t, A - (A[0] + np.outer(t, A[-1] - A[0])), 4); u = np.linspace(0, 1, n)
    R = np.polynomial.polynomial.polyval(u, q).T + A[0] + np.outer(u, A[-1] - A[0]); R[0], R[-1] = A[0], A[-1]; return R
SL, SF = smooth(LE), smooth(FT); OFF = 34
def cloth_pt(u, v):
    """u 0 popa .. 1 mastro, v 0 retranca .. 1 carangueja; barriga para -Y (vento de bombordo), no jogo a malha e espelhada no outro bordo."""
    y = 348 + (133 - 348) * v; l = np.interp(y, SL[:, 0], SL[:, 1]); r = 396 - (1 - v) * -8; x = l + (r - l) * u
    f = np.interp(x, SF[:, 0], SF[:, 1]) - 2; h = 133 + (x - 115) / 285 * 52; p = P(x, f + (h - f) * v)
    p.y = MY - .62 * (4 * u * (1 - u)) ** .8 * (4 * v * (1 - v)) ** .7 - .03 * math.sin(v * 16 + u * 3) * (4 * v * (1 - v)); return p
def cross(bm, uvl, p, a, r=.12):
    a = a.normalized(); b = a.cross(Vector((0, 1, 0))).normalized()
    for s in (1, -1):
        d = (a + b * s).normalized() * r; tube(bm, [p - d + Vector((0, -.03, 0)), p + Vector((0, -.055, 0)), p + d + Vector((0, -.03, 0)), p + d * 1.1, p + d + Vector((0, .03, 0)), p + Vector((0, .055, 0)), p - d + Vector((0, .03, 0)), p - d * 1.1], .024, 1, uvl, closed=True, sides=6)
def main_sail(bm, uvl):
    NU, NV = 48, 40; V = {(i, j, s): bm.verts.new(cloth_pt(i / NU, j / NV) + Vector((0, .008 * s, 0))) for i in range(NU + 1) for j in range(NV + 1) for s in (1, -1)}
    for s in (1, -1):
        for i in range(NU):
            for j in range(NV):
                q = [(i, j), (i, j + 1), (i + 1, j + 1), (i + 1, j)][::s]; f = bm.faces.new([V[a, b, s] for a, b in q]); f.smooth = True
                for l, (a, b) in zip(f.loops, q): l[uvl].uv = (a / NU * .8, b / NV)
    foot = [P(x, np.interp(x, SF[:, 0], SF[:, 1]) + 5) for x in np.linspace(74, 402, 26)]; ga, gb = P(80, 121.5), P(400, 179)
    tube(bm, foot, .115, 2, uvl, lambda f, k: (f, .3 + .6 * k), 12); spar(bm, uvl, ga, gb, .115, 2, 12)
    at = lambda x: P(x, np.interp(x, SF[:, 0], SF[:, 1]) + 5)
    for x in (107, 187, 260, 314, 372, 396): coil(bm, at(x), at(x + 4) - at(x - 4), .15, .026, uvl, 3, 16)
    for x in (127, 187, 270, 339, 372, 390): coil(bm, ga.lerp(gb, (x - 80) / 320), gb - ga, .15, .026, uvl, 3, 16)
    for u, ts in ((.045, (.13, .27, .40, .53, .66, .79, .90)), (.955, (.09, .21, .34, .47, .61, .76, .90))):
        tube(bm, [cloth_pt(u, t) for t in np.linspace(0, 1, 30)], .022, 1, uvl)
        for t in ts: cross(bm, uvl, cloth_pt(u, t), cloth_pt(u, t + .02) - cloth_pt(u, t - .02))
    for u in (0, 1): tube(bm, [cloth_pt(u, t) for t in np.linspace(0, 1, 30)], .015, 1, uvl)
    for z in (BOOM, GAFF): ring(bm, uvl, z, .15)
    for z in (P(0, 353).z, P(0, 268).z, P(0, 196).z): coil(bm, AX(z), UP, MR(z) + .03, .024, uvl, 2, 22)
    tube(bm, sag(ga.lerp(gb, .93), P(402, 126), 0), .02, 1, uvl)                               # adriça da carangueja
m = mesh_obj('SM_VeleiroG_Vela', main_sail, MATS); PIV = AX(BOOM); m.data.transform(Matrix.Translation(-PIV)); m.location = PIV
# ---- vela de proa
JA, JB, JC = STAY0.lerp(STAY1, .06), STAY0.lerp(STAY1, .74), P(498, 410) + Vector((0, -.20, .05))
def jib(bm, uvl):
    e1 = (JC - JA); e2 = (JB - JA)
    def uv(p): return (.85 + .10 * max(0, min(1, (p.x - JC.x) / (JA.x - JC.x))), .60 + .37 * max(0, min(1, (p.z - JA.z) / (JB.z - JA.z))))
    pt = sheet(bm, uvl, JB, JA, JC, uv, -.34, 0, 30, .10)
    leech, foot = (lambda t: pt(0, 30 * t)), (lambda t: pt(30 * (1 - t), 30 * t))
    for f in (leech, foot): tube(bm, [f(t) for t in np.linspace(0, 1, 30)], .017, 1, uvl)
    for t in (.10, .28, .46, .64, .82): p = leech(t); cross(bm, uvl, p + Vector((.10, 0, 0)), leech(t + .02) - leech(t - .02), .10)
    for t in (.06, .15, .26): cross(bm, uvl, STAY0.lerp(STAY1, .06 + t * .68) + Vector((-.16, -.02, -.06)), STAY1 - STAY0, .085)
    for t in np.linspace(.08, .73, 9): coil(bm, STAY0.lerp(STAY1, t), STAY1 - STAY0, .052, .016, uvl, 2, 12)
    coil(bm, JC, Vector((-.5, 0, -.8)), .055, .02, uvl, 4, 12); tube(bm, sag(JC, Vector((1.45, -1.78, 3.0)), .05), .022, 1, uvl)
j = mesh_obj('SM_VeleiroG_VelaProa', jib, MATS); j.data.transform(Matrix.Translation(-STAY0)); j.location = STAY0
def flag(bm, uvl):
    G = []; n = 30
    for i in range(n + 1):
        t = i / n; x = .20 + 2.9 * t; h = .33 * (1 - t) ** .8 + .004; y = .16 * math.sin(t * 8) * t ** .6; z = .10 * math.sin(t * 7) * t ** .5 - .22 * t
        G.append([Vector((x, y, z - h)), Vector((x, y, z)), Vector((x, y, z + h))])
    for sd in (1, -1):
        V = [[bm.verts.new(p + Vector((0, .005 * sd, 0))) for p in c] for c in G]
        for i in range(n):
            for k in range(2):
                q = [(i, k), (i + 1, k), (i + 1, k + 1), (i, k + 1)][::sd]; f = bm.faces.new([V[a][b] for a, b in q]); f.smooth = True
                for l, (a, b) in zip(f.loops, q): l[uvl].uv = (.86 + .05 * b, .03 + .38 * a / n)
    tube(bm, [c[2] for c in G], .013, 1, uvl)
    for z in (-.27, .27): coil(bm, Vector((0, 0, z)), UP, .205, .02, uvl, 2, 18)
f = mesh_obj('SM_VeleiroG_Bandeira', flag, MATS); f.location = AX(P(0, 108).z); f.rotation_euler = (0, 0, math.radians(172))
# ---- timao: roda gira no eixo X; o pedestal fica parado no tombadilho, atras do caixote
WHEEL = Vector((-4.86, 0, 3.72)); WR = .43
def wheel(bm, uvl):
    circ = lambda r, x=0, n=32: [Vector((x, r * math.cos(t), r * math.sin(t))) for t in np.linspace(0, 2 * math.pi, n, endpoint=False)]
    tube(bm, circ(WR), .036, 2, uvl, lambda f, k: (f, .3 + .5 * k), 10, closed=True); tube(bm, circ(WR - .075), .014, 2, uvl, iron, 6, closed=True)
    tube(bm, [Vector((x, 0, 0)) for x in (-.10, -.09, -.05, .05, .09, .10)], lambda f: (.04, .075, .10, .10, .075, .04)[round(f * 5)], 2, uvl, lambda f, k: (f * .2, .3 + .5 * k), 16)
    tube(bm, [Vector((x, 0, 0)) for x in (-.135, -.12, -.09)], lambda f: (.02, .04, .045)[round(f * 2)], 2, uvl, iron, 12)
    for t in np.arange(8) * math.pi / 4:
        d = Vector((0, math.cos(t), math.sin(t))); rs = (.06, .20, .30, WR - .03, WR + .05, WR + .09, WR + .15, WR + .19, WR + .205); r = (.028, .020, .026, .022, .019, .027, .030, .024, .010)
        tube(bm, [d * q for q in rs], lambda f: r[round(f * 8)], 2, uvl, lambda f, k: (f * .4, .35 + .5 * k), 10)
    coil(bm, Vector((0, 0, WR)), Vector((0, 1, 0)), .046, .010, uvl, 5, 12)                    # amarra que marca o meio do leme
wh = mesh_obj('SM_VeleiroG_Timao', wheel, MATS); wh.location = WHEEL
def stand(bm, uvl):
    x, z = WHEEL.x + .24, WHEEL.z; z0 = 2.68
    box(bm, uvl, (x - .22, -.26, z0), (x + .16, .26, z0 + .10), 2, WOOD)
    loft(bm, uvl, [[Vector((x - a, -b, q)), Vector((x + a, -b, q)), Vector((x + a, b, q)), Vector((x - a, b, q))] for q, a, b in ((z0 + .08, .12, .17), (z0 + .35, .095, .12), (z - .12, .095, .12), (z + .13, .11, .14), (z + .17, .07, .09))], 2, WOOD, .014)
    tube(bm, [Vector((q, 0, z)) for q in (x - .16, x + .16)], .040, 2, uvl, iron, 12); coil(bm, Vector((x, 0, z - .30)), UP, .165, .018, uvl, 4, 18)
    for s in (1, -1): tube(bm, [Vector((x - .02, s * .15, z0 + .10)), Vector((x - .02, s * .15, z0 + .13))], .03, 2, uvl, iron, 8)
mesh_obj('SM_VeleiroG_Pedestal', stand, MATS)
# ---- leme no cadaste
ks = [T.ray_cast(Vector((-9, 0, z)), Vector((1, 0, 0)))[0] for z in (.15, .5, 1, 1.5, 1.9)]; ks = [q for q in ks if q]; print('cadaste', [tuple(round(c, 2) for c in q) for q in ks])
k0, k1 = ks[0], ks[-1]; HINGE = k0.copy(); axis = (k1 - k0).normalized()
def rudder(bm, uvl):
    L = (k1 - k0).length; sec = lambda t, b, h: [k0 + axis * t * L + Vector((x, y, 0)) - HINGE for x, y in ((-b, -h), (-.03, -h * 1.3), (-.03, h * 1.3), (-b, h))]
    loft(bm, uvl, [sec(t, b, h) for t, b, h in ((-.02, .62, .04), (.10, .70, .045), (.45, .62, .05), (.80, .40, .055), (1.0, .28, .06))], 2, WOOD, .016)
    for t in (.18, .72): q = k0 + axis * t * L - HINGE; box(bm, uvl, (q.x - .42, -.085, q.z - .05), (q.x + .10, .085, q.z + .05), 2, METAL)
r = mesh_obj('SM_VeleiroG_Leme', rudder, MATS); r.location = HINGE
# ---- duas escadas de corda a bombordo e a escota da retranca
def side(x, z): h = T.ray_cast(Vector((x, 6, z)), Vector((0, -1, 0)))[0]; return h.y + .05 if h else None
def ladders(bm, uvl):
    for x0 in (-2.02, -.62):
        R = []; zs = np.linspace(2.62, .55, 9)
        for x in (x0 - .24, x0 + .24):
            ys = [side(x, z) for z in zs]; ok = [q for q in ys if q]; ys = np.full(len(zs), max(ok) + .02); L = [Vector((x, q, z)) for q, z in zip(ys, zs)]
            top_ = T.ray_cast(Vector((x, ys[0] - .16, 5)), -UP)[0]; tz = (top_.z if top_ else 2.7) + .03
            tube(bm, [Vector((x, ys[0] - .26, tz - .10)), Vector((x, ys[0] - .16, tz)), Vector((x, ys[0], tz - .02))] + L + [L[-1] - Vector((0, 0, .16))], .026, 1, uvl); coil(bm, L[-1] - Vector((0, 0, .16)), UP, .035, .02, uvl, 2, 10); R.append(L)
        for a_, b in list(zip(*R))[1:]: tube(bm, [a_ + Vector((-.07, .01, 0)), b + Vector((.07, .01, 0))], .026, 2, uvl, lambda f, k: (f * .2, .3 + .5 * k), 8); coil(bm, a_, Vector((1, 0, 0)), .034, .012, uvl, 3, 10); coil(bm, b, Vector((1, 0, 0)), .034, .012, uvl, 3, 10)
mesh_obj('SM_VeleiroG_Escadas', ladders, MATS)
print({o.name: sum(len(p.vertices) - 2 for p in o.data.polygons) for o in D if o.name.startswith('SM_VeleiroG')}, 'retranca', round(BOOM, 2), 'topo', round(TOP, 2))
bpy.ops.wm.save_mainfile()
