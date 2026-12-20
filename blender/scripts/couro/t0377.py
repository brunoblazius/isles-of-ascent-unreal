import bpy, numpy as np, bmesh, math
from mathutils.bvhtree import BVHTree
from mathutils import Vector, Matrix
rig=bpy.data.objects['BB2_Rig']; body=bpy.data.objects['BB2_Body']
def rot_world(name, ang):
    pb=rig.pose.bones[name]; M=rig.matrix_world@pb.matrix; piv=M.translation.copy()
    R=Matrix.Translation(piv)@Matrix.Rotation(math.radians(ang),4,Vector((0,1,0)))@Matrix.Translation(-piv)
    pb.matrix=rig.matrix_world.inverted()@R@M; bpy.context.view_layer.update()
def pose_ref():
    for pb in rig.pose.bones: pb.matrix_basis.identity()
    bpy.context.view_layer.update(); rot_world('upperarm_l',30); rot_world('upperarm_r',-30)
def vis_weights(o, arm_no_side=True):
    dg=bpy.context.evaluated_depsgraph_get()
    bm=bmesh.new(); bm.from_object(body,dg); bm.transform(body.matrix_world); tree=BVHTree.FromBMesh(bm); bm.free()
    ev=o.evaluated_get(dg); me=ev.to_mesh(); Mw=o.matrix_world; M3=Mw.to_3x3()
    co=[Mw@v.co for v in me.vertices]; no=[(M3@v.normal).normalized() for v in me.vertices]; ev.to_mesh_clear()
    N=len(co); W=np.zeros((N,3))
    for i in range(N):
        p=co[i]; nn=no[i]
        for j,d in enumerate((Vector((0,-1,0)),Vector((0,1,0)),Vector((1 if nn.x>=0 else -1,0,0)))):
            fac=max(nn.dot(d),0.0)
            if fac>0 and tree.ray_cast(p+d*0.003,d,3.0)[0] is None: W[i,j]=fac**2
    bm=bmesh.new(); bm.from_mesh(o.data); bm.verts.ensure_lookup_table(); nb=[np.array([e.other_vert(v).index for e in v.link_edges],int) for v in bm.verts]; bm.free()
    for _ in range(3): W=np.array([(W[i]+W[nb[i]].sum(0))/(1+len(nb[i])) for i in range(N)])
    if arm_no_side:
        names={g.index:g.name for g in o.vertex_groups}
        for v in o.data.vertices:
            b=max(v.groups,key=lambda g:g.weight,default=None)
            if b and names[b.group].startswith(('upperarm','lowerarm','hand')): W[v.index,2]=0
    s=W.sum(1); nf=np.array([[max(-v.y,0),max(v.y,0),abs(v.x)] for v in no])**2; W[s<1e-4]=nf[s<1e-4]
    W=W/np.maximum(W.sum(1,keepdims=True),1e-6)
    a=o.data.attributes.get('vw') or o.data.attributes.new('vw','FLOAT_VECTOR','POINT'); a.data.foreach_set('vector',W.ravel())
def bake(o, mat, img):
    sc_=bpy.context.scene; prev=sc_.render.engine; sc_.render.engine='CYCLES'; sc_.cycles.samples=1; sc_.render.bake.margin=12
    tn=[n for n in mat.node_tree.nodes if n.type=='TEX_IMAGE' and n.image==img]
    tn=tn[0] if tn else mat.node_tree.nodes.new('ShaderNodeTexImage'); tn.image=img; mat.node_tree.nodes.active=tn
    o.data.materials.clear(); o.data.materials.append(mat)
    for x in bpy.data.objects: x.select_set(False)
    o.select_set(True); bpy.context.view_layer.objects.active=o; bpy.ops.object.bake(type='EMIT'); img.save()
    sc_.render.engine=prev
bpy.app.driver_namespace['ioa_tools']=dict(pose_ref=pose_ref,vis_weights=vis_weights,bake=bake)
