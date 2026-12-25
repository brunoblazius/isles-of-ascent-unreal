"""Veleiro pequeno (versao das imagens REF_Veleiro_Novo_*), proa em +X, metros. Rode dentro do Blender em blender/Itens/Veleiro_Novo.blend.
O casco vem do modelo gerado (GEN_Veleiro_Novo); velas, retranca, bandeira, leme e mastro sao montados sobre a vista de lado
da referencia: P(px, py) converte um pixel dela em posicao do barco."""
import bpy, bmesh, math
import numpy as np
from mathutils import Vector, Matrix
D = bpy.data.objects; OUT = bpy.path.abspath('//Export/'); K = .72
src = open(bpy.path.abspath('//../scripts/veleiro_vela.py'), encoding='utf-8').read()
def cutout(name):                                                 # reaproveita as funcoes do primeiro veleiro
    a = src.index('def ' + name + '('); import re
    m = re.search(r'\n(?=[^\s])', src[a:]); return src[a:a + m.start()]
for n in ('material', 'tube', 'coil', 'sag'): exec(cutout(n), globals())
js = open(bpy.path.abspath('//../scripts/veleiro_jogo.py'), encoding='utf-8').read()
def cutout2(name):
    import re; a = js.index('def ' + name + '('); m = re.search(r'\n(?=[^\s])', js[a:]); return js[a:a + m.start()]
for n in ('drop', 'mesh_obj', 'loft', 'box'): exec(cutout2(n), globals())
cloth = material('M_VeleiroN_Vela', 'T_VeleiroN_Vela_BaseColor.png', 'T_VeleiroN_Vela_Normal.png', .92)
pano = material('M_VeleiroN_Pano', 'T_VeleiroN_Pano_BaseColor.png', 'T_VeleiroN_Pano_Normal.png', .92)
wood = material('M_VeleiroN_Tabuas', 'T_VeleiroN_Tabuas_BaseColor.png', 'T_Veleiro_Tabuas_Normal.png', .75)
rope = material('M_Corda', 'T_Corda_BaseColor.png', 'T_Corda_Normal.png', .9)
WOOD, METAL = (0, .27, 1, .98), (.02, .03, .5, .22)
MX, S = MASTX, 7.59 / 545                                         # MASTX e medido no casco antes de rodar
P = lambda x, y, side=0: Vector((MX - (x - 318) * S, side, (420 - y) * S))
AX = lambda z: Vector((MX, 0, z))
MATS = (cloth, rope, wood)
def spar(bm, uvl, a, b, r, mat=2, sides=10):
    d = (b - a).length; tube(bm, [a.lerp(b, t) for t in np.linspace(0, 1, 9)], r, mat, uvl, lambda f, k: (f * min(d / 2.4, 1), .3 + .6 * k), sides)
def sheet(bm, uvl, A, B, C, uv, belly, mat, N=30, hollow=0):
    """Pano triangular A, B, C (cantos fixos), barriga para +Y; hollow recolhe a beira B-C. Dos dois lados."""
    def pt(i, j):
        b, c = i / N, j / N; a = 1 - b - c; p = A * a + B * b + C * c
        p = p + (A - (B + C) / 2) * hollow * 4 * b * c; p.y += belly * (27 * max(a * b * c, 0)) ** .75; return p
    V = {}
    for i in range(N + 1):
        for j in range(N + 1 - i):
            for s in (1, -1): V[i, j, s] = bm.verts.new(pt(i, j) + Vector((0, .005 * s, 0)))
    for s in (1, -1):
        for i in range(N):
            for j in range(N - i):
                for t in [((i, j), (i + 1, j), (i, j + 1))] + ([((i, j + 1), (i + 1, j), (i + 1, j + 1))] if j < N - i - 1 else []):
                    n = [V[a, b, s] for a, b in t]; nor = (n[1].co - n[0].co).cross(n[2].co - n[0].co).y * s
                    f = bm.faces.new(n if nor > 0 else n[::-1]); f.smooth = True; f.material_index = mat
                    for l in f.loops: l[uvl].uv = uv(l.vert.co)
    return pt
px = lambda co: (318 - (co.x - MX) / S, 420 - co.z / S)
TACK, HEAD, CLEW = P(324, 287), P(324, 94), P(598, 215)
def sail(bm, uvl):
    def uv(co): x, y = px(co); return ((x - 316) / 296, 1 - (y - 84) / 216)
    sheet(bm, uvl, TACK, HEAD, CLEW, uv, .42, 0, 34)
    b0, b1, y0, y1 = P(322, 294), P(610, 215.5), P(319, 88), P(604, 214)
    spar(bm, uvl, b0, b1, .052); spar(bm, uvl, y0, y1, .034)
    ax = Vector((0, 0, 1))
    for y in (100, 137, 178, 219, 258, 288): coil(bm, P(318, y), ax, .125, .015, uvl, 2, 20, .01)
    for t in (.15, .30, .43, .64, .78): coil(bm, b0.lerp(b1, t), b1 - b0, .066, .015, uvl, 3, 14)
    for t in (.10, .24, .38, .52, .66, .80): coil(bm, y0.lerp(y1, t), y1 - y0, .046, .012, uvl, 2, 14)
    coil(bm, P(598, 217), b1 - b0, .074, .018, uvl, 4, 16); coil(bm, P(322, 92), Vector((.4, 0, 1)), .07, .016, uvl, 3, 14)
s = mesh_obj('SM_VeleiroN_Vela', sail, MATS); s.data.transform(Matrix.Translation(-AX(P(318, 290).z))); s.location = AX(P(318, 290).z)
J0, J1 = P(141, 303), P(313, 92)
def jib(bm, uvl):
    A, B, C = J0.lerp(J1, .05), J0.lerp(J1, .74), P(268, 275)
    def uv(co):
        x, y = px(co); return (.01 + max(0, min(.72, (x - 145) / 130 * .72)), 1 - (y - 140) / 160)
    sheet(bm, uvl, A, B, C, uv, .16, 0, 22, .10)
    tube(bm, sag(J0, J1, .0), .021, 1, uvl)
    for t in (.05, .74): coil(bm, J0.lerp(J1, t), J1 - J0, .036, .014, uvl, 4, 12)
    coil(bm, C, Vector((-.5, 0, -.8)), .034, .013, uvl, 4, 12)
    for d in (-.05, .05): tube(bm, sag(C, P(306, 322, d), .02), .013, 1, uvl)
    tube(bm, sag(B, P(311, 178), .04), .011, 1, uvl)
j = mesh_obj('SM_VeleiroN_Vela_Proa', jib, (pano, rope, wood)); j.data.transform(Matrix.Translation(-J0)); j.location = J0
def flag(bm, uvl):
    G = []; n = 20
    for i in range(n + 1):
        t = i / n; x = .09 + 1.12 * t; h = .135 * (1 - .55 * t); y = .075 * math.sin(t * 9) * t ** .6; z = -.05 * math.sin(t * 7 + .6) * t
        G.append([Vector((x, y, z - h)), Vector((x - (.16 if i == n else 0), y, z)), Vector((x, y, z + h))])
    for sd in (1, -1):
        V = [[bm.verts.new(p + Vector((0, .003 * sd, 0))) for p in c] for c in G]
        for i in range(n):
            for k in range(2):
                q = [(i, k), (i + 1, k), (i + 1, k + 1), (i, k + 1)][::sd]; f = bm.faces.new([V[a][b] for a, b in q]); f.smooth = True
                for l, (a, b) in zip(f.loops, q): l[uvl].uv = (.765 + .22 * a / n, b / 2)
    coil(bm, Vector((0, 0, .06)), Vector((0, 0, 1)), .088, .013, uvl, 3, 16)
TOP = AX(P(318, 78).z); f = mesh_obj('SM_VeleiroN_Bandeira', flag, (pano, rope)); f.location = TOP
HINGE = Vector((TRANSOM - .07, 0, .75))
def rudder(bm, uvl):
    sec = lambda z, b, fr, h: [Vector((b, -h, z)), Vector((fr, -h, z)), Vector((fr, h, z)), Vector((b, h, z))]
    loft(bm, uvl, [sec(z - .75, b, fr, h) for z, b, fr, h in ((.02, -.60, -.04, .032), (.10, -.62, -.02, .036), (.45, -.46, 0, .042), (.80, -.26, .02, .055), (.95, -.15, .03, .062), (1.52, -.15, .03, .062))], 2, WOOD, .014)
    pts = [(-.17, .80, .052), (-.05, .81, .052), (.2, .815, .046), (.55, .81, .040), (.85, .80, .034), (1.02, .795, .032), (1.05, .795, .038), (1.10, .79, .038)]
    loft(bm, uvl, [[Vector((x, math.cos(t) * r, z + math.sin(t) * r)) for t in np.linspace(0, 2 * math.pi, 10, endpoint=False)] for x, z, r in pts], 2, WOOD)
    for z in (-.32, .12): box(bm, uvl, (-.20 if z > 0 else -.34, -.078, z - .045), (.10, .078, z + .045), 2, METAL)
    for z in (.62, .68): coil(bm, Vector((-.06, 0, z)), Vector((0, 0, 1)), .115, .014, uvl, 1, 16)
r = mesh_obj('SM_VeleiroN_Leme', rudder, MATS); r.location = HINGE
def extra(bm, uvl):
    top = P(318, 66).z; rr = lambda f: STUBR * (1 - f) + .072 * f
    tube(bm, [AX(z) for z in np.linspace(1.5, top, 14)], rr, 2, uvl, lambda f, k: (f, .3 + .6 * k), 16)
    tube(bm, [AX(top + z) for z in (0, .03, .06, .10, .15)], lambda f: (.085, .10, .09, .06, .012)[round(f * 4)], 2, uvl, lambda f, k: (f * .1, .3 + .3 * k), 16)
    for z, n in ((2.10, 4), (4.55, 4), (4.68, 2)): coil(bm, AX(z), Vector((0, 0, 1)), STUBR + (.072 - STUBR) * (z - 1.5) / (top - 1.5) + .012, .017, uvl, n, 22)
    coil(bm, J0 + Vector((.02, 0, -.02)), Vector((.5, 0, 1)), .085, .018, uvl, 3, 18)
e = mesh_obj('SM_VeleiroN_Mastro', extra, MATS)
print({o.name: (sum(len(p.vertices) - 2 for p in o.data.polygons), [round(c, 3) for c in o.location]) for o in D if o.name.startswith('SM_VeleiroN')})

# ---- moitao dos dois lados, colisao e exportacao (nomes do jogo: SM_Veleiro_*) ----
casco = D['SM_VeleiroN_Casco']
if not casco.get('moitao'):
    bm = bmesh.new(); bm.from_mesh(casco.data); box_ = [f for f in bm.faces if all(-2.35 < v.co.x < -1.35 and abs(v.co.y) > .55 and v.co.z > 1.085 for v in f.verts)]
    ys = np.array([v.co[:] for f in box_ for v in f.verts]); print('moitao', ys.min(0).round(3), ys.max(0).round(3), len(box_))
    side = 1 if np.median(ys[:, 1]) > 0 else -1; box_ = [f for f in box_ if f.calc_center_median().y * side > 0]
    new = bmesh.ops.duplicate(bm, geom=box_)['geom']
    for v in [g for g in new if isinstance(g, bmesh.types.BMVert)]: v.co.y *= -1
    bmesh.ops.reverse_faces(bm, faces=[g for g in new if isinstance(g, bmesh.types.BMFace)]); bm.to_mesh(casco.data); bm.free(); casco['moitao'] = 1
for x in [x for x in D if x.name.startswith('UCX_')]: D.remove(x)
H = []
def hull(vs):
    u = bpy.data.meshes.new(f'UCX_SM_Veleiro_Pequeno_{len(H):02d}'); u.from_pydata([tuple(v) for v in vs], [], []); b = bmesh.new(); b.from_mesh(u); bmesh.ops.convex_hull(b, input=b.verts); b.to_mesh(u); b.free()
    x = D.new(f'UCX_SM_Veleiro_Pequeno_{len(H):02d}', u); bpy.context.scene.collection.objects.link(x); H.append(x); x.hide_set(True)
def cube(x0, x1, h, z0, z1): hull([(x, y, z) for x in (x0, x1) for y in (-h, h) for z in (z0, z1)])
#     x      fora  dentro piso  borda
W = [(-3.72, .64, .50, .61, 1.10), (-3.3, .70, .57, .61, 1.10), (-2.6, .82, .70, .60, 1.07), (-1.45, .95, .83, .59, 1.06), (0, .97, .85, .62, 1.07), (.72, .89, .77, .67, 1.13), (1.45, .78, .65, .77, 1.23), (2.16, .57, .44, .86, 1.34), (2.9, .30, .17, .95, 1.55)]
for a, b in zip(W, W[1:]):
    hull([(x, s * i * f, z) for x, h, i, d, t in (a, b) for s in (-1, 1) for z, f in ((.05, .55), (d, 1.02))])
    for s in (-1, 1): hull([(x, s * y, z) for x, h, i, d, t in (a, b) for y in (h, i) for z in (d - .25, t + .20)])      # borda 20 cm mais alta que a visivel: nao se cai andando
cube(-3.80, -3.66, .62, .1, 1.35); hull([(2.8, y, z) for y in (-.3, .3) for z in (.5, 1.9)] + [(x, y, z) for x, z in ((3.35, .6), (3.55, 2.1)) for y in (-.08, .08)])
cube(-1.0, -.43, .82, .88, .96); cube(.5, 1.15, .72, .75, .985); cube(-.36, .52, .28, .6, 1.34); cube(1.32, 1.98, .30, .8, 1.02)
hull([AX(z) + Vector((.12 * math.cos(t), .12 * math.sin(t), 0)) for z in (.6, 5.0) for t in np.linspace(0, 2 * math.pi, 8, endpoint=False)])
def export(name, objs, at=Vector()):
    for x in bpy.context.selected_objects: x.select_set(False)
    keep = [(x, x.location.copy(), x.hide_get()) for x in objs]; n0 = objs[0].name; objs[0].name = name; objs[0].data.name = name      # o Unreal casa a colisao UCX_ com o nome da malha
    for x in objs: x.hide_set(False); x.select_set(True); x.location = x.location - at
    bpy.context.view_layer.objects.active = objs[0]; bpy.context.view_layer.update()
    bpy.ops.export_scene.fbx(filepath=OUT + name + '.fbx', use_selection=True, object_types={'MESH'}, apply_scale_options='FBX_SCALE_NONE', mesh_smooth_type='FACE', add_leaf_bones=False, path_mode='STRIP')
    objs[0].name = n0
    for x, l, h in keep: x.location = l; x.hide_set(h)
for x in bpy.context.selected_objects: x.select_set(False)
drop('TMP_Casco'); t = casco.copy(); t.data = casco.data.copy(); t.name = 'TMP_Casco'; m = e.copy(); m.data = e.data.copy()
m.data.uv_layers[0].name = t.data.uv_layers.active.name
for x in (t, m): bpy.context.scene.collection.objects.link(x); x.hide_set(False); x.select_set(True)
bpy.context.view_layer.objects.active = t; bpy.ops.object.join(); print('casco+mastro', sum(len(p.vertices) - 2 for p in t.data.polygons), [q.name for q in t.data.materials])
export('SM_Veleiro_Pequeno', [t] + H); D.remove(t)
for n, g in (('Vela', 'Vela'), ('Vela_Proa', 'VelaProa'), ('Leme', 'Leme'), ('Bandeira', 'Fita')): o = D['SM_VeleiroN_' + n]; export('SM_Veleiro_' + g, [o], o.location.copy())
print('colisao', len(H))
