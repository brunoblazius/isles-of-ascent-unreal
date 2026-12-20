import bpy, numpy as np
S=bpy.app.driver_namespace['ioa_samp']; G=S['G']; nbr=S['nbr']
body=bpy.data.objects['BB2_Body']
rest=np.array([tuple(v.co) for v in body.data.vertices]); nrm=np.array([tuple(v.normal) for v in body.data.vertices]); x=rest[:,0]
torsoR=np.isin(G,['torso','pelvis','neck'])|((G=='uarm')&(np.abs(x)<0.22))
idx=np.nonzero(torsoR)[0]; nb_idx=[nbr[i] for i in idx]
def lap(co,it,f=0.5):
    co=co.copy()
    for _ in range(it):
        mean=np.array([co[nb].mean(0) for nb in nb_idx]); co[idx]+=f*(mean-co[idx])
    return co
Lc=lap(rest,70)
c=np.maximum(0,((Lc-rest)*nrm).sum(1))
def shell(base):
    v=rest+nrm*(base+c)[:,None]
    v=lap(v,10)
    return v
S['shell']=(shell(0.003),shell(0.010))
print('fill depth max',c[idx].max().round(4),'p90',np.percentile(c[idx],90).round(4))