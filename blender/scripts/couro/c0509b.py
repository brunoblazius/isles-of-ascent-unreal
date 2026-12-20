import bpy, bmesh, numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
X=bpy.app.driver_namespace['ioa_proj']; apply=bpy.app.driver_namespace['ioa_apply']; T=bpy.app.driver_namespace['ioa_tools']
ve=bpy.data.objects['CL3_Torso_Colete']; sh=bpy.data.objects['CL3_Torso_Camisa']
Nv=len(ve.data.vertices)//2; Ns=len(sh.data.vertices)//2
bm=bmesh.new(); bm.from_mesh(ve.data); bm.verts.ensure_lookup_table()
nb=[np.array([e.other_vert(v).index for e in v.link_edges if e.other_vert(v).index<Nv],int) for v in bm.verts[:Nv]]
bnd=np.array([any(e.other_vert(v).index>=Nv for e in v.link_edges) for v in bm.verts[:Nv]])
bm.free()
co=np.array([tuple(v.co) for v in ve.data.vertices]); o0=co[:Nv].copy()
c=o0.copy()
for it in range(30):
    for f in (0.5,-0.53):
        m=np.array([c[n].mean(0) if len(n) else c[i] for i,n in enumerate(nb)])
        upd=c+f*(m-c); upd[bnd]=c[bnd]; c=upd
d=c-o0; co[:Nv]=c; co[Nv:]+=d
ve.data.vertices.foreach_set('co',co.ravel()); ve.data.update()
print('max move mm',np.abs(d).max()*1000)
T['pose_ref'](); bpy.context.view_layer.update(); dg=bpy.context.evaluated_depsgraph_get()
ev=ve.evaluated_get(dg); me=ev.to_mesh(); Mw=ve.matrix_world
vco=[Mw@v.co for v in me.vertices]; faces=[tuple(p.vertices) for p in me.polygons if all(i<Nv for i in p.vertices)]; ev.to_mesh_clear()
VO=BVHTree.FromPolygons(vco,faces)
for it in range(2):
    bpy.context.view_layer.update()
    P,Nn=X['posed'](sh); D=np.zeros_like(P); nf=0
    for i in range(Ns):
        q=Vector(P[i])
        if q.z<0.970+0.036*min((abs(q.x)/0.12)**1.3,1.0)+0.012: continue
        loc,nr,fi,dist=VO.find_nearest(q,0.02)
        if loc is not None and (q-loc).dot(nr)>-0.005: D[i]=np.array(loc-nr*0.007)-P[i]; nf+=1
    apply(sh,P,D,[(i,i+Ns) for i in range(Ns)]); print('fix',nf)
for pb in bpy.data.objects['BB2_Rig'].pose.bones: pb.matrix_basis.identity()
bpy.context.view_layer.update()