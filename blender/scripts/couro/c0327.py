import bpy, numpy as np, sys
sys.path.append(r"C:\Users\Bruno Blazius\Project\isles-of-ascent-unreal\blender\scripts"); import importlib, ioa_char as C; importlib.reload(C)
S=bpy.app.driver_namespace['ioa_samp']; co=S['co']; lab=S['lab']; G=S['G']
body=bpy.data.objects['BB2_Body']
nbr=C.vert_neighbors(body); S['nbr']=nbr
def smooth(m,it=4,th=0.5):
    f=m.astype(float)
    for _ in range(it):
        f=np.array([ (f[i]+f[nb].sum())/(1+len(nb)) for i,nb in enumerate(nbr)])
    return f>th
z=co[:,2]
up=np.isin(G,['torso','pelvis','uarm','neck','clavicle'])
shirt=up&(z>0.905)&(z<1.52)&np.isin(lab,['teal','brown'])
shirt=smooth(shirt,6)&up&(z>0.905)
vest=np.isin(G,['torso','pelvis','neck'])&(z>0.99)&(lab=='brown')
vest=smooth(vest,6)&shirt&(z>0.99)
legs=~np.isin(G,['larm','hand','uarm','head','neck'])
pants=legs&(z<0.97)&(z>0.225)
boots=np.isin(G,['calf','foot'])&(z<0.255)
br=(G=='larm')&(lab=='brown'); br=smooth(br,6)&(G=='larm')
S['masks']=dict(shirt=shirt,vest=vest,pants=pants,boots=boots,bracers=br)
print({k:int(v.sum()) for k,v in S['masks'].items()})
# preview: vertex color attribute on body
me=body.data
a=me.color_attributes.get('Lab') or me.color_attributes.new('Lab','FLOAT_COLOR','POINT')
cols=np.tile([0.8,0.6,0.5,1.0],(len(co),1))
for k,c in (('pants',(0.55,0.47,0.35)),('boots',(0.35,0.2,0.1)),('shirt',(0.2,0.45,0.5)),('vest',(0.45,0.25,0.12)),('bracers',(0.3,0.15,0.05))):
    cols[S['masks'][k],:3]=c
a.data.foreach_set('color',cols.ravel())