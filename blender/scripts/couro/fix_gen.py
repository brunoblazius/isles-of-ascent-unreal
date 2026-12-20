import sys, numpy as np
from PIL import Image
from scipy import ndimage as nd
P,M=sys.argv[1],sys.argv[2]
def lin(x): return np.where(x<=0.04045,x/12.92,((x+0.055)/1.055)**2.4)
def srgb(x): x=np.clip(x,0,1); return np.where(x<=0.0031308,x*12.92,1.055*x**(1/2.4)-0.055)
def lum(a): return a@np.array([0.3,0.55,0.15])
LG=np.array([0.97,1.0,1.40]); TG=np.array([1.0,1.18,1.55]); PG=np.array([1.30,1.38,1.55])
def fill(a,region,bad):
    g=(region&~bad).astype(float)
    idx=nd.distance_transform_edt(g<0.5,return_distances=False,return_indices=True)
    near=a[tuple(idx)]
    out=a.copy()
    for s in (6,14,30):
        num=np.stack([nd.gaussian_filter(a[...,c]*g,s) for c in range(3)],-1); den=nd.gaussian_filter(g,s)[...,None]
        sm=num/np.maximum(den,1e-6)
        ok=(den[...,0]>0.08)&bad&(out is not None)
        out[ok]=sm[ok]; bad=bad&~ok
    out[bad]=near[bad]; return out
def save(n,L): Image.fromarray((srgb(L)*255).round().astype(np.uint8)).save(f'{M}/T_Couro_{n}_BaseColor.png')
for n in ('Colete','Calca','Botas'):
    a=np.array(Image.open(f'{M}/T_Couro_{n}_Gen.png')).astype(float)/255; hit=a[...,3]>0.5; a=a[...,:3]
    raw=np.array(Image.open(f'{P}/raw/T_Couro_{n}_BaseColor.png').convert('RGB')).astype(float)/255 if n in ('Colete','Calca') else np.array(Image.open(f'{M}/T_Couro_{n}_BaseColor_V3src.png').convert('RGB')).astype(float)/255 if False else None
    cover = np.array(Image.open(f'{P}/COV_{n}.png').convert('L'))>128
    cover = nd.binary_dilation(cover, iterations=3)
    miss = cover & ~hit
    if n=='Colete':
        part=np.array(Image.open(P+'/T_Part.png').convert('L')).astype(float)/255>0.5
        shirt=cover&~part; vest=cover&part
        teal=(a[...,2]>a[...,0]+0.02)
        tl=np.median(lum(a[shirt&hit&teal])); vl=np.median(lum(a[vest&hit&~teal]))
        bs=shirt&(miss|~teal|(lum(a)<0.84*tl)|(lum(a)>1.35*tl)); bv=vest&(miss|(a[...,2]>a[...,0]-0.03)|(lum(a)<0.62*vl)|(lum(a)>1.6*vl))
        nimg=np.array(Image.open(f'{M}/T_Couro_Colete_NormalRaw.png').convert('RGB')).astype(float)/255
        steep=((nimg[...,2]<0.62)&shirt)|((nimg[...,2]<0.5)&vest); bn=(nd.binary_dilation(bs,iterations=2)&shirt)|nd.binary_dilation(steep,iterations=2); w=np.clip(nd.gaussian_filter(bn.astype(float),2)*1.4,0,1)[...,None]
        flat=np.array([0.5,0.5,1.0]); nimg=nimg*(1-w)+flat*w
        Image.fromarray((nimg*255).round().astype(np.uint8)).save(f'{M}/T_Couro_Colete_Normal.png')
        print('normal flattened shirt',bn.sum()/shirt.sum(),'vest bad',bv.sum()/vest.sum())
        a=fill(a,shirt,bs); a=fill(a,vest,bv)
        refb=np.array(Image.open(P+'/REFB_Colete.png').convert('RGB')).astype(float)/255
        bw=np.array(Image.open(P+'/BACKW_Colete.png').convert('L')).astype(float)/255
        wb=np.clip((bw-0.75)*4,0,1)
        rv=(refb[...,0]-refb[...,2])>0.12; rt=(refb[...,2]>refb[...,0]+0.02)&(refb[...,2]-refb[...,1]<0.07)
        okm=((vest&rv)|(shirt&rt)).astype(float)
        w=nd.gaussian_filter(wb*okm,1.5)[...,None]
        a=a*(1-w)+refb*w
        print('back ref used',(w[...,0]>0.5).sum()/cover.sum())
        nimg2=np.array(Image.open(f'{M}/T_Couro_Colete_Normal.png').convert('RGB')).astype(float)/255
        wn=(0.7*nd.gaussian_filter(wb*vest,2))[...,None]; nimg2=nimg2*(1-wn)+np.array([0.5,0.5,1.0])*wn
        Image.fromarray((nimg2*255).round().astype(np.uint8)).save(f'{M}/T_Couro_Colete_Normal.png')
        L=lin(a); L=np.where(part[...,None],L*LG,L*TG)
        print(n,'miss',miss.sum()/cover.sum())
    else:
        bad=cover&(miss|(lum(a)<0.09)); a=fill(a,cover,bad); L=lin(a)
        if n=='Calca':
            red=(a[...,0]-a[...,2])>0.12; L=np.where(red[...,None],L*LG*1.1,L*PG)
        else: L=L*LG
        print(n,'miss',miss.sum()/cover.sum())
    save(n,L)
