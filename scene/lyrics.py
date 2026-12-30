"""Where the lyrics go in each room. blender -b -P scene/lyrics.py -- WIDTH HEIGHT SAMPLES
Night City gets a misted window, the other rooms a patch of light. The app cuts the words out of the pictures made here:
lyrics_on.png is the spot lit (or wiped wet) all over, and lyrics_fog.png is the mist itself."""
import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from common import *; import json
W,H,SPP=map(int,sys.argv[sys.argv.index('--')+1:][:3]); D=os.path.join(RES,f'{W}x{H}'); pi=np.pi
s=Scene(W,H,SPP,1)
# centre, width, height, light: place, power, colour, and the page the words are set on: size, how much to stretch it, room for words, largest letters, and other room if a widget is in the way
WALL=dict(at=(.45,3.44,2.95),size=(5.6,1.9),flat=False,on='wall',lamp=(-.55,-11,6.5),power=8000,col=(1,.74,.46),spot=.9,soft=.05,page=(1680,570),stretch=1,area=(60,30,1560,510),letters=158)
DESK=dict(at=(-4.45,-1.8,.003),size=(4.3,2.4),flat=True,on='desk',lamp=(-2.67,-1.5,11),power=16000,col=(1,.60,.26),spot=1.2,soft=.03,page=(1500,600),stretch=1.6,area=(50,20,1400,335),letters=118)
GLASS=dict(at=(-2.53,3.355,3.13),size=(6.66,3.94),flat=False,page=(1700,1006),stretch=1,area=(110,470,1480,470),letters=172,spare=(800,130,790,810))
P=dict(city=GLASS,gold=DESK,dusk=WALL)[SCENE]; D_=bpy.data
def quad():
    (x,y,z),(w,h)=P['at'],P['size']; return [s.px(Vector((x+a*w/2,y+(b*h/2 if P['flat'] else 0),z+(0 if P['flat'] else b*h/2)))) for a,b in((-1,-1),(1,-1),(1,1),(-1,1))]
def blur(a,r):
    k=int(r*3)+1; g=np.exp(-.5*(np.arange(-k,k+1)/r)**2); g/=g.sum()
    for ax in(0,1): p=[(0,0)]*a.ndim; p[ax]=(k,k); a=sum(gi*np.take(np.pad(a,p,mode='edge'),np.arange(i,i+a.shape[ax]),ax) for i,gi in enumerate(g))
    return a
q=quad(); r=s.rect(q,8); x,y,w,h=r; crop=lambda a:a[y:y+h,x:x+w]
art=dict(label=s.K); base=s.render(**art); print('DONE base',flush=True)
def save(name,rgb,alpha=None):
    im=new(name,np.clip(crop(rgb),0,1),alpha=None if alpha is None else np.clip(crop(alpha),0,1)); im.filepath_raw=os.path.join(D,name+'.png'); im.file_format='PNG'; im.save()
if SCENE!='city':
    l=D_.lights.new('words','SPOT'); l.energy=P['power']; l.color=P['col']; l.spot_size=P['spot']; l.spot_blend=.3; l.shadow_soft_size=P['soft']
    o=D_.objects.new('words',l); s.S.collection.objects.link(o); o.location=P['lamp']; o.rotation_euler=(Vector(P['at'])-o.location).to_track_quat('-Z','Y').to_euler(); o.visible_camera=False
    on=next(k for k in D_.objects if k.type=='MESH' and k.name.split('.')[0]==P['on'] and k.dimensions.x>30); c=D_.collections.new('words'); c.objects.link(on); l=o.light_linking; l.receiver_collection=c
    d=np.maximum(s.render(r,**art)-crop(base),0); f=finish(base); f[y:y+h,x:x+w]+=d
    m=blur(d.max(-1),1.2*W/2560); al=np.zeros((H,W)); al[y:y+h,x:x+w]=np.clip(m/(.03*np.percentile(m,90))-.5,0,1)   # nothing where the light does not reach
    save('lyrics_on',s.display(f),al)
else:
    m=D_.materials.new('mist'); m.use_nodes=True; b=m.node_tree.nodes['Principled BSDF']; b.inputs['Base Color'].default_value=(0,0,0,1); b.inputs['Specular IOR Level'].default_value=0; b.inputs['Emission Color'].default_value=(1,1,1,1); b.inputs['Emission Strength'].default_value=1
    (cx,cy,cz),(gw,gh)=P['at'],P['size']; me=D_.meshes.new('mist'); me.from_pydata([(cx+a*gw/2,cy,cz+b_*gh/2) for a,b_ in((-1,-1),(1,-1),(1,1),(-1,1))],[],[(0,1,2,3)]); me.materials.append(m); s.S.collection.objects.link(D_.objects.new('mist',me)); bpy.context.view_layer.update()
    k=W/2560; pad=int(260*k); X0,Y0,X1,Y1=max(0,x-pad),max(0,y-pad),min(W,x+w+pad),min(H,y+h+pad); big=lambda a:a[Y0:Y1,X0:X1]   # work on the window and a little round it
    seen=np.zeros((H,W,1)); seen[y:y+h,x:x+w]=np.clip(1.5-np.abs(s.render(r,**art)-1).max(-1,keepdims=True)/.08,0,1)       # only the glass, not what stands before it
    gl=blur(big(seen),.7*k); o=big(base); B=np.minimum(o,1.5)
    def through(a,r): return blur(a*gl,r)/np.maximum(blur(gl,r),.02)
    g=np.random.default_rng(3); n=0
    for z,t in((60,.5),(18,.3),(5,.2)): f=blur(g.normal(0,1,gl.shape),z*k); n=n+t*f/f.std()
    mist=(.6*through(B,W*.0085)+.4*through(B,W*.03))*.55+np.array((.052,.060,.072))*(1+.10*n)
    M=homography(q); u,v=uv(M,[X0,Y0,X1-X0,Y1-Y0]); e=np.clip(np.minimum.reduce([u,1-u,v,1-v])/.10,0,1)[...,None]; thick=np.clip(e*e*(3-2*e)*(1+.10*n),0,1)*.985
    A=thick*gl; wet=np.minimum(through(o,W*.0025),.05)*.5     # dim, so the city's lights never break up the letters
    for name,c in(('lyrics_fog',o*(1-A)+mist*A),('lyrics_on',o*(1-A)+(mist*.05+wet*.95)*A)):
        full=base.copy(); full[Y0:Y1,X0:X1]=c; al=np.zeros((H,W)); al[Y0:Y1,X0:X1]=(np.clip(A/.15,0,1)*gl)[...,0]; save(name,s.display(finish(full)),al)
J=json.load(open(D+'/scene.json')); J['quads']['lyrics']=q; J['rects']['lyrics']=r; J['lyrics']=dict({k:P[k] for k in('page','stretch','area','letters','spare') if k in P},ink='finger' if SCENE=='city' else 'light')
json.dump(J,open(D+'/scene.json','w'),indent=1); print('DONE lyrics',r,flush=True)
