import numpy as np
S='C:/Users/Bruno Blazius/AppData/Local/Temp/claude/s/655987477378/scratchpad/couro/'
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
skin=(v>.52)&(s>.30)&(s<.50)&((h<.068)|(h>.97))
skin=smooth(skin,3)>.5; skin=despeck(skin,4.0e-4)
cloth=~skin&(c[:,2]<1.57)
p=comps(cloth); u,i=np.unique(p[cloth],return_inverse=True); ar=np.bincount(i,area[cloth])
for k in np.argsort(-ar)[:8]: m=cloth&(p==u[k]); print('cloth comp',m.sum(),'cm2',round(ar[k]*1e4,1),c[m].min(0).round(2),c[m].max(0).round(2),col[m].mean(0).round(2))
big=np.isin(p,u[ar>8e-3])&cloth
nr=np.cross(a[fv[:,1]]-a[fv[:,0]],a[fv[:,2]]-a[fv[:,0]]); nr/=np.linalg.norm(nr,axis=1,keepdims=True)+1e-12
L=np.zeros(nf,int); arm=big&(abs(c[:,0])>.30)&(c[:,2]<1.25)&(smooth(col[:,2]<col[:,0],2)>.5)&(np.bincount(p,cloth*area,nf)[p]<.12); L[arm]=4
rest=big&~arm
teal=smooth(col[:,2]>col[:,0]+.055,2)>.5; greyish=smooth((s<.34)&(col[:,2]<=col[:,0]+.03),4)>.5
L[rest]=1
L[rest&(c[:,2]<.96)&~teal]=2
L[rest&(c[:,2]<.36)&~greyish]=3
def tidy(pairs,lim):
    for x,y in pairs:
        q=comps(L==x); g=np.bincount(q,area,nf)[q]; L[(L==x)&(g<lim)]=y
tidy(((3,2),(2,1)),8e-3); tidy(((2,3),),8e-3)
L[(L==2)&(c[:,2]<.17)]=3
# lining of the shirt hem and of the boot cuffs (faces the body) belongs to the outer piece
rd=c-np.array((0,.02,0)); rd[:,2]=0; rd/=np.linalg.norm(rd,axis=1,keepdims=True)
for sg in (1,-1):
    m=(L==3)&(c[:,0]*sg>0)&(c[:,2]>.17); ax=c[m].mean(0); r2=c-ax; r2[:,2]=0; r2/=np.linalg.norm(r2,axis=1,keepdims=True)
    L[(L==2)&(c[:,0]*sg>0)&(smooth((nr*r2).sum(1),5)<0)&(c[:,2]<.33)&(abs(c-ax)[:,:2].max(1)<.12)]=3
tidy(((3,2),(2,1),(1,2),(2,3)),8e-3)
for x in (1,2,3,4):
    q=comps(L==x); g=np.bincount(q[L==x],area[L==x],nf); print('part',x,(L==x).sum(),'cm2',(g[g>0]*1e4).round(1)[np.argsort(-g[g>0])][:6],c[L==x].min(0).round(3),c[L==x].max(0).round(3))
np.save(S+'lab.npy',L)
