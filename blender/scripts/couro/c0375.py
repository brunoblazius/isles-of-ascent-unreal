import bpy, numpy as np, bmesh, math
from mathutils import Vector
import ioa_char as C; ss=C._ss
S=bpy.app.driver_namespace['ioa_samp']; G=S['G']
body=bpy.data.objects['BB2_Body']; rig=bpy.data.objects['BB2_Rig']
def build_iso2(name, co, field, th, wrap, cuts=(), analytic=None, refine=None, refine_cuts=2):
    me=body.data.copy(); me.name=name
    o=bpy.data.objects.new(name,me); bpy.context.scene.collection.objects.link(o)
    o.parent=rig; o.matrix_parent_inverse=body.matrix_parent_inverse.copy(); o.matrix_basis=body.matrix_basis.copy()
    if me.shape_keys: o.shape_key_clear()
    for ca in list(me.color_attributes): me.color_attributes.remove(ca)
    me.vertices.foreach_set('co',co.ravel())
    bm=bmesh.new(); bm.from_mesh(me); bm.verts.ensure_lookup_table()
    fl=bm.verts.layers.float.new('iso')
    for v in bm.verts: v[fl]=field[v.index]
    bmesh.ops.delete(bm, geom=[f for f in bm.faces if max(v[fl] for v in f.verts)<0.5], context='FACES_ONLY')
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context='VERTS')
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=0.0005)
    if refine:
        for _ in range(refine_cuts):
            es=[e for e in bm.edges if refine(e.verts[0].co) and refine(e.verts[1].co)]
            if es: bmesh.ops.subdivide_edges(bm, edges=es, cuts=1, use_grid_fill=True)
    if analytic:
        for v in bm.verts: v[fl]=min(v[fl], analytic(v.co))
    cross=[e for e in bm.edges if (e.verts[0][fl]-0.5)*(e.verts[1][fl]-0.5)<0]
    newv=set()
    for e in cross:
        a,b=e.verts; fa,fb=a[fl],b[fl]; t=(0.5-fa)/(fb-fa)
        ne,nv=bmesh.utils.edge_split(e,a,t); nv[fl]=0.5; newv.add(nv)
    for f in list(bm.faces):
        vs=[v for v in f.verts if v in newv]
        if len(vs)==2: bmesh.ops.connect_verts(bm, verts=vs)
    bmesh.ops.delete(bm, geom=[f for f in bm.faces if sum(v[fl] for v in f.verts)/len(f.verts)<0.5], context='FACES_ONLY')
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context='VERTS')
    for (sel, p, n) in cuts:
        faces=[f for f in bm.faces if sel(f.calc_center_median())]
        if not faces: continue
        geom=list({v for f in faces for v in f.verts})+list({e for f in faces for e in f.edges})+faces
        bmesh.ops.bisect_plane(bm, geom=geom, plane_co=Vector(p), plane_no=Vector(n), dist=0.0002)
        kill=[f for f in bm.faces if sel(f.calc_center_median()) and (np.array(f.calc_center_median())-p)@n>0]
        bmesh.ops.delete(bm, geom=kill, context='FACES')
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context='VERTS')
    bm.to_mesh(me); bm.free()
    for m in list(o.modifiers): o.modifiers.remove(m)
    for x in bpy.data.objects: x.select_set(False)
    bpy.context.view_layer.objects.active=o; o.select_set(True)
    if wrap:
        sw=o.modifiers.new('Sw','SHRINKWRAP'); sw.target=body; sw.wrap_method='NEAREST_SURFACEPOINT'; sw.wrap_mode='OUTSIDE'; sw.offset=wrap
        bpy.ops.object.modifier_apply(modifier='Sw')
    sol=o.modifiers.new('Sol','SOLIDIFY'); sol.thickness=th; sol.offset=-1; sol.use_rim=True; sol.use_even_offset=False; sol.use_quality_normals=True
    bpy.ops.object.modifier_apply(modifier='Sol')
    # weights for subdivided verts come interpolated by bmesh; make sure every vertex has weights
    o.modifiers.new('Armature','ARMATURE').object=rig; me.materials.clear()
    return o
bpy.app.driver_namespace['ioa_build_iso2']=build_iso2
print('ok')