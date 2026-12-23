"""Outfits for the new male body, cut from the dressed Meshy models: pano (Z1), then couro (Z2).

blender -b --factory-startup -P roupa.py -- pano|couro <work dir with seg0.npz, lab.npy>   (see segmentar*.py and pose*.py)
The order matters: couro adds its skin shapes to the body file pano wrote.
 1. takes the faces of each piece, reduces them, makes one shared 2048 atlas and bakes colour and relief;
 2. copies the body's weights by surface (posed like the dressed model) and undoes that pose;
 3. gives the trousers a waistband (the model has none under the shirt);
 4. adds the body's Fit_* shapes that keep the covered skin under the cloth; exports everything.
"""
import bpy, bmesh, sys, os, math, glob
import numpy as np
from mathutils import Vector as V, Matrix
from mathutils.bvhtree import BVHTree
from mathutils.kdtree import KDTree
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
sys.path.insert(0, os.path.dirname(HERE))
import ioa_char as C  # noqa: E402
NAME, WORK = sys.argv[sys.argv.index('--') + 1:][:2]
OUT = os.path.join(ROOT, 'blender', 'Estilizados', 'Novo')
# part label -> (asset, triangles); 1 torso, 2 legs, 3 feet, 4 hands
OUTFIT = {
    'pano': dict(src='Z1', base='Personagem_Novo.blend', tex='Pano', hem=0., cage=(.003, .008), tight=False,
                 parts={1: ('SKM_Novo_Pano_Camisa', 15000), 2: ('SKM_Novo_Pano_Bermuda', 8000), 3: ('SKM_Novo_Pano_Sandalia', 9000)},
                 # shape, how deep the hidden skin goes, where rays start under the skin, how far the cloth may be
                 shapes={1: ('Fit_Torso_Pano', .012, .05, .075), 2: ('Fit_Legs_Pano', .02, .05, .075),
                         3: ('Fit_Feet_Pano', .0005, .018, .03)}),
    'couro': dict(src='Z2', base='Personagem_Novo_Pano.blend', tex='Couro', hem=.06, cage=(.007, .016), tight=True,
                  parts={1: ('SKM_Novo_Couro_Colete', 17000), 2: ('SKM_Novo_Couro_Calca', 11000),
                         3: ('SKM_Novo_Couro_Botas', 10000), 4: ('SKM_Novo_Couro_Bracadeiras', 3600)},
                  shapes={1: ('Fit_Torso_Couro', .012, .05, .075), 2: ('Fit_Legs_Couro', .02, .05, .085),
                          3: ('Fit_Feet_Couro', .012, .03, .05), 4: ('Fit_Hands_Couro', .006, .025, .04)})}[NAME]
PARTS, HEM = OUTFIT['parts'], OUTFIT['hem']
SIZE = 2048


def ss(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def coords(o):
    a = np.empty(len(o.data.vertices) * 3)
    o.data.vertices.foreach_get('co', a)
    return a.reshape(-1, 3)


def setco(me, a):
    me.vertices.foreach_set('co', np.asarray(a, float).ravel())
    me.update()


def active(o):
    for x in bpy.data.objects:
        x.select_set(x == o)
    bpy.context.view_layer.objects.active = o


def nbrs(me):
    e = np.empty(len(me.edges) * 2, int)
    me.edges.foreach_get('vertices', e)
    return e.reshape(-1, 2)


def lap(x, e, n, k=0.5):
    x = x.copy()
    d = np.bincount(e.ravel(), minlength=len(x)).astype(float)
    d[d == 0] = 1
    for _ in range(n):
        s = np.zeros_like(x)
        np.add.at(s, e[:, 0], x[e[:, 1]])
        np.add.at(s, e[:, 1], x[e[:, 0]])
        x = x * (1 - k) + s / d.reshape((-1,) + (1,) * (x.ndim - 1)) * k
    return x


bpy.ops.wm.open_mainfile(filepath=os.path.join(OUT, OUTFIT['base']))
for x in [x for x in bpy.data.objects if x.name.startswith('SKM_')]:
    bpy.data.objects.remove(x)
body, rig = bpy.data.objects['BN_Body'], bpy.data.objects['BN_Rig']
for pb in rig.pose.bones:
    pb.matrix_basis = Matrix()
bpy.context.view_layer.update()
MW = np.array(body.matrix_world)
b0 = coords(body) @ MW[:3, :3].T + MW[:3, 3]
bf = [tuple(p.vertices) for p in body.data.polygons]
B = [b.name for b in rig.data.bones]
g2b = {g.index: B.index(g.name) for g in body.vertex_groups}
BW = np.zeros((len(b0), len(B)))
for v in body.data.vertices:
    for g in v.groups:
        BW[v.index, g2b[g.group]] = g.weight
BW /= BW.sum(1, keepdims=True)
M = np.load(os.path.join(HERE, f"pose_{OUTFIT['src']}.npy"))
T = np.tensordot(BW, M, (1, 0))
bp = np.einsum('nij,nj->ni', T[:, :, :3], b0) + T[:, :, 3]          # body posed like the dressed model

# ------------------------------------------------------------ pieces
d = np.load(os.path.join(WORK, 'seg0.npz'))
lab = np.load(os.path.join(WORK, 'lab.npy'))
before = set(bpy.data.objects)
bpy.ops.import_scene.fbx(filepath=glob.glob(os.path.join(ROOT, 'SourceArt', 'Characters', 'Meshy_Novo', OUTFIT['src'], '*', '*.fbx'))[0])
src = [o for o in set(bpy.data.objects) - before if o.type == 'MESH'][0]
active(src)
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
a = coords(src)
a[:, 2] -= a[:, 2].min()
setco(src.data, a)
assert len(src.data.polygons) == len(lab)
src.data.attributes.new('part', 'INT', 'FACE').data.foreach_set('value', lab.astype(np.int32))
low, high = {}, {}
for k, (name, tris) in PARTS.items():
    o = src.copy()
    o.data = src.data.copy()
    o.name = o.data.name = name
    bpy.context.scene.collection.objects.link(o)
    bm = bmesh.new()
    bm.from_mesh(o.data)
    ly = bm.faces.layers.int['part']
    bmesh.ops.delete(bm, geom=[f for f in bm.faces if f[ly] != k], context='FACES')
    for _ in range(6):                                              # the cut follows triangles: straighten it
        ed = [v for v in bm.verts if v.is_boundary]
        new = {}
        for v in ed:
            q = [e.other_vert(v).co for e in v.link_edges if e.is_boundary]
            if len(q) == 2:
                new[v] = v.co * .4 + (q[0] + q[1]) * .3
        for v, p in new.items():
            v.co = p
    bm.to_mesh(o.data)
    bm.free()
    high[k] = o.copy()                                              # each piece is baked only from itself
    high[k].data = o.data.copy()
    bpy.context.scene.collection.objects.link(high[k])
    active(o)
    n = len(o.data.polygons)
    md = o.modifiers.new('D', 'DECIMATE')
    md.ratio = tris / n
    bpy.ops.object.modifier_apply(modifier='D')
    if OUTFIT['tight']:
        bm = bmesh.new()
        bm.from_mesh(o.data)
        hs = BVHTree.FromPolygons([v.co for v in high[k].data.vertices], [tuple(p.vertices) for p in high[k].data.polygons])
        for it in range(20):                                        # needle triangles would crease when the body bends
            thin = set()
            for f in bm.faces:
                L = max(e.calc_length() for e in f.edges)
                if 2 * f.calc_area() < .16 * L * L:
                    thin |= {v for v in f.verts if not v.is_boundary}
            if it == 0:
                nt0 = len(thin)
            new = {}
            for v in thin:
                c = v.co * .5 + sum((e.other_vert(v).co for e in v.link_edges), V()) / len(v.link_edges) * .5
                h = hs.find_nearest(c, .01)[0]
                new[v] = h if h else c
            for v, c in new.items():
                v.co = c
            bm.normal_update()
        print('NEEDLES', name, nt0, '->', len(thin))
        folded = lambda: [e for e in bm.edges if len(e.link_faces) == 2 and e.link_faces[0].normal.dot(e.link_faces[1].normal) < -.3]
        n0 = len(folded())
        for it in range(40):                                        # triangles the reduction folded over: relax, then merge
            ed = folded()
            if not ed:
                break
            if it % 10 == 9:
                bmesh.ops.collapse(bm, edges=list({min(f.edges, key=lambda e: e.calc_length()) for f in {min(e.link_faces, key=lambda f: f.calc_area()) for e in ed}}), uvs=True)
            else:
                vs = {v for e in ed for f in e.link_faces for v in f.verts if not v.is_boundary}
                new = {v: v.co * .5 + sum((e.other_vert(v).co for e in v.link_edges), V()) / len(v.link_edges) * .5 for v in vs}
                for v, c in new.items():
                    v.co = c
            bm.normal_update()
        print('FOLDED', name, n0, '->', len(folded()))
        bm.to_mesh(o.data)
        bm.free()
    if o.data.has_custom_normals:
        bpy.ops.mesh.customdata_custom_splitnormals_clear()
    for p in o.data.polygons:
        p.use_smooth = True
    low[k] = o
    print('PART', name, n, '->', len(o.data.polygons))

# ------------------------------------------------------------ one atlas, baked from the full model
active(low[1])
for o in low.values():
    o.select_set(True)
bpy.ops.object.mode_set(mode='EDIT')
bpy.ops.mesh.select_all(action='SELECT')
bpy.ops.uv.smart_project(angle_limit=math.radians(66), island_margin=0.003)
bpy.ops.uv.select_all(action='SELECT')
bpy.ops.uv.average_islands_scale()
bpy.ops.uv.pack_islands(rotate=True, margin=0.003)
bpy.ops.object.mode_set(mode='OBJECT')
nt = src.data.materials[0].node_tree
bsdf = next(n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED')
ctex = next(l.from_node for l in bsdf.inputs['Base Color'].links)
em = nt.nodes.new('ShaderNodeEmission')
nt.links.new(ctex.outputs[0], em.inputs[0])
mout = next(n for n in nt.nodes if n.type == 'OUTPUT_MATERIAL')
mat = bpy.data.materials.new('M_Novo_' + OUTFIT['tex'])
try:
    mat.use_nodes = True
except Exception:
    pass
tn = mat.node_tree.nodes.new('ShaderNodeTexImage')
mat.node_tree.nodes.active = tn
for o in low.values():
    o.data.materials.clear()
    o.data.materials.append(mat)
for h in high.values():
    for p in h.data.polygons:
        p.use_smooth = True
sc = bpy.context.scene
sc.render.engine = 'CYCLES'
sc.cycles.samples = 1
imgs = {}
for kind in ('BaseColor', 'Normal'):
    im = imgs[kind] = bpy.data.images.new(f"T_Novo_{OUTFIT['tex']}_{kind}", SIZE, SIZE, alpha=False)
    tn.image = im
    if kind == 'Normal':
        im.colorspace_settings.name = 'Non-Color'
    nt.links.new((bsdf if kind == 'Normal' else em).outputs[0], mout.inputs['Surface'])
    for i, (k, o) in enumerate(low.items()):
        for x in bpy.data.objects:
            x.select_set(x in (high[k], o))
        bpy.context.view_layer.objects.active = o
        kw = dict(normal_space='TANGENT', normal_g='NEG_Y') if kind == 'Normal' else {}
        bpy.ops.object.bake(type='NORMAL' if kind == 'Normal' else 'EMIT', use_selected_to_active=True, cage_extrusion=OUTFIT['cage'][0],
                            max_ray_distance=OUTFIT['cage'][1], margin=10, use_clear=i == 0, **kw)
    im.filepath_raw = os.path.join(OUT, im.name + '.png')
    im.file_format = 'PNG'
    im.save()
tn.image = imgs['BaseColor']
b2 = next(n for n in mat.node_tree.nodes if n.type == 'BSDF_PRINCIPLED')
mat.node_tree.links.new(tn.outputs[0], b2.inputs['Base Color'])
for x in [src, *high.values()]:
    bpy.data.objects.remove(x)

# ------------------------------------------------------------ weights, then back to the body's own pose
arm = np.array([any(s in n for s in ('hand', 'lowerarm', 'index', 'middle', 'ring', 'pinky', 'thumb')) for n in B])
fa = BW[:, arm].sum(1)
use = [f for f in bf if max(fa[list(f)]) < .5]                       # hands hang beside the hem: not a source
surf = BVHTree.FromPolygons([V(c) for c in bp], use)
side = {s: np.array([n.endswith('_' + s) and any(q in n for q in ('thigh', 'calf', 'foot', 'ball')) for n in B]) for s in 'lr'}


def skin(k, pts, e, rounds):
    W = np.zeros((len(pts), len(B)))
    if k == 4:                                                      # a bracer is stiff: it only follows the forearm
        for sd, sg in (('l', 1), ('r', -1)):
            W[pts[:, 0] * sg > 0, B.index('lowerarm_' + sd)] = 1
        return W
    for i, c in enumerate(pts):
        p, _, fi, _ = surf.find_nearest(V(c))
        t = use[fi]
        w = np.array([1 / (1e-5 + (V(bp[j]) - p).length) for j in t])
        W[i] = (w[:, None] * BW[list(t)]).sum(0) / w.sum()
    W = lap(W, e, rounds)
    if OUTFIT['tight']:                                             # and by distance: thin triangles must not bend sharply
        kd = KDTree(len(pts))
        for i, c in enumerate(pts):
            kd.insert(V(c), i)
        kd.balance()
        for _ in range(2):
            W = np.array([np.average(W[[n[1] for n in q]], axis=0, weights=[1 - (n[2] / .031) ** 2 for n in q])
                          for q in (kd.find_range(V(c), .03) for c in pts)])
    if k == 3:                                                      # a sandal is stiff around the ankle and sole
        W = lap(W, e, 6)
    o4 = np.argsort(-W, 1)[:, 4:]
    np.put_along_axis(W, o4, 0, 1)
    return W / W.sum(1, keepdims=True)


def unpose(W, p):
    T = np.tensordot(W, M, (1, 0))
    return np.linalg.solve(T[:, :, :3], (p - T[:, :, 3])[:, :, None])[:, :, 0]


rest = BVHTree.FromPolygons([V(c) for c in b0], use)
GW = {}
for k, o in low.items():
    p = coords(o)
    W = GW[k] = skin(k, p, nbrs(o.data), ({1: 40, 2: 40, 3: 20, 4: 0} if OUTFIT['tight'] else {1: 14, 2: 14, 3: 6})[k])
    setco(o.data, unpose(W, p))
    if OUTFIT['tight']:                                             # thick details can fold when the pose is undone
        bm = bmesh.new()
        bm.from_mesh(o.data)
        for it in range(60):
            bm.normal_update()
            ed = [e for e in bm.edges if len(e.link_faces) == 2 and e.link_faces[0].normal.dot(e.link_faces[1].normal) < -.3]
            vs = {v for e in ed for f in e.link_faces for v in f.verts if not v.is_boundary}
            if not vs:
                break
            new = {v: v.co * .5 + sum((e.other_vert(v).co for e in v.link_edges), V()) / len(v.link_edges) * .5 for v in vs}
            for v, c in new.items():
                v.co = c
        print('FOLDED after pose', o.name, len(ed))
        bm.to_mesh(o.data)
        bm.free()
    q = coords(o)
    sd = []
    for c in q:
        h, n, _, _ = rest.find_nearest(V(c))
        sd.append((V(c) - h).dot(n) * 1000)
    print('REST', o.name, q.min(0).round(3), q.max(0).round(3), 'to skin mm p1/5/50/95', np.percentile(sd, [1, 5, 50, 95]).round(1))

# ------------------------------------------------------------ waistband of the shorts
o = low[2]
bm = bmesh.new()
bm.from_mesh(o.data)
bm.verts.ensure_lookup_table()
loops, seen = [], set()
for v in bm.verts:
    if v.is_boundary and v.index not in seen:
        st, lp = [v], []
        seen.add(v.index)
        while st:
            x = st.pop()
            lp.append(x)
            for e in x.link_edges:
                y = e.other_vert(x)
                if e.is_boundary and y.index not in seen:
                    seen.add(y.index)
                    st.append(y)
        loops.append(lp)
loops.sort(key=len, reverse=True)
top = max(loops, key=lambda l: min(v.co.z for v in l))
ring, at = [top[0]], top[0]
while True:                                                         # walk the top edge in order
    nx = [e.other_vert(at) for e in at.link_edges if e.is_boundary]
    nx = [v for v in nx if v not in ring[-2:]]
    if not nx or nx[0] is ring[0] or len(ring) > len(top):
        break
    at = nx[0]
    ring.append(at)
print('SHORTS top edge', len(ring), 'of', len(top))
CY = float(np.mean([v.co.y for v in ring]))
torso = BVHTree.FromPolygons([V(c) for c in b0], [f for f in use if abs(b0[list(f), 0]).max() < .26 and b0[f[0], 2] > .8])
NT = 180


def girth(z):
    r = []
    for i in range(NT):
        t = 2 * math.pi * i / NT
        dr = V((math.cos(t), math.sin(t), 0))
        h = torso.ray_cast(V((0, CY, z)) + dr * .4, -dr)[0]
        r.append((h - V((0, CY, z))).length if h else np.nan)
    r = np.array(r)
    r[np.isnan(r)] = np.nanmean(r)
    for _ in range(10):
        r = np.maximum(r, (np.roll(r, 1) + np.roll(r, -1)) / 2)     # cloth bridges the hollows
    return r


Z_TOP, BAND = 1.044, .036
uvl = bm.loops.layers.uv.active
# plain blue of the shorts' back for the new faces
ref = max((f for f in bm.faces if f.calc_center_median().y > .1), key=lambda f: f.calc_area())
ruv = sum((l[uvl].uv for l in ref.loops), V((0, 0))) / len(ref.loops)
# the model's shorts flare out to the shirt's hem at the top: bring that part back to the hips
own = BVHTree.FromBMesh(bm)
shirt_ = BVHTree.FromPolygons([V(c) for c in coords(low[1])], [tuple(p.vertices) for p in low[1].data.polygons])
r_s = []
for i in range(NT):
    t = 2 * math.pi * i / NT
    dr = V((math.cos(t), math.sin(t), 0))
    h = own.ray_cast(V((0, CY, .868 + HEM)) + dr * .4, -dr)[0]
    r_s.append((h - V((0, CY, .868 + HEM))).length if h else np.nan)
r_s = np.array(r_s)
r_s[np.isnan(r_s)] = np.nanmean(r_s)
for _ in range(25):
    r_s = (np.roll(r_s, 1) + 2 * r_s + np.roll(r_s, -1)) / 4
lev = np.arange(.85, 1.055, .005)
G_ = []
for z in lev:
    k = ss(.885 + HEM, 1.02, z)
    g = girth(z)
    r = r_s * (1 - k) + (g + .004) * k
    lim = []                                                        # always inside the shirt
    for i in range(NT):
        t = 2 * math.pi * i / NT
        dr, o_ = V((math.cos(t), math.sin(t), 0)), V((0, CY, z))
        h, hn = shirt_.ray_cast(o_, dr)[:2]
        if h and OUTFIT['tight'] and hn.dot(dr) < 0:                # the hem's lining: look for the outside
            h = shirt_.ray_cast(h + dr * 1e-4, dr)[0]
        lim.append((h - V((0, CY, z))).length - .008 if h else 9)
    lim = np.array(lim)
    lim = np.minimum(lim, np.minimum(np.roll(lim, 1), np.roll(lim, -1)))
    r = np.minimum(r, np.maximum(lim, g - .010) if z > 1.0 else lim)
    for _ in range(4):
        r = (np.roll(r, 1) + 2 * r + np.roll(r, -1)) / 4
    G_.append(r)
G_ = np.array(G_)


def hip(t, z):
    x = (t % (2 * math.pi)) / (2 * math.pi) * NT
    i = int(x)
    row = G_[int(np.clip(round((z - .85) / .005), 0, len(lev) - 1))]
    return row[i % NT] * (1 - x + i) + row[(i + 1) % NT] * (x - i)


for v in bm.verts if not OUTFIT['tight'] else ():             # (the leather shirt lies on the trousers: nothing to pull)
    if v.co.z > .855 + HEM and math.hypot(v.co.x, v.co.y - CY) > .07:
        t = math.atan2(v.co.y - CY, v.co.x)
        r = math.hypot(v.co.x, v.co.y - CY)
        k = float(ss(.858 + HEM, .905 + HEM, v.co.z))
        r2 = r * (1 - k) + hip(t, v.co.z) * k
        v.co.x, v.co.y = r2 * math.cos(t), CY + r2 * math.sin(t)
prev = ring
ang = [math.atan2(v.co.y - CY, v.co.x) for v in ring]
r0 = [math.hypot(v.co.y - CY, v.co.x) for v in ring]
z0 = [v.co.z for v in ring]
prof = [(max(.958, max(z0) + .003), 0), (max(.970, max(z0) + .008), 0), (max(.983, max(z0) + .013), 0), (Z_TOP - BAND, 0), (Z_TOP - BAND + .002, .0035), (Z_TOP - .012, .0035),
        (Z_TOP - .002, .0025), (Z_TOP, .0005), (Z_TOP - .003, -.002), (Z_TOP - .02, -.0025)]
for j, (z, off) in enumerate(prof):
    cur = []
    for t, zz, r in zip(ang, z0, r0):
        rr = hip(t, z) + off
        if OUTFIT['tight']:
            q = (.3, .65, .9, 1)[min(j, 3)]
            rr = min(r, rr) * q + r * (1 - q)
        cur.append(bm.verts.new((rr * math.cos(t), CY + rr * math.sin(t), max(z, zz + .002 + .004 * j) if j < 3 else z)))
    for q in range(len(ring)):
        w = (q + 1) % len(ring)
        f = bm.faces.new((prev[q], prev[w], cur[w], cur[q]))
        f.smooth = True
        for l in f.loops:
            l[uvl].uv = ruv + V((l.vert.co.x, l.vert.co.z - .98)) * .003
    prev = cur
bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
n_old = len(o.data.vertices)
bm.to_mesh(o.data)
bm.free()
out = sum(p.normal.y * (1 if p.center.y > CY else -1) for p in o.data.polygons if .97 < p.center.z < 1)
if out < 0:
    o.data.flip_normals()
print('BAND faces out', round(out, 1))
# weights of the band: the body right beneath
q = coords(o)
W = np.zeros((len(q), len(B)))
W[:n_old] = GW[2]
for i in range(n_old, len(q)):
    p, _, fi, _ = rest.find_nearest(V(q[i]))
    W[i] = BW[list(use[fi])].mean(0)
W2 = lap(W, nbrs(o.data), 6)
band = ss(.90, .95, q[:, 2])[:, None]
W = W * (1 - band) + W2 * band
np.put_along_axis(W, np.argsort(-W, 1)[:, 4:], 0, 1)
GW[2] = W / W.sum(1, keepdims=True)

# the shirt's hem moves exactly like the shorts under it, and stays outside of them
sh = low[1]
q = coords(sh)
sq, sf = coords(low[2]), [tuple(p.vertices) for p in low[2].data.polygons]
st_ = BVHTree.FromPolygons([V(c) for c in sq], sf)
k_ = 1 - ss(.97, 1.06, q[:, 2])
W = GW[1].copy()
for i in np.nonzero(k_ > 0)[0]:
    p, _, fi, _ = st_.find_nearest(V(q[i]))
    w = np.array([1 / (1e-5 + (V(sq[j]) - p).length) for j in sf[fi]])
    W[i] = W[i] * (1 - k_[i]) + (w[:, None] * GW[2][list(sf[fi])]).sum(0) / w.sum() * k_[i]
W = lap(W, nbrs(sh.data), 3)
np.put_along_axis(W, np.argsort(-W, 1)[:, 4:], 0, 1)
GW[1] = W / W.sum(1, keepdims=True)
bt = BVHTree.FromPolygons([V(c) for c in coords(low[2])], [tuple(p.vertices) for p in low[2].data.polygons])
mv = np.zeros(len(q))
for i in np.nonzero((q[:, 2] > .875) & (q[:, 2] < 1.056) & (abs(q[:, 0]) < .26))[0]:
    dr = V((q[i, 0], q[i, 1] - CY, 0)).normalized()
    h = bt.ray_cast(V((0, CY, q[i, 2])) + dr * .4, -dr)[0]
    if h:
        mv[i] = max(0, (h - V((0, CY, q[i, 2]))).length + (.005 if OUTFIT['tight'] else .0085) - math.hypot(q[i, 0], q[i, 1] - CY))
need = mv.copy()
for _ in range(12):
    mv = np.maximum(lap(mv, nbrs(sh.data), 1), need)
dr = np.stack((q[:, 0], q[:, 1] - CY, np.zeros(len(q))), 1)
setco(sh.data, q + dr / (np.linalg.norm(dr, axis=1, keepdims=True) + 1e-9) * mv[:, None])
print('SHIRT pushed over the band, mm max', round(need.max() * 1000, 1), 'points', int((need > 0).sum()))

# ------------------------------------------------------------ body shapes under each piece
nv = np.empty(len(b0) * 3)
body.data.vertex_normals.foreach_get('vector', nv)
nv = nv.reshape(-1, 3) @ np.linalg.inv(MW[:3, :3])
nv /= np.linalg.norm(nv, axis=1, keepdims=True)
be = nbrs(body.data)
elen = np.linalg.norm(b0[be[:, 0]] - b0[be[:, 1]], axis=1)
if not body.data.shape_keys:
    body.shape_key_add(name='Basis', from_mix=False)
hand = BW[:, [i for i, n in enumerate(B) if arm[i] and 'lowerarm' not in n]].sum(1) > .3
IM = np.linalg.inv(MW)
HD = {b.name: np.array(rig.matrix_world @ b.head_local) for b in rig.data.bones}
SEG = [(a + s_, a + s_, b + s_) for s_ in ('_l', '_r') for a, b in (('clavicle', 'upperarm'), ('upperarm', 'lowerarm'),
       ('lowerarm', 'hand'), ('thigh', 'calf'), ('calf', 'foot'), ('foot', 'ball'))]
SEG += [('ball_' + s_, 'ball_' + s_, None) for s_ in 'lr'] + [('pelvis', 'pelvis', 'spine_01')]
SEG += [(f'spine_0{i}', f'spine_0{i}', f'spine_0{i + 1}' if i < 5 else 'neck_01') for i in range(1, 6)]


def bone_point(p):
    """Point of the bones each skin point follows, blended by its weights."""
    out, tot = np.zeros_like(p), np.full(len(p), 1e-6)
    for n, a, b in SEG:
        w = BW[:, B.index(n)]
        A = HD[a]
        E = HD[b] if b else A + (A - HD[a.replace('ball', 'foot')]) * np.array((.5, .5, 0))
        if n == 'pelvis':
            A, E = A - np.array((0, 0, .05)), E
        t = np.clip((p - A) @ (E - A) / ((E - A) @ (E - A)), 0, 1)
        out += w[:, None] * (A + t[:, None] * (E - A))
        tot += w
    out /= tot[:, None]
    for _ in range(6):
        out = lap(out, be, 1)
    return np.where((tot > .5)[:, None], out, p)


RESULT = {}
for k, (key, deep, back, reach) in OUTFIT['shapes'].items():
    g = low[k]
    gq = coords(g)
    gt = BVHTree.FromPolygons([V(c) for c in gq], [tuple(p.vertices) for p in g.data.polygons])
    lo, hi = gq.min(0) - .03, gq.max(0) + .03
    t = np.full(len(b0), np.nan)
    for i in np.nonzero(((b0 > lo) & (b0 < hi)).all(1) & ~hand)[0]:
        n = V(nv[i])
        s0 = V(b0[i]) - n * back
        gone = 0
        while gone < back + reach:
            h, hn, _, dd = gt.ray_cast(s0, n, back + reach - gone)
            if h is None:
                break
            gone += dd
            if hn.dot(n) > .1:
                t[i] = gone - back
                break
            s0 = h + n * 1e-4
            gone += 1e-4
    cov = ~np.isnan(t)
    if OUTFIT['tight']:                                             # specks of 'bare' skin inside a fold are covered too
        idc = np.arange(len(b0))
        e_ = be[~cov[be[:, 0]] & ~cov[be[:, 1]]]
        for _ in range(400):
            m_ = np.minimum(idc[e_[:, 0]], idc[e_[:, 1]])
            q_ = idc.copy()
            np.minimum.at(q_, e_[:, 0], m_)
            np.minimum.at(q_, e_[:, 1], m_)
            if (q_ == idc).all():
                break
            idc = q_
        size = np.bincount(idc[~cov], minlength=len(b0))
        print('BARE islands', key, [(int(size[i]), tuple(np.round(b0[(idc == i) & ~cov].mean(0), 2).tolist())) for i in np.argsort(-size)[:14] if size[i] > 5])
        cov |= (size[idc] < 200) & (hand == False)
    dist = np.where(cov, 9., 0.)                                    # along the skin, from the nearest bare point
    for _ in range(40):
        np.minimum.at(dist, be[:, 0], dist[be[:, 1]] + elen)
        np.minimum.at(dist, be[:, 1], dist[be[:, 0]] + elen)
    m0 = .002 if key == 'Fit_Feet_Pano' else .004
    want = np.where(cov, np.minimum(np.nan_to_num(t) - m0, 0) - deep * ss(.004, .045, dist), 0)
    dep = want.copy()
    for _ in range(10):
        dep = np.minimum(lap(dep, be, 1), want)
    if k == 4:                                                      # folds of the cloth that dip between the skin's points
        gn = np.empty(len(gq) * 3)
        g.data.vertex_normals.foreach_get('vector', gn)
        gn = gn.reshape(-1, 3)
        for _ in range(5):
            now = b0 + nv * dep[:, None]
            nt_ = BVHTree.FromPolygons([V(c) for c in now], bf)
            hit = 0
            for i in range(len(gq)):
                h, hn, fi, _ = nt_.find_nearest(V(gq[i]), .06)
                if h is None or hn.dot(V(gn[i])) < .2:
                    continue
                need = m0 - (V(gq[i]) - h).dot(hn)
                if need > 5e-4:
                    hit += 1
                    for j in bf[fi]:
                        dep[j] = min(dep[j], (now[j] - b0[j]) @ nv[j] - need)
            low_ = dep.copy()
            for _ in range(2):
                dep = np.minimum(lap(dep, be, 1), low_)
        print('FOLDS still tight', key, hit)
    new = b0 + nv * dep[:, None]
    if OUTFIT['tight'] and k != 4:                                  # well under the cloth, the skin shrinks towards the bone
        s_ = ss(.0, {1: .045, 2: .06, 3: .06}[k], dist) * {1: .55, 2: .62, 3: .6}[k]
        for _ in range(3):
            s_ = lap(s_, be, 1)
        s_[~cov & (dist <= 0)] = np.minimum(s_[~cov & (dist <= 0)], .02)
        aim = bone_point(new)
        if k == 2:                                                  # the crotch hides at the hips, which do not swing with the thighs
            inn = (1 - ss(.05, .13, abs(b0[:, 0]))) * ss(.60, .72, b0[:, 2])
            aim = aim * (1 - inn[:, None]) + np.stack((b0[:, 0], np.full(len(b0), .015), np.full(len(b0), .94)), 1) * inn[:, None]
            crotch = inn * (1 - ss(.90, .97, b0[:, 2])) * (hand == False)   # always inside the trousers, seen or not
            print('CROTCH points', int((crotch > .5).sum()), 'marked bare', int(((crotch > .5) & ~cov).sum()))
            s_ = np.maximum(s_, .97 * np.maximum(crotch, inn * cov))
        new = new * (1 - s_[:, None]) + aim * s_[:, None]
    if k == 3:                                                      # the soles stand on the ground: feet lifted by their thickness
        up = -gq[:, 2].min()
        gq[:, 2] += up * (1 - ss(.02, .19, gq[:, 2]))
        setco(g.data, gq)
        new[:, 2] += up * (1 - ss(.02, .19, b0[:, 2]))
    key_ = body.shape_key_add(name=key, from_mix=False)
    loc = new @ IM[:3, :3].T + IM[:3, 3]
    key_.data.foreach_set('co', loc.ravel())
    RESULT[k] = new
    print('MORPH', key, 'covered', int(cov.sum()), 'deepest mm', round(-dep.min() * 1000, 1), 'bare skin moved >3mm', int(((dep < -.003) & ~cov).sum()))

# ------------------------------------------------------------ bind and export
for k, o in low.items():
    o.vertex_groups.clear()
    for j, n in enumerate(B):
        c = GW[k][:, j]
        if c.max() > 1e-3:
            vg = o.vertex_groups.new(name=n)
            for i in np.nonzero(c > 1e-4)[0]:
                vg.add([int(i)], float(c[i]), 'REPLACE')
    if 'part' in o.data.attributes:
        o.data.attributes.remove(o.data.attributes['part'])
    md = o.modifiers.new('Armature', 'ARMATURE')
    md.object = rig
    o.parent = rig
    o.matrix_parent_inverse = rig.matrix_world.inverted()
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, f"Personagem_Novo_{OUTFIT['tex']}.blend"))
C.export_fbx(rig, [body], os.path.join(OUT, 'SKM_Novo_M.fbx'))
for o in low.values():
    C.export_fbx(rig, [o], os.path.join(OUT, o.name + '.fbx'))
    print('OUT', o.name, len(o.data.vertices), 'verts', coords(o).min(0).round(3), coords(o).max(0).round(3))
print('DONE')
