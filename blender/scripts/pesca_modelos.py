"""Pesca: SM_Vara_Pesca, SM_Boia, SM_Peixe, SM_Peixe_Grande, SM_Peixe_Assado, texturas e icones.
blender -b --factory-startup -P pesca_modelos.py -- <pasta de previas>"""
import bpy, bmesh, math, sys, os
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.append(HERE); import ioa_icons
OUT = sys.argv[sys.argv.index('--') + 1]; ROOT = os.path.dirname(os.path.dirname(HERE)); EXP = os.path.join(ROOT, 'blender', 'Itens', 'Export')
for o in list(bpy.data.objects): bpy.data.objects.remove(o)
N = 512; y, x = np.mgrid[0:N, 0:N] / N
def noise(c, seed=3):
    g = np.random.default_rng(seed + c).random((c + 1, c + 1)); u, v = x * c, y * c; i, j = u.astype(int), v.astype(int); a, b = u - i, v - j
    a, b = a * a * (3 - 2 * a), b * b * (3 - 2 * b)
    return (g[j, i] * (1 - a) + g[j, i + 1] * a) * (1 - b) + (g[j + 1, i] * (1 - a) + g[j + 1, i + 1] * a) * b
def material(name, img, rough):
    T = bpy.data.images.new('T_%s_BaseColor' % name, N, N); T.pixels = np.concatenate([np.clip(img, 0, 1), np.ones((N, N, 1))], -1).astype('f').ravel()
    T.filepath_raw = os.path.join(EXP, T.name + '.png'); T.file_format = 'PNG'; T.save()
    m = bpy.data.materials.new('M_' + name); m.use_nodes = True; nt = m.node_tree; b = next(n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED')
    t = nt.nodes.new('ShaderNodeTexImage'); t.image = T; nt.links.new(t.outputs['Color'], b.inputs['Base Color']); b.inputs['Roughness'].default_value = rough
    return m
def finish(bm, name, mat):
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    for f in bm.faces: f.smooth = True
    me = bpy.data.meshes.new(name); bm.to_mesh(me); bm.free(); me.materials.append(mat); ob = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(ob)
    bpy.ops.object.select_all(action='DESELECT'); ob.select_set(True); bpy.context.view_layer.objects.active = ob
    bpy.ops.export_scene.fbx(filepath=os.path.join(EXP, name + '.fbx'), use_selection=True, apply_scale_options='FBX_SCALE_NONE', object_types={'MESH'}, mesh_smooth_type='FACE', path_mode='STRIP', add_leaf_bones=False)
    print('INFO', name, len(me.polygons), [round(v, 3) for v in ob.dimensions]); return ob
def tube(bm, uv, pts, rad, seg, uvf, caps=True):
    """Rings of radius rad[i] (or (ry, rz)) around pts[i], along Z."""
    rows = [[bm.verts.new((p[0] + r * math.cos(k * math.tau / seg), p[1] + r * math.sin(k * math.tau / seg), p[2])) for k in range(seg)] for p, r in zip(pts, rad)]
    for i in range(len(rows) - 1):
        for k in range(seg):
            f = bm.faces.new((rows[i][k], rows[i][(k + 1) % seg], rows[i + 1][(k + 1) % seg], rows[i + 1][k]))
            for l, (a, b) in zip(f.loops, ((i, k), (i, k + 1), (i + 1, k + 1), (i + 1, k))): l[uv].uv = uvf(a / (len(rows) - 1), b / seg)
    if caps:
        for row, a in ((rows[0][::-1], 0), (rows[-1], 1)):
            f = bm.faces.new(row)
            for l in f.loops: l[uv].uv = uvf(a, .5)

# --- rod and float: wood | rope | red | cream, side by side
wood = np.stack([c * (.72 + .35 * noise(6) + .10 * np.sin(x * math.tau * 60 + noise(9) * 6)) for c in (.50, .30, .13)], -1)
tw = .75 + .3 * np.sin((x * 60 + y * 90) * math.tau); img = wood.copy()
s = (x > .5) & (x < .7); img[s] = np.stack([.62 * tw, .46 * tw, .25 * tw], -1)[s]
s = (x >= .7) & (x < .85); img[s] = np.stack([c * (.85 + .25 * noise(8)) for c in (.72, .10, .06)], -1)[s]
s = x >= .85; img[s] = np.stack([c * (.85 + .2 * noise(8)) for c in (.86, .78, .60)], -1)[s]
M = material('Pesca', img, .75)
bm = bmesh.new(); uv = bm.loops.layers.uv.new('UVMap')
bend = lambda z: .10 * max(0, (z - .5) / 1.15) ** 2 + .012 * math.sin(z * 5)
zs = np.linspace(-.32, 1.65, 34); rad = [(.0175 - .0125 * (z + .32) / 1.97) * (1.22 if i % 6 == 3 else 1) for i, z in enumerate(zs)]
tube(bm, uv, [(bend(z), 0, z) for z in zs], rad, 10, lambda a, b: (.02 + .44 * b, a * 3))
def rope(z0, z1, r, turns):
    n = int(turns * 12)
    for k in range(int(turns)):  # stacked rings
        z = z0 + (z1 - z0) * (k + .5) / int(turns); h = (z1 - z0) / turns
        tube(bm, uv, [(bend(z), 0, z - h * .5), (bend(z), 0, z - h * .28), (bend(z), 0, z + h * .28), (bend(z), 0, z + h * .5)], [r * .86, r, r, r * .86], 12, lambda a, b: (.53 + .14 * a, b), False)
rope(-.13, .13, .0215, 14); rope(.62, .66, .0165, 3); rope(1.12, 1.15, .012, 3); rope(1.60, 1.635, .0085, 4)
ROD = finish(bm, 'SM_Vara_Pesca', M); print('INFO tip cm', round(bend(1.65) * 100, 1))
bm = bmesh.new(); uv = bm.loops.layers.uv.new('UVMap'); R = .052
an = np.linspace(-1.45, 1.45, 15); half = 7
tube(bm, uv, [(0, 0, R * math.sin(a)) for a in an[:half + 1]], [R * math.cos(a) for a in an[:half + 1]], 18, lambda a, b: (.87 + .11 * b, a))
tube(bm, uv, [(0, 0, R * math.sin(a)) for a in an[half:]], [R * math.cos(a) for a in an[half:]], 18, lambda a, b: (.72 + .11 * b, a))
tube(bm, uv, [(0, 0, -.095), (0, 0, .105)], [.006, .005], 8, lambda a, b: (.05 + .3 * b, a)); finish(bm, 'SM_Boia', M)

# --- fish: mouth at the origin, body towards -X, back up. u along the body (0..0.8), v belly to back; u > 0.82 is fins
def fish_tex(back, side, belly, fin, stripe, cooked=False):
    u = np.clip(x / .8, 0, 1); v = y; k1 = np.clip((v - .52) / .25, 0, 1)[..., None]; k2 = np.clip((v - .18) / .22, 0, 1)[..., None]
    c = (np.array(belly) * (1 - k2) + np.array(side) * k2) * (1 - k1) + np.array(back) * k1
    row = np.floor(v * 26); sc = np.hypot(((u * 46 + .5 * (row % 2)) % 1) - .5, (v * 26 % 1) - .5); body = ((u > .27) & (u < .93))[..., None]
    c = c * np.where(body, (1.10 - .34 * np.clip((sc - .28) * 3, 0, 1))[..., None], 1.0)
    if stripe: c = c * (1 - .42 * (np.clip(np.sin(u * math.tau * 7 + noise(5) * 1.5) * 2 - .6, 0, 1) * np.clip((v - .4) * 4, 0, 1) * (u > .25))[..., None])
    gill = np.abs(u - (.235 + .05 * np.cos((v - .5) * 3.2))); c = c * (1 - .55 * np.exp(-(gill / .008) ** 2) * ((v > .18) & (v < .78)))[..., None]
    c = c * (.9 + .2 * noise(12))[..., None]
    if cooked:
        ch = noise(7) * .6 + noise(17) * .4; c = c * (1.15 - .75 * np.clip((ch - .45) * 3, 0, 1))[..., None]
        bars = np.clip(np.cos((u * 9 + v * 1.2) * math.tau) * 3 - 2.1, 0, 1) * ((u > .25) & (u < .9)); c = c * (1 - .72 * bars)[..., None]
    r = np.hypot((u - .115) * 1.55, (v - .60) * .62)
    for lim, col in ((.040, (.93, .88, .70) if not cooked else (.80, .74, .62)), (.024, (.02, .02, .025) if not cooked else (.62, .58, .5))): c[r < lim] = col
    f = (.72 + .4 * (np.sin(y * math.tau * 16) * .5 + .5))[..., None] * np.array(fin); m = x > .815; c[m] = f[m]; return c
def fish(name, L, H, W, mat, tail):
    bm = bmesh.new(); uv = bm.loops.layers.uv.new('UVMap'); S = 22; n = 30; rows = []
    prof = lambda t: max(.02, (math.sin(math.pi * min(1, (t * .97 + .035)) ** .72)) ** .85) if t < .62 else None
    tt = [0, .03, .08, .16, .28, .42, .56, .70, .82, .92, 1]; hh = [.10, .30, .52, .76, .96, 1, .90, .66, .42, .26, .24]; ww = [.20, .42, .68, .92, 1, .96, .80, .54, .30, .15, .08]
    for i in range(n):
        t = i / (n - 1); h = np.interp(t, tt, hh) * H / 2; w = np.interp(t, tt, ww) * W / 2; zc = -.06 * H * math.sin(t * math.pi)
        rows.append([bm.verts.new((-t * L * .84, w * math.cos(a) * (1 - .12 * math.sin(a)), zc + h * math.sin(a))) for a in [k * math.tau / S for k in range(S)]])
    V = lambda k: .5 + .5 * math.sin(k * math.tau / S)
    for i in range(n - 1):
        for k in range(S):
            f = bm.faces.new((rows[i][k], rows[i + 1][k], rows[i + 1][(k + 1) % S], rows[i][(k + 1) % S]))
            for l, (a, b) in zip(f.loops, ((i, k), (i + 1, k), (i + 1, k + 1), (i, k + 1))): l[uv].uv = (.005 + .79 * a / (n - 1), .02 + .96 * V(b))
    for row, a in ((rows[0], 0), (rows[-1][::-1], 1)):
        f = bm.faces.new(row)
        for l in f.loops: l[uv].uv = (.01 + .78 * a, .45)
    def fin(base, tip, y0=0, out=0, th=.006):  # sheets with a little thickness
        for sgn in (1, -1):
            A = [bm.verts.new((p[0] * L, y0 + sgn * th * L * .5, p[1] * H)) for p in base]; B = [bm.verts.new((p[0] * L, y0 + out * L + sgn * th * L * .1, p[1] * H)) for p in tip]
            for i in range(len(base) - 1):
                f = bm.faces.new((A[i], A[i + 1], B[i + 1], B[i]) if sgn > 0 else (A[i], B[i], B[i + 1], A[i + 1])); q = len(base) - 1
                for l in f.loops:
                    j = (A + B).index(l.vert); l[uv].uv = (.84 + .14 * (j >= len(A)), .1 + .8 * (j % len(A)) / q)
    fin([(-.27, .33), (-.37, .33), (-.48, .28), (-.58, .20), (-.66, .11)], [(-.33, .72), (-.44, .74), (-.54, .64), (-.63, .52), (-.70, .38)])
    fin([(-.52, -.38), (-.60, -.29), (-.68, -.19)], [(-.59, -.66), (-.67, -.54), (-.73, -.36)])
    fin([(-.80, .12), (-.815, .06), (-.835, 0), (-.835, -.06), (-.82, -.12)], [(-1.0, .5 * tail), (-.95, .22 * tail), (-.90, 0), (-.95, -.22 * tail), (-1.0, -.5 * tail)])
    for sg in (1, -1): fin([(-.25, -.02), (-.255, -.10), (-.26, -.18)], [(-.38, .0), (-.41, -.13), (-.37, -.27)], sg * W * .46, sg * .055)
    return finish(bm, name, mat)
A = material('Peixe', fish_tex((.10, .30, .34), (.50, .66, .66), (.86, .87, .80), (.80, .46, .16), True), .32)
B = material('Peixe_Grande', fish_tex((.06, .20, .42), (.80, .62, .16), (.93, .86, .58), (.10, .34, .52), False), .3)
C = material('Peixe_Assado', fish_tex((.42, .20, .06), (.66, .36, .12), (.78, .50, .22), (.26, .12, .04), False, True), .5)
fish('SM_Peixe', .34, .125, .062, A, 1.05); fish('SM_Peixe_Grande', .78, .25, .115, B, 1.35); fish('SM_Peixe_Assado', .34, .125, .062, C, 1.05)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(ROOT, 'blender', 'Itens', 'Pesca.blend'))

# --- icons
ioa_icons.setup_scene()
try: bpy.context.scene.cycles.samples = 48
except Exception: pass
bpy.data.objects['SM_Vara_Pesca'].rotation_euler = (0, math.radians(42), 0); bpy.data.objects['SM_Vara_Pesca'].scale = (2.6, 2.6, 1)
fl = bpy.data.objects['SM_Boia']; fl.location = (.88, -.05, .28); fl.scale = (2.6, 2.6, 2.6)
cu = bpy.data.curves.new('Linha', 'CURVE'); cu.dimensions = '3D'; cu.bevel_depth = .007; sp = cu.splines.new('POLY'); sp.points.add(1)
tip = bpy.data.objects['SM_Vara_Pesca'].rotation_euler.to_matrix() @ __import__('mathutils').Vector((bend(1.65) * 2.6, 0, 1.65)); fl.location.x = tip.x - .02
sp.points[0].co = (*tip, 1); sp.points[1].co = (fl.location.x, -.05, .5, 1); ln = bpy.data.objects.new('Linha', cu); bpy.context.scene.collection.objects.link(ln)
lm = bpy.data.materials.new('linha'); lm.use_nodes = True; next(n for n in lm.node_tree.nodes if n.type == 'BSDF_PRINCIPLED').inputs['Base Color'].default_value = (.7, .62, .45, 1); cu.materials.append(lm)
bpy.ops.object.select_all(action='DESELECT'); ln.select_set(True); bpy.context.view_layer.objects.active = ln; bpy.ops.object.convert(target='MESH')
bpy.context.view_layer.update(); ioa_icons.render_icon(['SM_Vara_Pesca', 'SM_Boia', 'Linha'], 'T_Icon_Vara_Pesca.png', (.0, -1, .1))
for n, i in (('SM_Peixe', 'Peixe_Cru'), ('SM_Peixe_Grande', 'Peixe_Grande'), ('SM_Peixe_Assado', 'Peixe_Assado')):
    o = bpy.data.objects[n]; o.rotation_euler = (0, math.radians(20), 0); bpy.context.view_layer.update(); ioa_icons.render_icon([n], 'T_Icon_%s.png' % i, (-.25, -1, .28))
