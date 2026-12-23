import bpy, glob, math, numpy as np, colorsys
from mathutils import Vector as V, Matrix
R='C:/Users/Bruno Blazius/Project/isles-of-ascent-unreal/SourceArt/Characters/Meshy_Novo/'
S='C:/Users/Bruno Blazius/AppData/Local/Temp/claude/s/655987477378/scratchpad/couro/'
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=glob.glob(R+'Z2/*/*.fbx')[0]); o=[x for x in bpy.context.selected_objects if x.type=='MESH'][0]
bpy.context.view_layer.objects.active=o; bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
n=len(o.data.vertices); a=np.empty(n*3); o.data.vertices.foreach_get('co',a); a=a.reshape(-1,3); o.data.transform(Matrix.Translation((0,0,-a[:,2].min()))); a[:,2]-=a[:,2].min()
me=o.data; nf=len(me.polygons); print('INFO sides',set(len(p.vertices) for p in me.polygons))
fv=np.empty(nf*3,int); me.polygons.foreach_get('vertices',fv); fv=fv.reshape(-1,3)
uv=np.empty(len(me.loops)*2); me.uv_layers.active.data.foreach_get('uv',uv); uv=uv.reshape(-1,3,2).mean(1)
mat=me.materials[0]; tex=[l.from_node for x in mat.node_tree.nodes if x.type=='BSDF_PRINCIPLED' for l in x.inputs['Base Color'].links][0].image
W,H=tex.size; px=np.empty(W*H*4,np.float32); tex.pixels.foreach_get(px); px=px.reshape(H,W,4)[:,:,:3]
col=px[(uv[:,1]%1*(H-1)).astype(int),(uv[:,0]%1*(W-1)).astype(int)]
c=a[fv].mean(1)
# weld by position for connectivity
k=np.round(a*1e5).astype(np.int64); _,inv=np.unique(k,axis=0,return_inverse=True); inv=inv.ravel(); print('INFO welded',inv.max()+1,'of',n)
wf=inv[fv]; E=np.sort(np.concatenate((wf[:,[0,1]],wf[:,[1,2]],wf[:,[2,0]])),1); fid=np.tile(np.arange(nf),3)
o_=np.lexsort((E[:,1],E[:,0])); E=E[o_]; fid=fid[o_]; same=(E[1:]==E[:-1]).all(1); A=np.stack((fid[:-1][same],fid[1:][same]),1)
def comps(mask):
    """component id for faces in mask"""
    p=np.arange(nf); e=A[mask[A[:,0]]&mask[A[:,1]]]
    while True:
        m=np.minimum(p[e[:,0]],p[e[:,1]]); q=p.copy(); np.minimum.at(q,e[:,0],m); np.minimum.at(q,e[:,1],m); q=q[q]
        if (q==p).all(): return p
        p=q
al=comps(np.ones(nf,bool)); u,ct=np.unique(al,return_counts=True); print('INFO shells',len(u),sorted(ct)[::-1][:12])
hsv=np.array([colorsys.rgb_to_hsv(*x) for x in col])
for nm,m in (('face',(c[:,2]>1.62)&(c[:,1]<-.05)),('forearm',(abs(c[:,0])>.42)&(c[:,2]>1.0)),('chest cloth',(abs(c[:,0])<.12)&(c[:,2]>1.15)&(c[:,2]<1.3)&(c[:,1]<-.05)),('back',(abs(c[:,0])<.12)&(c[:,2]>1.15)&(c[:,2]<1.3)&(c[:,1]>.05)),('shorts',(c[:,2]>.6)&(c[:,2]<.8)&(abs(c[:,0])<.2)),('calf',(c[:,2]>.3)&(c[:,2]<.45)),('sole',c[:,2]<.015),('strap',(c[:,2]>.17)&(c[:,2]<.21))):
    print('INFO',nm,m.sum(),'rgb',np.median(col[m],0).round(2),'hsv p5',np.percentile(hsv[m],5,0).round(2),'p50',np.median(hsv[m],0).round(2),'p95',np.percentile(hsv[m],95,0).round(2))
np.savez(S+'seg0.npz',a=a,fv=fv,col=col,hsv=hsv,c=c,A=A,inv=inv,shell=al)
