"""Rain on a window. Drops land, join, sag and run; the shape of the water is worked out once and kept in scene/out/cache."""
import os, numpy as np
def soft(a,r):
    k=max(1,int(r*3)); g=np.exp(-.5*(np.arange(-k,k+1)/r)**2); g/=g.sum()
    for ax in(0,1):
        n=a.shape[ax]; m=n+2*k; p=[(0,0)]*2; p[ax]=(k,k); q=np.pad(a,p,mode='edge'); G=np.fft.rfft(np.pad(g,(0,m-len(g)))); sh=[1,1]; sh[ax]=-1
        o=np.fft.irfft(np.fft.rfft(q,axis=ax)*G.reshape(sh),n=m,axis=ax); a=np.take(o,np.arange(2*k,2*k+n),ax)
    return a
def cloud(h,w,g,sizes):
    o=np.zeros((h,w))
    for s,t in sizes: f=soft(g.normal(0,1,(h//8+1,w//8+1)),s/8); f/=f.std(); o+=t*np.kron(f,np.ones((8,8)))[:h,:w]
    return soft(o,6)
def water(x0,x1,z0,z1,out,ppu=300,seed=11):
    """Returns the way the surface faces (h,w,3), where there is water (h,w) and how misted the glass is (h,w). Row 0 is the bottom."""
    f=os.path.join(out,f'rain-v4-{x0}-{x1}-{z0}-{z1}-{ppu}-{seed}.npz')
    if os.path.exists(f): d=np.load(f); return d['n'],d['m'],d['f']
    g=np.random.default_rng(seed); W,H=int((x1-x0)*ppu),int((z1-z0)*ppu); hgt=np.zeros((H,W),np.float32); wiped=np.zeros((H,W),np.float32)
    def drop(cx,cy,r,tall=1.,sag=0.,flat=.42,wob=.10,clear=0):              # centre and radius in map pixels; heavier at the bottom
        R=int(r*tall*1.5)+2; X0,X1,Y0,Y1=max(0,int(cx)-R),min(W,int(cx)+R+1),max(0,int(cy)-R),min(H,int(cy)+R+1)
        if X1<=X0 or Y1<=Y0: return
        y,x=np.mgrid[Y0:Y1,X0:X1]; u=(x-cx)/r; v=(y-cy)/(r*tall); u=u*(1+sag*np.clip(v,-1,1.4)); t=np.arctan2(v,u); p=g.uniform(0,6.28,3)
        q=np.hypot(u,v)/(1+wob*(.6*np.sin(2*t+p[0])+.5*np.sin(3*t+p[1])+.25*np.sin(5*t+p[2])))
        c=r*flat*np.clip(1-q*q,0,1)**.62; s=hgt[Y0:Y1,X0:X1]
        if clear: k=np.clip((clear-q)/.15,0,1); s*=1-k; wiped[Y0:Y1,X0:X1]=np.maximum(wiped[Y0:Y1,X0:X1],k)
        np.maximum(s,c,out=s)
    def scatter(n,lo,hi,pw,free=.0,**k):                                    # many small drops for each large one
        u=g.random(n); r=(lo**(1-pw)+u*(hi**(1-pw)-lo**(1-pw)))**(1/(1-pw))*ppu; xs,ys=g.uniform(0,W,n),g.uniform(0,H,n)
        for a,b,c in zip(xs,ys,r):
            i,j=min(H-1,int(b)),min(W-1,int(a))
            if free and (hgt[i,j]>0 or g.random()<free*wiped[i,j]): continue
            big=min(1,c/ppu/.05); drop(a,b,c,g.uniform(1,1.06+.35*big),.16*big*g.random(),g.uniform(.34,.46),.04+.16*big)
    area=(x1-x0)*(z1-z0)
    scatter(int(95*area),.007,.05,2.6); scatter(int(5.5*area),.035,.085,2.4)
    for _ in range(int(1.1*area)):                                          # neighbours that have just joined
        a,b,r=g.uniform(0,W),g.uniform(0,H),g.uniform(.03,.06)*ppu
        for _ in range(int(g.integers(2,5))): drop(a,b,r*g.uniform(.6,1),g.uniform(1,1.4),.1,.36,.15); a+=g.normal(0,1.0)*r; b+=g.uniform(.4,1.3)*r
    for _ in range(int(.36*area)):                                          # drops that ran down, wiping a path and leaving beads behind
        x=g.uniform(0,W); y=g.uniform(.25,1.08)*H; end=max(-20,y-g.uniform(.12,.75)*H); r=g.uniform(.034,.062)*ppu; drift=0; path=[]
        while y>end:
            drift=.90*drift+g.normal(0,.10); 
            if g.random()<.012: drift+=g.choice([-1,1])*g.uniform(.5,1.1)
            x+=drift*r*.24; y-=r*.28; path.append((x,y,r*(1+.16*np.sin(y/ppu*9))))
        for a,b,c in path: drop(a,b,c*.80,1.1,0,.0001,.03,clear=1.12)
        skip=0
        for a,b,c in path:
            skip-=1
            if skip<0: drop(a+g.normal(0,.10)*c,b,c*g.uniform(.16,.50),g.uniform(1.1,2.3),.12,.36,.12); skip=int(g.integers(2,13))
        a,b,c=path[-1]; drop(a,b,c*1.22,1.42,.20,.50,.05,clear=1.05)
    scatter(int(85*area),.006,.02,2.6,.80)
    hgt=soft(hgt,1.0*ppu/300); gy,gx=np.gradient(hgt); m=np.clip(hgt/(.0022*ppu),0,1); n=np.stack([-gx,-np.ones_like(gx),-gy],-1); n/=np.linalg.norm(n,axis=-1,keepdims=True)
    y,x=np.mgrid[0:H,0:W]; z=z0+y/ppu; c=cloud(H,W,g,((340,.6),(120,.35),(36,.12)))
    fog=np.clip(np.exp(-np.maximum(z-1.1,0)/1.25)*1.05+.17*c+.03,0,1); fog*=1-.86*soft(wiped,1.6)
    out_=(n.astype(np.float32),m.astype(np.float32),fog.astype(np.float32)); os.makedirs(out,exist_ok=True); np.savez(f,n=out_[0],m=out_[1],f=out_[2]); return out_
