import bpy, numpy as np, bmesh, math
from mathutils import Vector
import ioa_char as C; ss=C._ss
S=bpy.app.driver_namespace['ioa_samp']; Mk=S['masks']; G=S['G']; nbr=S['nbr']
body=bpy.data.objects['BB2_Body']; rig=bpy.data.objects['BB2_Rig']
rest=np.array([tuple(v.co) for v in body.data.vertices]); nrm=np.array([tuple(v.normal) for v in body.data.vertices]); z=rest[:,2]
N=len(rest)
def lapf(f, it, sel=None):
    f=f.astype(float).copy()
    for _ in range(it):
        g=np.array([f[nb].mean(0) if len(nb) else f[i] for i,nb in enumerate(nbr)])
        f=np.where(sel[:,None] if (sel is not None and f.ndim==2) else (sel if sel is not None else True), 0.5*f+0.5*g, f)
    return f
torsoR=np.isin(G,['torso','pelvis','neck'])|((G=='uarm')&(np.abs(rest[:,0])<0.22))
# smoothed torso surface (pecs/abs filled), arms barely touched
sm=lapf(rest+nrm*0.004, 45, torsoR)
me=body.data.copy(); tmp=bpy.data.objects.new('TMP_S',me); bpy.context.scene.collection.objects.link(tmp)
if me.shape_keys: tmp.shape_key_clear()
me.vertices.foreach_set('co',sm.ravel()); me.update()
nS=np.array([tuple(v.normal) for v in me.vertices]); bpy.data.objects.remove(tmp); bpy.data.meshes.remove(me)
# smooth region fields for clean outlines
shirt_f=lapf((Mk['shirt']&(z<1.475)).astype(float),25)
vest_f=lapf(S['vest_ext'].astype(float),25)
S['torso_smooth']=(sm,nS,shirt_f,vest_f)
print('ok', np.abs(sm-rest).max().round(3))