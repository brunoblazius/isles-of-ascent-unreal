"""Colisao e exportacao do veleiro grande (rodar no Veleiro_Grande_Aguia.blend, depois de veleiro_grande.py e veleiro_grande_lampioes.py).
Proa em +X, boreste em -Y, metros. Casco + mastro + pedestal + escadas viram uma malha; vela, vela de proa, leme,
flamula e timao saem com o pivo no eixo em que giram."""
import bpy, bmesh, math, numpy as np
from mathutils import Vector
D = bpy.data.objects; OUT = bpy.path.abspath('//Export/'); NOME = 'SM_Veleiro_Grande'; H = []
for x in [x for x in D if x.name.startswith('UCX_')]: D.remove(x)

def hull(vs):
    n = f'UCX_{NOME}_{len(H):02d}'
    u = bpy.data.meshes.new(n); u.from_pydata([tuple(v) for v in vs], [], []); b = bmesh.new(); b.from_mesh(u); bmesh.ops.convex_hull(b, input=b.verts); b.to_mesh(u); b.free()
    x = D.new(n, u); bpy.context.scene.collection.objects.link(x); H.append(x); x.hide_set(True)
def cube(x0, x1, h, z0, z1): hull([(x, y, z) for x in (x0, x1) for y in (-h, h) for z in (z0, z1)])

#     x      fora  dentro
W = [(-6.45, 1.90, 1.60), (-5.4, 2.02, 1.72), (-4.2, 2.05, 1.76), (-3.0, 2.03, 1.76), (-1.0, 2.0, 1.76), (.5, 1.98, 1.74), (2.0, 1.75, 1.50), (3.0, 1.50, 1.24), (3.6, 1.28, 1.02), (4.3, .92, .66), (4.9, .52, .28)]
def larg(x, k): return float(np.interp(x, [w[0] for w in W], [w[k] for w in W]))
PISO = [(-6.45, 2.76), (-5.4, 2.73), (-3.9, 2.69)]                       # tombadilho
CONVES = [(-2.75, 2.13), (-1.0, 2.24), (.5, 2.34), (2.0, 2.41), (3.0, 2.50), (3.6, 2.62), (4.3, 2.93), (4.9, 3.12)]
for P in (PISO, CONVES):
    for (a, za), (b, zb) in zip(P, P[1:]):
        hull([(x, s * larg(x, 1) * f, z) for x, d in ((a, za), (b, zb)) for s in (-1, 1) for z, f in ((d, 1), (1.2, .92))])
        hull([(x, s * larg(x, 1) * f, z) for x in (a, b) for s in (-1, 1) for z, f in ((1.2, .92), (.15, .35))])
        for s in (-1, 1):                                                 # borda mais alta que a visivel: nao se cai correndo
            hull([(x, s * larg(x, k), z) for x, d in ((a, za), (b, zb)) for k in (1, 2) for z in (d - .3, d + 1.05)])
for a, b, z in ((-3.98, -3.40, 2.86), (-3.40, -3.05, 2.63), (-3.05, -2.70, 2.39)): cube(a, b, 2.0, 1.2, z)
cube(-3.95, -2.7, 1.9, .3, 1.25)
for s in (-1, 1): hull([(x, s * y, z) for x, z in ((-3.95, 3.75), (-3.95, 2.3), (-2.70, 1.9), (-2.70, 3.2)) for y in (2.04, 1.76)])
cube(-6.95, -6.42, 1.72, 1.2, 3.85)                                      # popa
hull([(4.7, y, z) for y in (-.5, .5) for z in (1.2, 4.1)] + [(5.6, y, z) for y in (-.2, .2) for z in (2.6, 4.2)])
hull([(x, y, z) for x, z in ((5.4, 3.5), (7.0, 4.1)) for y in (-.1, .1) for z in (z - .2, z + .1)])
cube(-1.78, -.48, .36, 2.1, 3.02); cube(.95, 1.62, .34, 2.3, 3.4); cube(1.9, 3.22, .72, 2.3, 3.25); cube(-4.5, -4.0, .37, 2.6, 3.36)
cube(-5.03, -4.55, .30, 2.6, 4.0)                                        # pedestal e timao
hull([(.2 + .3 * math.cos(t), .02 + .3 * math.sin(t), z) for z in (2.2, 10.4) for t in np.linspace(0, 2 * math.pi, 8, endpoint=False)])

def export(name, objs, at=Vector()):
    for x in bpy.context.selected_objects: x.select_set(False)
    keep = [(x, x.location.copy(), x.rotation_euler.copy(), x.hide_get()) for x in objs]; n0 = objs[0].name; objs[0].name = name; objs[0].data.name = name
    for x in objs: x.hide_set(False); x.select_set(True); x.location = x.location - at; x.rotation_euler = (0, 0, 0)
    bpy.context.view_layer.objects.active = objs[0]; bpy.context.view_layer.update()
    bpy.ops.export_scene.fbx(filepath=OUT + name + '.fbx', use_selection=True, object_types={'MESH'}, apply_scale_options='FBX_SCALE_NONE', mesh_smooth_type='FACE', add_leaf_bones=False, path_mode='STRIP')
    objs[0].name = n0
    for x, l, r, h in keep: x.location = l; x.rotation_euler = r; x.hide_set(h)

P = []
for n in ('Casco', 'Mastro', 'Pedestal', 'Escadas', 'Lampioes'):
    o = D['SM_VeleiroG_' + n]; t = o.copy(); t.data = o.data.copy(); bpy.context.scene.collection.objects.link(t); P.append(t)
uv = P[0].data.uv_layers.active.name
for x in bpy.context.selected_objects: x.select_set(False)
for t in P: t.data.uv_layers.active.name = uv; t.hide_set(False); t.select_set(True)
bpy.context.view_layer.objects.active = P[0]; bpy.ops.object.join(); t = P[0]
print('casco', sum(len(p.vertices) - 2 for p in t.data.polygons), [m.name for m in t.data.materials], [u.name for u in t.data.uv_layers])
export(NOME, [t] + H); D.remove(t)
for n, g in (('Vela', 'Vela'), ('VelaProa', 'VelaProa'), ('Leme', 'Leme'), ('Bandeira', 'Flamula'), ('Timao', 'Timao')):
    o = D['SM_VeleiroG_' + n]; export('SM_VeleiroG_' + g, [o], o.location.copy())
    c = [Vector(q) for q in o.bound_box]; print(g, [round(min(q[i] for q in c), 2) for i in range(3)], [round(max(q[i] for q in c), 2) for i in range(3)])
print('colisao', len(H))
