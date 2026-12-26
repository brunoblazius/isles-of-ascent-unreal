"""Ilha do ferro: pequena, rochosa, com um pico que se ve de longe, uma enseada de areia do lado leste (+X, de onde o jogador
chega) e uma trilha em rampa ate o patamar alto. Metros, nivel do mar em z 0. Rode em blender/Itens/Ilha_Ferro.blend.
As cores vem do material do Unreal: vermelho = rocha, verde = mato, azul = trilha; o resto e areia."""
import bpy, bmesh, math, numpy as np
from mathutils import Vector, noise
D = bpy.data.objects; OUT = bpy.path.abspath('//Export/')
for o in list(D): D.remove(o)
N, HALF = 200, 135.0
g = np.linspace(-HALF, HALF, N + 1); X, Y = np.meshgrid(g, g, indexing='ij')
def fbm(x, y, s, o=0, k=4):
    f = np.vectorize(lambda a, b: noise.fractal(Vector((a / s + o, b / s - o, o * .7)), .55, 2.1, k)); return f(x, y)
sm = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (b - a), 0, 1))
A = np.arctan2(Y, X); R = np.hypot(X, Y)
coast = 78 + 9 * np.sin(2 * A + .6) + 6 * np.sin(3 * A + 2) + 9 * fbm(X, Y, 45, 3)
cove = np.exp(-(A / .42) ** 2); coast = coast - 20 * cove                                    # enseada a leste
r = R / coast; n1, n2 = fbm(X, Y, 26, 11), fbm(X, Y, 9, 23)
Z = np.interp(r, [0, .80, .92, 1.0, 1.10, 1.45, 3], [3.6, 2.6, 1.5, 0, -2.4, -14, -20])       # praia e fundo do mar
# macico: patamares separados por paredes
d = np.hypot(X + 12, (Y - 4) * 1.05) + 13 * n1 + 5 * np.sin(3 * A) + 14 * fbm(X, Y, 60, 31, 2) - .10 * X
def step(h, r0, w): return h * (1 - sm(r0 - w, r0 + w, d))
T1, T2, T3 = step(9, 50, 3.0 + 5 * np.clip(n1 + .15, 0, 1)), step(12, 31, 2.6 + 6 * np.clip(-n1 + .1, 0, 1)), step(19, 13, 7.0)
rock = np.maximum.reduce([np.exp(-((d - q) / w) ** 2) for q, w in ((50, 5), (31, 5), (13, 9))])
Z = Z + (T1 + T2 + T3) * sm(1.0, .85, r) + n1 * 1.3 * sm(1, .7, r) + n2 * (.35 + .9 * rock) * sm(1.02, .85, r)
for _ in range(2):                                                                                 # tira os espinhos
    q = np.pad(Z, 1, mode='edge'); Z = (4 * Z + 2 * (q[:-2, 1:-1] + q[2:, 1:-1] + q[1:-1, :-2] + q[1:-1, 2:]) + q[:-2, :-2] + q[2:, 2:] + q[:-2, 2:] + q[2:, :-2]) / 16
# trilha: sobe em caracol da enseada ao patamar alto
P = [(66, -2, 1.6), (52, -8, 3.0), (43, -22, 4.6), (30, -38, 7.6), (10, -45, 11.0), (-12, -42, 13.4), (-31, -31, 15.6), (-42, -12, 18.2), (-41, 9, 21.0), (-28, 24, 24.0), (-14, 24, 25.2)]
Q = []
for a, b in zip(P, P[1:]): Q += [tuple(np.array(a) + (np.array(b) - np.array(a)) * t) for t in np.linspace(0, 1, 14, endpoint=False)]
Q = np.array(Q + [P[-1]]); K = np.exp(-np.linspace(-2, 2, 11) ** 2); K /= K.sum(); Q = np.stack([np.convolve(np.pad(Q[:, i], 5, mode='edge'), K, 'valid') for i in range(3)], 1)
dist = np.full_like(Z, 1e9); tz = np.zeros_like(Z)
for q in Q: e = np.hypot(X - q[0], Y - q[1]); m = e < dist; dist = np.where(m, e, dist); tz = np.where(m, q[2], tz)
w = 1 - sm(3.2, 9.5, dist); Z = Z * (1 - w) + (tz + .12 * n2) * w; path = 1 - sm(2.2, 3.8, dist)
Z = np.where(r > 1.0, np.minimum(Z, np.interp(r, [1.0, 1.1, 1.45, 3], [.0, -2.4, -14, -20]) + .8 * n2 * sm(1, 1.2, r)), Z)
bm = bmesh.new(); V = [[bm.verts.new((X[i, j] + (0 if i in (0, N) or j in (0, N) else .30 * n2[i, j]), Y[i, j] + .30 * n1[i, j], Z[i, j])) for j in range(N + 1)] for i in range(N + 1)]
for i in range(N):
    for j in range(N):
        a, b, c, e = V[i][j], V[i + 1][j], V[i + 1][j + 1], V[i][j + 1]
        for f in (((a, b, c), (a, c, e)) if abs(a.co.z - c.co.z) < abs(b.co.z - e.co.z) else ((a, b, e), (b, c, e))): bm.faces.new(f)
bmesh.ops.delete(bm, geom=[v for v in bm.verts if math.hypot(v.co.x, v.co.y) > 131], context='VERTS'); bm.normal_update()
col = bm.loops.layers.color.new('Mascara')
def tint(v):
    x, y, z = v.co; s = v.normal.z; k = noise.fractal(Vector((x / 14 + 5, y / 14, 2)), .5, 2, 3)
    ro = float(np.clip((.86 - s) / .10 + .5 * k * (z > 3), 0, 1)) * float(np.clip((z + 1) / 1.5, 0, 1)); gr = float(np.clip((z - 2.6 + 1.6 * k) / 1.0, 0, 1)) * (1 - ro) * float(np.clip(.80 + 1.2 * k, 0, 1))
    i, j = (int(np.clip(round((c + HALF) / (2 * HALF) * N), 0, N)) for c in (x, y)); p = float(path[i, j]) * (z > 1.2); return ro * (1 - .8 * p), gr * (1 - p), p, 1
C = {v: tint(v) for v in bm.verts}
for f in bm.faces:
    f.smooth = True
    for l in f.loops: l[col] = C[l.vert]
me = bpy.data.meshes.new('SM_Ilha_Ferro'); bm.to_mesh(me); bm.free(); o = D.new('SM_Ilha_Ferro', me); bpy.context.scene.collection.objects.link(o); me.set_sharp_from_angle(angle=math.radians(24))
uv = me.uv_layers.new(name='UVMap'); co = np.empty(len(me.vertices) * 3); me.vertices.foreach_get('co', co); co = co.reshape(-1, 3); li = np.empty(len(me.loops), int); me.loops.foreach_get('vertex_index', li); uv.data.foreach_set('uv', (co[li][:, :2] / 270 + .5).ravel())
m = bpy.data.materials.new('M_Ilha'); m.use_nodes = True; nt = m.node_tree; bs = next(q for q in nt.nodes if q.type == 'BSDF_PRINCIPLED'); at = nt.nodes.new('ShaderNodeVertexColor'); at.layer_name = 'Mascara'; nt.links.new(at.outputs[0], bs.inputs['Base Color']); me.materials.append(m)
bpy.context.view_layer.update()
for x in bpy.context.scene.objects: x.select_set(False)
o.select_set(True); bpy.context.view_layer.objects.active = o
bpy.ops.export_scene.fbx(filepath=OUT + 'SM_Ilha_Ferro.fbx', use_selection=True, object_types={'MESH'}, apply_scale_options='FBX_SCALE_NONE', mesh_smooth_type='FACE', add_leaf_bones=False, path_mode='STRIP', colors_type='LINEAR')
print('tris', len(me.polygons), 'pico', round(Z.max(), 1), 'area seca m2', round(float((Z > 0).sum()) * (2 * HALF / N) ** 2)); sl = np.gradient(Q[:, 2]) / np.hypot(np.gradient(Q[:, 0]), np.gradient(Q[:, 1])); print('trilha, inclinacao max', round(math.degrees(math.atan(sl.max())), 1))
