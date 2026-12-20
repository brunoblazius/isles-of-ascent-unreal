import bpy, numpy as np
R=r"C:\Users\Bruno Blazius\Project\isles-of-ascent-unreal\SourceArt\Characters\Reference"
def pix(path):
    im=bpy.data.images.load(path,check_existing=True); w,h=im.size
    a=np.array(im.pixels[:],dtype=np.float32).reshape(h,w,im.channels)[::-1,:,:3]  # row 0 = top
    return a
F=pix(R+r"\REF_Outfit_Couro.png"); B=pix(R+r"\REF_Outfit_Couro_Back.png")
# blender loads sRGB png pixels as float display values? check range
print(F.shape, F[5,5], F.max())
body=bpy.data.objects['BB2_Body']
for k in body.data.shape_keys.key_blocks: k.value=0
dg=bpy.context.evaluated_depsgraph_get(); ev=body.evaluated_get(dg); me=ev.to_mesh()
n=len(me.vertices); co=np.zeros(n*3); me.vertices.foreach_get('co',co); co=co.reshape(-1,3)
nr=np.zeros(n*3); me.vertices.foreach_get('normal',nr); nr=nr.reshape(-1,3)
M=np.array(body.matrix_world); co=co@M[:3,:3].T+M[:3,3]; nr=nr@M[:3,:3].T
ev.to_mesh_clear()
pxm=850/1.80
def samp(img,col,row):
    c=np.clip(np.round(col).astype(int),0,383); r=np.clip(np.round(row).astype(int),0,951); return img[r,c]
cf=samp(F,192+co[:,0]*pxm-2,864-co[:,2]*pxm); cb=samp(B,192-co[:,0]*pxm-8,864-co[:,2]*pxm-4)
w=np.clip(0.5-nr[:,1]*3,0,1)[:,None]   # front weight
col=cf*w+cb*(1-w)
bpy.app.driver_namespace['ioa_samp']=dict(co=co,nr=nr,cf=cf,cb=cb,w=w,col=col)
print(n, col[:5])