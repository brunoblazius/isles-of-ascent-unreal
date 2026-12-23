import numpy as np
S='C:/Users/Bruno Blazius/AppData/Local/Temp/claude/s/655987477378/scratchpad/pano/'
d=np.load(S+'seg0.npz'); a,fv,col,hsv,c,A=[d[k] for k in ('a','fv','col','hsv','c','A')]; nf=len(fv)
area=np.linalg.norm(np.cross(a[fv[:,1]]-a[fv[:,0]],a[fv[:,2]]-a[fv[:,0]]),axis=1)/2
def comps(mask):
    p=np.arange(nf); e=A[mask[A[:,0]]&mask[A[:,1]]]
    while True:
        m=np.minimum(p[e[:,0]],p[e[:,1]]); q=p.copy(); np.minimum.at(q,e[:,0],m); np.minimum.at(q,e[:,1],m); q=q[q]
        if (q==p).all(): return p
        p=q
def smooth(x,n):
    x=x.astype(float)
    for _ in range(n):
        s=x*area; w=area.copy(); np.add.at(s,A[:,0],x[A[:,1]]*area[A[:,1]]); np.add.at(s,A[:,1],x[A[:,0]]*area[A[:,0]]); np.add.at(w,A[:,0],area[A[:,1]]); np.add.at(w,A[:,1],area[A[:,0]]); x=s/w
    return x
def despeck(m,amin):
    """drop islands (of either side) smaller than amin m2"""
    m=m.copy()
    for side in (True,False):
        p=comps(m==side); s=np.bincount(p,area,nf)[p]; m[(m==side)&(s<amin)]=not side
    return m
h,s,v=hsv.T
skin=(v>.5)&(s>.30)&((h<.068)|(h>.97))
skin=smooth(skin,3)>.5; skin=despeck(skin,2.0e-4)
cloth=~skin&(c[:,2]<1.56)
p=comps(cloth); u,i=np.unique(p[cloth],return_inverse=True); ar=np.bincount(i,area[cloth])
for k in np.argsort(-ar)[:14]: m=cloth&(p==u[k]); print('cloth comp',m.sum(),'cm2',round(ar[k]*1e4,1),c[m].min(0).round(2),c[m].max(0).round(2),col[m].mean(0).round(2))
big=np.isin(p,u[ar>3e-3])&cloth
blue=(col[:,2]>col[:,0]+.02); blue=smooth(blue,4)>.5; blue&=big&(c[:,2]<1.0)&(c[:,2]>.4)
L=np.zeros(nf,int); foot=big&(c[:,2]<.4); L[foot]=3; up=big&~foot; L[up]=1; L[up&blue]=2
# islands of shirt colour inside the shorts (stitches) and the reverse
for x,y in ((1,2),(2,1)):
    q=comps(L==x); ss=np.bincount(q,area,nf)[q]; L[(L==x)&(ss<5e-2)]=y
# the shirt hem's lining (faces the body) belongs to the shirt, up to the crease
nr=np.cross(a[fv[:,1]]-a[fv[:,0]],a[fv[:,2]]-a[fv[:,0]]); nr/=np.linalg.norm(nr,axis=1,keepdims=True)+1e-12
rd=c-np.array((0,.02,0)); rd[:,2]=0; rd/=np.linalg.norm(rd,axis=1,keepdims=True)
inw=smooth((nr*rd).sum(1),5)<0; L[(L==2)&inw&(c[:,2]>.86)]=1
for x,y in ((1,2),(2,1)):
    q=comps(L==x); ss=np.bincount(q,area,nf)[q]; L[(L==x)&(ss<5e-2)]=y
for x in (1,2,3):
    q=comps(L==x); print('part',x,(L==x).sum(),sorted((np.bincount(q[L==x],area[L==x],nf)[np.unique(q[L==x])]*1e4).round(1))[::-1][:6],c[L==x].min(0).round(3),c[L==x].max(0).round(3))
np.save(S+'lab.npy',L)
