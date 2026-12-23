import bpy, math, sys, numpy as np
from mathutils import Vector as V
O='C:/Users/Bruno Blazius/AppData/Local/Temp/claude/s/655987477378/scratchpad/ico/'
which=sys.argv[-1]
bpy.ops.wm.open_mainfile(filepath=f'C:/Users/Bruno Blazius/Project/isles-of-ascent-unreal/blender/Estilizados/Novo/Personagem_Novo_{"Pano" if which=="retrato" else "Couro"}.blend')
sc=bpy.context.scene
for o in list(bpy.data.objects):
    if o.type in('LIGHT','CAMERA'): bpy.data.objects.remove(o)
for e in ('BLENDER_EEVEE','BLENDER_EEVEE_NEXT'):
    try: sc.render.engine=e; break
    except TypeError: pass
sc.view_settings.view_transform='Standard'; sc.view_settings.look='None'
sc.render.resolution_x=sc.render.resolution_y=1024; sc.render.film_transparent=True
w=bpy.data.worlds.new('W'); sc.world=w; w.use_nodes=True
bg=next(n for n in w.node_tree.nodes if n.type=='BACKGROUND'); bg.inputs[0].default_value=(1,.97,.92,1); bg.inputs[1].default_value=.5
for m in bpy.data.materials:
    if m.node_tree:
        for n in m.node_tree.nodes:
            if n.type=='BSDF_PRINCIPLED': n.inputs['Roughness'].default_value=.8
            if n.type=='BSDF_PRINCIPLED' and 'Specular IOR Level' in n.inputs: n.inputs['Specular IOR Level'].default_value=.2
def sun(d,e,c=(1,1,1)):
    l=bpy.data.lights.new('S','SUN'); l.energy=e; l.color=c; l.angle=.2; o=bpy.data.objects.new('S',l); sc.collection.objects.link(o); o.rotation_euler=(-V(d)).to_track_quat('-Z','Y').to_euler()
sun((-.6,-1,1.1),2.3,(1,.95,.86)); sun((1,-.6,.3),.7,(.85,.92,1)); sun((.3,1,.8),1.0)
cam=bpy.data.objects.new('C',bpy.data.cameras.new('C')); sc.collection.objects.link(cam); sc.camera=cam; cam.data.type='ORTHO'
def shot(name,objs,d,side=0,pad=1.12,box=None,roll=0):
    for o in bpy.data.objects:
        if o.type=='MESH': o.hide_render=o.name not in objs
    bpy.context.view_layer.update(); dg=bpy.context.evaluated_depsgraph_get(); P=[]
    for n in objs:
        o=bpy.data.objects[n]; e=o.evaluated_get(dg); m=e.to_mesh(); a=np.empty(len(m.vertices)*3); m.vertices.foreach_get('co',a); a=a.reshape(-1,3)@np.array(o.matrix_world)[:3,:3].T+np.array(o.matrix_world)[:3,3]; P.append(a)
    P=np.concatenate(P)
    if side: P=P[P[:,0]*side>0]
    d=V(d).normalized(); q=(-d).to_track_quat('-Z','Y'); q=q@__import__('mathutils').Quaternion((0,0,1),math.radians(roll))
    X,Y=np.array(q@V((1,0,0))),np.array(q@V((0,1,0)))
    if box is None:
        u,v=P@X,P@Y; cu,cv=(u.min()+u.max())/2,(v.min()+v.max())/2; s=max(np.ptp(u),np.ptp(v))*pad; c=V(X*cu+Y*cv)
    else: c,s=V(box[0]),box[1]
    cam.location=c+d*4; cam.rotation_mode='QUATERNION'; cam.rotation_quaternion=q; cam.data.ortho_scale=s
    sc.render.filepath=O+name+'.png'; bpy.ops.render.render(write_still=True)
K='SKM_Novo_Couro_'
if which=='retrato':
    b=bpy.data.objects['BN_Body']
    shot('T_Portrait_M',['BN_Body'],(0,-1,0),box=((0,0,1.485),.86))
else:
    o=bpy.data.objects[K+'Bracadeiras']; o.modifiers.clear()
    if o.data.shape_keys: o.shape_key_clear()
    import mathutils
    MW=np.array(o.matrix_world); a=np.array([v.co[:] for v in o.data.vertices])@MW[:3,:3].T+MW[:3,3]
    for sd,off,rl in ((1,(.075,.05,.03),18),(-1,(-.075,-.05,-.03),-4)):
        k=a[:,0]*sd>0; q=a[k]; c=q.mean(0); u,_,vt=np.linalg.svd(q-c); ax=vt[0]*(1 if vt[0][2]>0 else -1)
        R=V(ax).rotation_difference(V((.0,0,1))).to_matrix(); R=mathutils.Matrix.Rotation(math.radians(rl),3,'Y')@R
        a[k]=(q-c)@np.array(R).T+np.array(off)+np.array((0,0,1))
    IM=np.linalg.inv(MW); a=a@IM[:3,:3].T+IM[:3,3]
    o.data.vertices.foreach_set('co',a.ravel()); o.data.update()
    # one of each pair would be cut by the other: hide the far one with a mask of geometry
    shot('T_Icon_Colete_Couro',[K+'Colete'],(-.35,-1,.18)); shot('T_Icon_Calca_Couro',[K+'Calca'],(-.35,-1,.12)); shot('T_Icon_Botas_Couro',[K+'Botas'],(-.75,-1,.55)); shot('T_Icon_Bracadeiras_Couro',[K+'Bracadeiras'],(0,-1,.15))
