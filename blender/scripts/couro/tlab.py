import bpy, numpy as np
body=bpy.data.objects['BB2_Body']
a=body.data.color_attributes['GenLab']; c=np.zeros(len(body.data.vertices)*4); a.data.foreach_get('color',c); c=c.reshape(-1,4)[:,:3]
pal=np.array([[0,0,0],[0.1,0.5,0.6],[0.45,0.25,0.1],[1,0.8,0.7],[0.7,0.7,0.6]])
lab=np.argmin(((c[:,None,:]-pal[None])**2).sum(2),1)
bpy.app.driver_namespace['gen_lab']=lab
print('lab',{k:int((lab==k).sum()) for k in range(5)})
