import numpy as np, time
from scipy.spatial import cKDTree
from scipy.spatial.transform import Rotation as Ro
from scipy.optimize import least_squares
S='C:/Users/Bruno Blazius/AppData/Local/Temp/claude/s/655987477378/scratchpad/couro/'
b=np.load(S+'body.npz'); a,f,W,J,P,B=[b[k] for k in ('a','f','W','J','P','B')]; B=list(B); order=[]
while len(order)<len(B): order+= [i for i in range(len(B)) if i not in order and (P[i]<0 or P[i] in order)]
FREE=['pelvis','spine_03','neck_01','head']+[n+s for s in ('_l','_r') for n in ('clavicle','upperarm','lowerarm','hand','thigh','calf','foot')]
def mats(x):
    s=x[0]; t=x[1:4]; rot={B.index(n):Ro.from_rotvec(x[4+3*i:7+3*i]).as_matrix() for i,n in enumerate(FREE)}
    M=np.zeros((len(B),3,4))
    for i in order:
        pr=M[P[i]] if P[i]>=0 else np.concatenate((np.eye(3)*s,t[:,None]),1)
        R=rot.get(i,np.eye(3)); loc=np.concatenate((R,(J[i]-R@J[i])[:,None]),1)
        M[i,:,:3]=pr[:,:3]@loc[:,:3]; M[i,:,3]=pr[:,:3]@loc[:,3]+pr[:,3]
    return M
def pose(x,p,w):
    M=mats(x); T=np.tensordot(w,M,(1,0)); return np.einsum('nij,nj->ni',T[:,:,:3],p)+T[:,:,3]
if __name__=='__main__':
    d=np.load(S+'seg0.npz'); L=np.load(S+'lab.npy'); c=d['c']; fv=d['fv']; za=d['a']
    n=np.cross(za[fv[:,1]]-za[fv[:,0]],za[fv[:,2]]-za[fv[:,0]]); n/=np.linalg.norm(n,axis=1,keepdims=True)+1e-12
    sk=(L==0)&((c[:,2]<1.62)); cl=L>0
    rng=np.random.default_rng(1); vis=rng.choice(np.nonzero(sk)[0],14000,replace=False); cov=rng.choice(np.nonzero(cl)[0],6000,replace=False)
    bn=np.zeros_like(a); fn=np.cross(a[f[:,1]]-a[f[:,0]],a[f[:,2]]-a[f[:,0]]); [np.add.at(bn,f[:,k],fn) for k in range(3)]; bn/=np.linalg.norm(bn,axis=1,keepdims=True)
    keep=a[:,2]<1.66; A_=a[keep]; W_=W[keep]
    x=np.zeros(4+3*len(FREE)); x[0]=1
    for s,q in (('_l',1),('_r',-1)): x[4+3*FREE.index('upperarm'+s)+1]=-q*np.radians(25)
    reg=np.r_[2,np.ones(3)*.5,np.ones(3*len(FREE))*.03]
    z1=np.load(S.replace('couro','pano')+'pose.npy'); x[4:]=z1[4:]; x0=x.copy(); boot=L[cov]==3; aim=np.where(boot,.011,.018); wc=np.where(boot,.25,.06); t0=time.time()
    for it in range(11):
        p=pose(x,A_,W_); T=cKDTree(p); dv,iv=T.query(c[vis]); lim=max(.12*.75**it,.02); ok=dv<lim
        dc,ic=T.query(c[cov]); q=c[vis][ok]; nq=n[vis][ok]; ii=iv[ok]
        def res(x):
            u,inv=np.unique(np.r_[ii,ic],return_inverse=True); pp=pose(x,A_[u],W_[u]); a1=pp[inv[:len(ii)]]; a2=pp[inv[len(ii):]]
            r1=((a1-q)*nq).sum(1); r1b=(a1-q).ravel()*.25; r2=((a2-c[cov])*n[cov]).sum(1); r2=np.r_[np.maximum(r2+.003,0)*.5,(r2+aim)*wc]
            return np.r_[r1,r1b,r2,(x-x0)*reg*3]
        x=least_squares(res,x,loss='soft_l1',f_scale=.004,max_nfev=6).x
        if it%3==1 or it==10: print(it,'ok',ok.sum(),'skin med/p90 mm',np.percentile(dv,[50,90]).round(4)*1000,'s',round(time.time()-t0))
    p=pose(x,A_,W_); dv,_=cKDTree(p).query(c[vis])
    for lo,hi in ((0,.25),(.25,.6),(.8,1.1),(1.1,1.4),(1.4,1.62)): m=(c[vis][:,2]>=lo)&(c[vis][:,2]<hi); print(lo,np.percentile(dv[m],[50,90]).round(4)*1000 if m.any() else None)
    print('scale',x[0].round(4),'t',x[1:4].round(4)); [print(n_,np.degrees(x[4+3*i:7+3*i]).round(1)) for i,n_ in enumerate(FREE)]
    np.save(S+'pose.npy',x)
