"""Rebuild a cover from the exported files alone and compare with Blender. blender -b -P scene/check_export.py -- WIDTH HEIGHT SAMPLES [DIR]"""
import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from common import *; import json
a=sys.argv[sys.argv.index('--')+1:]; W,H,SPP=map(int,a[:3]); D=a[3] if len(a)>3 else os.path.join(RES,f'{W}x{H}'); J=json.load(open(D+'/scene.json')); ok=True
def f16(n,r): return np.fromfile(f'{D}/{n}.f16',np.float16).reshape(r[3],r[2],4)[...,:3].astype(float)
T=np.fromfile(D+'/look.f16',np.float16).reshape(48,48,48,4)[...,:3].astype(float)
def look(c):
    p=np.clip((np.log2(np.maximum(c,1e-9))+10)/16.5,0,1)*47; i=np.minimum(p.astype(int),46); f=p-i; o=0
    for x in(0,1):
        for y in(0,1):
            for z in(0,1): o=o+T[i[...,2]+z,i[...,1]+y,i[...,0]+x]*np.where(x,f[...,0],1-f[...,0])[...,None]*np.where(y,f[...,1],1-f[...,1])[...,None]*np.where(z,f[...,2],1-f[...,2])[...,None]
    return o
n=512; y,x=np.mgrid[0:n,0:n]/n; art=np.stack([.98-.3*y,.25+.6*(np.sin(9*x+5*y)>0),.15+.5*x],-1); art[np.hypot(x-.5,y-.5)<.2]=.97; art[(np.abs(y-.8)<.05)]=.03
s=Scene(W,H,SPP,0); im=new('art',art); A=lin(art); FX=os.path.join(HERE,'..','app','Tests','Fixtures')
def save(n,a): i=new(n,a); i.filepath_raw=os.path.join(FX,n+'.png'); i.file_format='PNG'; i.save()
if W==640: os.makedirs(FX,exist_ok=True); save('cover',art)
raw=s.render() if SCENE!='dusk' else None
def lit(r,c):
    if raw is None: return c
    x,y,w,h=r; a=raw.copy(); a[y:y+h,x:x+w]=c; return finish(a)[y:y+h,x:x+w]
for k in[k for k in('now','pile','label','display') if k in J['rects']]:
    r=J['rects'][k]; truth=s.display(lit(r,s.render(r,**{k:im if k!='display' else new('dots',art[(n-int(round(n*13/178)))//2:][:int(round(n*13/178))])}))); M=homography(J['quads'][k]); c=int(round(n*13/178)); o=(n-c)//2; w=warp(M,r,A if k!='display' else np.repeat(A[o:o+c],3,0)[(np.arange(n)*c*3//n)]); u,v=uv(M,r)
    if W==640: save('truth_'+k,truth)
    if k=='label':
        i=bpy.data.images.load(D+'/label_fixed.png'); i.colorspace_settings.name='Non-Color'; q=np.array(i.pixels[:]).reshape(r[3],r[2],4); al=q[...,3:]
        got=look(np.array(J['labelMeanBlack'])+np.array(J['labelMeanLight'])*w)*(1-al)+q[...,:3]*al; mask=np.hypot(u-.5,v-.5)<.48; lim=3.5
    else: got=look(f16(k+'_base',r)+f16(k+'_light',r)*w); mask=np.ones(u.shape,bool); lim=1.0
    def soft(a): p=np.pad(a,((3,2),(3,2),(0,0)),mode='edge'); c=np.pad(p.cumsum(0).cumsum(1),((1,0),(1,0),(0,0))); return ((c[5:,5:]-c[5:,:-5]-c[:-5,5:]+c[:-5,:-5])/25)[1:,1:][:a.shape[0],:a.shape[1]]
    if os.environ.get('DUMP'): np.savez(os.path.join(os.environ['DUMP'],f'{SCENE}_{k}.npz'),got=got,truth=truth,mask=mask); print('SMOOTH',SCENE,k,round(np.abs(soft(got-truth))[mask].mean()*255,2),'bias',((got-truth)[mask].mean(0)*255).round(1),flush=True)
    e=np.abs(got-truth)[mask].mean()*255; ok&=e<=lim; print(f'RESULT {W}x{H} {k}: {e:.2f} (limit {lim})',flush=True)
print('RESULT',SCENE,'PASS' if ok else 'FAIL',f'{W}x{H}'); sys.exit(0 if ok else 1)
