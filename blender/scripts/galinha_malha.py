"""Galinha-do-mato, passo 1: reduz o modelo do Meshy e passa cor e relevo para uma malha leve com UV nova.
Uso: blender -b <bruta.blend> -P galinha_malha.py -- <pasta de saida>   (objeto GEN_Galinha no arquivo)"""
import bpy, sys, os, time
OUT = sys.argv[sys.argv.index('--') + 1]; os.makedirs(OUT, exist_ok=True)
TRIS, SIZE = 12000, 1024
t0 = time.time()
high = bpy.data.objects['GEN_Galinha']
bpy.context.view_layer.objects.active = high
low = high.copy(); low.data = high.data.copy(); low.name = low.data.name = 'SKM_Galinha'
bpy.context.scene.collection.objects.link(low)
tris = sum(len(p.vertices) - 2 for p in low.data.polygons)
bpy.ops.object.select_all(action='DESELECT'); low.select_set(True); bpy.context.view_layer.objects.active = low
# Weld first: seams of the generated mesh would open into cracks.
bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.mesh.remove_doubles(threshold=0.00002); bpy.ops.object.mode_set(mode='OBJECT')
d = low.modifiers.new('d', 'DECIMATE'); d.ratio = TRIS / tris; d.use_collapse_triangulate = True
bpy.ops.object.modifier_apply(modifier='d')
print('INFO tris', tris, '->', len(low.data.polygons), round(time.time() - t0))
bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT')
bpy.ops.mesh.normals_make_consistent(inside=False)
while low.data.uv_layers: 
    bpy.ops.object.mode_set(mode='OBJECT'); low.data.uv_layers.remove(low.data.uv_layers[0]); 
bpy.ops.object.mode_set(mode='OBJECT'); low.data.uv_layers.new(name='UVMap')
bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT')
bpy.ops.uv.smart_project(angle_limit=1.15, island_margin=0.004); bpy.ops.object.mode_set(mode='OBJECT')
for p in low.data.polygons: p.use_smooth = True
# The source material must bake as plain colour.
low.data.materials.clear(); mat = bpy.data.materials.new('M_Galinha'); mat.use_nodes = True; low.data.materials.append(mat)
nt = mat.node_tree; tex = nt.nodes.new('ShaderNodeTexImage'); nt.nodes.active = tex
sc = bpy.context.scene; sc.render.engine = 'CYCLES'; sc.cycles.samples = 4; sc.cycles.device = 'CPU'
for m in high.data.materials:
    b = next(n for n in m.node_tree.nodes if n.type == 'BSDF_PRINCIPLED'); b.inputs['Metallic'].default_value = 0
    for l in list(b.inputs['Metallic'].links): m.node_tree.links.remove(l)
bpy.ops.object.select_all(action='DESELECT'); high.select_set(True); low.select_set(True); bpy.context.view_layer.objects.active = low
imgs = {}
for kind, name, noncolor in (('DIFFUSE', 'T_Galinha_BaseColor', False), ('NORMAL', 'T_Galinha_Normal', True)):
    im = bpy.data.images.new(name, SIZE, SIZE); im.colorspace_settings.name = 'Non-Color' if noncolor else 'sRGB'; tex.image = im
    kw = dict(pass_filter={'COLOR'}) if kind == 'DIFFUSE' else {}
    bpy.ops.object.bake(type=kind, use_selected_to_active=True, cage_extrusion=0.006, max_ray_distance=0.015, margin=8, **kw)
    im.filepath_raw = os.path.join(OUT, name + '.png'); im.file_format = 'PNG'; im.save(); imgs[kind] = im
    print('INFO baked', kind, round(time.time() - t0))
b = next(n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED'); b.inputs['Roughness'].default_value = 0.85
tex.image = imgs['DIFFUSE']; nt.links.new(tex.outputs['Color'], b.inputs['Base Color'])
t2 = nt.nodes.new('ShaderNodeTexImage'); t2.image = imgs['NORMAL']; nm = nt.nodes.new('ShaderNodeNormalMap')
nt.links.new(t2.outputs['Color'], nm.inputs['Color']); nt.links.new(nm.outputs['Normal'], b.inputs['Normal'])
hm = high.data; bpy.data.objects.remove(high); bpy.data.meshes.remove(hm)
bpy.data.orphans_purge(do_recursive=True)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, 'galinha_malha.blend'))
print('INFO done', round(time.time() - t0))
