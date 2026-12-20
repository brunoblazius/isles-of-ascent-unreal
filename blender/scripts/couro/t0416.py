import bpy, numpy as np, bmesh
from mathutils import Vector, Matrix
from mathutils.bvhtree import BVHTree
T=bpy.app.driver_namespace['ioa_tools']; T['pose_ref']()
g0=bpy.data.objects['GEN_Couro_Full']; g0.location.x=0; bpy.context.view_layer.update()
rig=bpy.data.objects['BB2_Rig']; body=bpy.data.objects['BB2_Body']; g=bpy.data.objects['GEN_Couro_Full']
dg=bpy.context.evaluated_depsgraph_get()
def bvh(o):
    bm=bmesh.new(); bm.from_object(o,dg); bm.transform(o.matrix_world); t=BVHTree.FromBMesh(bm); bm.free(); return t
GT=bvh(g); BT=bvh(body)
S={}
for pb in rig.pose.bones:
    S[pb.name]=np.array(rig.matrix_world@pb.matrix@pb.bone.matrix_local.inverted()@rig.matrix_world.inverted())
def posed(o):
    ev=o.evaluated_get(dg); me=ev.to_mesh(); Mw=o.matrix_world; M3=Mw.to_3x3()
    P=np.array([tuple(Mw@v.co) for v in me.vertices]); Nn=np.array([tuple((M3@v.normal).normalized()) for v in me.vertices]); ev.to_mesh_clear(); return P,Nn
def lbs(o):
    names={vg.index:vg.name for vg in o.vertex_groups}
    Ms=np.zeros((len(o.data.vertices),4,4))
    for v in o.data.vertices:
        ws=[(names[gr.group],gr.weight) for gr in v.groups if names[gr.group] in S and gr.weight>0]
        tw=sum(w for _,w in ws) or 1
        Ms[v.index]=sum(S[n]*(w/tw) for n,w in ws) if ws else np.eye(4)
    return Ms
def nbrs(o):
    bm=bmesh.new(); bm.from_mesh(o.data); bm.verts.ensure_lookup_table()
    r=[np.array([e.other_vert(v).index for e in v.link_edges],int) for v in bm.verts]; bm.free(); return r
def project(o, outer, skip=None, lo=-0.006, hi=0.022, smooth=3, both_layers=True):
    P,Nn=posed(o); N=len(P); D=np.zeros((N,3)); ok=np.zeros(N,bool)
    for i in outer:
        if skip is not None and skip[i]: continue
        p=Vector(P[i]); n=Vector(Nn[i]); best=None
        for sgn in (1,-1):
            h=GT.ray_cast(p-n*0.002*sgn, n*sgn, 0.03)
            if h[0] is not None:
                d=(h[0]-p).dot(n)
                if best is None or abs(d)<abs(best): best=d
        if best is None: continue
        d=min(max(best,lo),hi)
        bh=BT.ray_cast(p,-n,0.05)
        if bh[0] is not None:
            gap=(p-bh[0]).dot(n)+d
            if gap<0.003: d+= 0.003-gap
        D[i]=Nn[i]*d; ok[i]=True
    nb=nbrs(o)
    for _ in range(smooth):
        D2=D.copy()
        for i in outer:
            if len(nb[i]): 
                m=nb[i][np.isin(nb[i],outer)]
                if len(m): D2[i]=0.5*D[i]+0.5*D[m].mean(0)
        D=D2
    return P,Nn,D,ok
bpy.app.driver_namespace['ioa_proj']=dict(project=project,lbs=lbs,posed=posed,bvh=bvh)
print('ready')