# Builds the turntable scene. 1 unit = 10 cm. Run through draft.py or export.py.
import bpy, math, sys, os
import numpy as np
from mathutils import Vector
OUT=os.path.dirname(os.path.abspath(__file__))
args=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
ARM=float(os.environ.get('ARM','1')); ASPECT=float(os.environ.get('ASPECT',2560/1664))
W=int(args[0]) if args else 1280; SPP=int(args[1]) if len(args)>1 else 96
bpy.ops.wm.read_factory_settings(use_empty=True)
S=bpy.context.scene; rng=np.random.default_rng(7)

# ---------- generated art ----------
def fbm(n,base=3,oct=6,sx=1,sy=1):
    o=np.zeros((n,n)); a=1; t=0
    for k in range(oct):
        gx=int(base*sx*2**k)+2; gy=int(base*sy*2**k)+2
        g=rng.random((gy,gx)); x=np.linspace(0,gx-1.001,n); y=np.linspace(0,gy-1.001,n)
        xi=x.astype(int); yi=y.astype(int); fx=x-xi; fy=(y-yi)[:,None]
        fx=fx*fx*(3-2*fx); fy=fy*fy*(3-2*fy)
        a0=g[yi][:,xi]*(1-fx)+g[yi][:,xi+1]*fx; a1=g[yi+1][:,xi]*(1-fx)+g[yi+1][:,xi+1]*fx
        o+=a*(a0*(1-fy)+a1*fy); t+=a; a*=.5
    return o/t
def img(name,rgb):
    n=rgb.shape[0]; rgb=np.clip(rgb+rng.normal(0,.018,(n,n,1)),0,1)
    im=bpy.data.images.new(name,n,n); px=np.ones((n,n,4),np.float32); px[...,:3]=rgb
    im.pixels.foreach_set(px.ravel()); im.pack(); return im
def lerp(a,b,t): return np.array(a)*(1-t[...,None])+np.array(b)*t[...,None]
def dunes(name,sky0,sky1,sun,land,n=1024,sunpos=(.5,.6),r=.2):
    y,x=np.mgrid[0:n,0:n]/n                      # y=0 is the bottom
    c=lerp(sky0,sky1,np.clip(y*1.1+.15*(fbm(n)-.5),0,1))
    d=np.hypot(x-sunpos[0],y-sunpos[1]); c=lerp((0,0,0),(1,1,1),np.ones_like(d))*c
    m=np.clip((r-d)*n/3,0,1); c=c*(1-m[...,None])+np.array(sun)*m[...,None]
    for i in range(5):
        h=.46-.09*i+.07*np.sin(x*(4+i*1.3)+i*2.1)+.05*(fbm(n,2,4)[n//2][None,:]-.5)
        m=np.clip((h-y)*n/3,0,1)[...,None]; k=(i+1)/5
        col=(np.array(sun)*(1-k)*.55+np.array(land)*k)*(.75+.5*fbm(n,4,5,1,5))[...,None]
        c=c*(1-m)+col*m
    return img(name,c)
def smoke(name,a,b,c_,n=1024):
    f=fbm(n,2,6); g=fbm(n,3,6); v=.5+.5*np.sin(14*f+7*g)
    return img(name,lerp(a,b,v**1.6)+np.array(c_)*(np.clip(g-.55,0,1)*2)[...,None])
COVER=dunes('cover',(.98,.66,.52),(.20,.50,.62),(1,.93,.78),(.10,.24,.36))
C2=smoke('c2',(.05,.06,.08),(.80,.80,.80),(.1,.1,.1))
C3=smoke('c3',(.04,.17,.18),(.12,.42,.40),(.5,.3,.1))
C4=dunes('c4',(.75,.70,.58),(.55,.60,.55),(.72,.22,.12),(.16,.2,.17),r=.15)
def botanical(n=1024):
    y,x=np.mgrid[0:n,0:n]/n; c=np.ones((n,n,3))*np.array((.10,.13,.105))*(.8+.5*fbm(n,2,6))[...,None]
    def leaf(cx,cy,L,wd,ang,col):
        u=(x-cx)*math.cos(ang)+(y-cy)*math.sin(ang); v=-(x-cx)*math.sin(ang)+(y-cy)*math.cos(ang); t_=np.clip(u/L,0,1)
        half=wd*np.sin(math.pi*t_**.8); m=np.clip((half-np.abs(v))*n/4,0,1)*((u>0)&(u<L))
        vein=1-.35*np.exp(-(v/.0025)**2)-.10*(np.sin((u-np.abs(v)*.8)*230)>.93); c[:]=c*(1-m[...,None])+(np.array(col)*(vein*(.75+.45*fbm(n,5,4)))[...,None])*m[...,None]
    stem=np.clip((.004-np.abs(x-(.5+.05*np.sin(y*3))))*n/3,0,1)*(y>.05)*(y<.86); c[:]=c*(1-stem[...,None])+np.array((.45,.36,.2))*stem[...,None]
    for k in range(6):
        yy=.14+.12*k; xx=.5+.05*math.sin(yy*3); L=.34-.028*k; g_=(.42+.03*k,.40+.01*k,.22)
        leaf(xx,yy,L,.055,.62+.05*k,g_); leaf(xx,yy+.05,L*.95,.052,math.pi-.60-.05*k,(.55,.40-.01*k,.20))
    leaf(.5+.05*math.sin(2.5),.83,.15,.035,1.5,(.62,.42,.2)); return img('paint',c)
PAINT=botanical()

# ---------- materials ----------
def mat(name,col=(.8,.8,.8),rough=.5,metal=0,**kw):
    m=bpy.data.materials.new(name); m.use_nodes=True; b=m.node_tree.nodes['Principled BSDF']
    b.inputs['Base Color'].default_value=(*col,1); b.inputs['Roughness'].default_value=rough
    b.inputs['Metallic'].default_value=metal
    for k,v in kw.items(): b.inputs[k.replace('_',' ')].default_value=v
    return m,m.node_tree,b
def N(t,kind,**kw):
    n=t.nodes.new(kind)
    for k,v in kw.items():
        if hasattr(n,k): setattr(n,k,v)
        else: n.inputs[k].default_value=v
    return n
def ramp(t,stops):
    r=t.nodes.new('ShaderNodeValToRGB'); e=r.color_ramp.elements
    while len(e)<len(stops): e.new(.5)
    for q,(p,c) in zip(e,stops): q.position=p; q.color=(*c,1)
    return r
def wood(name,cols,scale=1.0,rough=.36,axis='x',coat=.15):
    m,t,b=mat(name,rough=rough); L=t.links.new
    co=N(t,'ShaderNodeTexCoord'); s={'x':(.09,1.5,1.5),'y':(1.5,.09,1.5),'z':(1.5,1.5,.09)}[axis]
    mp=N(t,'ShaderNodeMapping'); mp.inputs['Scale'].default_value=[v*scale for v in s]; L(co.outputs['Object'],mp.inputs[0])
    big=N(t,'ShaderNodeTexNoise'); big.inputs['Scale'].default_value=1.3; big.inputs['Detail'].default_value=4; big.inputs['Distortion'].default_value=.9; L(mp.outputs[0],big.inputs['Vector'])
    mul=N(t,'ShaderNodeMath',operation='MULTIPLY'); mul.inputs[1].default_value=5; L(big.outputs[0],mul.inputs[0])
    fr=N(t,'ShaderNodeMath',operation='PINGPONG'); fr.inputs[1].default_value=1; L(mul.outputs[0],fr.inputs[0])
    mp2=N(t,'ShaderNodeMapping'); mp2.inputs['Scale'].default_value=[v*scale*14 if v>1 else v*scale*7 for v in s]; L(co.outputs['Object'],mp2.inputs[0])
    fine=N(t,'ShaderNodeTexNoise'); fine.inputs['Scale'].default_value=2.2; fine.inputs['Detail'].default_value=8; fine.inputs['Roughness'].default_value=.65; L(mp2.outputs[0],fine.inputs['Vector'])
    mx=N(t,'ShaderNodeMix',data_type='FLOAT'); mx.inputs[0].default_value=.66; L(fr.outputs[0],mx.inputs[2]); L(fine.outputs[0],mx.inputs[3])
    r=ramp(t,cols); L(mx.outputs[0],r.inputs[0]); L(r.outputs[0],b.inputs['Base Color'])
    rr=N(t,'ShaderNodeMapRange'); rr.inputs[3].default_value=rough-.08; rr.inputs[4].default_value=rough+.16; L(fine.outputs[0],rr.inputs[0]); L(rr.outputs[0],b.inputs['Roughness'])
    bp=N(t,'ShaderNodeBump'); bp.inputs['Strength'].default_value=.12; bp.inputs['Distance'].default_value=.02; L(fine.outputs[0],bp.inputs['Height']); L(bp.outputs[0],b.inputs['Normal'])
    mp3=N(t,'ShaderNodeMapping'); mp3.inputs['Scale'].default_value=[v*scale*(60 if v>1 else 22) for v in s]; L(co.outputs['Object'],mp3.inputs[0])
    po=N(t,'ShaderNodeTexNoise'); po.inputs['Scale'].default_value=1.0; po.inputs['Detail'].default_value=3; L(mp3.outputs[0],po.inputs['Vector'])
    pr_=ramp(t,[(.33,(.42,.42,.42)),(.50,(1,1,1))]); L(po.outputs[0],pr_.inputs[0])
    mu=N(t,'ShaderNodeMix',data_type='RGBA',blend_type='MULTIPLY'); mu.inputs[0].default_value=.8; L(r.outputs[0],mu.inputs[6]); L(pr_.outputs[0],mu.inputs[7]); L(mu.outputs[2],b.inputs['Base Color'])
    b.inputs['Coat Weight'].default_value=coat; b.inputs['Coat Roughness'].default_value=.22
    return m
DESK=wood('desk',[(.2,(.055,.017,.008)),(.5,(.125,.042,.018)),(.85,(.21,.078,.032))],.6,.36)
WALNUT=wood('walnut',[(.22,(.05,.022,.010)),(.5,(.16,.075,.034)),(.8,(.29,.15,.072))],2.2,.42)
def noisebump(t,b,scale,strength,dist=.02):
    co=N(t,'ShaderNodeTexCoord'); n=N(t,'ShaderNodeTexNoise'); n.inputs['Scale'].default_value=scale; n.inputs['Detail'].default_value=8
    t.links.new(co.outputs['Object'],n.inputs['Vector']); bp=N(t,'ShaderNodeBump'); bp.inputs['Strength'].default_value=strength; bp.inputs['Distance'].default_value=dist
    t.links.new(n.outputs[0],bp.inputs['Height']); t.links.new(bp.outputs[0],b.inputs['Normal'])
WALL,t,b=mat('wall',(.62,.50,.41),.9); noisebump(t,b,2.2,.35,.05)
CREAM,t,b=mat('cream',(.70,.64,.54),.38); noisebump(t,b,60,.03)
STEEL,_,_=mat('steel',(.72,.69,.64),.24,1); BRASS,_,_=mat('brass',(.72,.47,.20),.27,1)
BLACK,_,_=mat('black',(.012,.012,.013),.38); RUBBER,_,_=mat('rubber',(.015,.015,.015),.8)
BRONZE,_,_=mat('bronze',(.10,.058,.032),.33,1); PAPER,_,_=mat('paper',(.62,.55,.44),.8); MATB,_,_=mat('matboard',(.60,.53,.42),.9)
def picture(name,im,rough=.42,coat=0):
    m,t,b=mat(name,rough=rough); i=t.nodes.new('ShaderNodeTexImage'); i.image=im; i.extension='EXTEND'
    t.links.new(i.outputs[0],b.inputs['Base Color']); noisebump(t,b,45,.05,.01); b.inputs['Coat Weight'].default_value=coat; return m
# record: radial anisotropy, with groove density varying by radius
VINYL,t,b=mat('vinyl',(.008,.008,.009),.27,Anisotropic=.75); L=t.links.new
tg=N(t,'ShaderNodeTangent',direction_type='RADIAL',axis='Z'); L(tg.outputs[0],b.inputs['Tangent'])
co=N(t,'ShaderNodeTexCoord'); sp=N(t,'ShaderNodeSeparateXYZ'); L(co.outputs['Object'],sp.inputs[0])
cv=N(t,'ShaderNodeCombineXYZ'); L(sp.outputs[0],cv.inputs[0]); L(sp.outputs[1],cv.inputs[1])
ln=N(t,'ShaderNodeVectorMath',operation='LENGTH'); L(cv.outputs[0],ln.inputs[0])
g=N(t,'ShaderNodeTexNoise',noise_dimensions='1D'); g.inputs['Scale'].default_value=34; g.inputs['Detail'].default_value=3; L(ln.outputs['Value'],g.inputs['W'])
mr=N(t,'ShaderNodeMapRange'); mr.inputs[1].default_value=.3; mr.inputs[2].default_value=.7; mr.inputs[3].default_value=.17; mr.inputs[4].default_value=.42; L(g.outputs[0],mr.inputs[0]); L(mr.outputs[0],b.inputs['Roughness'])
bp=N(t,'ShaderNodeBump'); bp.inputs['Strength'].default_value=.18; bp.inputs['Distance'].default_value=.01; L(g.outputs[0],bp.inputs['Height']); L(bp.outputs[0],b.inputs['Normal'])
# amber glass that lets light through instead of casting black shadows
GLASS,t,b=mat('glass',(1,.80,.54),.04,Transmission_Weight=1.0,IOR=1.45); L=t.links.new
lp=N(t,'ShaderNodeLightPath'); tr=N(t,'ShaderNodeBsdfTransparent'); tr.inputs[0].default_value=(1,.84,.62,1)
ms=N(t,'ShaderNodeMixShader'); L(lp.outputs['Is Shadow Ray'],ms.inputs[0]); L(b.outputs[0],ms.inputs[1]); L(tr.outputs[0],ms.inputs[2]); L(ms.outputs[0],t.nodes['Material Output'].inputs[0])
def emit(name,col,s):
    m,t,b=mat(name,(0,0,0)); b.inputs['Emission Color'].default_value=(*col,1); b.inputs['Emission Strength'].default_value=s; return m

# ---------- geometry ----------
def obj(name,v,f,m,loc=(0,0,0),rot=(0,0,0),smooth=True,uv=None):
    me=bpy.data.meshes.new(name); me.from_pydata(v,[],f); me.validate(); me.update()
    if uv:
        l=me.uv_layers.new(); 
        for p in me.loops: l.data[p.index].uv=uv[p.vertex_index]
    if smooth: me.polygons.foreach_set('use_smooth',[True]*len(me.polygons)); me.set_sharp_from_angle(angle=math.radians(38))
    o=bpy.data.objects.new(name,me); S.collection.objects.link(o); o.location=loc; o.rotation_euler=rot; me.materials.append(m); return o
def box(name,size,m,loc,rot=(0,0,0),bev=.03):
    x,y,z=[s/2 for s in size]; v=[(a,b_,c) for a in(-x,x) for b_ in(-y,y) for c in(-z,z)]
    f=[(0,1,3,2),(4,6,7,5),(0,4,5,1),(2,3,7,6),(0,2,6,4),(1,5,7,3)]
    o=obj(name,v,f,m,loc,rot)
    if bev: q=o.modifiers.new('b','BEVEL'); q.width=bev; q.segments=4; q.harden_normals=True
    return o
def lathe(name,prof,m,loc=(0,0,0),rot=(0,0,0),seg=128,flute=0,amp=0):
    v=[];f=[];n=len(prof)
    for i in range(seg):
        a=2*math.pi*i/seg
        for r,z in prof:
            q=r*(1+amp*math.cos(flute*a)) if flute else r
            v.append((q*math.cos(a),q*math.sin(a),z))
    for i in range(seg):
        for j in range(n-1): k=(i+1)%seg; f.append((i*n+j,k*n+j,k*n+j+1,i*n+j+1))
    return obj(name,v,f,m,loc,rot)
def cyl(name,r,h,m,loc,rot=(0,0,0),bev=.02,seg=96):
    return lathe(name,[(1e-4,0),(r-bev,0),(r-bev*.3,bev*.3),(r,bev),(r,h-bev),(r-bev*.3,h-bev*.3),(r-bev,h),(1e-4,h)],m,loc,rot,seg)
def disc(name,r,m,loc,rot=(0,0,0),seg=128):
    v=[(r*math.cos(2*math.pi*i/seg),r*math.sin(2*math.pi*i/seg),0) for i in range(seg)]
    return obj(name,v,[tuple(range(seg))],m,loc,rot,False,[(x/(2*r)+.5,y/(2*r)+.5) for x,y,_ in v])
def plane(name,w,h,m,loc,rot): # lies in XY, faces +Z
    return obj(name,[(-w/2,-h/2,0),(w/2,-h/2,0),(w/2,h/2,0),(-w/2,h/2,0)],[(0,1,2,3)],m,loc,rot,False,[(0,0),(1,0),(1,1),(0,1)])
def tube(name,pts,r,m):
    c=bpy.data.curves.new(name,'CURVE'); c.dimensions='3D'; c.bevel_depth=r; c.bevel_resolution=8; c.use_fill_caps=True
    s=c.splines.new('POLY'); s.points.add(len(pts)-1)
    for p,q in zip(s.points,pts): p.co=(*q,1)
    s.use_smooth=True; c.materials.append(m); o=bpy.data.objects.new(name,c); S.collection.objects.link(o); return o
def sleeve(name,im,loc,rot,s=3.15):
    e=bpy.data.objects.new(name,None); S.collection.objects.link(e); e.location=loc; e.rotation_euler=rot
    a=box(name+'b',(s,s,.045),PAPER,(0,0,0),bev=.012); p=plane(name+'f',s-.015,s-.015,picture(name,im),(0,0,.0236),(0,0,0))
    a.parent=e; p.parent=e

def display(glow=2.6,w=4.10):                          # the song name, in amber dots behind dark glass in the wooden front
    n=1424; im=bpy.data.images.new('dots',n,104); a=np.ones((104,n,4),np.float32); y,x=np.mgrid[0:104,0:n]; lit=(x%8>0)&(y%8>0); a[...,:3]=np.where(lit&(y//8>2)&(y//8<10)&(x//8%6<5)&(x//8>4)&(x//8<95),1,np.where(lit,.235,0))[...,None]; im.pixels.foreach_set(a.ravel()); im.pack()
    m,t,b=mat('display',(.006,.006,.007),.10,Coat_Weight=1,Coat_Roughness=.04); i=t.nodes.new('ShaderNodeTexImage'); i.image=im; i.extension='EXTEND'
    mx=N(t,'ShaderNodeMix',data_type='RGBA',blend_type='MULTIPLY'); mx.inputs[0].default_value=1; mx.inputs[7].default_value=(1,.42,.08,1); t.links.new(i.outputs[0],mx.inputs[6]); t.links.new(mx.outputs[2],b.inputs['Emission Color']); b.inputs['Emission Strength'].default_value=glow
    h=w*13/178; box('bezel',(w+.12,.05,h+.10),BLACK,(0,-1.745,.45),bev=.018); plane('displayf',w,h,m,(0,-1.7715,.45),(math.pi/2,0,0))

box('desk',(40,13,.8),DESK,(0,-3.1,-.4),bev=.05)
plane('wall',40,24,WALL,(0,3.45,6),(math.pi/2,0,0))
# turntable
TX=-.45
box('plinth',(4.6,3.5,.62),WALNUT,(0,0,.45),bev=.05); box('top',(4.6,3.5,.10),CREAM,(0,0,.81),bev=.03)
for x in(-1.9,1.9):
    for y in(-1.35,1.35): cyl('foot',.2,.15,RUBBER,(x,y,0))
lathe('platter',[(1e-4,.0),(1.50,.0),(1.56,.02),(1.57,.05),(1.55,.07),(1.57,.09),(1.57,.15),(1.55,.17),(1.50,.18),(1e-4,.18)],STEEL,(TX,0,.88))
cyl('slip',1.5,.02,RUBBER,(TX,0,1.06),bev=.005)
lathe('record',[(1e-4,0),(1.49,0),(1.505,.012),(1.49,.028),(1.46,.022),(.58,.022),(.56,.026),(1e-4,.026)],VINYL,(TX,0,1.082),seg=256)
disc('label',.52,picture('label',COVER,.55),(TX,0,1.1095),(0,0,.5)); cyl('spindle',.032,.13,STEEL,(TX,0,1.1),bev=.012)
# tonearm: ARM 0 = parked on its rest, 1 = stylus in the groove
def ease(a): a=min(1,max(0,a)); return a*a*(3-2*a)
P=Vector((1.68,1.0,1.36)); PLAY=Vector((TX+.77,-.93,1.20)); v=PLAY-P; span=math.hypot(v.x,v.y)
a1=math.atan2(v.y,v.x); a0=math.atan2(-1.0,.03); sw=ease((ARM-.15)/.65); up=.13*(ease(ARM/.15)-ease((ARM-.8)/.2)); yaw=a0+((a1-a0+math.pi)%(2*math.pi)-math.pi)*sw
H=Vector((P.x+span*math.cos(yaw),P.y+span*math.sin(yaw),1.20+up)); d=(H-P).normalized()
side=Vector((-math.sin(yaw-.35),math.cos(yaw-.35),0)); fwd=Vector((math.cos(yaw-.35),math.sin(yaw-.35),0))
cyl('armbase',.34,.14,BLACK,(P.x,P.y,.86)); cyl('armring',.36,.03,STEEL,(P.x,P.y,.86),bev=.01); cyl('armpost',.17,.42,STEEL,(P.x,P.y,.98)); box('gimbal',(.30,.24,.20),BLACK,P,(0,0,yaw),.04)
for q_ in(-1,1): cyl('pivot',.05,.05,STEEL,P+Vector((-math.sin(yaw),math.cos(yaw),0))*(.12*q_)-Vector((0,0,0)),(math.pi/2,0,yaw),bev=.01)
tube('arm',[P-d*.75,P,H-d*.12],.036,STEEL); q=d.to_track_quat('Z','Y').to_euler()
cyl('weight',.18,.30,STEEL,P-d*.80,q,.03); cyl('weightring',.185,.05,BLACK,P-d*.52,q,.01); cyl('collar',.055,.10,BLACK,H-d*.30,q,.01)
box('shell',(.40,.16,.035),BLACK,H,(0,-.07,yaw-.35),.012); box('cart',(.24,.13,.085),BRASS,H+Vector((0,0,-.055)),(0,0,yaw-.35),.012)
tube('lift',[H+side*.07,H+side*.17+Vector((0,0,.01)),H+side*.21+Vector((0,0,.05))],.010,STEEL)
for q_ in(-1,1): cyl('screw',.018,.02,STEEL,H+side*(.045*q_)+Vector((0,0,.015)),bev=.004)
cyl('rest',.035,.36,BLACK,(1.71,-.02,.86),bev=.01); box('cradle',(.13,.09,.05),BLACK,(1.71,-.02,1.225),bev=.015)
display()
# controls, front left
cyl('knob',.17,.15,BRASS,(-1.98,-1.42,.86),bev=.03); cyl('led',.028,.02,emit('led',(1,.25,.05),6),(-1.42,-1.56,.86),bev=.005)
def text(body,size,loc):
    c=bpy.data.curves.new(body,'FONT'); c.body=body; c.size=size; c.extrude=.001; c.align_x='CENTER'; c.materials.append(BLACK); o=bpy.data.objects.new(body,c); S.collection.objects.link(o); o.location=loc
text('33',.095,(-2.17,-1.66,.862)); text('45',.095,(-1.76,-1.66,.862))
for k in range(120):                                    # strobe dots round the platter
    a=2*math.pi*k/120; box('dot',(.012,.03,.022),BLACK,(TX+1.572*math.cos(a),1.572*math.sin(a),1.01),(0,0,a),0)
# album on its stand
lean=math.radians(78); yw=math.radians(9); X=-4.35;Y=.35
box('stand',(3.5,.62,.2),WALNUT,(X,Y,.1),(0,0,yw),.03); box('lip',(3.5,.10,.13),WALNUT,(X+.25*math.sin(yw),Y-.25*math.cos(yw),.24),(0,0,yw),.02)
sleeve('now',COVER,(X-.30*math.sin(yw),Y+.32,.20+1.575*math.sin(lean)),(lean,0,yw))
# old sleeves
for i,(im,x,y,r) in enumerate([(C4,4.25,-1.15,.22),(C3,4.45,-1.25,-.10),(C2,4.38,-1.33,.07)]): sleeve(f's{i}',im,(x,y,.026+i*.05),(0,0,r),3.0)
# lamp: fluted amber globe on a bronze foot
LX,LY=4.75,1.75
lathe('lampbase',[(1e-4,0),(.72,0),(.76,.03),(.74,.09),(.50,.17),(.24,.30),(.15,.50),(.13,.85),(.16,.98),(.46,1.05),(.48,1.10),(.45,1.14),(1e-4,1.14)],BRONZE,(LX,LY,0))
pr=[(.46,1.14)]+[(1.08*math.sin(a)**.8,2.18-1.10*math.cos(a)) for a in np.linspace(.42,math.pi-.02,44)]
gl=lathe('globe',pr,GLASS,(LX,LY,0),seg=432,flute=36,amp=.022); s=gl.modifiers.new('s','SOLIDIFY'); s.thickness=.05
cyl('socket',.17,.28,BRASS,(LX,LY,1.12)); lathe('bulb',[(1e-4,1.4),(.15,1.42),(.20,1.55),(.21,2.25),(.16,2.42),(1e-4,2.48)],emit('bulb',(1,.56,.22),38),(LX,LY,0))
tube('cord',[(LX+.6,LY+.1,.03),(LX+1.4,LY+.35,.03),(LX+2.4,LY+.3,.03),(LX+4,LY+.7,.03),(LX+7,LY+.9,.03)],.03,BLACK)
# framed picture
FX,FZ=.95,5.75; fw,fh=3.7,3.0
plane('mount',fw,fh,MATB,(FX,3.30,FZ),(math.pi/2,0,0)); plane('paint',fw-1,fh-.9,picture('paint',PAINT,.5,.3),(FX,3.29,FZ),(math.pi/2,0,0))
for sx in(-1,1): box('fv',(.17,.24,fh-.17),WALNUT,(FX+sx*fw/2,3.28,FZ),bev=.012)
for sz in(-1,1): box('fh',(fw+.17,.24,.17),WALNUT,(FX,3.28,FZ+sz*fh/2),bev=.02)

# ---------- light, camera ----------
def light(kind,loc,e,col,target=None,**kw):
    l=bpy.data.lights.new(kind,kind); l.energy=e; l.color=col
    for k,v in kw.items(): setattr(l,k,v)
    o=bpy.data.objects.new(kind,l); S.collection.objects.link(o); o.location=loc
    if target: o.rotation_euler=(Vector(target)-Vector(loc)).to_track_quat('-Z','Y').to_euler()
    o.visible_camera=False; return o
light('POINT',(LX,LY,2.0),520,(1,.50,.19),shadow_soft_size=.28)
light('POINT',(-8.2,2.0,2.2),470,(1,.40,.17),shadow_soft_size=.5)              # second lamp, off screen
light('AREA',(-3.0,-9,7),270,(1,.72,.50),(-2,0,1),size=3.0)                    # soft fill
rim=light('AREA',(-1.5,3.2,3.6),60,(1,.66,.38),(TX,0,1),size=.8)
only=bpy.data.collections.new('record only'); only.objects.link(bpy.data.objects['record']); rim.light_linking.receiver_collection=only                   # rim on the record
w=bpy.data.worlds.new('w'); S.world=w; w.use_nodes=True; w.node_tree.nodes['Background'].inputs[0].default_value=(.10,.055,.04,1); w.node_tree.nodes['Background'].inputs[1].default_value=.35
c=bpy.data.cameras.new('c'); co_=bpy.data.objects.new('c',c); S.collection.objects.link(co_); S.camera=co_
co_.location=(.2,-19.2,7.0); co_.rotation_euler=(Vector((.2,.5,1.95))-co_.location).to_track_quat('-Z','Y').to_euler(); c.lens=49
if ASPECT>1.7: co_.location=Vector((.2,.5,1.95))+(co_.location-Vector((.2,.5,1.95)))*1.06   # wider screen: step back rather than crop
c.dof.use_dof=True; c.dof.focus_distance=(Vector((0,-.6,1))-co_.location).length; c.dof.aperture_fstop=.28
S.render.engine='CYCLES'; pf=bpy.context.preferences.addons['cycles'].preferences; pf.compute_device_type='METAL'; pf.get_devices()
for dv in pf.devices: dv.use=True
S.cycles.device='GPU'; S.cycles.samples=SPP; S.cycles.use_denoising=True; S.cycles.max_bounces=14; S.cycles.transmission_bounces=12; S.cycles.sample_clamp_indirect=6
S.render.resolution_x=W; S.render.resolution_y=int(round(W/ASPECT)); S.render.use_persistent_data=True; S.view_settings.view_transform='AgX'
try: S.view_settings.look='AgX - Medium High Contrast'
except Exception as e: print(e)
S.view_settings.exposure=float(args[2]) if len(args)>2 else 0
SCENE=os.environ.get('SCENE','dusk')
if SCENE!='dusk':
    if OUT not in sys.path: sys.path.insert(0,OUT)
    import rooms; S.view_settings.exposure=rooms.apply(SCENE,dict(globals()))
