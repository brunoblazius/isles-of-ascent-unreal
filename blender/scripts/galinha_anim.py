"""Galinha-do-mato, passo 2: endireita o rabo, monta esqueleto, pesos e animacoes, e exporta para o Unreal.
Uso: blender -b <galinha_malha.blend> -P galinha_anim.py -- <pasta de saida> [pasta das previas]
Centimetros (unidade 0.01), olhando para -Y, origem entre os pes."""
import bpy, sys, os, math
import numpy as np
from mathutils import Matrix, Vector
A = sys.argv[sys.argv.index('--') + 1:]; OUT = A[0]; PREV = A[1] if len(A) > 1 else None
os.makedirs(os.path.join(OUT, 'Export'), exist_ok=True)
S = 100.0; FPS = 30
sc = bpy.context.scene; sc.unit_settings.scale_length = 0.01; sc.render.fps = FPS
ob = bpy.data.objects['SKM_Galinha']; me = ob.data

# ---- tail back to the middle, origin between the feet
P = np.array([v.co for v in me.vertices])
t = np.clip(P[:, 1] / 0.07, 0, 1); t = t * t * (3 - 2 * t); th = t * math.radians(37)
x, y = P[:, 0].copy(), P[:, 1].copy()
P[:, 0] = x * np.cos(th) - y * np.sin(th); P[:, 1] = x * np.sin(th) + y * np.cos(th)
P[:, 1] += 0.08; P[:, 2] -= P[:, 2].min(); P *= S
me.vertices.foreach_set('co', P.ravel()); me.update()

# ---- skeleton
arm = bpy.data.armatures.new('Armature'); rig = bpy.data.objects.new('Armature', arm); sc.collection.objects.link(rig)
bpy.context.view_layer.objects.active = rig; bpy.ops.object.mode_set(mode='EDIT')
def bone(n, h, tl, parent=None, deform=True):
    b = arm.edit_bones.new(n); b.head = Vector(h) * S; b.tail = Vector(tl) * S; b.use_deform = deform
    if parent: b.parent = arm.edit_bones[parent]
bone('root', (0, 0, 0), (0, 0, .05), None, False)
bone('pelvis', (0, .03, .17), (0, .06, .20), 'root', False)
bone('body', (0, .05, .18), (0, -.02, .28), 'pelvis')
bone('neck', (0, -.02, .29), (0, -.025, .37), 'body')
bone('head', (0, -.025, .375), (0, -.085, .385), 'neck')
bone('tail', (0, .11, .21), (0, .27, .36), 'body')
for s, k in (('l', 1), ('r', -1)):
    bone('wing_' + s, (.055 * k, .01, .305), (.125 * k, .01, .235), 'body')
    bone('wingtip_' + s, (.125 * k, .01, .235), (.17 * k, .01, .13), 'wing_' + s)
    bone('thigh_' + s, (.045 * k, .025, .175), (.047 * k, .011, .10), 'pelvis')
    bone('shin_' + s, (.047 * k, .011, .10), (.052 * k, -.012, .022), 'thigh_' + s)
    bone('foot_' + s, (.052 * k, -.012, .022), (.056 * k, -.07, .006), 'shin_' + s)
bpy.ops.object.mode_set(mode='OBJECT')
bpy.ops.object.select_all(action='DESELECT'); ob.select_set(True); rig.select_set(True); bpy.context.view_layer.objects.active = rig
bpy.ops.object.parent_set(type='ARMATURE_AUTO')
bpy.context.view_layer.objects.active = ob
# Legs below the thigh feathers follow only the leg bones; no wing weight on legs, head or belly.
names = {g.index: g.name for g in ob.vertex_groups}; W = np.zeros((len(P), len(names)))
for v in me.vertices:
    for g in v.groups: W[v.index, g.group] = g.weight
idx = {n: i for i, n in names.items()}
X = np.abs(P[:, 0]) / S; Z = P[:, 2] / S
for n, i in idx.items():
    side = 1 if n.endswith('_l') else -1 if n.endswith('_r') else 0
    if side: W[P[:, 0] * side < -0.5, i] = 0
    if n.startswith('wing'): W[(X < .055) | ((Z < .13) & (X < .10)), i] = 0
    if n.startswith(('thigh', 'shin', 'foot')): W[(Z > .22) | (X > .10) & (Z > .05), i] = 0
    if n in ('body', 'tail', 'neck', 'head'): W[Z < .095, i] = 0
zero = W.sum(1) < 1e-4; print('INFO unweighted', int(zero.sum()))
for v in np.nonzero(zero)[0]:
    d = [(min((Vector(P[v]) - b.head_local).length, (Vector(P[v]) - b.tail_local).length), b.name) for b in arm.bones if b.use_deform]; W[v, idx[min(d)[1]]] = 1
for i in range(len(names)):  # at most 4 influences, normalised
    pass
o4 = np.argsort(-W, 1)[:, 4:]; np.put_along_axis(W, o4, 0, 1); W /= W.sum(1, keepdims=True)
for g in list(ob.vertex_groups): ob.vertex_groups.remove(g)
for i in range(len(names)):
    g = ob.vertex_groups.new(name=names[i])
    for v in np.nonzero(W[:, i] > 0.002)[0]: g.add([int(v)], float(W[v, i]), 'REPLACE')
print('INFO wing verts', int((W[:, idx['wing_l']] > .3).sum()), int((W[:, idx['wing_r']] > .3).sum()))

# ---- animation: every bone turned about world axes at rest (degrees), children follow
PB = rig.pose.bones; M3 = {b.name: b.matrix_local.to_3x3() for b in arm.bones}
for b in PB: b.rotation_mode = 'QUATERNION'
def turn(n, rx=0, ry=0, rz=0):
    r = Matrix.Rotation(math.radians(rz), 3, 'Z') @ Matrix.Rotation(math.radians(ry), 3, 'Y') @ Matrix.Rotation(math.radians(rx), 3, 'X')
    PB[n].rotation_quaternion = (M3[n].inverted() @ r @ M3[n]).to_quaternion()
def move(n, v): PB[n].location = M3[n].inverted() @ Vector(v)
def wings(fold, tip=None, sweep=0):  # + folds onto the body, - opens and lifts
    tip = fold * .4 if tip is None else tip
    for s, k in (('l', 1), ('r', -1)): turn('wing_' + s, 0, fold * k, sweep * k); turn('wingtip_' + s, 0, tip * k, 0)
def rest():
    for b in PB: b.rotation_quaternion = (1, 0, 0, 0); b.location = (0, 0, 0)
    wings(30)
def legs(ph, amp, lift):  # returns how far the hips drop so the standing foot stays on the ground
    drop = 0
    for s, o in (('l', 0), ('r', .5)):
        f = (ph + o) % 1
        if f < .5: a = -amp + 4 * amp * f; k = 0; drop = 15.3 - 15.74 * math.cos(math.radians(a))  # ankle 15.3 below and 3.7 ahead of the hip: 15.74 away
        else:
            u = (f - .5) * 2; e = u * u * (3 - 2 * u); a = amp - 2 * amp * e; k = lift * math.sin(math.pi * u)
        a += 13.6  # the step swings about the vertical under the hip
        turn('thigh_' + s, a - k * .55); turn('shin_' + s, k); turn('foot_' + s, -a - k * .45 + k * .5)
    return drop
def sm(a, b, x): u = min(max((x - a) / (b - a), 0), 1); return u * u * (3 - 2 * u)
TAU = math.tau
def idle(f, n):
    p = f / n; br = math.sin(TAU * p * 2)
    turn('body', br * 1.2); turn('tail', br * 2)
    look = 35 * (sm(.10, .14, p) - sm(.36, .40, p)) - 40 * (sm(.55, .59, p) - sm(.86, .90, p)); tilt = 12 * (sm(.62, .65, p) - sm(.78, .81, p))
    turn('neck', br * -1, 0, look * .4); turn('head', 0, tilt, look * .6)
def eat(f, n):
    p = f / n; dn = sm(0, .16, p) - sm(.84, 1, p); pk = max(0, math.sin(TAU * p * 5)) * dn
    a = 40 * dn; move('pelvis', (0, 0, -3 * dn))
    for s in 'lr': turn('thigh_' + s, -a); turn('shin_' + s, 2 * a); turn('foot_' + s, -a)
    turn('body', 46 * dn + 6 * pk); turn('neck', 66 * dn + 16 * pk); turn('head', 12 * dn - 6 * pk); turn('tail', -8 * dn)
def walk(f, n):
    p = f / n; d = legs(p, 28, 60); c = (p * 2) % 1
    move('pelvis', (0, 0, -d + .2)); turn('pelvis', 0, 3 * math.sin(TAU * p), 0)
    # The head stays put, then jerks forward, twice per cycle.
    j = sm(0, .35, c) - c; turn('neck', 6 + 26 * j); turn('head', -6 - 22 * j); turn('tail', 3 * math.sin(TAU * p * 2))
def run(f, n):
    p = f / n; d = legs(p, 42, 85); b = abs(math.sin(TAU * p))
    move('pelvis', (0, 0, -d + 1.6 * b)); turn('body', 14 + 3 * b); turn('neck', 22); turn('head', -30); turn('tail', -12 + 5 * b)
    wings(4 - 10 * b, 6)
def fly(f, n):
    p = f / n; w = math.cos(TAU * p)
    wings(-52 - 50 * w, -22 + 24 * math.cos(TAU * p - 1.0), 8 * w); move('pelvis', (0, 0, -1.2 * w))
    turn('body', 16 - 3 * w); turn('neck', 20 + 3 * w); turn('head', -30); turn('tail', -22 + 4 * w)
    for s, o in (('l', 0), ('r', .6)): turn('thigh_' + s, 28 + 5 * math.sin(TAU * p + o)); turn('shin_' + s, 38); turn('foot_' + s, 25)
def hit(f, n):
    p = f / n; e = sm(0, .2, p) - sm(.35, 1, p)
    turn('body', -14 * e, 10 * e); turn('neck', -18 * e, 0, 20 * e); turn('head', 14 * e); wings(30 - 80 * e, 12 - 25 * e); move('pelvis', (0, 1.5 * e, 1 * e))
def death(f, n):
    p = f / n; r = sm(0, .55, p); q = sm(.3, .8, p); fl = math.sin(min(p / .8, 1) * math.pi * 5) * (1 - sm(.3, .8, p))
    move('pelvis', (-5 * r, 0, -4.8 * r + 4 * math.sin(math.pi * min(p / .55, 1))))
    turn('pelvis', 0, -84 * r, 0); turn('neck', 25 * q, 0, 0); turn('head', 20 * q, 0, 18 * q); turn('tail', 10 * q)
    turn('wing_l', 0, 30 - 24 * q + 25 * fl, 0); turn('wingtip_l', 0, 12 - 15 * q, 0); turn('wing_r', 0, -30, 0); turn('wingtip_r', 0, -12, 0)
    for s, o in (('l', 0), ('r', 14)): turn('thigh_' + s, 25 * q - o * q + 12 * fl); turn('shin_' + s, 30 * q); turn('foot_' + s, 35 * q)
ANIMS = [('Idle', idle, 120), ('Eat', eat, 90), ('Walk', walk, 12), ('Run', run, 8), ('Fly', fly, 6), ('Hit', hit, 10), ('Death', death, 28)]
rig.animation_data_create(); acts = {}
for name, fn, n in ANIMS:
    act = bpy.data.actions.new('A_Galinha_' + name); act.use_fake_user = True; rig.animation_data.action = act
    for f in range(n + 1):
        rest(); fn(f, n)
        for b in PB: b.keyframe_insert('rotation_quaternion', frame=f); b.keyframe_insert('location', frame=f)
    acts[name] = (act, n)
    # Lowest point of the feet over the clip: should stay near 0 on the ground.
    lo = []
    for f in range(0, n + 1, max(1, n // 8)):
        sc.frame_set(f); ev = ob.evaluated_get(bpy.context.evaluated_depsgraph_get()); lo.append(round(min((ev.matrix_world @ v.co).z for v in ev.data.vertices), 1))
    print('INFO', name, 'low', lo)

# ---- export
D = os.path.join(OUT, 'Export')
for i in bpy.data.images:
    if i.name.startswith('T_Galinha'):
        i.pixels[0]  # loads it
        i.filepath_raw = os.path.join(D, i.name.split('.')[0] + '.png'); i.file_format = 'PNG'; i.save()
kw = dict(use_selection=True, apply_scale_options='FBX_SCALE_NONE', add_leaf_bones=False, mesh_smooth_type='FACE', path_mode='STRIP')
rig.animation_data.action = None; rest_pose = [setattr(b, 'location', (0, 0, 0)) or setattr(b, 'rotation_quaternion', (1, 0, 0, 0)) for b in PB]; sc.frame_set(0)
bpy.ops.object.select_all(action='DESELECT'); ob.select_set(True); rig.select_set(True); bpy.context.view_layer.objects.active = rig
bpy.ops.export_scene.fbx(filepath=os.path.join(D, 'SKM_Galinha.fbx'), object_types={'ARMATURE', 'MESH'}, bake_anim=False, **kw)
ob.select_set(False)
for name, (act, n) in acts.items():
    rig.animation_data.action = act; sc.frame_start = 0; sc.frame_end = n
    bpy.ops.export_scene.fbx(filepath=os.path.join(D, f'A_Galinha_{name}.fbx'), object_types={'ARMATURE'}, bake_anim=True, bake_anim_use_all_actions=False,
                             bake_anim_use_nla_strips=False, bake_anim_force_startend_keying=True, bake_anim_simplify_factor=0, **kw)
rig.animation_data.action = acts['Idle'][0]; sc.frame_end = 120
bpy.ops.file.pack_all(); bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, 'Galinha.blend'), compress=True)

# ---- previews
if PREV:
    os.makedirs(PREV, exist_ok=True); sc.render.engine = 'BLENDER_WORKBENCH'; sc.display.shading.light = 'STUDIO'; sc.display.shading.color_type = 'TEXTURE'
    sc.render.resolution_x = sc.render.resolution_y = 300; sc.display.shading.show_cavity = True
    cam = bpy.data.objects.new('c', bpy.data.cameras.new('c')); sc.collection.objects.link(cam); sc.camera = cam; cam.data.type = 'ORTHO'; cam.data.ortho_scale = 62; cam.data.clip_end = 1000
    bpy.ops.mesh.primitive_plane_add(size=70, location=(0, 5, 0))
    for name, (act, n) in acts.items():
        rig.animation_data.action = act
        for vi, d in enumerate(((-1, -.0, .15), (-.6, -1, .35))):
            v = Vector(d).normalized(); cam.location = Vector((0, 5, 20)) + v * 200; cam.rotation_euler = v.to_track_quat('Z', 'Y').to_euler()
            for i in range(6):
                sc.frame_set(round(n * i / (5 if name in ('Hit', 'Death') else 6))); sc.render.filepath = os.path.join(PREV, f'{name}_{vi}_{i}.png'); bpy.ops.render.render(write_still=True)
print('INFO done')
