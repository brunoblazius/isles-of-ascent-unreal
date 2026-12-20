import bpy, numpy as np, bmesh, math
from mathutils import Vector
import ioa_char as C
S=bpy.app.driver_namespace['ioa_samp']; Mk=S['masks']; G=S['G']; nbr=S['nbr']
body=bpy.data.objects['BB2_Body']; rig=bpy.data.objects['BB2_Rig']; ss=C._ss
rest=np.array([tuple(v.co) for v in body.data.vertices]); nrm=np.array([tuple(v.normal) for v in body.data.vertices]); z=rest[:,2]
def dil(m,k):
    for _ in range(k): m=m|np.array([m[nb].any() for nb in nbr])
    return m
def ero(m,k):
    for _ in range(k): m=m&np.array([m[nb].all() for nb in nbr])
    return m
torsoG=np.isin(G,['torso','pelvis','neck'])
v0=(Mk['vest']&(z<1.455))|(torsoG&(z>0.965)&(z<1.04))
vest_ext=ero(dil(v0,5),5)&torsoG&(z<1.455)
print('vest',v0.sum(),'->',vest_ext.sum())
S['vest_ext']=vest_ext
def lap(co, sel, it):
    co=co.copy(); idx=np.nonzero(sel)[0]
    for _ in range(it):
        new=co.copy()
        for i in idx: new[i]=0.5*co[i]+0.5*co[nbr[i]].mean(0)
        co=new
    return co
boots_ext=np.isin(G,['calf','foot'])&(z<0.275)
bco=rest+nrm*(0.004+0.010*ss(0.0,0.04,z)+0.010*ss(0.19,0.25,z))[:,None]
toes=boots_ext&(z<0.10); sm=lap(bco,toes,80)
d=np.linalg.norm(bco-sm,axis=1); sm[toes]+=nrm[toes]*np.minimum(d[toes],0.012)[:,None]
S['boot_co']=sm
print('toe shift max',d[toes].max().round(4))