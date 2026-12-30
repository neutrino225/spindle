"""What a real lens and sensor add: glow round bright things, darker corners, fine grain. Works in linear light."""
import os, numpy as np
SCENE=os.environ.get('SCENE','dusk'); _c={}
def finish(a):
    if SCENE=='dusk': return a
    h,w=a.shape[:2]
    if (h,w) not in _c:
        fy=np.fft.fftfreq(2*h)[:,None]; fx=np.fft.rfftfreq(2*w)[None]; f=fx*fx+fy*fy
        K=sum(g*np.exp(-2*np.pi**2*(w*s)**2*f) for g,s in [(.040,.004),(.020,.016),(.010,.05)]+([(.018,.10)] if SCENE=='gold' else []))
        y,x=np.mgrid[0:h,0:w]; r=np.hypot((x-w/2)/(w/2),(y-h/2)/(w/2)); q=np.random.default_rng(5)
        _c[h,w]=K,(1-.26*np.clip(r-.35,0,1)**1.5)[...,None],q.normal(0,1,(h,w,1))+q.normal(0,.35,(h,w,3))
    K,v,n=_c[h,w]; b=np.minimum(a,90 if SCENE=='gold' else 12)
    glow=np.stack([np.fft.irfft2(np.fft.rfft2(np.pad(b[...,i],((0,h),(0,w)),mode='symmetric'))*K,s=(2*h,2*w))[:h,:w] for i in range(3)],-1).clip(0)
    a=(a*.93+glow)*v; return np.maximum(a+n*(.0005+.0042*np.sqrt(a)),0)
