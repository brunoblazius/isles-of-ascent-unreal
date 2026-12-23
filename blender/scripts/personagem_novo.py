"""New male character from a Meshy model (T-pose): decimate, fit the game's Manny-based rig to it, weight it, export.

Run headless:  blender -b --factory-startup -P personagem_novo.py -- <meshy.fbx> <out_dir> <target_tris>
Uses BB2_Rig (the current male rig, Manny bones + root) from blender/Personagens_Estilizados.blend as the bone template.
Writes <out_dir>/Personagem_Novo.blend, <out_dir>/SKM_Novo_M.fbx and preview renders.
"""
import bpy, sys, os, math
import numpy as np
from mathutils import Vector as V, Matrix

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import ioa_char as C  # noqa: E402

args = sys.argv[sys.argv.index('--') + 1:]
SRC, OUT, TARGET = args[0], args[1], int(args[2])
PROJECT_BLEND = os.path.join(os.path.dirname(HERE), 'Personagens_Estilizados.blend')
os.makedirs(OUT, exist_ok=True)

bpy.ops.wm.read_factory_settings(use_empty=True)

# ---------------------------------------------------------------- template rig
with bpy.data.libraries.load(PROJECT_BLEND, link=False) as (src, dst):
    dst.objects = ['BB2_Rig', 'BB2_Body']
for o in dst.objects:
    bpy.context.scene.collection.objects.link(o)
    o.select_set(False)
bpy.context.view_layer.update()   # appended objects have no world matrix until the scene is evaluated
OLD = bpy.data.objects['BB2_Rig']
OLDB = bpy.data.objects['BB2_Body']
for pb in OLD.pose.bones:
    pb.matrix_basis = Matrix()
OW = OLD.matrix_world
OH = {b.name: OW @ b.head_local for b in OLD.data.bones}
OLDR = {b.name: b.matrix_local.to_3x3().normalized() for b in OLD.data.bones}   # rest frames the animations expect

# ---------------------------------------------------------------- the new mesh
bpy.ops.import_scene.fbx(filepath=SRC)
body = [o for o in bpy.context.selected_objects if o.type == 'MESH'][0]
for o in bpy.data.objects:
    o.select_set(o == body)
body.name = 'BN_Body'
body.data.name = 'BN_Body'
bpy.context.view_layer.objects.active = body
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
co = np.array([tuple(v.co) for v in body.data.vertices])
body.data.transform(Matrix.Translation(V((-(co[:, 0].max() + co[:, 0].min()) / 2, 0, -co[:, 2].min()))))
body.data.calc_loop_triangles()
n0 = len(body.data.loop_triangles)
m = body.modifiers.new('Decimate', 'DECIMATE')
m.ratio = min(1.0, TARGET / n0)
bpy.ops.object.modifier_apply(modifier='Decimate')
body.data.calc_loop_triangles()
print('TRIS', n0, '->', len(body.data.loop_triangles))
co = np.array([tuple(v.co) for v in body.data.vertices])
X, Y, Z = co[:, 0], co[:, 1], co[:, 2]
top = Z.max()


def centroid(mask):
    p = co[mask]
    return V(p.mean(0)) if len(p) else None


# crotch: highest point of the gap between the legs
gap = (np.abs(X) < 0.015) & (Z > 0.3) & (Z < 1.2)
crotch = Z[gap].min()
bgap = np.array([tuple(OLDB.matrix_world @ v.co) for v in OLDB.data.vertices])
bcr = bgap[(np.abs(bgap[:, 0]) < 0.015) & (bgap[:, 2] > 0.3) & (bgap[:, 2] < 1.2)][:, 2].min()
sl = crotch / bcr                                  # legs scale
su = sl  # torso scale: the same as the legs (the shoulders are not reliable on a hanging arm)




def mapz(z):
    return z * sl if z <= bcr else crotch + (z - bcr) * su


# left arm (+X), any pose from T to A: fit the arm's axis, then measure sections across it
arm0 = co[(X > 0.24 * top / 1.9) & (Z > 0.6)]
c_arm = V(arm0.mean(0))
_, _, vt = np.linalg.svd(arm0 - arm0.mean(0))
d = V(vt[0])
if d.x < 0:
    d = -d
e1 = d.cross(V((0, 1, 0))).normalized()
e2 = d.cross(e1).normalized()
rel = co - np.array(c_arm)
tt = rel @ np.array(d)
perp = np.linalg.norm(rel - np.outer(tt, np.array(d)), axis=1)
arm = (perp < 0.09) & (X > 0.12) & (Z > 0.5)


def section(t, w=0.006):
    msk = arm & (np.abs(tt - t) < w)
    if msk.sum() < 6:
        return None
    p = co[msk] - np.array(c_arm)
    return V(co[msk].mean(0)), np.ptp(p @ np.array(e1)) * np.ptp(p @ np.array(e2))


t_s = (mapz(OH['upperarm_l'].z) - c_arm.z) / d.z
t_tip = tt[arm].max()
tip_pt = V(co[arm][np.argmax(tt[arm])])
cand = [(t, section(t)) for t in np.arange(t_s + 0.62 * (t_tip - t_s), t_s + 0.85 * (t_tip - t_s), 0.005)]
cand = [(t, sc) for t, sc in cand if sc]
t_w, (wrist_c, _) = min(cand, key=lambda x: x[1][1])
P = {}
sh = section(t_s + 0.05)[0]
P['upperarm_l'] = sh - d * 0.05
P['hand_l'] = wrist_c.copy()
el_t = 0.221 / (0.221 + 0.203)
t_e = t_s + (t_w - t_s) * el_t
P['lowerarm_l'] = section(t_e, 0.01)[0].copy()
P['lowerarm_l'].y += 0.012  # elbow sits a little behind the arm's middle
print('ARM dir', tuple(round(v, 3) for v in d), 'deg below horizontal', round(math.degrees(math.asin(-d.z)), 1))

def leg_centre(z):
    c = centroid((X > 0.02) & (np.abs(Z - z) < 0.012))
    return c


for n in ('thigh_l', 'calf_l', 'foot_l'):
    z = mapz(OH[n].z)
    c = leg_centre(z if n != 'thigh_l' else crotch - 0.06)
    P[n] = V((c.x, c.y, z))
P['calf_l'].y += 0.01  # knee joint a little behind the front of the knee
P['ball_l'] = P['foot_l'] + (OH['ball_l'] - OH['foot_l']) * sl
# spine, neck and head: same front-to-back place inside the body's section as in the old body
for n in ('pelvis', 'spine_01', 'spine_02', 'spine_03', 'spine_04', 'spine_05', 'neck_01', 'neck_02', 'head'):
    zo, zn = OH[n].z, mapz(OH[n].z)
    hw = 0.08 if n in ('neck_01', 'neck_02', 'head') else 0.13
    so = bgap[(np.abs(bgap[:, 0]) < hw) & (np.abs(bgap[:, 2] - zo) < 0.01)][:, 1]
    sn = Y[(np.abs(X) < hw) & (np.abs(Z - zn) < 0.01)]
    u = (OH[n].y - so.min()) / (so.max() - so.min())
    P[n] = V((0.0, sn.min() + u * (sn.max() - sn.min()), zn))
P['clavicle_l'] = V((0.015, OH['clavicle_l'].y, mapz(OH['clavicle_l'].z)))
P['head_top'] = V((0, P['head'].y, top - 0.07))   # minus the hair


# hand: BB2's fingers moved rigidly into the new hand (palm down, fingers along +X)
def frame(d, s):
    d = d.normalized()
    s = (s - d * s.dot(d)).normalized()
    return Matrix((d, s, d.cross(s))).transposed()


old_len = (OH['middle_03_l'] - OH['hand_l']).length * 1.25
new_len = t_tip - t_w
k = new_len / old_len
Fo = frame(OH['middle_01_l'] - OH['hand_l'], OH['pinky_01_l'] - OH['index_01_l'])
Fn = frame(tip_pt - P['hand_l'], V((0, 1, 0)))
Rh = Fn @ Fo.transposed()
for b in OLD.data.bones:
    n = b.name
    if n.endswith('_l') and any(n.startswith(f) for f in ('index', 'middle', 'ring', 'pinky', 'thumb')):
        P[n] = P['hand_l'] + Rh @ (OH[n] - OH['hand_l']) * k
for f in ('index', 'middle', 'ring', 'pinky', 'thumb'):
    a, b2 = P[f'{f}_02_l'], P[f'{f}_03_l']
    P[f'{f}_tip_l'] = b2 + (b2 - a) * 0.9

# ---------------------------------------------------------------- fingers measured on the mesh
# The rigid copy above leaves the finger joints short of the real fingers: put every knuckle on the finger itself.
h = np.array(P['hand_l'])
edges = np.array([tuple(e.vertices) for e in body.data.edges])


def components(mask):
    par = np.arange(len(co))

    def f(a):
        while par[a] != a:
            par[a] = par[par[a]]
            a = par[a]
        return a
    for a, b in edges:
        if mask[a] and mask[b]:
            ra, rb = f(a), f(b)
            if ra != rb:
                par[ra] = rb
    roots = {}
    for i in np.where(mask)[0]:
        roots.setdefault(f(i), []).append(i)
    return sorted(roots.values(), key=len, reverse=True)


rel = co - h
d0 = np.array((tip_pt - P['hand_l']).normalized())
sh = rel @ d0
perp_h = np.linalg.norm(rel - np.outer(sh, d0), axis=1)
onhand = (perp_h < 0.065) & (sh > -0.02) & (sh < 0.30)
L = sh[onhand].max()
handzone = onhand & (sh > 0.45 * L)
comps = components(handzone)
fing_idx, thumb_idx = np.array(comps[0]), np.array(comps[1])
F = co[fing_idx]
df = F.mean(0) - h
df /= np.linalg.norm(df)
_, _, vt = np.linalg.svd(F - F.mean(0))
nrm = vt[2]
side = np.cross(nrm, df)
side /= np.linalg.norm(side)
if side @ np.array((0, 1, 0)) < 0:        # +side runs from the index (front) to the pinky (back)
    side = -side
fs = (F - h) @ df
fw = (F - h) @ side
band = (fs > 0.62 * L) & (fs < 0.78 * L)
c = np.quantile(fw[band], [0.12, 0.37, 0.63, 0.88])
for _ in range(30):                        # 1-D k-means across the palm
    lab = np.argmin(np.abs(fw[band][:, None] - c[None, :]), axis=1)
    c = np.array([fw[band][lab == k].mean() for k in range(4)])
cuts = (c[:-1] + c[1:]) / 2
which = np.searchsorted(cuts, fw)
ratio = {}
for f in ('index', 'middle', 'ring', 'pinky', 'thumb'):
    seg = [OH[f'{f}_01_l'], OH[f'{f}_02_l'], OH[f'{f}_03_l']]
    ln = [(seg[1] - seg[0]).length, (seg[2] - seg[1]).length, (seg[2] - seg[1]).length * 0.9]
    tot = sum(ln)
    ratio[f] = (ln[0] / tot, (ln[0] + ln[1]) / tot)
k01 = (OH['middle_01_l'] - OH['hand_l']).length / ((OH['middle_03_l'] - OH['hand_l']).length * 1.18)
for k, f in enumerate(('index', 'middle', 'ring', 'pinky')):
    pts = F[which == k]
    ss = fs[which == k]
    tip = pts[np.argmax(ss)]
    # centre line: centroids of slices along the finger
    line = []
    for t0 in np.linspace(ss.min() + 0.004, ss.max() - 0.006, 8):
        sl_ = pts[np.abs(ss - t0) < 0.004]
        if len(sl_) >= 3:
            line.append(sl_.mean(0))
    line = np.array(line)
    ax = line[-1] - line[0]
    ax /= np.linalg.norm(ax)
    knuckle = line[0] - ax * max(0.0, (line[0] - h) @ df - k01 * ((tip - h) @ df))
    flen = np.linalg.norm(tip - knuckle)
    P[f'{f}_01_l'] = V(knuckle)
    P[f'{f}_02_l'] = V(knuckle + ax * flen * ratio[f][0])
    P[f'{f}_03_l'] = V(knuckle + ax * flen * ratio[f][1])
    P[f'{f}_tip_l'] = V(tip)
    print('FINGER', f, len(pts), 'len cm', round(flen * 100, 1))
T = co[thumb_idx]
tt_ = (T - np.array(P['thumb_01_l'])) @ np.array((V(T.mean(0)) - P['thumb_01_l']).normalized())
ttip = T[np.argmax(tt_)]
t1 = np.array(P['thumb_01_l'])
tax = ttip - t1
tl = np.linalg.norm(tax)
tax /= tl
P['thumb_02_l'] = V(t1 + tax * tl * ratio['thumb'][0])
P['thumb_03_l'] = V(t1 + tax * tl * ratio['thumb'][1])
P['thumb_tip_l'] = V(ttip)
print('THUMB', len(T), 'len cm', round(tl * 100, 1), 'comps', [len(c_) for c_ in comps[:4]], 'L', round(L, 3))

# mirror to the right
for n in list(P):
    if n.endswith('_l'):
        p = P[n]
        P[n[:-2] + '_r'] = V((-p.x, p.y, p.z))
for n in sorted(P):
    print('JOINT', n, tuple(round(v, 3) for v in P[n]))

# ---------------------------------------------------------------- rig, weights
rig = C.build_rig(OLD, 'BN_Rig', P)
tmp = C.weight_body(body, rig, P, 'BN_Tmp')
C.legs_procedural(body, tmp, z_pelvis=(crotch - 0.12, crotch + 0.04), z_top=crotch + 0.1, feet=(0.0, 0.0), fade=0.08)
groups = [g.name for g in body.vertex_groups]
W = np.zeros((len(body.data.vertices), len(groups)))
for v in body.data.vertices:
    for g in v.groups:
        W[v.index, g.group] = g.weight
print('UNWEIGHTED', int((W.sum(1) < 1e-4).sum()), 'of', len(W))

# ---------------------------------------------------------------- match the game's rest pose
# The game's animations are local bone rotations from the old body's rest pose (arms 50 deg down, its hand and finger
# frames). Pose the T-pose rig into those frames, bake the mesh there and make that the rest pose.
order = []


def walk(b):
    order.append(b.name)
    for c in b.children:
        walk(c)


for b in rig.data.bones:
    if b.parent is None:
        walk(b)
for pb in rig.pose.bones:
    pb.matrix_basis = Matrix()
for n in order:
    pb = rig.pose.bones[n]
    bpy.context.view_layer.update()
    head = pb.matrix.translation.copy()
    m = OLDR[n].to_4x4()
    m.translation = head
    pb.matrix = m
bpy.context.view_layer.update()
bpy.context.view_layer.objects.active = body
for o in bpy.data.objects:
    o.select_set(o == body)
arm_mod = next(md for md in body.modifiers if md.type == 'ARMATURE')
bpy.ops.object.modifier_apply(modifier=arm_mod.name)
bpy.context.view_layer.objects.active = rig
for o in bpy.data.objects:
    o.select_set(o == rig)
bpy.ops.object.mode_set(mode='POSE')
bpy.ops.pose.armature_apply(selected=False)
bpy.ops.object.mode_set(mode='OBJECT')
md = body.modifiers.new('Armature', 'ARMATURE')
md.object = rig
dev = max((rig.data.bones[n].matrix_local.to_3x3().normalized() - OLDR[n]).to_quaternion().angle if False else
          OLDR[n].to_quaternion().rotation_difference(rig.data.bones[n].matrix_local.to_3x3().normalized().to_quaternion()).angle
          for n in order)
print('REST_MATCH max deg', round(math.degrees(dev), 3))

for o in (OLD, OLDB):
    bpy.data.objects.remove(o)
bpy.data.objects.remove(tmp)

# ---------------------------------------------------------------- previews
sc = bpy.context.scene
try:
    sc.render.engine = 'BLENDER_EEVEE'
except TypeError:
    sc.render.engine = 'BLENDER_EEVEE_NEXT'
sc.render.resolution_x, sc.render.resolution_y = 800, 900
w = bpy.data.worlds.new('W')
sc.world = w
w.use_nodes = True
bg = next(nd for nd in w.node_tree.nodes if nd.type == 'BACKGROUND')
bg.inputs[0].default_value = (0.25, 0.27, 0.3, 1)
bg.inputs[1].default_value = 1.5
sun = bpy.data.objects.new('Sun', bpy.data.lights.new('Sun', 'SUN'))
sc.collection.objects.link(sun)
sun.rotation_euler = (math.radians(50), 0, math.radians(30))
sun.data.energy = 3
cam = bpy.data.objects.new('Cam', bpy.data.cameras.new('Cam'))
sc.collection.objects.link(cam)
sc.camera = cam
cam.data.type = 'ORTHO'
cam.data.ortho_scale = 2.1


def shot(name, yaw=0.0):
    a = math.radians(yaw)
    cam.location = V((5 * math.sin(a), -5 * math.cos(a), 0.95))
    cam.rotation_euler = (math.radians(90), 0, a)
    sc.render.filepath = os.path.join(OUT, name)
    bpy.ops.render.render(write_still=True)


def pose(rot):
    for pb in rig.pose.bones:
        pb.matrix_basis = Matrix()
    for n, (axis, deg) in rot.items():
        pb = rig.pose.bones[n]
        pb.rotation_mode = 'XYZ'
        e = [0, 0, 0]
        e['XYZ'.index(axis)] = math.radians(deg)
        pb.rotation_euler = e
    bpy.context.view_layer.update()


shot('novo_rest_frente.png')
# arms down, elbows and knees bent: shows whether the weights hold
rest_dirs = {}
pose({})
pose({'upperarm_l': ('Z', 0), 'upperarm_r': ('Z', 0)})
for s, sg in (('l', 1), ('r', -1)):
    pb = rig.pose.bones[f'upperarm_{s}']
    # rotate the whole arm down 60 degrees around the bone's own forward axis, found from world space
    pb.rotation_mode = 'QUATERNION'
    bw = rig.matrix_world @ pb.bone.matrix_local
    axis_world = V((0, 1, 0)) * sg
    q_world = Matrix.Rotation(math.radians(0), 3, axis_world)
    local = (bw.to_3x3().inverted() @ q_world @ bw.to_3x3())
    pb.rotation_quaternion = local.to_quaternion()
for s in 'lr':
    for n, deg in ((f'calf_{s}', 35), (f'lowerarm_{s}', 40)):
        pb = rig.pose.bones[n]
        pb.rotation_mode = 'QUATERNION'
        bw = rig.matrix_world @ pb.bone.matrix_local
        q_world = Matrix.Rotation(math.radians(deg if 'calf' in n else -deg), 3, V((1, 0, 0)))
        pb.rotation_quaternion = (bw.to_3x3().inverted() @ q_world @ bw.to_3x3()).to_quaternion()
bpy.context.view_layer.update()
shot('novo_pose_frente.png')
shot('novo_pose_lado.png', 90)
for pb in rig.pose.bones:
    pb.matrix_basis = Matrix()

# ---------------------------------------------------------------- save, export
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, 'Personagem_Novo.blend'))
C.export_fbx(rig, [body], os.path.join(OUT, 'SKM_Novo_M.fbx'))
print('DONE')
