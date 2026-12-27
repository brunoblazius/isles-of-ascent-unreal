"""Fogueira: reduz o modelo do Meshy, passa cor e relevo para uma malha leve com UV nova, exporta o FBX e desenha o icone.
Uso: blender -b blender/Itens/Fogueira_Bruta.blend -P blender/scripts/fogueira_malha.py   (objeto GEN_Fogueira no arquivo)"""
import bpy, bmesh, math, os, time
import numpy as np
from mathutils import Vector
R = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); OUT = os.path.join(R, 'blender', 'Itens', 'Export', '')
TRIS, SIZE, t0 = 24000, 2048, time.time()
D = bpy.data.objects; sc = bpy.context.scene; high = D['GEN_Fogueira']
def so(*o):
    bpy.ops.object.select_all(action='DESELECT')
    for q in o: q.select_set(True)
    bpy.context.view_layer.objects.active = o[-1]
low = high.copy(); low.data = high.data.copy(); low.name = low.data.name = 'SM_Station_Fogueira'; sc.collection.objects.link(low); so(low)
bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.mesh.remove_doubles(threshold=.00002); bpy.ops.object.mode_set(mode='OBJECT')   # costuras abririam
tris = sum(len(p.vertices) - 2 for p in low.data.polygons); d = low.modifiers.new('d', 'DECIMATE'); d.ratio = TRIS / tris; d.use_collapse_triangulate = True; bpy.ops.object.modifier_apply(modifier='d')
while low.data.uv_layers: low.data.uv_layers.remove(low.data.uv_layers[0])
low.data.uv_layers.new(name='UVMap'); bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.mesh.normals_make_consistent(inside=False); bpy.ops.uv.smart_project(angle_limit=1.15, island_margin=.003); bpy.ops.object.mode_set(mode='OBJECT')
for p in low.data.polygons: p.use_smooth = True
print('INFO tris', tris, '->', len(low.data.polygons), round(time.time() - t0), 's')
low.data.materials.clear(); m = bpy.data.materials.new('M_Station_Fogueira'); m.use_nodes = True; low.data.materials.append(m); nt = m.node_tree; tex = nt.nodes.new('ShaderNodeTexImage'); nt.nodes.active = tex
for q in high.data.materials:
    b = next(n for n in q.node_tree.nodes if n.type == 'BSDF_PRINCIPLED'); b.inputs['Metallic'].default_value = 0
    for l in list(b.inputs['Metallic'].links): q.node_tree.links.remove(l)
sc.render.engine = 'CYCLES'; sc.cycles.samples = 4; so(high, low); I = {}
for kind, n in (('DIFFUSE', 'BaseColor'), ('NORMAL', 'Normal')):
    im = bpy.data.images.new('T_Station_Fogueira_' + n, SIZE, SIZE); im.colorspace_settings.name = 'Non-Color' if n == 'Normal' else 'sRGB'; tex.image = im
    kw = dict(pass_filter={'COLOR'}) if kind == 'DIFFUSE' else dict(normal_space='TANGENT', normal_g='NEG_Y')
    bpy.ops.object.bake(type=kind, use_selected_to_active=True, cage_extrusion=.008, max_ray_distance=.02, margin=8, **kw)
    im.filepath_raw = OUT + im.name + '.png'; im.file_format = 'PNG'; im.save(); I[n] = im; print('INFO', n, round(time.time() - t0), 's')
b = next(n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED'); b.inputs['Roughness'].default_value = .85; tex.image = I['BaseColor']; nt.links.new(tex.outputs[0], b.inputs['Base Color'])
t2 = nt.nodes.new('ShaderNodeTexImage'); t2.image = I['Normal']; nm = nt.nodes.new('ShaderNodeNormalMap'); nt.links.new(t2.outputs[0], nm.inputs['Color']); nt.links.new(nm.outputs[0], b.inputs['Normal'])
hm = high.data; D.remove(high); bpy.data.meshes.remove(hm); bpy.data.orphans_purge(do_recursive=True)
# colisao: o anel de pedras e as toras
P = np.array([v.co for v in low.data.vertices]); print('INFO caixa', P.min(0).round(3), P.max(0).round(3)); H = []
for i, (r0, r1, z0, z1) in enumerate(((.56, .52, 0, .16), (.34, .10, .16, .60))):
    bm = bmesh.new(); [bm.verts.new((r * math.cos(a), r * math.sin(a), z)) for r, z in ((r0, z0), (r1, z1)) for a in np.linspace(0, 2 * math.pi, 12, endpoint=False)]
    bmesh.ops.convex_hull(bm, input=bm.verts); me = bpy.data.meshes.new('u'); bm.to_mesh(me); bm.free(); u = D.new(f'UCX_SM_Station_Fogueira_{i:02d}', me); sc.collection.objects.link(u); H.append(u)
so(*H, low); bpy.ops.export_scene.fbx(filepath=OUT + 'SM_Station_Fogueira.fbx', use_selection=True, object_types={'MESH'}, apply_scale_options='FBX_SCALE_NONE', mesh_smooth_type='FACE', add_leaf_bones=False, path_mode='STRIP')
for u in H: D.remove(u)
for im in I.values(): im.pack()
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(R, 'blender', 'Itens', 'Fogueira.blend'), compress=True)
# icone, com a chama
old = set(D); bpy.ops.import_scene.fbx(filepath=OUT + 'SM_Station_Fogueira_Chama.fbx'); F = [o for o in D if o not in old and o.type == 'MESH']
fm = bpy.data.materials.new('chama'); fm.use_nodes = True; e = fm.node_tree.nodes.new('ShaderNodeEmission'); g = fm.node_tree.nodes.new('ShaderNodeValToRGB'); s = fm.node_tree.nodes.new('ShaderNodeSeparateXYZ'); t = fm.node_tree.nodes.new('ShaderNodeTexCoord')
k = fm.node_tree; k.links.new(t.outputs['Generated'], s.inputs[0]); k.links.new(s.outputs['Z'], g.inputs[0]); k.links.new(g.outputs[0], e.inputs[0]); k.links.new(e.outputs[0], next(n for n in k.nodes if n.type == 'OUTPUT_MATERIAL').inputs[0]); e.inputs[1].default_value = 1.3
g.color_ramp.elements[0].color = (1, .62, .12, 1); g.color_ramp.elements[1].color = (1, .22, .02, 1)
for o in F: o.data.materials.clear(); o.data.materials.append(fm); o.scale = [q * 1.15 for q in o.scale]; print('INFO chama', [round(q, 2) for q in o.dimensions], o.location[:])
for n, en, rot in (('a', 3.2, (45, 0, 35)), ('b', 1.2, (60, 0, -120))):
    l = bpy.data.lights.new(n, 'SUN'); l.energy = en; o = D.new(n, l); sc.collection.objects.link(o); o.rotation_euler = [math.radians(q) for q in rot]
w = bpy.data.worlds.new('w'); w.use_nodes = True; bg = next(n for n in w.node_tree.nodes if n.type == 'BACKGROUND'); bg.inputs[0].default_value = (.8, .85, .9, 1); bg.inputs[1].default_value = .6; sc.world = w
c = bpy.data.cameras.new('c'); c.type = 'ORTHO'; c.ortho_scale = 1.22; o = D.new('c', c); sc.collection.objects.link(o); o.location = (1.6, -2.6, 1.9); o.rotation_euler = (Vector((0, 0, .27)) - o.location).to_track_quat('-Z', 'Y').to_euler(); sc.camera = o
sc.cycles.samples = 48; sc.render.film_transparent = True; sc.render.resolution_x = sc.render.resolution_y = 512; sc.view_settings.view_transform = 'Standard'; sc.render.filepath = OUT + 'T_Icon_Fogueira.png'; bpy.ops.render.render(write_still=True); print('INFO fim', round(time.time() - t0), 's')
