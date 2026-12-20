import bpy, numpy as np
S=bpy.app.driver_namespace['ioa_samp']; co=S['co']; nr=S['nr']
def classify(c):
    r,g,b=c[:,0],c[:,1],c[:,2]; mx=c.max(1); mn=c.min(1); s=(mx-mn)/np.maximum(mx,1e-6)
    lab=np.full(len(c),'other',dtype=object)
    bg=(b>r+0.08)&(b>g+0.06)
    teal=(~bg)&(g>=r-0.01)&(b>=r-0.02)
    skin=(r>=g)&(g>=b)&(s>0.3)&(mx>0.6)&((r-b)>0.25)
    lab[teal]='teal'; lab[skin]='skin'; lab[bg]='bg'
    dark=(mx<0.25)&~bg; lab[dark&(lab=='other')]='dark'
    lab[(lab=='other')]='brown'
    return lab
lf=classify(S['cf']); lb=classify(S['cb'])
front=nr[:,1]<0
lab=np.where(front,lf,lb); alt=np.where(front,lb,lf)
lab=np.where(lab=='bg',alt,lab)
body=bpy.data.objects['BB2_Body']
names={g.index:g.name for g in body.vertex_groups}
dom=np.empty(len(co),dtype=object)
for v in body.data.vertices:
    best=max(v.groups,key=lambda g:g.weight,default=None); dom[v.index]=names[best.group] if best else 'none'
def grp(nm):
    for k,p in (('head','head'),('neck','neck'),('spine','torso'),('clavicle','torso'),('pelvis','pelvis'),('upperarm','uarm'),('lowerarm','larm'),('hand','hand'),('thumb','hand'),('index','hand'),('middle','hand'),('ring','hand'),('pinky','hand'),('thigh','thigh'),('calf','calf'),('foot','foot'),('ball','foot')):
        if nm.startswith(k): return p
    return 'other'
G=np.array([grp(d) for d in dom],dtype=object)
S['lab']=lab; S['G']=G
from collections import Counter
for g in ('neck','torso','pelvis','uarm','larm','thigh','calf','foot'):
    m=G==g; print(g, m.sum(), Counter(lab[m]).most_common())