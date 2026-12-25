"""Pecas do veleiro pequeno para o jogo, a partir de blender/Itens/Veleiro_Pequeno.blend (proa em +X, metros).
Rode dentro do Blender depois de veleiro_vela.py. Exporta casco (com colisao), vela, leme, fita do mastro e corda da vela.
Origens: a vela no eixo do mastro, o leme na dobradica, a fita no alto do mastro, a corda na ponta (1 m ao longo de +X)."""
import bpy, bmesh, math
import numpy as np
from mathutils import Vector
SRC = bpy.path.abspath('//../scripts/veleiro_vela.py')
exec(compile(open(SRC, encoding='utf-8').read(), SRC, 'exec'), globals())
D = bpy.data.objects
planks = material('M_Veleiro_Tabuas', 'T_Veleiro_Tabuas_BaseColor.png', 'T_Veleiro_Tabuas_Normal.png', .8)
ribbon = material('M_Veleiro_Fita', 'T_Veleiro_Fita_BaseColor.png', 'T_Corda_Normal.png', .9)
SAIL_AT, HINGE, TOP = AXIS(2.42), Vector((-3.36, 0, 1.0)), AXIS(5.0)
WOOD, METAL = (0, .27, 1, .98), (.02, .03, .5, .22)          # u0 v0 u1 v1 em T_Veleiro_Tabuas

def drop(*names):
    for n in names:
        if D.get(n): D.remove(D[n])
def mesh_obj(name, build, mats):
    drop(name); bm = bmesh.new(); uvl = bm.loops.layers.uv.new('UVMap'); build(bm, uvl)
    me = bpy.data.meshes.new(name); bm.to_mesh(me); bm.free()
    for m in mats: me.materials.append(m)
    o = D.new(name, me); bpy.context.scene.collection.objects.link(o); return o
def loft(bm, uvl, rings, mat, rect, bevel=0):
    """Une aneis de mesmo numero de pontos; a fibra da madeira (u) corre ao longo do loft."""
    vs = [[bm.verts.new(p) for p in r] for r in rings]; n = len(rings[0]); mk = []
    u0, v0, u1, v1 = rect; L = [0]
    for a, b in zip(rings, rings[1:]): L.append(L[-1] + (sum(b, Vector()) / n - sum(a, Vector()) / n).length)
    for i in range(len(vs) - 1):
        for k in range(n):
            f = bm.faces.new((vs[i][k], vs[i][(k + 1) % n], vs[i + 1][(k + 1) % n], vs[i + 1][k])); mk.append(f); f.material_index = mat
            for l, (d, kk) in zip(f.loops, ((L[i], k), (L[i], k + 1), (L[i + 1], k + 1), (L[i + 1], k))):
                l[uvl].uv = (u0 + min(d / 2.4, 1) * (u1 - u0), v0 + (kk / n) * (v1 - v0))
    for r in (vs[0][::-1], vs[-1]):
        f = bm.faces.new(r); f.material_index = mat; mk.append(f)
        for l in f.loops: l[uvl].uv = (u0 + .05 + l.vert.co.x % .2, v0 + .1 + (l.vert.co.y + l.vert.co.z) % .2)
    if bevel: bmesh.ops.bevel(bm, geom=list({e for f in mk for e in f.edges if e.calc_face_angle(0) > .6}), offset=bevel, segments=2, affect='EDGES', clamp_overlap=True)
def box(bm, uvl, a, b, mat, rect, bevel=.012):
    q = lambda x: [Vector((x, a[1], a[2])), Vector((x, b[1], a[2])), Vector((x, b[1], b[2])), Vector((x, a[1], b[2]))]
    loft(bm, uvl, [q(a[0]), q(b[0])], mat, rect, bevel)

def rudder(bm, uvl):
    def sec(z, back, front, h): return [Vector((back, -h, z)), Vector((front, -h, z)), Vector((front, h, z)), Vector((back, h, z))]
    loft(bm, uvl, [sec(z, b, f, h) for z, b, f, h in ((-1.30, -.50, -.06, .035), (-1.0, -.52, -.01, .045), (-.55, -.42, 0, .055), (-.15, -.24, 0, .062), (.2, -.17, 0, .068), (.70, -.17, 0, .068))], 0, WOOD, .014)
    # cana: sai do topo da madre e vem para dentro do barco, com um punho mais fino
    P = [(-.20, .615, .05), (-.05, .62, .05), (.15, .615, .045), (.5, .575, .038), (.85, .525, .032), (1.02, .50, .031), (1.05, .497, .036), (1.10, .49, .036)]
    loft(bm, uvl, [[Vector((x, math.cos(t) * r, z + math.sin(t) * r)) for t in np.linspace(0, 2 * math.pi, 10, endpoint=False)] for x, z, r in P], 0, WOOD)
    for z in (-.45, .12): box(bm, uvl, (-.15, -.082, z - .045), (.05, .082, z + .045), 0, METAL)
    for z in (.50, .57): coil(bm, Vector((-.085, 0, z)), Vector((0, 0, 1)), .118, .014, uvl, 1, 16)
r = mesh_obj('SM_Veleiro_Leme', rudder, (planks, rope)); r.location = HINGE

def pennant(bm, uvl):
    G = []; n = 14
    for i in range(n + 1):
        t = i / n; x = .10 + .85 * t; h = .10 * (1 - .45 * t); y = .055 * math.sin(t * 7.5) * t ** .6; notch = .10 if i == n else 0
        G.append([Vector((x, y, -h)), Vector((x - notch, y, 0)), Vector((x, y, h))])
    for s in (1, -1):
        V = [[bm.verts.new(p + Vector((0, .003 * s, 0))) for p in c] for c in G]
        for i in range(n):
            for k in range(2):
                q = [(i, k), (i + 1, k), (i + 1, k + 1), (i, k + 1)][::s]; f = bm.faces.new([V[a][b] for a, b in q]); f.smooth = True
                for l, (a, b) in zip(f.loops, q): l[uvl].uv = (a / n, b / 2)
    coil(bm, Vector((0, 0, .03)), Vector((0, 0, 1)), .125, .014, uvl, 3, 16)
p = mesh_obj('SM_Veleiro_Fita', pennant, (ribbon, rope)); p.location = TOP
mesh_obj('SM_Veleiro_Escota', lambda bm, uvl: tube(bm, [Vector((t, 0, 0)) for t in np.linspace(0, 1, 25)], .019, 0, uvl), (rope,)).location = (0, 4, 0)

# casco: copia do modelo aprovado, com a coluna da popa cortada na altura da borda (a madre do leme toma o lugar dela)
drop('SM_Veleiro_Casco'); o = D['SM_Veleiro_Pequeno'].copy(); o.data = o.data.copy(); o.name = 'SM_Veleiro_Casco'; bpy.context.scene.collection.objects.link(o)
bm = bmesh.new(); bm.from_mesh(o.data); uvl = bm.loops.layers.uv.active
near = [v for v in bm.verts if v.co.x < -2.62 and abs(v.co.y) < .32]; ns = set(near)
geo = near + [e for e in bm.edges if all(v in ns for v in e.verts)] + [f for f in bm.faces if all(v in ns for v in f.verts)]
cut = bmesh.ops.bisect_plane(bm, geom=geo, plane_co=(0, 0, 1.475), plane_no=(0, 0, 1), clear_outer=False)
bmesh.ops.delete(bm, geom=[v for v in bm.verts if v.co.x < -2.62 and abs(v.co.y) < .32 and v.co.z > 1.4751], context='VERTS')
for m in (planks, rope): o.data.materials.append(m)
def extra(bm, uvl):
    box(bm, uvl, (-3.33, -.165, 1.455), (-2.70, .165, 1.50), 1, WOOD)                     # tampa da coluna cortada
    HW = ((-2.62, .44), (-2.4, .60), (-2.1, .74), (-1.8, .85), (-1.5, .95), (-1.2, 1.01), (-.6, 1.07), (0, 1.08), (.6, 1.02), (1.2, .91), (1.8, .70), (2.3, .44), (2.6, .22), (2.75, .05))
    W = 9; V = [[bm.verts.new((x, h * (2 * k / W - 1), .425)) for k in range(W + 1)] for x, h in HW]
    for i in range(len(V) - 1):                                                            # fundo fechado sob o piso
        for k in range(W):
            f = bm.faces.new((V[i][k], V[i + 1][k], V[i + 1][k + 1], V[i][k + 1])); f.material_index = 1
            for l in f.loops: l[uvl].uv = (l.vert.co.x * .4 % 1 if False else (l.vert.co.x + 3) / 6, .30 + .12 * (.5 + l.vert.co.y / 2.2))
    for z in (.55, 1.12):
        for s in (1, -1): box(bm, uvl, (-3.32, s * .135 - .018, z - .045), (-2.98, s * .135 + .018, z + .045), 1, METAL)
extra(bm, uvl); bm.to_mesh(o.data); bm.free()
drop('CAB_tmp'); c = mesh_obj('CAB_tmp', lambda bm, uvl: (tube(bm, sag(Vector((3.10, 0, 1.70)), AXIS(4.72) + Vector((.13, 0, 0)), .05), .024, 0, uvl), coil(bm, Vector((3.09, 0, 1.60)), Vector((.12, 0, 1)), .19, .026, uvl, 3, 20)), (rope,))
c.data.uv_layers[0].name = o.data.uv_layers.active.name
for x in bpy.context.selected_objects: x.select_set(False)
o.hide_set(False); o.select_set(True); c.select_set(True); bpy.context.view_layer.objects.active = o; bpy.ops.object.join(); o.data.materials.clear if False else None

# colisao
for x in [x for x in D if x.name.startswith('UCX_SM_Veleiro_Pequeno')]: D.remove(x)
H = []
def hull(vs):
    u = bpy.data.meshes.new('u'); u.from_pydata([tuple(v) for v in vs], [], []); b = bmesh.new(); b.from_mesh(u); bmesh.ops.convex_hull(b, input=b.verts); b.to_mesh(u); b.free()
    x = D.new(f'UCX_SM_Veleiro_Pequeno_{len(H):02d}', u); bpy.context.scene.collection.objects.link(x); H.append(x)
W = [(-2.65, .70, .46), (-2.1, 1.0, .72), (-1.5, 1.24, .94), (-.6, 1.34, 1.08), (.6, 1.30, 1.02), (1.4, 1.10, .84), (2.0, .85, .58), (2.6, .45, .22)]
for a, b in zip(W, W[1:]):
    hull([(x, s * i * 1.02, z) for x, h, i in (a, b) for s in (-1, 1) for z in (.08, .49)])
    for s in (-1, 1): hull([(x, s * y, z) for x, h, i in (a, b) for y in (h, i) for z in (.35, 1.31)])
hull([(x, y, z) for x in (-3.25, -2.6) for y in (-.55, .55) for z in (.35, 1.46)])
hull([(2.55, y, z) for y in (-.45, .45) for z in (.2, 1.36)] + [(3.25, y, z) for y in (-.1, .1) for z in (.5, 1.75)])
for x0, x1, h in ((-1.92, -1.36, .95), (.22, .70, 1.0), (1.98, 2.4, .6)): hull([(x, y, z) for x in (x0, x1) for y in (-h, h) for z in (1.0, 1.09)])
hull([AXIS(z) + Vector((.13 * math.cos(t), .13 * math.sin(t), 0)) for z in (.45, 5.1) for t in np.linspace(0, 2 * math.pi, 8, endpoint=False)])

def export(name, objs, at=Vector()):
    for x in bpy.context.selected_objects: x.select_set(False)
    keep = [(x, x.name, x.location.copy()) for x in objs]
    for x in objs: x.hide_set(False); x.select_set(True); x.location = x.location - at
    bpy.context.view_layer.objects.active = objs[0]; bpy.context.view_layer.update()
    bpy.ops.export_scene.fbx(filepath=OUT + name + '.fbx', use_selection=True, object_types={'MESH'}, apply_scale_options='FBX_SCALE_NONE', mesh_smooth_type='FACE', add_leaf_bones=False, path_mode='STRIP')
    for x, n, l in keep: x.location = l
def named(ob, name, fn):
    old = D.get(name)
    if old and old is not ob: old.name = 'TMP_old'
    was = ob.name; ob.name = name; fn(); ob.name = was
    if old and old is not ob: old.name = name
def bake_origin(ob, at):
    from mathutils import Matrix
    ob.data.transform(Matrix.Translation(-at)); ob.location = at
if D['SM_Veleiro_Vela'].location.length < .01: bake_origin(D['SM_Veleiro_Vela'], SAIL_AT)
drop('SM_Veleiro_Cabos')
named(o, 'SM_Veleiro_Pequeno', lambda: export('SM_Veleiro_Pequeno', [o] + H))
for n in ('SM_Veleiro_Vela', 'SM_Veleiro_Leme', 'SM_Veleiro_Fita', 'SM_Veleiro_Escota'): export(n, [D[n]], D[n].location.copy())
D['SM_Veleiro_Pequeno'].hide_set(True)
for x in H: x.hide_set(True)
for nd in o.data.materials[0].node_tree.nodes:
    if nd.type == 'TEX_IMAGE':
        t = [l.to_node.type for l in nd.outputs[0].links]; k = 'BaseColor' if 'BSDF_PRINCIPLED' in t else 'Normal' if 'NORMAL_MAP' in t else None
        if k: i = nd.image; i.filepath_raw = OUT + f'T_Veleiro_{k}.png'; i.file_format = 'PNG'; i.save(); i.pack()
print('casco', sum(len(p.vertices) - 2 for p in o.data.polygons), [m.name for m in o.data.materials], 'colisao', len(H))
for n in ('SM_Veleiro_Vela', 'SM_Veleiro_Leme', 'SM_Veleiro_Fita', 'SM_Veleiro_Escota'): print(n, sum(len(p.vertices) - 2 for p in D[n].data.polygons), [round(x, 2) for x in D[n].location], [m.name for m in D[n].data.materials])
