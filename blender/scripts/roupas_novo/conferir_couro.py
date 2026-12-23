import bpy, sys, numpy as np
from mathutils import Vector as V, Matrix
S=sys.argv[-1]+'/'; bpy.ops.wm.open_mainfile(filepath=sys.argv[-3]); mode=sys.argv[-2]
G={'C':('SKM_Novo_Couro_Colete','Fit_Torso_Couro'),'B':('SKM_Novo_Couro_Calca','Fit_Legs_Couro'),'S':('SKM_Novo_Couro_Botas','Fit_Feet_Couro'),'M':('SKM_Novo_Couro_Bracadeiras','Fit_Hands_Couro')}
for k,(o,m) in G.items():
    bpy.data.objects[o].hide_render=k not in mode; bpy.data.objects['BN_Body'].data.shape_keys.key_blocks[m].value=1.0 if k in mode else 0.0
if 'p' in mode:
    rig=bpy.data.objects['BN_Rig']
    def turn(n,ax,deg):
        import math
        pb=rig.pose.bones[n]; bpy.context.view_layer.update(); m=rig.matrix_world@pb.matrix; h=m.translation.copy()
        pb.matrix=rig.matrix_world.inverted()@(Matrix.Translation(h)@Matrix.Rotation(math.radians(deg),4,V(ax))@Matrix.Translation(-h)@m); bpy.context.view_layer.update()
    for s,q in (('l',1),('r',-1)):
        turn('thigh_'+s,(1,0,0),-50 if q>0 else 25); turn('calf_'+s,(1,0,0),70 if q>0 else 30); turn('upperarm_'+s,(1,0,0),-60*q); turn('lowerarm_'+s,(1,0,0),-60)
    turn('spine_03',(0,0,1),15)

from mathutils.bvhtree import BVHTree
import collections
bpy.context.view_layer.update(); dg=bpy.context.evaluated_depsgraph_get(); T={}; own=[]; vs=[]; fs=[]
for k,n in [('body','BN_Body')]+[(k,G[k][0]) for k in G if k in mode]:
    e=bpy.data.objects[n].evaluated_get(dg); m=e.to_mesh(); b=len(vs); vs+=[e.matrix_world@v.co for v in m.vertices]; fs+=[[b+i for i in p.vertices] for p in m.polygons]; own+=[k]*len(m.polygons)
tr=BVHTree.FromPolygons(vs,fs); cnt=collections.Counter(); ex={}
for a in range(0,360,30):
    d=V((np.cos(np.radians(a)),np.sin(np.radians(a)),.0)); u=V((-d.y,d.x,0))
    for x in np.arange(-.62,.62,.006):
        for z in np.arange(0.01,1.62,.006):
            o=u*x+V((0,0,z))+d*2; h,hn,i,dist=tr.ray_cast(o,-d)
            if h is None: continue
            k=own[i]
            if k in 'body' or k=='B':
                h2,n2,i2,d2=tr.ray_cast(h-d*1e-4,-d,.03)
                if h2 is not None and hn.dot(d)>0 and n2.dot(d)>.2 and own[i2]!=k and own[i2]!='body' and not (k=='B' and own[i2]=='S'):
                    kk=(k,own[i2]); cnt[kk]+=1; ex.setdefault(kk,[]).append((round(h.x,2),round(h.y,2),round(h.z,2)))
print('PIERCE',mode,{k:(v,ex[k][::max(1,len(ex[k])//6)][:7]) for k,v in cnt.items()})
