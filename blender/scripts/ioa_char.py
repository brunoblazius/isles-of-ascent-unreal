"""Character pipeline helpers for Isles of Ascent (run inside Blender).

Meshy A-pose body -> UE5 Manny skeleton (with root) -> weights -> FBX for Unreal.
Usage from the Blender MCP:
    import importlib, sys; sys.path.append(r'<repo>/blender/scripts'); import ioa_char; importlib.reload(ioa_char)
"""
import bpy
import bmesh
import numpy as np
from mathutils import Vector, Matrix

V = lambda *a: Vector(a)


def _ss(a, b, x):
    x = np.clip((x - a) / (b - a), 0, 1)
    return x * x * (3 - 2 * x)


# ---------------------------------------------------------------- measuring

def section(obj, co, no, minn=8):
    """Cross-section loops of obj's mesh with a plane -> [(centroid, min, max)] sorted by x."""
    base = bmesh.new()
    base.from_mesh(obj.data)
    r = bmesh.ops.bisect_plane(base, geom=base.verts[:] + base.edges[:] + base.faces[:], plane_co=co, plane_no=no)
    edges = [e for e in r['geom_cut'] if isinstance(e, bmesh.types.BMEdge)]
    par = {}

    def f(a):
        while par.get(a, a) != a:
            a = par[a]
        return a
    vs = {}
    for e in edges:
        a, b = e.verts
        vs[a.index] = a.co.copy()
        vs[b.index] = b.co.copy()
        ra, rb = f(a.index), f(b.index)
        if ra != rb:
            par[ra] = rb
    groups = {}
    for i, c in vs.items():
        groups.setdefault(f(i), []).append(c)
    out = []
    for pts in groups.values():
        if len(pts) < minn:
            continue
        a = np.array([tuple(c) for c in pts])
        out.append((a.mean(0), a.min(0), a.max(0)))
    base.free()
    return sorted(out, key=lambda t: t[0][0])


def torso_y(obj, z):
    """Centroid y of the widest loop near x=0 at height z."""
    s = [x for x in section(obj, V(0, 0, z), V(0, 0, 1)) if abs(x[0][0]) < 0.05]
    return float(max(s, key=lambda x: x[2][0] - x[1][0])[0][1]) if s else 0.0


def print_sections(obj, z0, z1, step=0.04):
    for z in np.arange(z0, z1, step):
        s = section(obj, V(0, 0, z), V(0, 0, 1))
        print(round(z, 2), ' | '.join(f"({c[0]:.3f},{c[1]:.3f}) w{mx[0]-mn[0]:.3f} d{mx[1]-mn[1]:.3f}" for c, mn, mx in s))


def fit_fingers(obj, wrist, finger_lines, knuckle_back=0.02, tip_in=0.006):
    """finger_lines: {name: (p_after_split, p_further)} for the LEFT hand (+x).
    Vertices past the splits are assigned to the nearest line; returns {name: [01, 02, 03, tip]}."""
    co = np.array([tuple(v.co) for v in obj.data.vertices])
    w = np.array(wrist)
    h = co[(co[:, 0] > w[0] - 0.08) & (co[:, 2] < w[2] + 0.02)]
    lines = {n: (np.array(a), np.array(b)) for n, (a, b) in finger_lines.items()}
    zsplit = max(a[2] for a, _ in lines.values()) + 0.005
    xs = min(a[0] for a, _ in lines.values()) - 0.012
    fs = h[(h[:, 2] < zsplit) & (h[:, 0] > xs)]
    dist = []
    for a, b in lines.values():
        d = (b - a) / np.linalg.norm(b - a)
        r = fs - a
        dist.append(np.linalg.norm(r - np.outer(r @ d, d), axis=1))
    lab = np.argmin(np.array(dist), axis=0)
    out = {}
    for i, (n, (a, b)) in enumerate(lines.items()):
        d = (b - a) / np.linalg.norm(b - a)
        f = fs[lab == i]
        tip = a + d * ((f - a) @ d).max()
        k01 = a - d * knuckle_back
        tipin = tip - d * tip_in
        out[n] = [Vector(k01), Vector(k01 + 0.45 * (tipin - k01)), Vector(k01 + 0.73 * (tipin - k01)), Vector(tipin)]
    return out


# ---------------------------------------------------------------- rig

def ensure_root(rig):
    """Manny rigs imported without the UE root bone: add 'root' at origin and parent the top bones to it."""
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode='EDIT')
    eb = rig.data.edit_bones
    if 'root' not in eb:
        r = eb.new('root')
        r.head = (0, 0, 0)
        r.tail = (0, 10, 0)  # rig space is cm (object scale 0.01); +Y like UE-imported bones
        r.roll = 0
        for b in eb:
            if b.parent is None and b.name != 'root':
                b.parent = r
                b.use_connect = False
    bpy.ops.object.mode_set(mode='OBJECT')


def build_rig(src_rig, name, P):
    """Copy src_rig (Manny) and move its joints to P {bone: world Vector}; bone frames rotate with the limb."""
    old = bpy.data.objects.get(name)
    if old:
        bpy.data.objects.remove(old)
    rig = src_rig.copy()
    rig.data = src_rig.data.copy()
    rig.name = name
    rig.data.name = name
    bpy.context.scene.collection.objects.link(rig)
    rig.hide_set(False)
    for pb in rig.pose.bones:
        pb.matrix_basis = Matrix()
    ensure_root(rig)
    MW = rig.matrix_world
    MI = MW.inverted()
    OH = {b.name: MW @ b.head_local for b in rig.data.bones}
    children = {b.name: [c.name for c in b.children] for b in rig.data.bones}
    parent = {b.name: (b.parent.name if b.parent else None) for b in rig.data.bones}

    def rmin(a, b):
        return a.rotation_difference(b).to_matrix()

    def frame(d, s):
        d = d.normalized()
        s = (s - d * s.dot(d)).normalized()
        return Matrix((d, s, d.cross(s))).transposed()

    aim = {}
    for s in 'lr':
        aim.update({f'clavicle_{s}': f'upperarm_{s}', f'upperarm_{s}': f'lowerarm_{s}', f'lowerarm_{s}': f'hand_{s}',
                    f'thigh_{s}': f'calf_{s}', f'calf_{s}': f'foot_{s}', f'foot_{s}': f'ball_{s}',
                    f'thumb_01_{s}': f'thumb_02_{s}', f'thumb_02_{s}': f'thumb_03_{s}'})
        for f in ('index', 'middle', 'ring', 'pinky'):
            aim[f'{f}_metacarpal_{s}'] = f'{f}_01_{s}'
            aim[f'{f}_01_{s}'] = f'{f}_02_{s}'
            aim[f'{f}_02_{s}'] = f'{f}_03_{s}'
    spine = ['pelvis', 'spine_01', 'spine_02', 'spine_03', 'spine_04', 'spine_05', 'neck_01', 'neck_02', 'head']
    for a, b in zip(spine, spine[1:]):
        aim[a] = b
    order = []

    def walk(n):
        order.append(n)
        for c in children[n]:
            walk(c)
    for b in rig.data.bones:
        if b.parent is None:
            walk(b.name)
    hs = {s: (OH[f'middle_01_{s}'] - OH[f'hand_{s}']).length for s in 'lr'}
    NH, R = {}, {}
    for n in order:
        p = parent[n]
        Rp = R[p] if p else Matrix.Identity(3)
        side = n[-1] if n[-2:] in ('_l', '_r') else None
        if n in P:
            NH[n] = P[n].copy()
        elif 'twist' in n or n.startswith('ik_') or n in ('center_of_mass', 'interaction', 'root'):
            NH[n] = None
        elif 'metacarpal' in n or n.startswith('thumb_01'):
            k = (P[f'middle_01_{side}'] - P[f'hand_{side}']).length / hs[side]
            NH[n] = NH[p] + R[p] @ (OH[n] - OH[p]) * k
        else:
            NH[n] = (NH[p] + Rp @ (OH[n] - OH[p])) if p else OH[n].copy()
        if NH[n] is None:
            R[n] = Rp
            continue
        if n.startswith('hand_'):
            od = OH[f'middle_01_{side}'] - OH[n]
            nd = P[f'middle_01_{side}'] - P[n]
            os_ = OH[f'pinky_01_{side}'] - OH[f'index_01_{side}']
            ns = P[f'pinky_01_{side}'] - P[f'index_01_{side}']
            R[n] = frame(nd, ns) @ frame(od, os_).transposed()
        elif n in aim:
            c = aim[n]
            R[n] = rmin(Rp @ (OH[c] - OH[n]), P[c] - NH[n]) @ Rp
        elif any(n.startswith(f) for f in ('index_03', 'middle_03', 'ring_03', 'pinky_03', 'thumb_03')):
            f = n.split('_')[0]
            R[n] = rmin(Rp @ (OH[n] - OH[p]), P[f'{f}_tip_{side}'] - NH[n]) @ Rp
        else:
            R[n] = Rp
    for n in order:
        if NH[n] is not None:
            continue
        p = parent[n]
        if 'twist' in n:
            side = n[-1]
            base = n.split('_twist')[0] + '_' + side
            nxt = aim[base]
            a0, b0 = OH[base], OH[nxt]
            t = (OH[n] - a0).dot(b0 - a0) / (b0 - a0).length_squared
            NH[n] = NH[base].lerp(P[nxt], t)
        elif n in ('ik_foot_l', 'ik_foot_r'):
            NH[n] = NH['foot_' + n[-1]].copy()
        elif n in ('ik_hand_l', 'ik_hand_r'):
            NH[n] = NH['hand_' + n[-1]].copy()
        elif n == 'ik_hand_gun':
            NH[n] = NH['hand_r'].copy()
        elif n == 'center_of_mass':
            NH[n] = NH['pelvis'].copy()
        else:
            NH[n] = OH[n].copy()
        R[n] = Matrix.Identity(3) if (n.startswith('ik_') or n in ('root', 'interaction', 'center_of_mass')) else R[p]
    bpy.context.view_layer.objects.active = rig
    for x in bpy.data.objects:
        x.select_set(False)
    rig.select_set(True)
    bpy.ops.object.mode_set(mode='EDIT')
    eb = rig.data.edit_bones
    for b in eb:
        b.use_connect = False
    oldm = {b.name: b.matrix.copy() for b in eb}
    for n in order:
        nm = (R[n] @ oldm[n].to_3x3()).to_4x4()
        nm.translation = MI @ NH[n]
        eb[n].matrix = nm
    bpy.ops.object.mode_set(mode='OBJECT')
    rig.show_in_front = True
    rig.data.display_type = 'STICK'
    return rig


# ---------------------------------------------------------------- weights

def weight_body(body, rig, P, tmp_name):
    """Heat weights on a temp rig whose bones point along the limbs; groups keep the UE names."""
    MW = rig.matrix_world
    H = {b.name: MW @ b.head_local for b in rig.data.bones}
    deform = [b.name for b in rig.data.bones
              if not (b.name.startswith('ik_') or b.name in ('root', 'center_of_mass', 'interaction'))]
    segs = {}

    def split(base, nxt_pt, side):
        tw = [n for n in deform if n.startswith(base.rsplit('_', 1)[0] + '_twist') and n.endswith('_' + side)]
        a, d = H[base], nxt_pt - H[base]
        items = sorted([(0.0, base)] + [((H[t] - a).dot(d) / d.length_squared, t) for t in tw])
        for i, (t, n) in enumerate(items):
            t2 = items[i + 1][0] if i + 1 < len(items) else 1.0
            segs[n] = (a + d * t, a + d * t2)
    for s in 'lr':
        split(f'upperarm_{s}', H[f'lowerarm_{s}'], s)
        split(f'lowerarm_{s}', H[f'hand_{s}'], s)
        split(f'thigh_{s}', H[f'calf_{s}'], s)
        split(f'calf_{s}', H[f'foot_{s}'], s)
        segs[f'clavicle_{s}'] = (H[f'clavicle_{s}'], H[f'upperarm_{s}'])
        segs[f'hand_{s}'] = (H[f'hand_{s}'], H[f'middle_metacarpal_{s}'].lerp(H[f'middle_01_{s}'], 0.3))
        segs[f'foot_{s}'] = (H[f'foot_{s}'], H[f'ball_{s}'])
        segs[f'ball_{s}'] = (H[f'ball_{s}'], H[f'ball_{s}'] + V(0, -0.07, 0))
        for f in ('index', 'middle', 'ring', 'pinky', 'thumb'):
            if f != 'thumb':
                segs[f'{f}_metacarpal_{s}'] = (H[f'{f}_metacarpal_{s}'], H[f'{f}_01_{s}'])
            segs[f'{f}_01_{s}'] = (H[f'{f}_01_{s}'], H[f'{f}_02_{s}'])
            segs[f'{f}_02_{s}'] = (H[f'{f}_02_{s}'], H[f'{f}_03_{s}'])
            segs[f'{f}_03_{s}'] = (H[f'{f}_03_{s}'], P[f'{f}_tip_{s}'])
    sp = ['pelvis', 'spine_01', 'spine_02', 'spine_03', 'spine_04', 'spine_05', 'neck_01', 'neck_02', 'head']
    for a, b in zip(sp, sp[1:]):
        segs[a] = (H[a], H[b])
    segs['head'] = (H['head'], V(0, H['head'].y, P['head_top'].z))
    t = bpy.data.objects.get(tmp_name)
    if t:
        bpy.data.objects.remove(t)
    arm = bpy.data.armatures.new(tmp_name)
    t = bpy.data.objects.new(tmp_name, arm)
    bpy.context.scene.collection.objects.link(t)
    bpy.context.view_layer.objects.active = t
    for x in bpy.data.objects:
        x.select_set(False)
    t.select_set(True)
    bpy.ops.object.mode_set(mode='EDIT')
    for n, (a, b) in segs.items():
        e = arm.edit_bones.new(n)
        e.head = a
        e.tail = b if (b - a).length > 1e-4 else a + V(0, 0, 0.01)
    for n in segs:
        p = rig.data.bones[n].parent
        while p and p.name not in segs:
            p = p.parent
        if p:
            arm.edit_bones[n].parent = arm.edit_bones[p.name]
    bpy.ops.object.mode_set(mode='OBJECT')
    body.vertex_groups.clear()
    body.modifiers.clear()
    body.parent = None
    heat_weights_scaled(body, t)
    # rebind to the real rig
    body.modifiers.clear()
    body.parent = rig
    body.matrix_parent_inverse = rig.matrix_world.inverted()
    m = body.modifiers.new('Armature', 'ARMATURE')
    m.object = rig
    t.hide_set(True)
    return t


def heat_weights_scaled(body, tmp, factor=10.0):
    """Bone-heat weights computed on 10x copies (heat fails on small Meshy meshes), copied back by vertex index."""
    bc = body.copy()
    bc.data = body.data.copy()
    tc = tmp.copy()
    tc.data = tmp.data.copy()
    for x in (bc, tc):
        bpy.context.scene.collection.objects.link(x)
        x.hide_set(False)
    bc.parent = None
    bc.modifiers.clear()
    bc.vertex_groups.clear()
    if bc.data.shape_keys:
        bc.shape_key_clear()
    bc.matrix_world = body.matrix_world.copy()
    for x in (bc, tc):
        x.scale = (x.scale[0] * factor, x.scale[1] * factor, x.scale[2] * factor)
        x.location = x.location * factor
    for x in bpy.data.objects:
        x.select_set(False)
    bc.select_set(True)
    tc.select_set(True)
    bpy.context.view_layer.objects.active = tc
    bpy.ops.object.parent_set(type='ARMATURE_AUTO')
    names = [g.name for g in bc.vertex_groups]
    W = np.zeros((len(bc.data.vertices), len(names)))
    for v in bc.data.vertices:
        for g in v.groups:
            W[v.index, g.group] = g.weight
    bpy.data.objects.remove(bc)
    bpy.data.objects.remove(tc)
    body.vertex_groups.clear()
    for nm in names:
        body.vertex_groups.new(name=nm)
    write_weights(body, W, {nm: i for i, nm in enumerate(names)})
    return int((W.sum(1) < 1e-4).sum())


def legs_procedural(body, tmp, z_pelvis=(0.72, 0.88), max_x=0.25, z_top=0.95, feet=(0.11, 0.16), sigma=0.025, fade=0.0):
    """Partition legs/hips along the bone axes (heat weighting fails on loose cloth)."""
    # fade > 0 blends back into the heat weights over that height below z_top (no seam at the waist).
    o = body
    TW = tmp.matrix_world
    co = np.array([tuple(v.co) for v in o.data.vertices])
    n = len(co)

    def leg(s):
        names = [f'thigh_{s}', f'thigh_twist_01_{s}', f'thigh_twist_02_{s}', f'calf_{s}', f'calf_twist_01_{s}', f'calf_twist_02_{s}']
        W = {}
        for nm in names:
            b = tmp.data.bones[nm]
            h = np.array(TW @ b.head_local)
            tl = np.array(TW @ b.tail_local)
            d = tl - h
            L = np.linalg.norm(d)
            a = (co - h) @ (d / L)
            W[nm] = np.exp(-(np.maximum(np.maximum(-a, a - L), 0) / sigma) ** 2)
        S = sum(W.values()) + 1e-9
        return {k: v / S for k, v in W.items()}
    WL, WR = leg('l'), leg('r')
    x, z = co[:, 0], co[:, 2]
    side = _ss(-0.025, 0.025, x)
    pel = _ss(z_pelvis[0], z_pelvis[1], z)
    f = np.where((np.abs(x) < max_x) & (z < z_top), _ss(feet[0], feet[1], z), 0.0)
    if fade > 0:
        f *= 1 - _ss(z_top - fade, z_top, z)
    new = {k: v * side * (1 - pel) for k, v in WL.items()}
    new.update({k: v * (1 - side) * (1 - pel) for k, v in WR.items()})
    new['pelvis'] = pel
    groups = {g.name: g.index for g in o.vertex_groups}
    old = np.zeros((n, len(groups)))
    for v in o.data.vertices:
        for g in v.groups:
            old[v.index, g.group] = g.weight
    final = old * (1 - f)[:, None]
    for k, v in new.items():
        final[:, groups[k]] += v * f
    final /= final.sum(1, keepdims=True) + 1e-9
    write_weights(o, final, groups)


def write_weights(o, W, groups):
    for nm, gi in groups.items():
        vg = o.vertex_groups[nm]
        col = W[:, gi]
        vg.remove([int(i) for i in np.nonzero(col <= 1e-4)[0]])
        for i in np.nonzero(col > 1e-4)[0]:
            vg.add([int(i)], float(col[i]), 'REPLACE')


# ---------------------------------------------------------------- export

def export_fbx(rig, meshes, path):
    for x in bpy.data.objects:
        x.select_set(False)
    # hidden objects are skipped by use_selection: an invisible rig exports an unskinned mesh
    rig.hide_set(False)
    rig.hide_viewport = False
    for m in meshes:
        m.hide_set(False)
        m.hide_viewport = False
    rig.select_set(True)
    for m in meshes:
        m.select_set(True)
    bpy.context.view_layer.objects.active = rig
    for pb in rig.pose.bones:
        pb.matrix_basis = Matrix()
    old = rig.name
    rig.name = 'Armature'   # UE skips a node named Armature, so 'root' stays the top bone
    try:
        bpy.ops.export_scene.fbx(filepath=path, use_selection=True, object_types={'ARMATURE', 'MESH'},
                                 add_leaf_bones=False, bake_anim=False, mesh_smooth_type='FACE',
                                 path_mode='COPY', embed_textures=False, apply_unit_scale=True)
    finally:
        rig.name = old


# ---------------------------------------------------------------- garments

def eval_coords(o):
    dg = bpy.context.evaluated_depsgraph_get()
    ev = o.evaluated_get(dg)
    me = ev.to_mesh()
    a = np.array([tuple(v.co) for v in me.vertices])
    ev.to_mesh_clear()
    return a


def vert_neighbors(o):
    bm = bmesh.new()
    bm.from_mesh(o.data)
    bm.verts.ensure_lookup_table()
    nbr = [np.array([e.other_vert(v).index for e in v.link_edges]) for v in bm.verts]
    bm.free()
    return nbr


def face_base_colors(o):
    """Base-colour texture sample at each face's UV centre -> (colors Nx3, centers Nx3)."""
    me = o.data
    mat = me.materials[0]
    img = None
    for n in mat.node_tree.nodes:
        if n.type == 'TEX_IMAGE':
            for out in n.outputs:
                for lk in out.links:
                    if lk.to_node.type == 'BSDF_PRINCIPLED' and lk.to_socket.name == 'Base Color':
                        img = n.image
    W, H = img.size
    px = np.array(img.pixels[:]).reshape(H, W, 4)
    uv = me.uv_layers.active.data
    nf = len(me.polygons)
    cuv = np.zeros((nf, 2))
    cz = np.zeros((nf, 3))
    for p in me.polygons:
        cuv[p.index] = np.mean([uv[l].uv for l in p.loop_indices], axis=0)
        cz[p.index] = p.center
    col = px[np.clip((cuv[:, 1] % 1 * H).astype(int), 0, H - 1), np.clip((cuv[:, 0] % 1 * W).astype(int), 0, W - 1), :3]
    return col, cz


def smooth_labels(o, L, iterations=8, nlab=None):
    bm = bmesh.new()
    bm.from_mesh(o.data)
    bm.faces.ensure_lookup_table()
    nb = [[e.index for ed in f.edges for e in ed.link_faces if e.index != f.index] for f in bm.faces]
    bm.free()
    nlab = nlab or int(L.max()) + 1
    for _ in range(iterations):
        L = np.array([np.argmax(np.bincount(L[ns + [i]], minlength=nlab)) for i, ns in enumerate(nb)])
    return L


def extract_garment(src_body, labels, label, name):
    """Copy of src_body keeping only faces with labels == label (keeps weights + armature modifier)."""
    old = bpy.data.objects.get(name)
    if old:
        bpy.data.objects.remove(old)
    g = src_body.copy()
    g.data = src_body.data.copy()
    g.name = g.data.name = name
    bpy.context.scene.collection.objects.link(g)
    bm = bmesh.new()
    bm.from_mesh(g.data)
    bm.faces.ensure_lookup_table()
    bmesh.ops.delete(bm, geom=[f for f in bm.faces if labels[f.index] != label], context='FACES')
    bm.to_mesh(g.data)
    bm.free()
    return g


def bake_to_rig_space(g, src_rig, dst_rig):
    """Pose src_rig into dst_rig's rest, apply the garment's armature, freeze it in dst proportions."""
    for pb in dst_rig.pose.bones:
        pb.matrix_basis = Matrix()
    order = []

    def walk(b):
        order.append(b.name)
        for c in b.children:
            walk(c)
    for b in src_rig.data.bones:
        if b.parent is None:
            walk(b)
    for n in order:
        if n in dst_rig.data.bones:
            src_rig.pose.bones[n].matrix = src_rig.matrix_world.inverted() @ dst_rig.matrix_world @ dst_rig.data.bones[n].matrix_local
            bpy.context.view_layer.update()
    for x in bpy.data.objects:
        x.select_set(False)
    g.hide_set(False)
    g.select_set(True)
    bpy.context.view_layer.objects.active = g
    for m in list(g.modifiers):
        bpy.ops.object.modifier_apply(modifier=m.name)
    mw = g.matrix_world.copy()
    g.parent = None
    g.matrix_world = mw
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    g.vertex_groups.clear()
    for pb in src_rig.pose.bones:
        pb.matrix_basis = Matrix()


def clean_garment(g, edge_factor=3.5, min_island=40):
    """Remove stretched strand faces and tiny islands left by colour segmentation."""
    bm = bmesh.new()
    bm.from_mesh(g.data)
    lim = np.median([e.calc_length() for e in bm.edges]) * edge_factor
    bad = [f for f in bm.faces if any(e.calc_length() > lim for e in f.edges)]
    bmesh.ops.delete(bm, geom=bad, context='FACES')
    visited, small = set(), []
    for f in bm.faces:
        if f in visited:
            continue
        stack, isl = [f], []
        visited.add(f)
        while stack:
            x = stack.pop()
            isl.append(x)
            for e in x.edges:
                for y in e.link_faces:
                    if y not in visited:
                        visited.add(y)
                        stack.append(y)
        if len(isl) < min_island:
            small += isl
    bmesh.ops.delete(bm, geom=small, context='FACES')
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context='VERTS')
    bm.to_mesh(g.data)
    bm.free()
    return len(bad), len(small)


def make_cloth_envelope(body, name, iterations=5, smooth=12, gap=0.004):
    """Smoothed copy of the body that never goes inside it: fills muscle grooves so cloth drapes."""
    old = bpy.data.objects.get(name)
    if old:
        bpy.data.objects.remove(old)
    px = body.copy()
    px.data = body.data.copy()
    px.name = name
    bpy.context.scene.collection.objects.link(px)
    mw = body.matrix_world.copy()
    px.parent = None
    px.modifiers.clear()
    px.matrix_world = mw
    if px.data.shape_keys:
        px.shape_key_clear()
    for _ in range(iterations):
        m = px.modifiers.new('sm', 'SMOOTH')
        m.factor = 1.0
        m.iterations = smooth
        m2 = px.modifiers.new('sw', 'SHRINKWRAP')
        m2.target = body
        m2.wrap_method = 'NEAREST_SURFACEPOINT'
        m2.wrap_mode = 'ABOVE_SURFACE'
        m2.offset = gap
        P = eval_coords(px)
        px.modifiers.clear()
        px.data.vertices.foreach_set('co', P.ravel())
        px.data.update()
    px.hide_set(True)
    return px


def girth_fit(g, target, tmp, bones, gap=0.01, nbins=8, smooth=10, smax=1.6):
    """Scale each band of the garment radially around its nearest bone so its tightest point sits gap outside target."""
    from mathutils.bvhtree import BVHTree
    bvh = BVHTree.FromObject(target, bpy.context.evaluated_depsgraph_get())
    TW = tmp.matrix_world
    segs = {b.name: (np.array(TW @ b.head_local), np.array(TW @ b.tail_local)) for b in tmp.data.bones}
    co = np.array([tuple(v.co) for v in g.data.vertices])
    n = len(co)
    best = np.full(n, 1e9)
    bi = np.zeros(n, int)
    ap = np.zeros((n, 3))
    tpar = np.zeros(n)
    for j, b in enumerate(bones):
        h, tl = segs[b]
        d = tl - h
        a = np.clip((co - h) @ d / (d @ d), 0, 1)
        p = h + a[:, None] * d
        dist = np.linalg.norm(co - p, axis=1)
        m = dist < best
        best[m], bi[m], ap[m], tpar[m] = dist[m], j, p[m], a[m]
    ratio = np.ones(n)
    for i in range(n):
        dv = co[i] - ap[i]
        r = np.linalg.norm(dv)
        if r < 1e-4:
            continue
        hit = bvh.ray_cast(Vector(ap[i]), Vector(dv / r), 0.3)
        if hit[0] is not None:
            ratio[i] = min(smax, (hit[3] + gap) / r)
    key = bi * nbins + np.minimum((tpar * nbins).astype(int), nbins - 1)
    S = np.ones(n)
    for kk in np.unique(key):
        m = key == kk
        S[m] = np.clip(np.percentile(ratio[m], 95), 1.0, smax)
    nbr = vert_neighbors(g)
    for _ in range(smooth):
        S = 0.5 * S + 0.5 * np.array([S[nb].mean() if len(nb) else S[i] for i, nb in enumerate(nbr)])
    g.data.vertices.foreach_set('co', (ap + (co - ap) * S[:, None]).ravel())
    g.data.update()
    return float(S.min()), float(S.max())


def push_outside(g, target, offset):
    m = g.modifiers.new('sw', 'SHRINKWRAP')
    m.target = target
    m.wrap_method = 'NEAREST_SURFACEPOINT'
    m.wrap_mode = 'ABOVE_SURFACE'
    m.offset = offset
    P = eval_coords(g)
    g.modifiers.remove(m)
    g.data.vertices.foreach_set('co', P.ravel())
    g.data.update()


def push_borders(g, body, offset=0.006, hops=12):
    """Push only the band near the garment's open edges outside the body (the rest of the body is hidden)."""
    bm = bmesh.new()
    bm.from_mesh(g.data)
    bm.verts.ensure_lookup_table()
    bnd = np.array([v.is_boundary for v in bm.verts])
    nbr = [[e.other_vert(v).index for e in v.link_edges] for v in bm.verts]
    bm.free()
    hop = np.full(len(bnd), 999)
    hop[bnd] = 0
    frontier = list(np.nonzero(bnd)[0])
    for h in range(1, hops + 2):
        nxt = []
        for i in frontier:
            for j in nbr[i]:
                if hop[j] > h:
                    hop[j] = h
                    nxt.append(j)
        frontier = nxt
    w = np.clip(1 - hop / float(hops), 0, 1)
    P0 = np.array([tuple(v.co) for v in g.data.vertices])
    m = g.modifiers.new('sw', 'SHRINKWRAP')
    m.target = body
    m.wrap_method = 'NEAREST_SURFACEPOINT'
    m.wrap_mode = 'ABOVE_SURFACE'
    m.offset = offset
    P1 = eval_coords(g)
    g.modifiers.remove(m)
    g.data.vertices.foreach_set('co', (P0 + (P1 - P0) * w[:, None]).ravel())
    g.data.update()


def covered_faces(body, g, reach=0.10):
    """Body faces under the garment: a ray along +/- the face normal hits the garment within reach."""
    from mathutils.bvhtree import BVHTree
    bvh = BVHTree.FromObject(g, bpy.context.evaluated_depsgraph_get())
    cov = np.zeros(len(body.data.polygons), bool)
    for p in body.data.polygons:
        c, n = Vector(p.center), Vector(p.normal)
        for d in (n, -n):
            if bvh.ray_cast(c - d * 0.0005, d, reach)[0] is not None:
                cov[p.index] = True
                break
    return cov


def preview_hidden_body(body, cov, name='PV_BodyHidden'):
    old = bpy.data.objects.get(name)
    if old:
        bpy.data.objects.remove(old)
    pv = body.copy()
    pv.data = body.data.copy()
    pv.name = name
    bpy.context.scene.collection.objects.link(pv)
    bm = bmesh.new()
    bm.from_mesh(pv.data)
    bm.faces.ensure_lookup_table()
    bmesh.ops.delete(bm, geom=[f for f in bm.faces if cov[f.index]], context='FACES')
    bm.to_mesh(pv.data)
    bm.free()
    return pv


def adapt_body_to_garment(body, g, chest_region=None):
    """Move the body's skin just under garment g (the garment itself is never changed).
    1) along the skin normal, only where cloth lies directly over/under it;
    2) nearest-point pass for skin still over the cloth (cloth facing the same way, away from edges);
    3) optional tighter pass in chest_region (bool array) near collar/pecs."""
    from mathutils.bvhtree import BVHTree
    from mathutils.kdtree import KDTree
    me = body.data
    n = len(me.vertices)
    bvh = BVHTree.FromObject(g, bpy.context.evaluated_depsgraph_get())
    bm = bmesh.new()
    bm.from_mesh(g.data)
    bv = [tuple(v.co) for v in bm.verts if v.is_boundary]
    bm.free()
    kd = KDTree(len(bv))
    for i, c in enumerate(bv):
        kd.insert(c, i)
    kd.balance()
    gn = {gg.index: gg.name for gg in body.vertex_groups}
    head = np.zeros(n)
    for v in me.vertices:
        for e in v.groups:
            if gn[e.group].startswith('head'):
                head[v.index] += e.weight
    nbr = vert_neighbors(body)

    def cur():
        return np.array([tuple(v.co) for v in me.vertices]), np.array([tuple(v.normal) for v in me.vertices])
    co, nr = cur()
    push = np.zeros(n)
    for i in range(n):
        if head[i] > 0.01:
            continue
        c, nv = Vector(co[i]), Vector(nr[i])
        up = bvh.ray_cast(c + nv * 0.0003, nv, 0.07)
        dn = bvh.ray_cast(c - nv * 0.0003, -nv, 0.07)
        if up[0] is not None:
            loc, dist = up[0], up[3]
        elif dn[0] is not None and dn[1].dot(nv) > 0:
            loc, dist = dn[0], -dn[3]
        else:
            continue
        depth = 0.002 + 0.006 * min(1.0, kd.find(loc)[2] / 0.02)
        if dist < depth:
            push[i] = depth - dist
    P = push.copy()
    for _ in range(6):
        P = np.maximum(push, 0.5 * P + 0.5 * np.array([P[nb].mean() if len(nb) else P[i] for i, nb in enumerate(nbr)]))
    for _ in range(2):
        P = 0.6 * P + 0.4 * np.array([P[nb].mean() if len(nb) else P[i] for i, nb in enumerate(nbr)])
    P = np.maximum(P, push)
    P[head > 0.01] = 0
    me.vertices.foreach_set('co', (co - nr * P[:, None]).ravel())
    me.update()

    def nearest_pass(region, maxd, dotmin, edgemin, iters, smooth):
        co, nr = cur()
        D = np.zeros((n, 3))
        hit = np.zeros(n, bool)
        for _ in range(iters):
            for i in np.nonzero(region)[0]:
                c = Vector(co[i] + D[i])
                loc, nrm, idx, dist = bvh.find_nearest(c, maxd)
                if loc is None or nrm.dot(Vector(nr[i])) < dotmin:
                    continue
                de = kd.find(loc)[2]
                if de < edgemin:
                    continue
                depth = 0.0015 + 0.0065 * min(1.0, de / 0.02)
                if (c - loc).dot(nrm) > -depth:
                    D[i] += np.array(loc - nrm * depth - c)
                    hit[i] = True
        S = D.copy()
        for _ in range(smooth):
            A = np.array([S[nb].mean(0) if len(nb) else S[i] for i, nb in enumerate(nbr)])
            S = np.where(hit[:, None], D, 0.5 * S + 0.5 * A)
        S[head > 0.01] = 0
        me.vertices.foreach_set('co', (co + S).ravel())
        me.update()
    nearest_pass(head < 0.01, 0.04, 0.5, 0.006, 2, 6)
    if chest_region is not None:
        nearest_pass(chest_region & (head < 0.01), 0.03, 0.2, 0.0015, 3, 4)


def skin_garment(g, body, rig):
    """Copy the body's weights onto the garment (nearest face, interpolated) and bind it to rig."""
    g.vertex_groups.clear()
    for vg in body.vertex_groups:
        g.vertex_groups.new(name=vg.name)
    m = g.modifiers.new('dt', 'DATA_TRANSFER')
    m.object = body
    m.use_vert_data = True
    m.data_types_verts = {'VGROUP_WEIGHTS'}
    m.vert_mapping = 'POLYINTERP_NEAREST'
    m.layers_vgroup_select_src = 'ALL'
    m.layers_vgroup_select_dst = 'NAME'
    for x in bpy.data.objects:
        x.select_set(False)
    g.select_set(True)
    bpy.context.view_layer.objects.active = g
    bpy.ops.object.modifier_apply(modifier=m.name)
    g.parent = rig
    g.matrix_parent_inverse = rig.matrix_world.inverted()
    a = g.modifiers.new('Armature', 'ARMATURE')
    a.object = rig
