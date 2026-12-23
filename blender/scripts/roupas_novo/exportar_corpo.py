import bpy, numpy as np
S='C:/Users/Bruno Blazius/AppData/Local/Temp/claude/s/655987477378/scratchpad/pano/'
bpy.ops.wm.open_mainfile(filepath='C:/Users/Bruno Blazius/Project/isles-of-ascent-unreal/blender/Estilizados/Novo/Personagem_Novo.blend')
o=bpy.data.objects['BN_Body']; r=bpy.data.objects['BN_Rig']; me=o.data
a=np.array([tuple(o.matrix_world@v.co) for v in me.vertices]); f=np.array([tuple(p.vertices) for p in me.polygons]); B=[b.name for b in r.data.bones]; gi={g.index:B.index(g.name) for g in o.vertex_groups}
W=np.zeros((len(a),len(B)),np.float32)
for v in me.vertices:
    for g in v.groups: W[v.index,gi[g.group]]=g.weight
W/=W.sum(1,keepdims=True)
J=np.array([tuple(r.matrix_world@b.head_local) for b in r.data.bones]); P=np.array([B.index(b.parent.name) if b.parent else -1 for b in r.data.bones])
np.savez(S+'body.npz',a=a,f=f,W=W,J=J,P=P,B=np.array(B)); print('INFO',a.shape,f.shape,len(B),r.matrix_world.to_scale(),a.max(0))
