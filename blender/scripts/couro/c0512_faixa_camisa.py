import bpy, bmesh, numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
X=bpy.app.driver_namespace['ioa_proj']; apply=bpy.app.driver_namespace['ioa_apply']; T=bpy.app.driver_namespace['ioa_tools']
sh=bpy.data.objects['CL3_Torso_Camisa']; Ns=len(sh.data.vertices)//2
bm=bmesh.new(); bm.from_mesh(sh.data); bm.verts.ensure_lookup_table()
nb=[np.array([e.other_vert(v).index for e in v.link_edges if e.other_vert(v).index<Ns],int) for v in bm.verts[:Ns]]
bnd=np.array([any(e.other_vert(v).index>=Ns for e in v.link_edges) for v in bm.verts[:Ns]]); bm.free()
co=np.array([tuple(v.co) for v in sh.data.vertices]); o0=co[:Ns].copy(); c=o0.copy()
sel=(c[:,2]<1.03)&~bnd
for it in range(12):
    for f in (0.5,-0.52):
        m=np.array([c[n].mean(0) if len(n) else c[i] for i,n in enumerate(nb)])
        upd=c+f*(m-c); c=np.where(sel[:,None],upd,c)
d=c-o0; co[:Ns]=c; co[Ns:]+=d; sh.data.vertices.foreach_set('co',co.ravel()); sh.data.update()
print('smooth max mm',np.abs(d).max()*1000)
kb=bpy.data.objects['BB2_Body'].data.shape_keys.key_blocks
for k in kb: k.value=0
T['pose_ref'](); bpy.context.view_layer.update(); dg=bpy.context.evaluated_depsgraph_get()
pa=bpy.data.objects['CL3_Pernas_Calca']; ev=pa.evaluated_get(dg); me=ev.to_mesh(); Mw=pa.matrix_world
PT=BVHTree.FromPolygons([Mw@v.co for v in me.vertices],[tuple(p.vertices) for p in me.polygons]); ev.to_mesh_clear()
P,Nn=X['posed'](sh); D=np.zeros_like(P); nf=0
for i in range(Ns):
    q=Vector(P[i])
    if q.z>1.02: continue
    loc,nr,fi,dist=PT.find_nearest(q,0.03)
    if loc is not None and (q-loc).dot(nr)<0.004: D[i]=np.array(loc+nr*0.005)-P[i]; nf+=1
apply(sh,P,D,[(i,i+Ns) for i in range(Ns)]); print('fix',nf)
for pb in bpy.data.objects['BB2_Rig'].pose.bones: pb.matrix_basis.identity()
for k in ('Fit_Torso_Couro','Fit_Legs_Couro'): kb[k].value=1
bpy.context.view_layer.update()