"""blender -b -P scene/export.py -- WIDTH HEIGHT SAMPLES"""
import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from common import *; import json
W,H,SPP=map(int,sys.argv[sys.argv.index('--')+1:][:3]); D=os.path.join(RES,f'{W}x{H}'); os.makedirs(D,exist_ok=True); m=W*.03
def f16(name,a): b=np.ones(a.shape[:2]+(4,),np.float16); b[...,:3]=a; b.tofile(os.path.join(D,name))
s=Scene(W,H,SPP,0); raw=s.render(); B=finish(raw); s.display(B,1,path=os.path.join(D,'base.png')); meta={'width':W,'height':H,'quads':s.quads,'rects':{},'lookMinStop':-10,'lookMaxStop':6.5}
def crop(a,r): x,y,w,h=r; return a[y:y+h,x:x+w]
def lit(r,c): x,y,w,h=r; a=raw.copy(); a[y:y+h,x:x+w]=c; return crop(finish(a),r)     # one freshly rendered piece, seen through the same lens
def clear(r):              # pieces are opaque, so trim one that would cut into the display
    d=meta['rects'].get('display')
    if not d: return r
    x0,y0,x1,y1=r[0],r[1],r[0]+r[2],r[1]+r[3]; a0,b0,a1,b1=d[0],d[1],d[0]+d[2],d[1]+d[3]
    if x0>=a1 or x1<=a0 or y0>=b1 or y1<=b0: return r
    c=min((x1-a0,0),(a1-x0,1),(y1-b0,2),(b1-y0,3))[1]
    if c==0: x1=a0
    elif c==1: x0=a1
    elif c==2: y1=b0
    else: y0=b1
    return [x0,y0,x1-x0,y1-y0]
COVERS=[k for k in('display','now','pile') if k in s.quads]
if os.environ.get('BASE_ONLY'):   # after a change that leaves covers, label and arm alone
    for k in COVERS: f16(f'{k}_base.f16',crop(B,json.load(open(D+'/scene.json'))['rects'][k]))
    sys.exit(0)
for k in COVERS:
    m=W*(.012 if k=='display' else .03); r=meta['rects'][k]=clear(s.rect(s.quads[k],m)); G=np.maximum(lit(r,s.render(r,**{k:s.W}))-crop(B,r),0); f16(f'{k}_base.f16',crop(B,r))
    Y,X=np.mgrid[0:r[3],0:r[2]]; edge=np.full(X.shape,1e9)      # fade to nothing at inner borders, so no seam
    for c,d in((r[0]>0,X),(r[1]>0,Y),(r[0]+r[2]<W,r[2]-1-X),(r[1]+r[3]<H,r[3]-1-Y)):
        if c: edge=np.minimum(edge,d)
    f16(f'{k}_light.f16',G*np.clip(edge/(m*.6),0,1)[...,None]); print('DONE',k,flush=True)
r=meta['rects']['label']=s.rect(s.quads['label'],6); b=crop(B,r); G=np.maximum(lit(r,s.render(r,label=s.W))-b,0); M=homography(s.quads['label']); u,v=uv(M,r); rad=np.hypot(u-.5,v-.5)
# The art turns under a still layer of shade and shine. Fit both over dark to bright art, so the split holds on a glossy, unevenly lit label.
lv=np.array([0,.03,.1,.25,.5,.8,1]); disk=rad<.47; DT=np.stack([s.display(b+G*t) for t in lv]); wt=np.array([1,1.2,1.4,1.4,1.2,1,.8])[:,None,None,None]; best=None; bd,gd=b[disk],G[disk]; ob,og=bd[np.argsort(bd.mean(-1))],gd[np.argsort(gd.mean(-1))]
near=lambda o,q: o[max(0,int(q*len(o))-len(o)//40):int(q*len(o))+len(o)//40+1].mean(0)
tries=[(near(ob,p),near(og,q)*k) for p in(.03,.12,.3,.5) for q in(.5,.7,.9) for k in(.7,1,1.4)]
SW=s.display(np.stack([np.stack([c0+c1*t for t in lv]) for c0,c1 in tries]))
for (c0,c1),L in zip(tries,SW):
    L=L[:,None,None,:]; ws=wt.sum(0); Lm=(L*wt).sum(0)/ws; Dm=(DT*wt).sum(0)/ws; kp=np.clip(((DT-Dm)*(L-Lm)*wt).sum((0,-1))/((L-Lm)**2*wt).sum((0,-1)),0,1)[...,None]
    for _ in range(4): fx=np.maximum(Dm-Lm*kp,0); kp=np.minimum(kp,1-fx.max(-1,keepdims=True)).clip(0)
    e=(np.abs(L*kp+fx-DT)*wt).mean(0).mean(-1)[disk].mean()
    if best is None or e<best[0]: best=(e,c0,c1,kp,fx)
e,mb,mg,kp,fx=best; meta['labelMeanBlack'],meta['labelMeanLight']=[float(x) for x in mb],[float(x) for x in mg]; al=1-kp[...,0]; col=fx/np.maximum(al,1e-3)[...,None]; print('LABEL fit',round(e*255,2),flush=True)
cov=sum((np.hypot(*(np.array(uv(M,r,(i+.5)/4,(j+.5)/4))-.5))<.494).astype(float) for i in range(4) for j in range(4))/16
im=new('f',np.clip(col,0,1),alpha=al*cov); im.filepath_raw=os.path.join(D,'label_fixed.png'); im.file_format='PNG'; im.save()
if os.environ.get('LABEL_ONLY'): J=json.load(open(D+'/scene.json')); J.update({k:meta[k] for k in('labelMeanBlack','labelMeanLight')}); json.dump(J,open(D+'/scene.json','w'),indent=1); sys.exit(0)
n=48; g=2.0**np.linspace(-10,6.5,n); c=np.zeros((n*n,n,3)); c[...,0]=g[None,:]; c[...,1]=np.repeat(g[None,:],n,0).reshape(-1)[:,None]; c[...,2]=np.repeat(g,n)[:,None]
f16('look.f16',s.display(c,depth='16'))
pts=[s.px(Vector((x,y,z))) for x in(-.05,2.4) for y in(-1.45,1.95) for z in(.86,1.75)]; r=s.rect(pts,8); last=None
if SCENE!='dusk':        # include the shadows the arm throws, but stop short of the cover
    near=s.rect([s.px(Vector((x,y,z))) for x in(-2.5,2.6) for y in(-2.6,1.9) for z in(0,1.75)],4); base=s.display(B); last=Scene(W,H,SPP,1); d=np.abs(last.display(finish(last.render()))-base).max(-1)
    c=np.cumsum(np.cumsum(np.pad(d,((4,3),(4,3))),0),1); c=np.pad(c,((1,0),(1,0))); d=(c[7:,7:]-c[7:,:-7]-c[:-7,7:]+c[:-7,:-7])[:H,:W]/49; m_=np.zeros((H,W),bool); x,y,w,h=near; m_[y:y+h,x:x+w]=d[y:y+h,x:x+w]>5/255
    ys,xs=np.nonzero(m_); x0,y0,x1,y1=min(r[0],xs.min()-8),min(r[1],ys.min()-8),max(r[0]+r[2],xs.max()+9),max(r[1]+r[3],ys.max()+9)
    r=[int(max(x0,0)),int(max(y0,0)),int(min(x1,W)-max(x0,0)),int(min(y1,H)-max(y0,0))]; print('ARM area',r,flush=True)
r=meta['rects']['arm']=clear(r)
R=meta['rects']
for a_ in R:             # pieces are opaque, so one must never cut into another's picture
    for b_ in R:
        if a_<b_ and {a_,b_}!={'arm','label'}:
            o=[min(R[a_][i]+R[a_][i+2],R[b_][i]+R[b_][i+2])-max(R[a_][i],R[b_][i]) for i in(0,1)]
            if min(o)>0: print('OVERLAP',a_,b_,o,flush=True)
json.dump(meta,open(os.path.join(D,'scene.json'),'w'),indent=1); print('DONE label',flush=True)
Y,X=np.mgrid[0:r[3],0:r[2]]; edge=np.minimum.reduce([X,Y,r[2]-1-X,r[3]-1-Y]).astype(float)
if 'now' in meta['quads']:      # clear where the cover stands, so the arm's shadow can run on below it
    M=homography(meta['quads']['now']); u,v=uv(M,r); c=np.array(meta['quads']['now']); cw,ch=np.ptp(c[:,0]),np.ptp(c[:,1]); edge=np.minimum(edge,np.maximum.reduce([-u*cw,(u-1)*cw,-v*ch,(v-1)*ch])-3)
fe=np.clip(edge/8,0,1)
for i in range(12):
    s=Scene(W,H,max(48,SPP//2),i/11); im=new('a',s.display(lit(r,s.render(r))),alpha=fe); im.filepath_raw=os.path.join(D,f'arm_{i:02d}.png'); im.file_format='PNG'; im.save(); print('DONE arm',i,flush=True)
