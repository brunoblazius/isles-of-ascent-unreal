import bpy, numpy as np
import ioa_char as C; ss=C._ss
S=bpy.app.driver_namespace['ioa_samp']; G=S['G']; nbr=S['nbr']
body=bpy.data.objects['BB2_Body']
rest=np.array([tuple(v.co) for v in body.data.vertices]); nrm=np.array([tuple(v.normal) for v in body.data.vertices]); z=rest[:,2]; x=rest[:,0]; y=rest[:,1]
torsoR=np.isin(G,['torso','pelvis','neck'])|((G=='uarm')&(np.abs(x)<0.22))
idx=np.nonzero(torsoR)[0]
nb_idx=[nbr[i] for i in idx]
co=rest+nrm*0.004
for it in range(80):
    for fac in (0.55,-0.58):
        mean=np.array([co[nb].mean(0) for nb in nb_idx])
        co[idx]=co[idx]+fac*(mean-co[idx])
me=body.data.copy(); tmp=bpy.data.objects.new('TMP_S',me); bpy.context.scene.collection.objects.link(tmp)
if me.shape_keys: tmp.shape_key_clear()
me.vertices.foreach_set('co',co.ravel()); me.update()
nS=np.array([tuple(v.normal) for v in me.vertices]); bpy.data.objects.remove(tmp); bpy.data.meshes.remove(me)
d=((co-rest)*nrm).sum(1)
print('signed offset over torso: min',d[idx].min().round(4),'median',np.median(d[idx]).round(4),'max',d[idx].max().round(4))
sm,_,shirt_f,vest_f=S['torso_smooth']
S['torso_smooth']=(co,nS,shirt_f,vest_f)