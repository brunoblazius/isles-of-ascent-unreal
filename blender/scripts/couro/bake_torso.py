# Joins CL3_Torso_Camisa + CL3_Torso_Colete, UVs them, bakes from GEN_Couro_Full and from the back reference,
# exports SKM_Couro_Colete.fbx. Run in Blender after run_all.py and the torso pipeline (c0510b, c0509b).
import bpy, os, math, sys
sys.path.append(r"C:\Users\Bruno Blazius\Project\isles-of-ascent-unreal\blender\scripts")
import ioa_char as C
D = r"C:\Users\Bruno Blazius\Project\isles-of-ascent-unreal\blender\Estilizados\Modular"
P = r"C:\Users\Bruno Blazius\AppData\Local\Temp\claude\s\655987477378\scratchpad\proj"
REF = r"C:\Users\Bruno Blazius\Project\isles-of-ascent-unreal\SourceArt\Characters\Reference\REF_Outfit_Couro_Back.png"
body = bpy.data.objects['BB2_Body']; rig = bpy.data.objects['BB2_Rig']
for k in body.data.shape_keys.key_blocks: k.value = 0
old = bpy.data.objects.get('CL3_Torso_ColeteCouro')
if old: bpy.data.objects.remove(old)
sh = bpy.data.objects['CL3_Torso_Camisa']; ve = bpy.data.objects['CL3_Torso_Colete']
for o, val in ((sh, 0.0), (ve, 1.0)):
    a = o.data.attributes.get('part') or o.data.attributes.new('part', 'FLOAT', 'POINT')
    a.data.foreach_set('value', [val] * len(o.data.vertices)); o.data.materials.clear()
for x in bpy.data.objects: x.select_set(False)
sh.hide_set(False); ve.hide_set(False); sh.select_set(True); ve.select_set(True)
bpy.context.view_layer.objects.active = sh; bpy.ops.object.join()
o = sh; o.name = 'CL3_Torso_ColeteCouro'; o.data.name = 'SKM_Couro_Colete'
bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT')
bpy.ops.uv.smart_project(angle_limit=math.radians(60), island_margin=0.003); bpy.ops.object.mode_set(mode='OBJECT')
bpy.app.driver_namespace['ioa_tools']['pose_ref']()
g = bpy.data.objects['GEN_Couro_Full']; g.hide_set(False); g.location.x = 0

def proj_mat(name, weight):
    """Emission material: back reference image projected orthographically (weight=False),
    or the back-facing weight 0.5+3*normal.y (weight=True)."""
    m = bpy.data.materials.get(name) or bpy.data.materials.new(name); m.use_nodes = True
    nt = m.node_tree; nt.nodes.clear(); L = nt.links.new
    out = nt.nodes.new('ShaderNodeOutputMaterial'); em = nt.nodes.new('ShaderNodeEmission'); L(em.outputs[0], out.inputs[0])
    geo = nt.nodes.new('ShaderNodeNewGeometry'); sep = nt.nodes.new('ShaderNodeSeparateXYZ')
    tgt = nt.nodes.new('ShaderNodeTexImage')  # bake target, unconnected
    if weight:
        L(geo.outputs['Normal'], sep.inputs[0])
        ma = nt.nodes.new('ShaderNodeMath'); ma.operation = 'MULTIPLY_ADD'; ma.use_clamp = True
        ma.inputs[1].default_value = 3.0; ma.inputs[2].default_value = 0.5
        L(sep.outputs['Y'], ma.inputs[0]); L(ma.outputs[0], em.inputs['Color'])
    else:
        L(geo.outputs['Position'], sep.inputs[0]); pxm = 850 / 1.80
        u = nt.nodes.new('ShaderNodeMath'); u.operation = 'MULTIPLY_ADD'
        u.inputs[1].default_value = -pxm / 384; u.inputs[2].default_value = 184 / 384; L(sep.outputs['X'], u.inputs[0])
        v = nt.nodes.new('ShaderNodeMath'); v.operation = 'MULTIPLY_ADD'
        v.inputs[1].default_value = pxm / 952; v.inputs[2].default_value = 92 / 952; L(sep.outputs['Z'], v.inputs[0])
        cmb = nt.nodes.new('ShaderNodeCombineXYZ'); L(u.outputs[0], cmb.inputs[0]); L(v.outputs[0], cmb.inputs[1])
        ref = nt.nodes.new('ShaderNodeTexImage'); ref.image = bpy.data.images.load(REF, check_existing=True)
        ref.extension = 'EXTEND'; L(cmb.outputs[0], ref.inputs[0]); L(ref.outputs['Color'], em.inputs['Color'])
    m.use_fake_user = True
    return m

sc = bpy.context.scene; prev = sc.render.engine; sc.render.engine = 'CYCLES'; sc.cycles.samples = 1; bk = sc.render.bake
def bake_img(name, typ, cs, sel, mat, path, margin=16, **kw):
    old = bpy.data.images.get(name)
    if old: bpy.data.images.remove(old)
    im = bpy.data.images.new(name, 2048, 2048, alpha=True); im.colorspace_settings.name = cs
    tn = next(n for n in mat.node_tree.nodes if n.type == 'TEX_IMAGE' and not n.inputs[0].links)
    tn.image = im; mat.node_tree.nodes.active = tn
    o.data.materials.clear(); o.data.materials.append(mat)
    bk.use_selected_to_active = sel; bk.margin = margin; bk.cage_extrusion = 0.035; bk.max_ray_distance = 0.09; bk.use_cage = False
    for x in bpy.data.objects: x.select_set(False)
    if sel: g.select_set(True)
    o.select_set(True); bpy.context.view_layer.objects.active = o
    bpy.ops.object.bake(type=typ, **kw)
    im.filepath_raw = path; im.file_format = 'PNG'; im.save(); return im
tm = bpy.data.materials['BAKE_TGT']
bake_img('T_Couro_Colete_Gen', 'DIFFUSE', 'sRGB', True, tm, os.path.join(D, 'T_Couro_Colete_Gen.png'), pass_filter={'COLOR'})
bpy.data.images.remove(bake_img('NRAW', 'NORMAL', 'Non-Color', True, tm, os.path.join(D, 'T_Couro_Colete_NormalRaw.png'), normal_space='TANGENT'))
bake_img('T_Part', 'EMIT', 'sRGB', False, bpy.data.materials['BAKE_Part'], P + r"\T_Part.png")
bpy.data.images.remove(bake_img('COV_Colete', 'EMIT', 'sRGB', False, bpy.data.materials['BAKE_Cover'], P + r"\COV_Colete.png", margin=0))
bpy.data.images.remove(bake_img('REFB', 'EMIT', 'sRGB', False, proj_mat('BAKE_RefBack', False), P + r"\REFB_Colete.png"))
bpy.data.images.remove(bake_img('BACKW', 'EMIT', 'Non-Color', False, proj_mat('BAKE_BackW', True), P + r"\BACKW_Colete.png"))
o.data.materials.clear(); o.data.materials.append(bpy.data.materials['M_Couro_Colete'])
sc.render.engine = prev; g.hide_set(True)
for pb in rig.pose.bones: pb.matrix_basis.identity()
bpy.context.view_layer.update()
C.export_fbx(rig, [o], os.path.join(D, 'SKM_Couro_Colete.fbx'))
nt = bpy.data.materials['M_Couro_Colete'].node_tree; nm_ = next(n for n in nt.nodes if n.type == 'NORMAL_MAP')
for t in [n for n in nt.nodes if n.type == 'TEX_IMAGE']:
    t.image = bpy.data.images['T_Couro_Colete_Normal'] if any(l.to_node == nm_ for l in t.outputs['Color'].links) else bpy.data.images['PRE_Colete']
bpy.ops.wm.save_mainfile(); print('baked', len(o.data.vertices))
