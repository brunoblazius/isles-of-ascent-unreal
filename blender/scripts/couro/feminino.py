# Female leather outfit: moves the four male pieces onto the female body (Personagem_F.blend).
# Each garment vertex follows the male skeleton to the female one (linear blend of bone rest matrices), then is
# corrected by how far the female skin is from the moved male skin under it, so it keeps the same clearance.
# The male body morphs Fit_Torso/Legs/Hands_Couro are carried over the same way; Fit_Feet_Couro follows the boot axis.
# Needs CL3_Torso_ColeteCouro, CL3_Pernas_Calca, CL4_Pes_Botas, CL3_Maos_Bracadeiras, BB2_Body, BB2_Rig appended.
import bpy, bmesh, numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from mathutils.kdtree import KDTree

# Number per piece = smoothing passes on the shift from his body to hers: the garment keeps its own shape and only
# takes her proportions (her skin relief is not copied; the Fit_* morphs tuck her skin under it instead).
PIECES = {'CL3_Torso_ColeteCouro': ('FCL_Torso_ColeteCouro', 300), 'CL3_Pernas_Calca': ('FCL_Pernas_CalcaCouro', 200),
          'CL4_Pes_Botas': ('FCL_Pes_BotasCouro', 8), 'CL3_Maos_Bracadeiras': ('FCL_Maos_BracadeirasCouro', 60)}
mr, fr = bpy.data.objects['BB2_Rig'], bpy.data.objects['F_Rig']
mbody, fbody = bpy.data.objects['BB2_Body'], bpy.data.objects['F_Body']
for r in (mr, fr):
    for pb in r.pose.bones: pb.matrix_basis.identity()
for b in (mbody, fbody):
    for k in b.data.shape_keys.key_blocks: k.value = 0
bpy.context.view_layer.update()
BONES = [b.name for b in mr.data.bones]
Mm = {b: np.array(mr.matrix_world @ mr.data.bones[b].matrix_local) for b in BONES}
Mf = {b: np.array(fr.matrix_world @ fr.data.bones[b].matrix_local) for b in BONES}
T_m2f = np.stack([Mf[b] @ np.linalg.inv(Mm[b]) for b in BONES])
T_f2m = np.stack([Mm[b] @ np.linalg.inv(Mf[b]) for b in BONES])

def weights(o):
    W = np.zeros((len(o.data.vertices), len(BONES)), np.float32)
    gi = {g.index: BONES.index(g.name) for g in o.vertex_groups if g.name in BONES}
    for v in o.data.vertices:
        for g in v.groups:
            if g.group in gi: W[v.index, gi[g.group]] += g.weight
    s = W.sum(1, keepdims=True); s[s == 0] = 1
    return W / s

def blend(P, W, T, vec=False):
    M = np.einsum('nb,bij->nij', W, T)
    h = np.concatenate([P, np.zeros((len(P), 1)) if vec else np.ones((len(P), 1))], 1)
    return np.einsum('nij,nj->ni', M, h)[:, :3]

def world_mesh(o):
    dg = bpy.context.evaluated_depsgraph_get()
    bm = bmesh.new(); bm.from_object(o, dg); bm.transform(o.matrix_world)
    t = BVHTree.FromBMesh(bm); bm.free(); return t

def neighbours(me):
    nb = [[] for _ in me.vertices]
    for e in me.edges:
        a, b = e.vertices; nb[a].append(b); nb[b].append(a)
    return nb

def smooth(F, nb, it):
    for _ in range(it):
        F = 0.5 * F + 0.5 * np.array([F[n].mean(0) if n else F[i] for i, n in enumerate(nb)])
    return F

MT, FT = world_mesh(mbody), world_mesh(fbody)

def fit_piece(src, dst_name, mode):
    old = bpy.data.objects.get(dst_name)
    if old: bpy.data.objects.remove(old)
    me = src.data.copy(); me.name = dst_name.replace('FCL_', 'SKM_Couro_F_')
    P = np.array([tuple(src.matrix_world @ v.co) for v in me.vertices])
    W = weights(src)
    ea, eb = [], []
    for e in me.edges:
        x, y = e.vertices; ea += [x, y]; eb += [y, x]
    ea = np.array(ea); eb = np.array(eb); deg = np.maximum(np.bincount(ea, minlength=len(P)), 1)[:, None]
    if mode >= 100:   # torso and trousers: a smooth skinning field keeps thin hems from being stretched
        cols = np.nonzero(W.sum(0) > 0)[0]; Wc = W[:, cols].astype(np.float64)
        for _ in range(mode):
            sm = np.zeros_like(Wc); np.add.at(sm, ea, Wc[eb]); Wc = 0.5 * Wc + 0.5 * sm / deg
        W = np.zeros_like(W); W[:, cols] = Wc
    Pr = blend(P, W, T_m2f)
    pm = np.zeros_like(P); nm = np.zeros_like(P)
    for i, p in enumerate(P):
        h = MT.find_nearest(Vector(p)); pm[i] = h[0]; nm[i] = h[1]
    d = ((P - pm) * nm).sum(1)
    pm2 = blend(pm, W, T_m2f); nm2 = blend(nm, W, T_m2f, vec=True)
    nm2 /= np.linalg.norm(nm2, axis=1, keepdims=True)
    pf = np.zeros_like(P); nf = np.zeros_like(P)
    for i, p in enumerate(pm2):
        h = FT.find_nearest(Vector(p)); pf[i] = h[0]; nf[i] = h[1]
    delta = (pf - pm2) + d[:, None] * (nf - nm2)
    L = np.linalg.norm(delta, axis=1); big = L > 0.06
    delta[big] *= (0.06 / L[big])[:, None]
    for _ in range(mode):
        sm = np.zeros_like(delta); np.add.at(sm, ea, delta[eb]); delta = 0.5 * delta + 0.5 * sm / deg
    Pn = Pr + delta
    for v, p in zip(me.vertices, Pn): v.co = p
    o = bpy.data.objects.new(dst_name, me); bpy.context.scene.collection.objects.link(o)
    o.parent = fr; o.matrix_parent_inverse = fr.matrix_world.inverted()
    o.matrix_world = o.matrix_world  # vertices are already world space with identity object transform
    for m in list(o.modifiers): o.modifiers.remove(m)
    o.vertex_groups.clear()
    for g in fbody.vertex_groups: o.vertex_groups.new(name=g.name)
    for x in bpy.context.selected_objects: x.select_set(False)
    o.select_set(True); bpy.context.view_layer.objects.active = o
    dt = o.modifiers.new('DT', 'DATA_TRANSFER'); dt.object = fbody; dt.use_vert_data = True
    dt.data_types_verts = {'VGROUP_WEIGHTS'}; dt.vert_mapping = 'POLYINTERP_NEAREST'
    bpy.ops.object.datalayout_transfer(modifier='DT'); bpy.ops.object.modifier_apply(modifier='DT')
    bpy.ops.object.vertex_group_normalize_all(lock_active=False)
    o.modifiers.new('Armature', 'ARMATURE').object = fr
    print(dst_name, len(me.vertices), 'max |delta|', round(float(L.max()), 3))
    return o

out = {dst: fit_piece(bpy.data.objects[src], dst, mode) for src, (dst, mode) in PIECES.items()}

# --- body morphs: carry the male deltas over ---
nF = len(fbody.data.vertices); nM = len(mbody.data.vertices)
def keyco(b, k, n):
    a = np.zeros(n * 3); b.data.shape_keys.key_blocks[k].data.foreach_get('co', a); return a.reshape(-1, 3)
FB = keyco(fbody, 'Basis', nF); MB = keyco(mbody, 'Basis', nM)
Fw = fbody.matrix_world; Mw = mbody.matrix_world
FBw = np.array([tuple(Fw @ Vector(p)) for p in FB]); MBw = np.array([tuple(Mw @ Vector(p)) for p in MB])
U = blend(FBw, weights(fbody), T_f2m)
kd = KDTree(nM)
for i, p in enumerate(MBw): kd.insert(Vector(p), i)
kd.balance()
idx = np.zeros((nF, 4), int); wt = np.zeros((nF, 4))
for i, p in enumerate(U):
    r = kd.find_n(Vector(p), 4)
    for j, (co, k, dist) in enumerate(r): idx[i, j] = k; wt[i, j] = 1 / (dist + 1e-4)
wt /= wt.sum(1, keepdims=True)
Mrot = np.array(Mw.to_3x3()); Frot_inv = np.array(Fw.to_3x3().inverted())
kbF = fbody.data.shape_keys.key_blocks
for k in ('Fit_Torso_Couro', 'Fit_Legs_Couro', 'Fit_Hands_Couro'):
    D = keyco(mbody, k, nM) - MB
    Dw = D @ Mrot.T
    Df = (Dw[idx] * wt[..., None]).sum(1) @ Frot_inv.T
    sk = kbF.get(k) or fbody.shape_key_add(name=k, from_mix=False)
    sk.data.foreach_set('co', (FB + Df).ravel())
    print(k, 'max', round(float(np.linalg.norm(Df, axis=1).max()), 4))

# feet: collapse to 5% around the female boot axis (see pes_morph.py)
bo = out['FCL_Pes_BotasCouro']
Pb = np.array([tuple(bo.matrix_world @ v.co) for v in bo.data.vertices])
new = FBw.copy()
for sx in (1, -1):
    S = Pb[Pb[:, 0] * sx > 0]; pts = []
    top = S[:, 2].max()
    for z0 in np.arange(top - 0.01, 0.10, -0.03):
        Tz = S[np.abs(S[:, 2] - z0) < 0.015]
        pts.append([(Tz[:, 0].min() + Tz[:, 0].max()) / 2, (Tz[:, 1].min() + Tz[:, 1].max()) / 2, z0])
    F = S[S[:, 2] < 0.09]
    for y0 in np.arange(F[:, 1].max() - 0.04, F[:, 1].min() + 0.04, -0.025):
        Tz = F[np.abs(F[:, 1] - y0) < 0.0125]
        pts.append([(Tz[:, 0].min() + Tz[:, 0].max()) / 2, y0, (Tz[:, 2].min() + Tz[:, 2].max()) / 2])
    poly = np.array(pts)
    zc = top + 0.015
    sel = (FBw[:, 2] < zc + 0.04) & (FBw[:, 0] * sx > 0.02)
    Q = FBw[sel]; core = np.zeros_like(Q); dmin = np.full(len(Q), 1e9)
    for a, b in zip(poly[:-1], poly[1:]):
        dd_ = b - a; t = np.clip(((Q - a) @ dd_) / (dd_ @ dd_ + 1e-12), 0, 1); c = a + t[:, None] * dd_
        dd = np.linalg.norm(Q - c, axis=1); m = dd < dmin; dmin[m] = dd[m]; core[m] = c[m]
    w = np.clip((zc - Q[:, 2]) / 0.05, 0, 1); kk = 1 - 0.95 * w
    new[np.nonzero(sel)[0]] = (core + (Q - core) * kk[:, None]) * w[:, None] + Q * (1 - w[:, None])
Df = (new - FBw) @ Frot_inv.T
sk = kbF.get('Fit_Feet_Couro') or fbody.shape_key_add(name='Fit_Feet_Couro', from_mix=False)
sk.data.foreach_set('co', (FB + Df).ravel())
print('boot top', round(float(Pb[:, 2].max()), 3))

# --- vest and shirt on her torso -------------------------------------------------------------
# The torso piece holds two shells: the shirt (blue) and the vest (brown). On her body the shirt could come
# through the vest, and the vest kept the male chest and abdomen muscles (geometry copied from the male fit).
fbm = bpy.data.objects['F_Body']
for k in fbm.data.shape_keys.key_blocks: k.value = 0
bpy.context.view_layer.update(); dg = bpy.context.evaluated_depsgraph_get()
bmb = bmesh.new(); bmb.from_object(fbm, dg); bmb.transform(fbm.matrix_world); BT = BVHTree.FromBMesh(bmb); bmb.free()
to = out['FCL_Torso_ColeteCouro']; tm = to.data
bm = bmesh.new(); bm.from_mesh(tm); bm.verts.ensure_lookup_table()
lab = np.full(len(bm.verts), -1); cid = 0
for v in bm.verts:
    if lab[v.index] >= 0: continue
    st = [v]; lab[v.index] = cid
    while st:
        x = st.pop()
        for e in x.link_edges:
            w = e.other_vert(x)
            if lab[w.index] < 0: lab[w.index] = cid; st.append(w)
    cid += 1
boundary = np.array([v.is_boundary for v in bm.verts]); bm.free()
im = bpy.data.images['PRE_Colete']; IW, IH = im.size; px = np.array(im.pixels[:], np.float32).reshape(IH, IW, 4)
uvd = tm.uv_layers.active.data; col = np.zeros((len(tm.vertices), 3)); cnt = np.zeros(len(tm.vertices))
for l in tm.loops:
    u, v = uvd[l.index].uv; col[l.vertex_index] += px[min(IH-1, int(v*IH)), min(IW-1, int(u*IW)), :3]; cnt[l.vertex_index] += 1
col /= np.maximum(cnt, 1)[:, None]
blue = [c for c in range(cid) if ((col[lab == c, 2] - col[lab == c, 0]) > 0.05).mean() > 0.5]
VEST = np.isin(lab, [c for c in range(cid) if c not in blue]); SHIRT = ~VEST
P = np.array([tuple(v.co) for v in tm.vertices])
ea = []; eb = []
for e in tm.edges:
    a, b = e.vertices; ea += [a, b]; eb += [b, a]
ea = np.array(ea); eb = np.array(eb); deg = np.bincount(ea, minlength=len(P)).astype(float)
def lapf(f, it, mask=None):
    f = f.copy()
    for _ in range(it):
        s = np.zeros_like(f); np.add.at(s, ea, f[eb])
        g = 0.5 * f + 0.5 * (s / np.maximum(deg, 1)[(...,) + (None,) * (f.ndim - 1)])
        f = g if mask is None else np.where(mask[(...,) + (None,) * (f.ndim - 1)], g, f)
    return f
# 0) where her body is fuller than his (chest, hips) the smoothed garment can sit in her skin: lift it to a minimum
#    clearance over her skin (shirt 3 mm, vest 8 mm, trousers 3 mm), spread so the lift has no edges
def lift(Pg, mask, clear, ea_, eb_, deg_, it=25):
    # the pieces are two-layer shells: the lift is spread in space (1.5 cm), not along the mesh, so the inner
    # and outer layer of a spot rise together and keep their order
    idx_ = np.nonzero(mask)[0]
    Hn = np.zeros((len(Pg), 3)); Nn_ = np.zeros((len(Pg), 3))
    for i in idx_:
        h = BT.find_nearest(Vector(Pg[i])); Hn[i] = h[0]; Nn_[i] = h[1]
    o_ = ((Pg - Hn) * Nn_).sum(1)
    L0 = np.where(mask, np.maximum(clear - o_, 0), 0)
    kd_ = KDTree(len(idx_))
    for j, i in enumerate(idx_): kd_.insert(Vector(Pg[i]), j)
    kd_.balance()
    L_ = L0.copy()
    for i in idx_[L0[idx_] > 0]:
        for co, j, dist in kd_.find_range(Vector(Pg[i]), 0.015):
            k = idx_[j]; L_[k] = max(L_[k], L0[i] * (1 - dist / 0.015) ** 0.5)
    for _ in range(it):
        sm = np.zeros_like(L_); np.add.at(sm, ea_, L_[eb_]); L_ = np.where(mask, np.maximum(L_, 0.5 * L_ + 0.5 * sm / deg_), 0)
    return Pg + Nn_ * L_[:, None], L_
P, Ls = lift(P, SHIRT, 0.003, ea, eb, np.maximum(deg, 1))
P, Lv = lift(P, VEST, 0.008, ea, eb, np.maximum(deg, 1))
print('lift shirt', round(float(Ls.max()), 4), 'vest', round(float(Lv.max()), 4))
# 1) vest: optional band-stop on its height over her skin (off: the heavy shift smoothing already keeps his clean vest)
BANDSTOP = False
vi = np.nonzero(VEST)[0]
Hs = np.zeros((len(P), 3)); Ns = np.zeros((len(P), 3))
for i in range(len(P)):
    h = BT.find_nearest(Vector(P[i])); Hs[i] = h[0]; Ns[i] = h[1]
off = ((P - Hs) * Ns).sum(1)
newo = off
if BANDSTOP:
    newo = off - lapf(off, 15, VEST) + lapf(off, 600, VEST)
    w = np.clip(lapf(boundary.astype(float), 40, VEST) * 4, 0, 1)
    newo = newo * (1 - w) + off * w
    P[VEST] += Ns[VEST] * (newo - off)[VEST, None]
# 2) shirt: wherever the vest covers it, keep it 4 mm under the vest
vset = set(vi.tolist())
VT = BVHTree.FromPolygons([tuple(p) for p in P], [tuple(p.vertices) for p in tm.polygons if p.vertices[0] in vset])
D = np.zeros_like(P)
for i in np.nonzero(SHIRT)[0]:
    p = Vector(P[i]); h = BT.find_nearest(p); o_ = p - h[0]
    if o_.length < 1e-6: o_ = h[1]
    o_.normalize()
    a = VT.ray_cast(h[0] + o_ * 0.001, o_, 0.08)
    if a[0] is None: continue
    tgt = (a[0] - h[0]).dot(o_) - 0.004; ds = (p - h[0]).dot(o_)
    if ds > tgt: D[i] = np.array(o_ * (max(tgt, 0.001) - ds))
# spread the dents so the shirt below the hem does not crease
for _ in range(10):
    s = np.zeros_like(D); np.add.at(s, ea, D[eb]); m = s / np.maximum(deg, 1)[:, None]
    big = np.linalg.norm(m, axis=1) > np.linalg.norm(D, axis=1)
    D = np.where((SHIRT & big)[:, None], 0.5 * D + 0.5 * m, D)
P[SHIRT] += D[SHIRT]
for v, p in zip(tm.vertices, P): v.co = p
tm.update()
print('vest band-stop max', round(float(np.abs(newo - off)[VEST].max()), 4), 'shirt pushed', int((np.linalg.norm(D, axis=1) > 1e-5).sum()))
# 3) her vest material uses textures with the muscle shading filtered out (T_Couro_F_Colete_*: colour and normal
#    minus a 6 px blur plus a 50 px blur, vest texels only). Made once in Blender; reused here.
mf = bpy.data.materials.get('M_Couro_F_Colete')
if mf: tm.materials.clear(); tm.materials.append(mf)
for k in ('Fit_Torso_Couro', 'Fit_Legs_Couro', 'Fit_Feet_Couro', 'Fit_Hands_Couro'): fbm.data.shape_keys.key_blocks[k].value = 1

pg = out['FCL_Pernas_CalcaCouro']; pm_ = pg.data
PP = np.array([tuple(v.co) for v in pm_.vertices])
pa, pb = [], []
for e in pm_.edges:
    x, y = e.vertices; pa += [x, y]; pb += [y, x]
pa = np.array(pa); pb = np.array(pb); pdeg = np.maximum(np.bincount(pa, minlength=len(PP)), 1).astype(float)
PP, Lp = lift(PP, np.ones(len(PP), bool), 0.003, pa, pb, pdeg)
for v, p_ in zip(pm_.vertices, PP): v.co = p_
pm_.update(); print('lift trousers', round(float(Lp.max()), 4))
# --- her own Fit_Torso/Legs/Hands_Couro: skin that a garment covers goes 4 mm inside it ------------------------
for k in fbm.data.shape_keys.key_blocks: k.value = 0
bpy.context.view_layer.update()
BN = np.array([tuple(Fw.to_3x3() @ v.normal) for v in fbody.data.vertices]); BN /= np.linalg.norm(BN, axis=1, keepdims=True)
for key, gname in (('Fit_Torso_Couro', 'FCL_Torso_ColeteCouro'), ('Fit_Legs_Couro', 'FCL_Pernas_CalcaCouro'),
                   ('Fit_Hands_Couro', 'FCL_Maos_BracadeirasCouro')):
    g = out[gname]; GT = world_mesh(g)
    new = FBw.copy(); n_ = 0
    for i in range(nF):
        p = Vector(FBw[i]); nn = Vector(BN[i])
        h = GT.ray_cast(p - nn * 0.03, nn, 0.07)
        if h[0] is None: continue
        s_ = (h[0] - p).dot(nn)
        if s_ < 0.004: new[i] = np.array(h[0] - nn * 0.004); n_ += 1
    D_ = (new - FBw) @ Frot_inv.T
    kbF[key].data.foreach_set('co', (FB + D_).ravel())
    print(key, 'skin moved', n_)
for k in ('Fit_Torso_Couro', 'Fit_Legs_Couro', 'Fit_Feet_Couro', 'Fit_Hands_Couro'): kbF[k].value = 1
