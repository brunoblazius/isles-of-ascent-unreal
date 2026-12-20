# Leather bracers (Couro leve): a clean tube around each forearm, cut straight at both ends, with rolled rims,
# a lacing seam on the outer side and crossed 3D ties, a painted texture and the body morph Fit_Hands_Couro.
# Run in Blender with Personagens_Estilizados.blend open.
import bpy, bmesh, math, os, sys
import numpy as np
from mathutils import Vector, Matrix
from mathutils.bvhtree import BVHTree
sys.path.append(r"C:\Users\Bruno Blazius\Project\isles-of-ascent-unreal\blender\scripts")
import ioa_char as C

OUT = r"C:\Users\Bruno Blazius\Project\isles-of-ascent-unreal\blender\Estilizados\Modular"
T0, T1 = 0.36, 0.93          # bracer span along elbow->wrist (fraction of the forearm)
GAP, THICK, RIM = 0.0035, 0.0035, 0.0025   # offset from the skin, leather thickness, rim bulge
NT, NA = 28, 56              # rings along the arm, segments around
U_CUFF = 0.90                # UV: cuff uses u 0..0.90, laces sit at u 0.95

body = bpy.data.objects['BB2_Body']; rig = bpy.data.objects['BB2_Rig']; RW = rig.matrix_world
for pb in rig.pose.bones: pb.matrix_basis.identity()
kb = body.data.shape_keys.key_blocks
for k in kb: k.value = 0
bpy.context.view_layer.update()
rest = np.array([tuple(v.co) for v in body.data.vertices]); nrm = np.array([tuple(v.normal) for v in body.data.vertices])
BT = BVHTree.FromPolygons([Vector(c) for c in rest], [tuple(p.vertices) for p in body.data.polygons])

def frame(side):
    e = np.array(RW @ rig.data.bones['lowerarm_' + side].head_local)
    w = np.array(RW @ rig.data.bones['hand_' + side].head_local)
    d = w - e; L = np.linalg.norm(d); d /= L
    sx = 1 if side == 'l' else -1
    lat = np.array([sx, 0, 0.0]); lat = lat - (lat @ d) * d; lat /= np.linalg.norm(lat)   # outer side
    b = np.cross(d, lat)
    return e, d, L, lat, b

def build(side):
    e, d, L, lat, b = frame(side)
    bm = bmesh.new(); uvl = bm.loops.layers.uv.new('UVMap')
    rad = np.zeros((NT, NA))
    for i, t in enumerate(np.linspace(T0, T1, NT)):
        c = e + d * L * t
        for j in range(NA):
            a = 2 * math.pi * j / NA; dirv = lat * math.cos(a) + b * math.sin(a)
            hit = BT.ray_cast(Vector(c + dirv * 0.12), Vector(-dirv), 0.12)
            rad[i, j] = 0.12 - hit[3] if hit[0] is not None else np.nan
    rad = np.where(np.isnan(rad), np.nanmedian(rad), rad)
    for _ in range(6):   # smooth around and along, so the cuff does not copy every muscle
        rad = 0.5 * rad + 0.25 * (np.roll(rad, 1, 1) + np.roll(rad, -1, 1))
        rad[1:-1] = 0.5 * rad[1:-1] + 0.25 * (rad[:-2] + rad[2:])
    vs = []
    for i, t in enumerate(np.linspace(T0, T1, NT)):
        f = (t - T0) / (T1 - T0)
        bulge = RIM * (math.exp(-((f - 0.0) / 0.05) ** 2) + math.exp(-((f - 1.0) / 0.05) ** 2))
        c = e + d * L * t; row = []
        for j in range(NA):
            a = 2 * math.pi * j / NA; dirv = lat * math.cos(a) + b * math.sin(a)
            row.append(bm.verts.new(Vector(c + dirv * (rad[i, j] + GAP + bulge))))
        vs.append(row)
    for i in range(NT - 1):
        for j in range(NA):
            j2 = (j + 1) % NA
            fc = bm.faces.new((vs[i][j], vs[i][j2], vs[i + 1][j2], vs[i + 1][j]))
            for lp, (ii, jj) in zip(fc.loops, ((i, j), (i, j + 1), (i + 1, j + 1), (i + 1, jj if False else j))):
                lp[uvl].uv = (U_CUFF * jj / NA, ii / (NT - 1))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    # crossed ties over the lacing seam (outer side, angle 0)
    for k in range(4):
        f = 0.16 + 0.68 * k / 3; t = T0 + (T1 - T0) * f
        i = f * (NT - 1); r0 = np.interp(i, np.arange(NT), rad[:, 0]) + GAP + THICK + 0.0012
        c = e + d * L * t + lat * r0
        for sgn in (1, -1):
            ax = Vector(b * math.cos(math.radians(40)) + d * sgn * math.sin(math.radians(40))).normalized()
            res = bmesh.ops.create_cone(bm, cap_ends=True, segments=8, radius1=0.0011, radius2=0.0011, depth=0.019)
            rot = Vector((0, 0, 1)).rotation_difference(ax).to_matrix().to_4x4()
            sq = Matrix.Diagonal((1.0, 0.55, 1.0, 1.0))
            bmesh.ops.transform(bm, matrix=Matrix.Translation(Vector(c)) @ rot @ sq, verts=res['verts'])
            for fc in {f_ for v in res['verts'] for f_ in v.link_faces}:
                for lp in fc.loops: lp[uvl].uv = (0.95, 0.5)
    me = bpy.data.meshes.new('BR_' + side); bm.to_mesh(me); bm.free()
    o = bpy.data.objects.new('BR_' + side, me); bpy.context.scene.collection.objects.link(o)
    return o

old = bpy.data.objects.get('CL3_Maos_Bracadeiras')
if old: old.name = 'CL3_Maos_Bracadeiras_OLD'; old.hide_set(True); old.hide_render = True
parts = [build('l'), build('r')]
for x in bpy.data.objects: x.select_set(False)
for p in parts: p.select_set(True)
bpy.context.view_layer.objects.active = parts[0]; bpy.ops.object.join()
o = parts[0]; o.name = 'CL3_Maos_Bracadeiras'; o.data.name = 'SKM_Couro_Bracadeiras'
sol = o.modifiers.new('Sol', 'SOLIDIFY'); sol.thickness = THICK; sol.offset = 1; sol.use_rim = True; sol.use_even_offset = True
bpy.ops.object.modifier_apply(modifier='Sol')
for p in o.data.polygons: p.use_smooth = True
# weights from the body
o.parent = rig; o.matrix_parent_inverse = rig.matrix_world.inverted()
for g in body.vertex_groups: o.vertex_groups.new(name=g.name)
dt = o.modifiers.new('DT', 'DATA_TRANSFER'); dt.object = body; dt.use_vert_data = True
dt.data_types_verts = {'VGROUP_WEIGHTS'}; dt.vert_mapping = 'POLYINTERP_NEAREST'
bpy.ops.object.datalayout_transfer(modifier='DT'); bpy.ops.object.modifier_apply(modifier='DT')
o.modifiers.new('Armature', 'ARMATURE').object = rig

# texture: brown leather, rolled light rims, stitch rows, dark seam, tan laces
def lin(x): return np.where(x <= 0.04045, x / 12.92, ((x + 0.055) / 1.055) ** 2.4)
def srgb(x): x = np.clip(x, 0, 1); return np.where(x <= 0.0031308, x * 12.92, 1.055 * x ** (1 / 2.4) - 0.055)
W = H = 1024; v, u = np.mgrid[0:H, 0:W]; u = (u + 0.5) / W; v = (v + 0.5) / H
rng = np.random.default_rng(7)
noise = np.zeros((H, W))
for s, amp in ((64, 0.05), (16, 0.03), (4, 0.02)):
    g = rng.standard_normal((H // s + 2, W // s + 2))
    up = np.kron(g, np.ones((s, s)))[:H, :W]
    for _ in range(3):   # box blur, so the noise is soft and not blocky
        for ax in (0, 1):
            c = np.cumsum(np.pad(up, [(s // 2 + 1, s // 2)] * 2 if False else ((s // 2 + 1, s // 2), (0, 0)) if ax == 0 else ((0, 0), (s // 2 + 1, s // 2)), mode='edge'), axis=ax)
            up = ((c[s:] - c[:-s]) if ax == 0 else (c[:, s:] - c[:, :-s])) / s
    noise += amp * up[:H, :W]
base = np.array([92, 60, 42]) / 255
col = base[None, None] * (1 + noise[..., None])
vv = 1 - v   # image row 0 is v=1
rim = (vv < 0.06) | (vv > 0.94)
col[rim] = np.array([118, 80, 56]) / 255
for s0 in (0.10, 0.90):
    st = (np.abs(vv - s0) < 0.006) & ((u * 140) % 1 < 0.55) & (u < U_CUFF)
    col[st] = np.array([176, 140, 100]) / 255
seam = (np.minimum(u, U_CUFF - u) < 0.006) & (u < U_CUFF + 0.01)
col[seam] = np.array([52, 34, 24]) / 255
col[u > 0.93] = np.array([170, 128, 86]) / 255
LG = np.array([0.97, 1.0, 1.40])
def save_png(arr, path, cs):
    h, w = arr.shape[:2]; im = bpy.data.images.new('TMP_SAVE', w, h, alpha=True); im.colorspace_settings.name = cs
    rgba = np.concatenate([arr, np.ones((h, w, 1))], 2)[::-1].astype(np.float32)
    im.pixels.foreach_set(rgba.ravel()); im.filepath_raw = path; im.file_format = 'PNG'; im.save(); bpy.data.images.remove(im)
save_png(srgb(lin(col) * LG), os.path.join(OUT, 'T_Couro_Bracadeiras_BaseColor.png'), 'Non-Color')
nmap = np.zeros((H, W, 3)); nmap[...] = (0.5, 0.5, 1.0)
for s0 in (0.10, 0.90):   # small groove at the stitch rows
    k = np.clip(1 - np.abs(vv - s0) / 0.01, 0, 1) * (u < U_CUFF)
    nmap[..., 1] += 0.18 * k * np.sign(vv - s0)
save_png(np.clip(nmap, 0, 1), os.path.join(OUT, 'T_Couro_Bracadeiras_Normal.png'), 'Non-Color')

mat = bpy.data.materials['M_Couro_Bracadeiras']; o.data.materials.clear(); o.data.materials.append(mat)
for n in ('PRE_Bracadeiras', 'T_Couro_Bracadeiras_Normal'):
    im = bpy.data.images.get(n)
    if im: im.reload()

# body morph: push the forearm skin 3 mm in under the cuff
sk = kb.get('Fit_Hands_Couro') or body.shape_key_add(name='Fit_Hands_Couro', from_mix=False)
co = rest.copy()
for side in ('l', 'r'):
    e, d, L, lat, b = frame(side)
    t = ((rest - e) @ d) / L
    rr = np.linalg.norm((rest - e) - np.outer((rest - e) @ d, d), axis=1)
    m = (rr < 0.09) & (t > T0 - 0.06) & (t < T1 + 0.06)
    wgt = np.clip(np.minimum(t - (T0 - 0.04), (T1 + 0.04) - t) / 0.03, 0, 1) * m
    co -= nrm * (0.003 * wgt)[:, None]
sk.data.foreach_set('co', co.ravel())
C.export_fbx(rig, [o], os.path.join(OUT, 'SKM_Couro_Bracadeiras.fbx'))
print('bracers', len(o.data.vertices), 'groups', len(o.vertex_groups))
