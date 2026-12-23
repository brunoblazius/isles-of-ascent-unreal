"""New male body: Meshy sculpt + Mixamo auto-rig weights + hand-made finger weights, on the game's Manny bone names.

Run headless:  blender -b --factory-startup -P personagem_mixamo.py
 1. cuts the thin webs Meshy left between the fingers (full mesh), then reduces it region by region;
 2. joints and weights of the body come from the Mixamo auto-rig (made on the same sculpt), copied by surface;
 3. fingers: joints measured on the sculpt, one hinge per knuckle, no finger pulls its neighbour;
 4. the sculpt keeps its own rest pose. The game's animations reach it through its own retargeter
    (RTG_Manny_To_Novo_M).
Writes Novo/Personagem_Novo.blend, SKM_Novo_M.fbx and preview renders.
"""
import bpy, bmesh, sys, os, math, glob
import numpy as np
from mathutils import Vector as V, Matrix
from mathutils.bvhtree import BVHTree

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, HERE)
import ioa_char as C  # noqa: E402

OUT = os.path.join(ROOT, 'blender', 'Estilizados', 'Novo')
SRC = glob.glob(os.path.join(ROOT, 'SourceArt', 'Characters', 'Meshy_Novo', 'Z0', '*', '*.fbx'))[0]
MIX = os.path.join(ROOT, 'SourceArt', 'Characters', 'Mixamo_Novo', 'Novo_Base_Para_Mixamo_OBJ.fbx')
TRIS = {'hand': 3600, 'head': 13000, 'body': 20000}

# ---- measured on the sculpt (left hand, metres; the right one is its mirror) ----
# webs between fingers: (y, z) of the root and of the lower end
WEBS = [((-.0333, .8365), (-.0425, .785)), ((-.0025, .8340), (-.0080, .790)), ((.0258, .8375), (.0247, .795))]
# knuckle, middle joint, last joint, tip: (y, z); x is read from the surface
FINGERS = {
    'index': [(-.0450, .8620), (-.0553, .8100), (-.0600, .7770), (-.0620, .7560)],
    'middle': [(-.0142, .8615), (-.0237, .8025), (-.0283, .7660), (-.0310, .7450)],
    'ring': [(.0137, .8600), (.0105, .8060), (.0080, .7716), (.0075, .7550)],
    'pinky': [(.0400, .8565), (.0383, .8160), (.0367, .7890), (.0353, .7735)]}
THUMB = [(.399, -.029, .947), (.378, -.058, .914), (.376, -.071, .871), (.375, -.071, .826)]
NAMES = ['index', 'middle', 'ring', 'pinky']


def ss(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def coords(o):
    a = np.empty(len(o.data.vertices) * 3)
    o.data.vertices.foreach_get('co', a)
    return a.reshape(-1, 3)


def active(o):
    for x in bpy.data.objects:
        x.select_set(x == o)
    bpy.context.view_layer.objects.active = o


bpy.ops.wm.read_factory_settings(use_empty=True)
with bpy.data.libraries.load(os.path.join(ROOT, 'blender', 'Personagens_Estilizados.blend'), link=False) as (src, dst):
    dst.objects = ['BB2_Rig']
OLD = dst.objects[0]
bpy.context.scene.collection.objects.link(OLD)
bpy.context.view_layer.update()
for pb in OLD.pose.bones:
    pb.matrix_basis = Matrix()
OH = {b.name: OLD.matrix_world @ b.head_local for b in OLD.data.bones}
OLDR = {b.name: b.matrix_local.to_3x3().normalized() for b in OLD.data.bones}

# ---------------------------------------------------------------- sculpt, feet on the ground
bpy.ops.import_scene.fbx(filepath=SRC)
body = [o for o in bpy.context.selected_objects if o.type == 'MESH'][0]
body.name = body.data.name = 'BN_Body'
active(body)
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
co = coords(body)
body.data.transform(Matrix.Translation(V((0, 0, -co[:, 2].min()))))
co = coords(body)
polys = [tuple(p.vertices) for p in body.data.polygons]
skin = BVHTree.FromPolygons([V(c) for c in co], polys)
uvl = body.data.uv_layers.active.data
poly_uv = [[tuple(uvl[i].uv) for i in p.loop_indices] for p in body.data.polygons]

# joints of the fingers: middle of the finger, a little towards the back of the hand at the knuckle
def through(y, z):
    """(outer x, inner x) of the finger at y, z."""
    h = skin.ray_cast(V((0.6, y, z)), V((-1, 0, 0)))
    g = skin.ray_cast(V((h[0].x - 1e-4, y, z)), V((-1, 0, 0)))
    return h[0].x, g[0].x


FJ = {}
for f, pts in FINGERS.items():
    FJ[f] = []
    for i, (y, z) in enumerate(pts):
        a, b = through(y, z)
        k = 0.38 if i == 0 else 0.5
        FJ[f].append(np.array((a + (b - a) * k, y, z)))
    print('FINGER', f, [tuple(round(float(v), 4) for v in p) for p in FJ[f]])
FJ['thumb'] = [np.array(p) for p in THUMB]

# ---------------------------------------------------------------- cut the webs between the fingers
HALF = 0.0012
bm = bmesh.new()
for sg in (1, -1):
    for (y0, z0), (y1, z1) in WEBS:
        n = np.array((z1 - z0, -(y1 - y0)))
        n = n / np.linalg.norm(n) * HALF
        vs = []
        for x in (0.36, 0.50):
            for (y, z), s in (((y0, z0), 1), ((y0, z0), -1), ((y1, z1), -1), ((y1, z1), 1)):
                vs.append(bm.verts.new((sg * x, y + s * n[0], z + s * n[1])))
        a, b = vs[:4], vs[4:]
        bm.faces.new(a)
        bm.faces.new(b)
        for i in range(4):
            bm.faces.new((a[i], a[(i + 1) % 4], b[(i + 1) % 4], b[i]))
bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
cme = bpy.data.meshes.new('Cut')
bm.to_mesh(cme)
bm.free()
cut = bpy.data.objects.new('Cut', cme)
bpy.context.scene.collection.objects.link(cut)
cme.materials.append(bpy.data.materials.new('CUT'))
active(body)
md = body.modifiers.new('B', 'BOOLEAN')
md.operation = 'DIFFERENCE'
md.object = cut
md.solver = 'EXACT'
try:
    md.material_mode = 'TRANSFER'
except Exception as e:
    print('material_mode', e)
bpy.ops.object.modifier_apply(modifier='B')
bpy.data.objects.remove(cut)
bm = bmesh.new()
bm.from_mesh(body.data)
seen, islands = set(), []
for v in bm.verts:
    if v.index in seen:
        continue
    st, isl = [v], []
    seen.add(v.index)
    while st:
        a = st.pop()
        isl.append(a)
        for e in a.link_edges:
            b = e.other_vert(a)
            if b.index not in seen:
                seen.add(b.index)
                st.append(b)
    islands.append(isl)
islands.sort(key=len, reverse=True)
print('ISLANDS', [len(i) for i in islands[:6]])
bmesh.ops.delete(bm, geom=[v for i in islands[1:] for v in i], context='VERTS')
bm.verts.ensure_lookup_table()


def web_dist(p):
    x, y, z = abs(p.x), p.y, p.z
    if x < 0.36:
        return 1
    best = 1
    for (y0, z0), (y1, z1) in WEBS:
        d = np.array((y1 - y0, z1 - z0))
        L = np.linalg.norm(d)
        d /= L
        r = np.array((y - y0, z - z0))
        t = np.clip(r @ d, 0, L)
        best = min(best, np.linalg.norm(r - d * t))
    return best


near = [v for v in bm.verts if abs(v.co.x) > 0.36 and v.co.z < 0.85 and web_dist(v.co) < 0.0035]
for _ in range(8):
    bmesh.ops.smooth_vert(bm, verts=near, factor=0.5, use_axis_x=True, use_axis_y=True, use_axis_z=True)
# the new inner sides take the colour of the skin beside them
lay = bm.loops.layers.uv.active
new = 0
for f in bm.faces:
    if f.material_index > 0 or all(l[lay].uv.length < 1e-6 for l in f.loops):
        c = f.calc_center_median()
        q = c + V((0.004 if c.x > 0 else -0.004, 0, 0))
        pi = skin.find_nearest(q)[2]
        for l, uv in zip(f.loops, (poly_uv[pi] * 4)[:len(f.loops)]):
            l[lay].uv = uv
        f.material_index = 0
        new += 1
print('CUT faces', new, 'open edges', sum(1 for e in bm.edges if len(e.link_faces) != 2))
bm.to_mesh(body.data)
bm.free()
while len(body.data.materials) > 1:
    body.data.materials.pop(index=len(body.data.materials) - 1)

# the full sculpt stays as the source of the colour and relief bake; the cut sides are plain skin there
full = body.copy()
full.data = body.data.copy()
full.name = 'FULL'
bpy.context.scene.collection.objects.link(full)
at = full.data.attributes.new('web', 'FLOAT', 'POINT')
at.data.foreach_set('value', [float(1 - ss(0.0065, 0.011, web_dist(v.co))) if v.co.z < 0.85 else 0.0 for v in full.data.vertices])
for p in full.data.polygons:
    p.use_smooth = True

# ---------------------------------------------------------------- reduce region by region
active(body)
bpy.ops.object.mode_set(mode='EDIT')
bpy.ops.mesh.select_all(action='SELECT')
bpy.ops.mesh.quads_convert_to_tris()
bpy.ops.object.mode_set(mode='OBJECT')
bpy.ops.object.mode_set(mode='EDIT')
bpy.context.tool_settings.mesh_select_mode = (False, False, True)


def region(name):
    bm = bmesh.from_edit_mesh(body.data)
    n = 0
    for f in bm.faces:
        c = f.calc_center_median()
        r = 'hand_l' if c.x > 0.34 and c.z < 0.985 else 'hand_r' if c.x < -0.34 and c.z < 0.985 else 'head' if c.z > 1.60 else 'body'
        f.select = r == name
        n += f.select
    bmesh.update_edit_mesh(body.data)
    return n


for name, t in (('body', TRIS['body']), ('head', TRIS['head']), ('hand_l', TRIS['hand']), ('hand_r', TRIS['hand'])):
    n = region(name)
    if n > t:
        bpy.ops.mesh.decimate(ratio=t / n)
    print('REDUCE', name, n, '->', region(name))
bpy.ops.object.mode_set(mode='OBJECT')
body.data.validate()
for p in body.data.polygons:
    p.use_smooth = True
if body.data.has_custom_normals:
    bpy.ops.mesh.customdata_custom_splitnormals_clear()
print('TRIS', len(body.data.polygons))

# ---------------------------------------------------------------- new UVs, colour and relief baked from the sculpt
active(body)
bpy.ops.object.mode_set(mode='EDIT')
bpy.ops.mesh.select_all(action='SELECT')
bpy.ops.uv.smart_project(angle_limit=math.radians(66), island_margin=0.002)
bpy.ops.object.mode_set(mode='OBJECT')
sm = full.data.materials[0]
nt = sm.node_tree
bsdf = next(n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED')
ctex = next(n for n in nt.nodes if n.type == 'TEX_IMAGE' and any(l.to_socket.name == 'Base Color' for l in n.outputs[0].links))
nlinks = [l.from_node.type for l in bsdf.inputs['Normal'].links]
print('SOURCE colour', ctex.image.name, 'normal from', nlinks)
px = np.empty(ctex.image.size[0] * ctex.image.size[1] * 4, dtype=np.float32)
ctex.image.pixels.foreach_get(px)
px = px.reshape(ctex.image.size[1], ctex.image.size[0], 4)
ful = full.data.uv_layers.active.data
sk = []
for p in full.data.polygons:                    # skin on the back of the hand
    c = p.center
    if 0.38 < c.x and 0.80 < c.z < 0.90 and web_dist(c) > 0.007:
        u = ful[p.loop_start].uv
        sk.append(px[int(u.y % 1 * (px.shape[0] - 1)), int(u.x % 1 * (px.shape[1] - 1)), :3])
SKIN = np.median(np.array(sk), 0)
print('SKIN', SKIN.round(3))
em = nt.nodes.new('ShaderNodeEmission')
mixn = nt.nodes.new('ShaderNodeMix')
mixn.data_type = 'RGBA'
an = nt.nodes.new('ShaderNodeAttribute')
an.attribute_name = 'web'
ci = [i for i in mixn.inputs if i.type == 'RGBA']
lin = np.where(SKIN <= .04045, SKIN / 12.92, ((SKIN + .055) / 1.055) ** 2.4)
ci[1].default_value = (*lin, 1)
nt.links.new(an.outputs['Fac'], mixn.inputs[0])
nt.links.new(ctex.outputs[0], ci[0])
nt.links.new(next(o for o in mixn.outputs if o.type == 'RGBA'), em.inputs[0])
mout = next(n for n in nt.nodes if n.type == 'OUTPUT_MATERIAL')
sc = bpy.context.scene
sc.render.engine = 'CYCLES'
sc.cycles.samples = 1
nm = bpy.data.materials.new('M_Novo_M')
try:
    nm.use_nodes = True
except Exception:
    pass
body.data.materials.clear()
body.data.materials.append(nm)
tn = nm.node_tree.nodes.new('ShaderNodeTexImage')
nm.node_tree.nodes.active = tn
for x in bpy.data.objects:
    x.select_set(x in (full, body))
bpy.context.view_layer.objects.active = body
bk = dict(use_selected_to_active=True, cage_extrusion=0.002, max_ray_distance=0.006, margin=12)
imgs = {}
for kind in ('BaseColor', 'Normal'):
    im = bpy.data.images.new('T_Novo_M_' + kind, 2048, 2048, alpha=False)
    if kind == 'Normal':
        im.colorspace_settings.name = 'Non-Color'
        nt.links.new(bsdf.outputs[0], mout.inputs['Surface'])
        tn.image = im
        bpy.ops.object.bake(type='NORMAL', normal_space='TANGENT', normal_g='NEG_Y', **bk)
    else:
        nt.links.new(em.outputs[0], mout.inputs['Surface'])
        tn.image = im
        bpy.ops.object.bake(type='EMIT', **bk)
    b = np.empty(2048 * 2048 * 4, dtype=np.float32)      # rays that found no sculpt: plain skin, flat relief
    im.pixels.foreach_get(b)
    b = b.reshape(-1, 4)
    b[(b[:, :3] < 0.01).all(1), :3] = SKIN if kind == 'BaseColor' else (0.5, 0.5, 1)
    im.pixels.foreach_set(b.ravel())
    im.filepath_raw = os.path.join(OUT, f'T_Novo_M_{kind}.png')
    im.file_format = 'PNG'
    im.save()
    imgs[kind] = im
b2 = next(n for n in nm.node_tree.nodes if n.type == 'BSDF_PRINCIPLED')
tn.image = imgs['BaseColor']
nm.node_tree.links.new(tn.outputs[0], b2.inputs['Base Color'])
bpy.data.objects.remove(full)

# ---------------------------------------------------------------- the Mixamo rig
bpy.ops.import_scene.fbx(filepath=MIX)
mx = [o for o in bpy.context.selected_objects if o.type == 'MESH'][0]
ma = [o for o in bpy.context.selected_objects if o.type == 'ARMATURE'][0]
MJ = {b.name.split(':')[1]: ma.matrix_world @ b.head_local * 100 for b in ma.data.bones}
mco = np.array([tuple(mx.matrix_world @ v.co * 100) for v in mx.data.vertices])
gn = [g.name.split(':')[1] for g in mx.vertex_groups]
MW = np.zeros((len(mco), len(gn)))
for v in mx.data.vertices:
    for g in v.groups:
        MW[v.index, g.group] = g.weight
MW /= np.maximum(MW.sum(1, keepdims=True), 1e-6)
mpoly = [tuple(p.vertices) for p in mx.data.polygons]
mt = BVHTree.FromPolygons([V(c) for c in mco], mpoly)
co = coords(body)
W0 = np.zeros((len(co), len(gn)))
far = 0
for i, c in enumerate(co):
    p, _, fi, dist = mt.find_nearest(V(c))
    far = max(far, dist)
    tri = mpoly[fi]
    a, b, d = (mco[j] for j in tri[:3])
    M = np.stack((b - a, d - a), 1)
    uv, *_ = np.linalg.lstsq(M, np.array(p) - a, rcond=None)
    w = np.clip((1 - uv.sum(), uv[0], uv[1]), 0, 1)
    W0[i] = (w[:, None] * MW[list(tri[:3])]).sum(0) / w.sum()
print('MIXAMO copied, farthest point mm', round(far * 1000, 1))
bpy.data.objects.remove(mx)
bpy.data.objects.remove(ma)

# ---------------------------------------------------------------- joints
P = {n: V((0, y, z)) for n, y, z in (
    ('pelvis', .015, .990), ('spine_01', .018, 1.045), ('spine_02', MJ['Spine'].y, MJ['Spine'].z),
    ('spine_03', .031, 1.205), ('spine_04', .039, 1.285), ('spine_05', MJ['Spine2'].y, MJ['Spine2'].z),
    ('neck_01', MJ['Neck'].y, MJ['Neck'].z), ('neck_02', (MJ['Neck'].y + MJ['Head'].y) / 2, (MJ['Neck'].z + MJ['Head'].z) / 2),
    ('head', MJ['Head'].y, MJ['Head'].z), ('head_top', MJ['Head'].y, 1.83))}
P['clavicle_l'] = V((0.03, MJ['LeftShoulder'].y, MJ['LeftShoulder'].z))
for a, b in (('upperarm_l', 'LeftArm'), ('lowerarm_l', 'LeftForeArm'), ('hand_l', 'LeftHand'), ('thigh_l', 'LeftUpLeg'),
             ('calf_l', 'LeftLeg'), ('foot_l', 'LeftFoot'), ('ball_l', 'LeftToeBase')):
    P[a] = MJ[b].copy()
P['ball_l'].z = 0.025
for f, js in FJ.items():
    for n, p in zip(('01', '02', '03', 'tip'), js):
        P[f'{f}_{n}_l'] = V(p)


# The hand's bones by its anatomy: the sculpt's palm is turned differently from the old body's, so "the old frame bent to
# the new direction" would leave the finger hinges turned and the closed fingers on top of each other.
def anatomy(j):
    x = (j('middle_01') - j('hand')).normalized()
    row = j('index_01') - j('pinky_01')
    y = (row - x * row.dot(x)).normalized()
    m = Matrix((x, y, x.cross(y)))
    m.transpose()
    return m


OLDH = anatomy(lambda n: OH[n + '_l'])
NEWH = anatomy(lambda n: P[n + '_l'])
FLESH = NEWH @ OLDH.transposed()                       # turns the old hand onto the new one
size = (P['middle_01_l'] - P['hand_l']).length / (OH['middle_01_l'] - OH['hand_l']).length
for f in NAMES:
    P[f'{f}_metacarpal_l'] = P['hand_l'] + FLESH @ (OH[f'{f}_metacarpal_l'] - OH['hand_l']) * size
for n in list(P):
    if n.endswith('_l'):
        P[n[:-2] + '_r'] = V((-P[n].x, P[n].y, P[n].z))
rig = C.build_rig(OLD, 'BN_Rig', P)

# bones whose frame means "how the part lies", not "where the next joint is": keep the old body's frame, or a foot
# whose toe joint sits a little lower would be animated tilted. Feet only turn with the direction of the toes.
fix = {n: OLDR[n] for n in ('pelvis', 'spine_01', 'spine_02', 'spine_03', 'spine_04', 'spine_05', 'neck_01', 'neck_02',
                            'head', 'clavicle_l', 'clavicle_r')}
for s in 'lr':
    o = OH[f'ball_{s}'] - OH[f'foot_{s}']
    n = P[f'ball_{s}'] - P[f'foot_{s}']
    yaw = math.atan2(n.y, n.x) - math.atan2(o.y, o.x)
    for b in ('foot', 'ball'):
        fix[f'{b}_{s}'] = Matrix.Rotation(yaw, 3, 'Z') @ OLDR[f'{b}_{s}']
    print('FOOT yaw', s, round(math.degrees(yaw), 1))
RA = rig.matrix_world.to_3x3().normalized()             # armature <-> world
mir = Matrix.Diagonal((-1, 1, 1))
for s in 'lr':
    F = FLESH if s == 'l' else mir @ FLESH @ mir
    F = RA.transposed() @ F @ RA
    fix[f'hand_{s}'] = F @ OLDR[f'hand_{s}']
    for f in NAMES + ['thumb']:
        ch = ([] if f == 'thumb' else [f'{f}_metacarpal']) + [f'{f}_01', f'{f}_02', f'{f}_03', f'{f}_tip']
        for i in range(len(ch) - 1):
            a, b = ch[i], ch[i + 1]
            new = RA.transposed() @ (P[f'{b}_{s}'] - P[f'{a}_{s}'])
            if b.endswith('tip'):                       # the last bone lies in line with the one before on the old hand
                c = ch[i - 1]
                q = OLDR[f'{a}_{s}'] @ OLDR[f'{c}_{s}'].transposed()
                old = q @ (RA.transposed() @ (OH[f'{a}_{s}'] - OH[f'{c}_{s}']))
            else:
                old = RA.transposed() @ (OH[f'{b}_{s}'] - OH[f'{a}_{s}'])
            fix[f'{a}_{s}'] = (F @ old).rotation_difference(new).to_matrix() @ F @ OLDR[f'{a}_{s}']
old_twist = rig.data.bones['hand_l'].matrix_local.to_3x3().normalized()
print('HAND turned by', round(math.degrees((old_twist.transposed() @ fix['hand_l']).to_quaternion().angle), 1), 'deg; size', round(size, 3))
active(rig)
bpy.ops.object.mode_set(mode='EDIT')
for n, r in fix.items():
    eb = rig.data.edit_bones[n]
    L = eb.length
    m = r.to_4x4()
    m.translation = eb.head
    eb.matrix = m
    eb.length = L
bpy.ops.object.mode_set(mode='OBJECT')
MWi = rig.matrix_world
bad = [(n, round((MWi @ rig.data.bones[n].head_local - P[n]).length * 100, 2)) for n in P
       if n in rig.data.bones and (MWi @ rig.data.bones[n].head_local - P[n]).length > 0.002]
print('JOINTS off (cm)', bad)

# ---------------------------------------------------------------- weights
groups = [b.name for b in rig.data.bones]
gi = {n: i for i, n in enumerate(groups)}
W = np.zeros((len(co), len(groups)))
G = {n: W0[:, i] for i, n in enumerate(gn)}
z = co[:, 2]
torso = G['Hips'] + G['Spine'] + G['Spine1'] + G['Spine2']
chain = ['pelvis', 'spine_01', 'spine_02', 'spine_03', 'spine_04', 'spine_05']
up = [np.ones(len(co))] + [ss(P[n].z - 0.045, P[n].z + 0.045, z) for n in chain[1:]] + [np.zeros(len(co))]
for i, n in enumerate(chain):
    W[:, gi[n]] = torso * np.prod(up[:i + 1], axis=0) * (1 - up[i + 1])
nk = ss(P['neck_02'].z - 0.03, P['neck_02'].z + 0.03, z)
W[:, gi['neck_01']] = G['Neck'] * (1 - nk)
W[:, gi['neck_02']] = G['Neck'] * nk
W[:, gi['head']] = G['Head']
for s, M in (('l', 'Left'), ('r', 'Right')):
    for a, b in (('clavicle', 'Shoulder'), ('upperarm', 'Arm'), ('lowerarm', 'ForeArm'), ('thigh', 'UpLeg'),
                 ('calf', 'Leg'), ('foot', 'Foot'), ('ball', 'ToeBase')):
        W[:, gi[f'{a}_{s}']] = G[M + b]


def seg_dist(p, a, b):
    t = np.clip((p - a) @ (b - a) / ((b - a) @ (b - a)), 0, 1)
    return np.linalg.norm(p - a - t[:, None] * (b - a), axis=1)


def along(p, js, before, r):
    """Share of (before, 1st, 2nd, 3rd) bone at every point: one soft hinge per joint."""
    d = [js[0] - before] + [js[i + 1] - js[i] for i in range(3)]
    d = [x / np.linalg.norm(x) for x in d]
    b = []
    for i in range(3):
        n = d[i] + d[i + 1]
        n /= np.linalg.norm(n)
        b.append(ss(-r[i], r[i], (p - js[i]) @ n))
    return np.stack((1 - b[0], b[0] * (1 - b[1]), b[0] * b[1] * (1 - b[2]), b[0] * b[1] * b[2]), 1)


nb = [[] for _ in range(len(co))]
for e in body.data.edges:
    a, b = e.vertices
    nb[a].append(b)
    nb[b].append(a)
wrist = np.array(P['hand_l'])
for s, M, sg in (('l', 'Left', 1), ('r', 'Right', -1)):
    H = G[M + 'Hand'] + sum(G[f'{M}HandIndex{i}'] for i in (1, 2, 3))
    idx = np.where(H > 1e-4)[0]
    p = co[idx] * np.array((sg, 1, 1))
    # which finger: sides of the three webs, soft only above the web roots
    left = np.ones(len(p))
    share = []
    for (y0, z0), (y1, z1) in WEBS:
        yl = y0 + (y1 - y0) * (p[:, 2] - z0) / (z1 - z0)
        w = 0.0004 + np.clip(p[:, 2] - (z0 - 0.001), 0, 0.02) * 0.45
        beyond = ss(-w, w, p[:, 1] - yl)
        share.append(left * (1 - beyond))
        left = left * beyond
    share.append(left)
    tj = FJ['thumb']
    dt = np.min([seg_dist(p, tj[i], tj[i + 1]) for i in range(3)], axis=0)
    ij = FJ['index']
    di = np.min([seg_dist(p, wrist, ij[0])] + [seg_dist(p, FJ[f][i], FJ[f][i + 1]) for f in NAMES for i in range(3)]
                + [seg_dist(p, wrist, FJ[f][0]) for f in NAMES], axis=0)
    th = 1 - ss(-0.015, 0.015, dt - di)
    loc = np.zeros((len(p), 1 + 15))               # hand, then 3 bones per finger, thumb last
    for k, f in enumerate(NAMES):
        a = along(p, FJ[f], wrist, (0.013, 0.0075, 0.0065)) * (share[k] * (1 - th))[:, None]
        loc[:, 0] += a[:, 0]
        loc[:, 1 + 3 * k:4 + 3 * k] += a[:, 1:]
    a = along(p, tj, wrist, (0.018, 0.011, 0.008)) * th[:, None]
    loc[:, 0] += a[:, 0]
    loc[:, 13:16] += a[:, 1:]
    where = {int(v): i for i, v in enumerate(idx)}
    nbl = [[where[j] for j in nb[v] if j in where] for v in idx]
    for _ in range(4):
        loc = np.array([0.5 * loc[i] + 0.5 * loc[n].mean(0) if n else loc[i] for i, n in enumerate(nbl)])
    loc *= H[idx][:, None]
    W[idx, gi[f'hand_{s}']] = loc[:, 0]
    for k, f in enumerate(NAMES + ['thumb']):
        for j in range(3):
            W[idx, gi[f'{f}_0{j + 1}_{s}']] = loc[:, 1 + 3 * k + j]
# at most 4 bones a vertex (what the game keeps), so nothing changes on import
o4 = np.argsort(-W, axis=1)[:, 4:]
np.put_along_axis(W, o4, 0, axis=1)
W /= W.sum(1, keepdims=True)
body.vertex_groups.clear()
for n in groups:
    if W[:, gi[n]].max() > 1e-3:
        body.vertex_groups.new(name=n)
for vg in body.vertex_groups:
    c = W[:, gi[vg.name]]
    for i in np.nonzero(c > 1e-4)[0]:
        vg.add([int(i)], float(c[i]), 'REPLACE')
md = body.modifiers.new('Armature', 'ARMATURE')
md.object = rig
body.parent = rig
body.matrix_parent_inverse = rig.matrix_world.inverted()

bpy.data.objects.remove(OLD)

# ---------------------------------------------------------------- previews
sc = bpy.context.scene
sc.render.engine = 'BLENDER_WORKBENCH'
for m in (body.data.materials[0],):
    m.node_tree.nodes.active = tn
sc.display.shading.light = 'STUDIO'
sc.display.shading.color_type = 'TEXTURE'
sc.display.shading.show_cavity = True
cam = bpy.data.objects.new('Cam', bpy.data.cameras.new('Cam'))
sc.collection.objects.link(cam)
sc.camera = cam
cam.data.type = 'ORTHO'


def shot(name, target, d, size, res=(700, 700)):
    sc.render.resolution_x, sc.render.resolution_y = res
    d = V(d).normalized()
    cam.data.ortho_scale = size
    cam.location = V(target) + d * 2
    cam.rotation_euler = (-d).to_track_quat('-Z', 'Y').to_euler()
    sc.render.filepath = os.path.join(OUT, name)
    bpy.ops.render.render(write_still=True)


def turn(n, axis, deg):
    """Turn a bone around a world axis, on top of its parents' pose."""
    pb = rig.pose.bones[n]
    bpy.context.view_layer.update()
    m = rig.matrix_world @ pb.matrix
    h = m.translation.copy()
    m = Matrix.Translation(h) @ Matrix.Rotation(math.radians(deg), 4, V(axis)) @ Matrix.Translation(-h) @ m
    pb.matrix = rig.matrix_world.inverted() @ m
    bpy.context.view_layer.update()


def reset():
    for pb in rig.pose.bones:
        pb.matrix_basis = Matrix()
    bpy.context.view_layer.update()


HT = (0.43, -0.01, 0.86)
for k, deg in (('aberta', 0), ('meia', 35), ('punho', 72)):
    reset()
    for f in NAMES:
        for j, q in ((1, 0.95), (2, 1.1), (3, 0.75)):
            turn(f'{f}_0{j}_l', (0, 1, 0), deg * q)
    turn('thumb_01_l', (0.2, 0.3, 1), deg * 0.35)
    turn('thumb_02_l', (0.2, 0.5, 1), deg * 0.45)
    turn('thumb_03_l', (0.2, 0.5, 1), deg * 0.6)
    for v, d in (('fora', (1, 0, 0.1)), ('frente', (0.15, -1, 0)), ('tresq', (0.8, -0.8, 0.2))):
        shot(f'pv_mao_{k}_{v}.png', HT, d, 0.27)
reset()
shot('pv_corpo_frente.png', (0, 0, 0.95), (0, -1, 0), 2.0, (700, 900))
for s in 'lr':
    turn(f'thigh_{s}', (1, 0, 0), -45 if s == 'l' else 20)
    turn(f'calf_{s}', (1, 0, 0), 70 if s == 'l' else 35)
    turn(f'upperarm_{s}', (0, 1, 0), 25 if s == 'l' else -25)
    turn(f'lowerarm_{s}', (1, 0, 0), -70)
shot('pv_corpo_pose_frente.png', (0, 0, 0.95), (0.3, -1, 0.1), 2.0, (700, 900))
shot('pv_corpo_pose_lado.png', (0, 0, 0.95), (1, -0.2, 0.1), 2.0, (700, 900))
reset()

bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, 'Personagem_Novo.blend'))
C.export_fbx(rig, [body], os.path.join(OUT, 'SKM_Novo_M.fbx'))
print('DONE')
