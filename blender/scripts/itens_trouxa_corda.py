"""Modelos: SM_Trouxa (item jogado no chao), SM_Arco_SemCorda e SM_Corda_Arco (corda que dobra ao puxar).
blender -b --factory-startup -P itens_trouxa_corda.py -- <pasta de previas>"""
import bpy, bmesh, math, sys, os
import numpy as np
from mathutils import Vector
OUT = sys.argv[sys.argv.index('--') + 1]
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
EXP = os.path.join(ROOT, 'blender', 'Itens', 'Export')
bpy.ops.wm.open_mainfile(filepath=os.path.join(ROOT, 'blender', 'Itens', 'Armas.blend'))
scene = bpy.context.scene

def export(ob, name):
    ob.name = name; loc = ob.location.copy(); ob.location = (0, 0, 0)
    bpy.ops.object.select_all(action='DESELECT'); ob.hide_set(False); ob.select_set(True); bpy.context.view_layer.objects.active = ob
    bpy.ops.export_scene.fbx(filepath=os.path.join(EXP, name + '.fbx'), use_selection=True, apply_scale_options='FBX_SCALE_NONE',
                             object_types={'MESH'}, mesh_smooth_type='FACE', path_mode='STRIP', add_leaf_bones=False)
    ob.location = loc

# --- bow without its string: the 12-vertex island far behind the grip
src = bpy.data.objects['SM_Arco']
bow = src.copy(); bow.data = src.data.copy(); scene.collection.objects.link(bow)
bm = bmesh.new(); bm.from_mesh(bow.data)
bmesh.ops.delete(bm, geom=[v for v in bm.verts if -.1873 < v.co.x < -.1827 and abs(v.co.y) < .002 and abs(abs(v.co.z) - .65) < .001], context='VERTS')
print('STRING REMOVED', len(src.data.vertices) - len(bm.verts)); bm.to_mesh(bow.data); bm.free()
export(bow, 'SM_Arco_SemCorda')

# --- string piece: 1 m along +X from its origin, same colour cell as the bow's string
bm = bmesh.new(); uv = bm.loops.layers.uv.new('UVMap'); R = .0021
rings = [[bm.verts.new((x, R * math.cos(k * math.tau / 6), R * math.sin(k * math.tau / 6))) for k in range(6)] for x in (0, 1)]
for k in range(6): bm.faces.new((rings[0][k], rings[0][(k + 1) % 6], rings[1][(k + 1) % 6], rings[1][k]))
bm.faces.new(rings[0][::-1]); bm.faces.new(rings[1]); bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
for f in bm.faces:
    f.smooth = True
    for l in f.loops: l[uv].uv = (.625, .125)
me = bpy.data.meshes.new('SM_Corda_Arco'); bm.to_mesh(me); bm.free(); me.materials.append(bpy.data.materials['M_Armas'])
cord = bpy.data.objects.new('SM_Corda_Arco', me); scene.collection.objects.link(cord); export(cord, 'SM_Corda_Arco')

# --- cloth bundle tied with rope. Left 3/4 of the texture is cloth, the right strip is rope.
N = 512; rng = np.random.default_rng(7); y, x = np.mgrid[0:N, 0:N] / N
def noise(c):
    g = rng.random((c + 1, c + 1)); g[:, -1] = g[:, 0]; u, v = x * c, y * c; i, j = u.astype(int), v.astype(int); a, b = u - i, v - j
    a, b = a * a * (3 - 2 * a), b * b * (3 - 2 * b)
    return (g[j, i] * (1 - a) + g[j, i + 1] * a) * (1 - b) + (g[j + 1, i] * (1 - a) + g[j + 1, i + 1] * a) * b
soft = noise(4) * .6 + noise(11) * .4
weave = (np.sin(x * math.tau * 90) * np.sin(y * math.tau * 120)) * .035
tone = .86 + soft * .24 + weave
img = np.stack([.60 * tone, .49 * tone, .33 * tone], -1)
tw = .8 + .25 * np.sin((x * 40 + y * 60) * math.tau)
rope = np.stack([.47 * tw, .33 * tw, .17 * tw], -1); img[x > .76] = rope[x > .76]
T = bpy.data.images.new('T_Trouxa_BaseColor', N, N); T.pixels = np.concatenate([np.clip(img, 0, 1), np.ones((N, N, 1))], -1).ravel()
T.filepath_raw = os.path.join(EXP, 'T_Trouxa_BaseColor.png'); T.file_format = 'PNG'; T.save()
mat = bpy.data.materials.new('M_Trouxa'); mat.use_nodes = True; nt = mat.node_tree
b = next(n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED'); t = nt.nodes.new('ShaderNodeTexImage'); t.image = T
nt.links.new(t.outputs['Color'], b.inputs['Base Color']); b.inputs['Roughness'].default_value = .95

bm = bmesh.new(); uv = bm.loops.layers.uv.new('UVMap'); SEG = 36
prof = [(.02, .0), (.115, .0), (.165, .022), (.19, .07), (.19, .12), (.165, .17), (.12, .21), (.07, .238), (.04, .255), (.036, .268), (.055, .29), (.085, .315), (.095, .33), (.07, .322), (.03, .295)]
rows = []
for r_i, (r, z) in enumerate(prof):
    gather = max(0, min(1, (z - .1) / .15)); row = []
    for k in range(SEG):
        a = k * math.tau / SEG
        fold = (.10 * gather) * math.sin(a * 9 + .7 * math.sin(a * 2)) + .035 * math.sin(a * 3 + 1) * (1 - gather * .5)
        rr = r * (1 + fold); zz = z + (.014 * math.sin(a * 4 + .5) if r_i in (11, 12, 13) else 0)
        row.append(bm.verts.new((rr * math.cos(a) * 1.04, rr * math.sin(a) * .95, zz)))
    rows.append(row)
def quad(v, us, vs):
    f = bm.faces.new(v); f.smooth = True
    for l, u_, v_ in zip(f.loops, us, vs): l[uv].uv = (u_, v_)
for i in range(len(rows) - 1):
    for k in range(SEG):
        n = (k + 1) % SEG; u0, u1 = .74 * k / SEG, .74 * (k + 1) / SEG; v0, v1 = i / len(rows), (i + 1) / len(rows)
        quad((rows[i][k], rows[i][n], rows[i + 1][n], rows[i + 1][k]), (u0, u1, u1, u0), (v0, v0, v1, v1))
for row, flip in ((rows[0], True), (rows[-1], False)):
    f = bm.faces.new(row[::-1] if flip else row)
    for l in f.loops: l[uv].uv = (.37 + l.vert.co.x, .5 + l.vert.co.y)
def tube(path, rad, closed):
    n = len(path); rs = []
    for i, p in enumerate(path):
        d = (path[(i + 1) % n if closed else min(i + 1, n - 1)] - path[(i - 1) % n if closed else max(i - 1, 0)]).normalized()
        s = d.cross(Vector((0, 0, 1))); s = s.normalized() if s.length > .1 else Vector((1, 0, 0)); w = s.cross(d)
        rs.append([bm.verts.new(p + (s * math.cos(q * math.tau / 7) + w * math.sin(q * math.tau / 7)) * rad) for q in range(7)])
    for i in range(n if closed else n - 1):
        for q in range(7):
            m = (q + 1) % 7; A, B = rs[i], rs[(i + 1) % n]; v0, v1 = i / 8, (i + 1) / 8
            quad((A[q], A[m], B[m], B[q]), (.8 + .16 * q / 7, .8 + .16 * (q + 1) / 7) * 1 + (.8 + .16 * (q + 1) / 7, .8 + .16 * q / 7), (v0, v0, v1, v1))
    if not closed: bm.faces.new(rs[0][::-1]); bm.faces.new(rs[-1])
for z in (.254, .27): tube([Vector((.046 * math.cos(a), .044 * math.sin(a), z)) for a in np.linspace(0, math.tau, 20, endpoint=False)], .0095, True)
for s in (1, -1): tube([Vector(p) for p in ((.045, s * .008, .262), (.085, s * .025, .256), (.135, s * .045, .224), (.18, s * .055, .172), (.2, s * .058, .135))], .0075, False)
bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
me = bpy.data.meshes.new('SM_Trouxa'); bm.to_mesh(me); bm.free(); me.materials.append(mat)
sack = bpy.data.objects.new('SM_Trouxa', me); scene.collection.objects.link(sack); me.calc_loop_triangles(); print('TRIS', len(me.loop_triangles)); export(sack, 'SM_Trouxa')

# preview
for o in scene.objects: o.hide_render = o is not sack
w = bpy.data.worlds.new('w'); w.use_nodes = True; w.node_tree.nodes['Background'].inputs[0].default_value = (.5, .55, .6, 1); scene.world = w
L = bpy.data.objects.new('L', bpy.data.lights.new('L', 'SUN')); L.data.energy = 3; L.rotation_euler = (.7, .3, .5); scene.collection.objects.link(L)
cam = bpy.data.objects.new('C', bpy.data.cameras.new('C')); scene.collection.objects.link(cam); scene.camera = cam
cam.location = (.85, -.55, .5); cam.rotation_euler = (Vector((0, 0, .15)) - cam.location).to_track_quat('-Z', 'Y').to_euler(); cam.data.lens = 60
scene.render.resolution_x = scene.render.resolution_y = 600; scene.render.filepath = os.path.join(OUT, 'trouxa.png'); scene.render.image_settings.file_format = 'PNG'
bpy.ops.render.render(write_still=True); print('DONE')
