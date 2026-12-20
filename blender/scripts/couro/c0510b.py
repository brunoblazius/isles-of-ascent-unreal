import bpy, bmesh, numpy as np, math, os
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from mathutils.kdtree import KDTree
import ioa_char as C; ss=C._ss
def torso_pipeline():
    S=bpy.app.driver_namespace['ioa_samp']; G=S['G']; nbr=S['nbr']; B=bpy.app.driver_namespace['ioa_build_iso2']
    X=bpy.app.driver_namespace['ioa_proj']; apply=bpy.app.driver_namespace['ioa_apply']; T=bpy.app.driver_namespace['ioa_tools']
    lab=bpy.app.driver_namespace['gen_lab']
    body=bpy.data.objects['BB2_Body']; rig=bpy.data.objects['BB2_Rig']
    for k in body.data.shape_keys.key_blocks: k.value=0
    for pb in rig.pose.bones: pb.matrix_basis.identity()
    bpy.context.view_layer.update()
    rest=np.array([tuple(v.co) for v in body.data.vertices]); z=rest[:,2]; x=rest[:,0]
    RW=rig.matrix_world
    def bone(n): return np.array(RW@rig.data.bones[n].head_local)
    def lapf(f,it):
        f=f.astype(float)
        for _ in range(it): f=0.5*f+0.5*np.array([f[nb].mean() if len(nb) else f[i] for i,nb in enumerate(nbr)])
        return f
    torsoG=np.isin(G,['torso','pelvis','neck'])|((G=='uarm')&(np.abs(x)<0.20))
    vb=((lab==2)&torsoG&(z>0.97)&(z<1.47)) | (np.isin(G,['torso','pelvis'])&(z>0.955)&(z<1.15))
    vf=np.where(torsoG,lapf(vb,10),0)
    _,_,shirt_f,_=S['torso_smooth']; shS,veS=S['shell']
    upG=np.isin(G,['torso','pelvis','uarm','neck'])
    sf=np.where(upG&(z>0.88)&(z<1.25), 1.0, np.where(upG,shirt_f,0))
    sf=np.where((G=='uarm')&(z<1.45), np.maximum(sf,1.0), sf)
    def slit(c):
        if c.y>-0.02 or c.z<1.355: return 1.0
        w=0.004+0.014*ss(1.355,1.42,c.z)
        return 0.5*abs(c.x)/w if abs(c.x)<w else 1.0
    def hem(c):
        return 0.970+0.036*min((abs(c.x)/0.12)**1.3,1.0)
    def vest_an(c): return min(1.0,max(0.0,0.5+(c.z-hem(c))*60))
    ref=lambda c: c.y<0 and c.z>1.24 and abs(c.x)<0.12
    shirt_cuts=[(lambda c:c.z<1.1 and abs(c.x)<0.26, np.array([0,0,0.915]), np.array([0,0,-1.0]))]
    for s_,sx in (('l',1),('r',-1)):
        h=bone('upperarm_'+s_); e=bone('lowerarm_'+s_); d1=(e-h)/np.linalg.norm(e-h)
        shirt_cuts.append(((lambda c,sx=sx: c.x*sx>0.17), h+d1*0.13, d1))
    for n in ('CL3_Torso_ColeteCouro','CL3_Torso_Camisa','CL3_Torso_Colete'):
        o=bpy.data.objects.get(n)
        if o: bpy.data.objects.remove(o)
    flare=(0.009*ss(1.0,0.91,z))[:,None]*np.array([tuple(v.normal) for v in body.data.vertices])
    sh=B('CL3_Torso_Camisa', shS+flare, sf, 0.0025, 0.0025, shirt_cuts, slit, ref, 2)
    ve=B('CL3_Torso_Colete', veS, vf, 0.004, 0.005, [], vest_an, lambda c: c.z>0.95 and c.z<1.5, 2)
    T['pose_ref']()
    Nv=len(ve.data.vertices)//2; Ns=len(sh.data.vertices)//2
    P,Nn,D,ok=X['project'](ve,np.arange(Nv),None,-0.004,0.015,smooth=12)
    apply(ve,P,D,[(i,i+Nv) for i in range(Nv)])
    bpy.context.view_layer.update(); dg=bpy.context.evaluated_depsgraph_get()
    bm=bmesh.new(); bm.from_object(ve,dg); bm.transform(ve.matrix_world); VT=BVHTree.FromBMesh(bm); bm.free()
    Pv,_=X['posed'](ve); kd=KDTree(Nv)
    for i in range(Nv): kd.insert(Vector(Pv[i]),i)
    kd.balance()
    P,Nn=X['posed'](sh)
    skip=np.zeros(len(P),bool); cap=np.full(len(P),np.inf); near=np.full(len(P),9.0)
    for i in range(Ns):
        h=VT.ray_cast(Vector(P[i])-Vector(Nn[i])*0.002, Vector(Nn[i]), 0.04)
        if h[0] is not None: skip[i]=True; cap[i]=(h[0]-Vector(P[i])).dot(Vector(Nn[i]))-0.006
        else: near[i]=kd.find(Vector(P[i]))[2]
    P,Nn,D,ok=X['project'](sh,np.arange(Ns),skip,-0.006,0.022,smooth=4)
    for i in range(Ns):
        if skip[i]: D[i]=Nn[i]*min(0.0,cap[i])
        elif near[i]<0.035:
            d=D[i]@Nn[i]; lim=0.002+0.010*max(0,(near[i]-0.01)/0.025)
            if d>lim: D[i]=Nn[i]*lim
    apply(sh,P,D,[(i,i+Ns) for i in range(Ns)])
    bpy.context.view_layer.update(); dg=bpy.context.evaluated_depsgraph_get()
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
        apply(sh,P,D,[(i,i+Ns) for i in range(Ns)])
    return sh,ve,nf
bpy.app.driver_namespace['torso_pipeline']=torso_pipeline
sh,ve,nf=torso_pipeline(); print('ok',nf)
for n,mn in (('CL3_Torso_Camisa','PV_Teal'),('CL3_Torso_Colete','PV_Brown')):
    o=bpy.data.objects[n]; o.data.materials.clear(); o.data.materials.append(bpy.data.materials[mn])
for pb in bpy.data.objects['BB2_Rig'].pose.bones: pb.matrix_basis.identity()
kb=bpy.data.objects['BB2_Body'].data.shape_keys.key_blocks
for k in ('Fit_Torso_Couro','Fit_Legs_Couro'): kb[k].value=1
for o in bpy.data.objects:
    if o.type=='MESH': o.hide_set(o.name not in {'BB2_Body','CL3_Torso_Camisa','CL3_Torso_Colete'})