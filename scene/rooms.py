"""Window rooms built around the turntable. SCENE=city or SCENE=gold."""
import bpy, math, os
import numpy as np
from mathutils import Vector

def apply(name, g):
    G=type('G',(),g); S=G.S; D=bpy.data; rng=np.random.default_rng(23); pi=math.pi
    def drop(*names):
        for o in list(D.objects):
            if any(o.name==n or o.name.startswith(n+'.') for n in names): D.objects.remove(o,do_unlink=True)
    drop('wall','stand','lip','mount','paint','fv','fh','lampbase','globe','socket','bulb','cord','desk')
    for o in list(D.objects):
        if o.type=='LIGHT' and o!=G.rim: D.objects.remove(o,do_unlink=True)
    def place(n,loc,rot): e=D.objects[n]; e.location=loc; e.rotation_euler=rot
    def world(c,s): b=G.w.node_tree.nodes['Background']; b.inputs[0].default_value=(*c,1); b.inputs[1].default_value=s
    def camera(loc,target,lens,focus,stop):
        c=G.c; o=G.co_; k=1.06 if G.ASPECT>1.7 else 1; t=Vector(target); o.location=t+(Vector(loc)-t)*k
        o.rotation_euler=(t-o.location).to_track_quat('-Z','Y').to_euler(); c.lens=lens; c.dof.focus_distance=(Vector(focus)-o.location).length; c.dof.aperture_fstop=stop
    # ---- the view outside: drawn sharp in linear light, then blurred with a round lens opening
    def blur(a,r):
        import hashlib
        a=np.ascontiguousarray(a); d=os.path.join(G.OUT,'out','cache'); os.makedirs(d,exist_ok=True); f=os.path.join(d,hashlib.blake2b(a.tobytes()+f'{r}{a.shape}'.encode(),digest_size=12).hexdigest()+'.npy')
        if os.path.exists(f): return np.load(f).astype(np.float64)
        h,w=a.shape[:2]; y,x=np.mgrid[0:h,0:w]; y=np.minimum(y,h-y); x=np.minimum(x,w-x); k=np.clip(r+.5-np.hypot(x,y),0,1); k/=k.sum(); K=np.fft.rfft2(k)
        o=np.stack([np.fft.irfft2(np.fft.rfft2(a[...,i])*K,s=(h,w)) for i in range(3)],-1).clip(0).astype(np.float32); np.save(f+'.tmp.npy',o); os.replace(f+'.tmp.npy',f); return o.astype(np.float64)
    def view(a,w,h,loc,strength):
        im=D.images.new('view',a.shape[1],a.shape[0],float_buffer=True); px=np.ones(a.shape[:2]+(4,),np.float32); px[...,:3]=a; im.pixels.foreach_set(px.ravel()); im.update()
        m,t,b=G.mat('view',(0,0,0),1); i=t.nodes.new('ShaderNodeTexImage'); i.image=im; i.extension='EXTEND'; t.links.new(i.outputs[0],b.inputs['Emission Color']); b.inputs['Emission Strength'].default_value=strength
        b.inputs['Specular IOR Level'].default_value=0; return G.plane('view',w,h,m,loc,(pi/2,0,0))
    # ---- props
    def pane(w,h,loc,reflect):
        m=D.materials.new('pane'); m.use_nodes=True; t=m.node_tree; t.nodes.remove(t.nodes['Principled BSDF']); L=t.links.new
        a=G.N(t,'ShaderNodeBsdfTransparent'); b=G.N(t,'ShaderNodeBsdfGlossy'); b.inputs['Roughness'].default_value=.015; x=G.N(t,'ShaderNodeMixShader'); x.inputs[0].default_value=reflect
        L(a.outputs[0],x.inputs[1]); L(b.outputs[0],x.inputs[2]); L(x.outputs[0],t.nodes['Material Output'].inputs[0]); return G.plane('pane',w,h,m,loc,(pi/2,0,0))
    def book(x,y,z,w,d,h,rot,col):
        cl,t,b=G.mat('cloth',col,.78); G.noisebump(t,b,40,.25,.01); e=D.objects.new('book',None); S.collection.objects.link(e); e.location=(x,y,z); e.rotation_euler=(0,0,rot)
        for o in(G.box('cov',(w,d,.035),cl,(0,0,.018),bev=.01),G.box('cov',(w,d,.035),cl,(0,0,h-.018),bev=.01),G.box('spine',(w,.04,h),cl,(0,-d/2+.02,h/2),bev=.015),G.box('pages',(w-.10,d-.09,h-.07),pages,(0,.01,h/2),bev=0)): o.parent=e
    pages,t,b=G.mat('pages',(.66,.56,.40),.9); co=G.N(t,'ShaderNodeTexCoord'); mp=G.N(t,'ShaderNodeMapping'); mp.inputs['Scale'].default_value=(.3,.3,60); nn=G.N(t,'ShaderNodeTexNoise'); nn.inputs['Scale'].default_value=2; t.links.new(co.outputs['Object'],mp.inputs[0]); t.links.new(mp.outputs[0],nn.inputs['Vector'])
    rr=G.ramp(t,[(.35,(.40,.31,.20)),(.6,(.70,.60,.44))]); t.links.new(nn.outputs[0],rr.inputs[0]); t.links.new(rr.outputs[0],b.inputs['Base Color'])
    def mug(x,y,rot,col,liquid=(.03,.012,.005)):
        cer,t,b=G.mat('ceramic',col,.32); G.noisebump(t,b,7,.10,.02); b.inputs['Coat Weight'].default_value=.35
        G.lathe('mug',[(1e-4,.02),(.36,.0),(.42,.03),(.45,.12),(.46,.85),(.455,.90),(.43,.905),(.41,.88),(.40,.2),(.34,.10),(1e-4,.09)],cer,(x,y,0))
        q=G.mat('drink',liquid,.05)[0]; G.disc('drink',.405,q,(x,y,.72))
        c,s=math.cos(rot),math.sin(rot); G.tube('handle',[(x+c*(.42+.30*math.sin(a)),y+s*(.42+.30*math.sin(a)),.46+.27*math.cos(a)) for a in np.linspace(.12,pi-.12,20)],.055,cer)
    def records(x0,y,z,n,depth,step=.055,lean=.10):                      # a row of sleeves on edge, spines toward us
        x=x0
        for i in range(n):
            th=rng.uniform(.028,.055); v=rng.random(); base=np.array([(.42,.34,.24),(.07,.06,.055),(.30,.08,.045),(.07,.11,.13),(.50,.43,.33),(.16,.10,.05)][rng.integers(6)])*rng.uniform(.6,1.1)
            G.box('spine',(th,depth,3.1+rng.uniform(-.02,.02)),G.mat('sp',tuple(base),.75)[0],(x,y+rng.uniform(-.06,.06),z+1.55),(0,lean+rng.uniform(-.012,.012),0),bev=.006); x+=th+rng.uniform(.004,.016)
        return x
    def curtain(x0,x1,y,z0,z1,m,waves,amp):
        n=260; k=14; v=[];f=[]
        for j in range(k+1):
            zz=z0+(z1-z0)*j/k; sp=1+.10*(1-j/k)
            for i in range(n+1):
                u=i/n; v.append((x0+(x1-x0)*u*sp,y+amp*math.sin(u*waves*2*pi+1.5*math.sin(u*5.1+.7)+.8*math.sin(u*11.3))*(.62+.38*math.sin(u*8.3+2))*(.75+.25*j/k)+.05*math.sin(u*31+j*.3),zz+(.05*math.sin(u*waves*2*pi+1.1)+.03*math.sin(u*23))*(1-j/k)**4))
        for j in range(k):
            for i in range(n): a=j*(n+1)+i; f.append((a,a+1,a+n+2,a+n+1))
        return G.obj('curtain',v,f,m)

    def lamp(lx,ly,head,at,power,col,spot=None):
        met,t,b=G.mat('enamel',col,.30); b.inputs['Coat Weight'].default_value=.6; G.noisebump(t,b,18,.05,.01); inner=G.mat('inner',(.85,.74,.55),.45)[0]
        G.lathe('lbase',[(1e-4,0),(.72,0),(.76,.03),(.76,.09),(.70,.14),(.20,.19),(.12,.25),(1e-4,.26)],G.BRASS if spot else met,(lx,ly,0))
        head=Vector(head); elbow=Vector((lx-.42,ly+.10,2.35)); G.tube('rod',[(lx,ly,.2),tuple(elbow)],.05,G.BRASS); G.tube('rod2',[tuple(elbow),tuple(head+Vector((-.05,0,.12)))],.045,G.BRASS)
        G.cyl('joint',.13,.24,G.BRASS,elbow+Vector((0,.12,0)),(pi/2,0,0)); aim=(Vector(at)-head).normalized(); q=(-aim).to_track_quat('Z','Y').to_euler()
        dome=[(.21+.72*math.cos(a)**.85,-.62+.80*math.sin(a)) for a in np.linspace(0,pi/2-.02,28)]
        G.lathe('shade',dome+[(.205,.20),(.20,.44),(.185,.49),(.15,.52),(1e-4,.53)],met,head,q,seg=256); G.lathe('shadein',[(r*.965,z-.012) for r,z in dome]+[(1e-4,.17)],inner,head,q,seg=256)
        G.lathe('rimring',[(.925,-.625),(.945,-.60),(.93,-.575)],G.BRASS,head,q,seg=256); bl=head+aim*.22; G.lathe('bulb',[(1e-4,-.24),(.13,-.20),(.20,-.05),(.18,.09),(.09,.22),(1e-4,.24)],G.emit('bulb',(1,.62,.28),45),bl,q)
        G.light('POINT',tuple(bl+aim*.30),power,(1,.52,.20),shadow_soft_size=.17)
        if spot: G.light('SPOT',tuple(bl+aim*.32),spot,(1,.60,.27),at,shadow_soft_size=.10,spot_size=math.radians(62),spot_blend=.55)
        G.tube('wire',[(lx-.6,ly+.2,.03),(lx-1.3,ly+.5,.03),(lx-2.2,ly+.3,.03),(lx-4,ly+.8,.03)],.028,G.BLACK)

    # ---- scanned materials and models (CC0, see scene/README.md)
    AS=os.path.join(G.OUT,'assets')
    def tex(t,path,raw=False,vec=None,box=False):
        i=t.nodes.new('ShaderNodeTexImage'); i.image=D.images.load(os.path.join(AS,path),check_existing=True)
        if raw: i.image.colorspace_settings.name='Non-Color'
        if box: i.projection='BOX'; i.projection_blend=.15
        if vec: t.links.new(vec,i.inputs[0])
        return i
    def scan(nm,folder,size,tint=(1,1,1),gain=1.0,sat=1.0,rough=(0,1),rot=(0,0,0),flat=False,coat=0,bump=.15):
        m,t,b=G.mat(nm); L=t.links.new; co=G.N(t,'ShaderNodeTexCoord'); mp=G.N(t,'ShaderNodeMapping'); mp.inputs['Scale'].default_value=(1/size,)*3; mp.inputs['Rotation'].default_value=rot; L(co.outputs['Object'],mp.inputs[0]); v=mp.outputs[0]
        d=tex(t,folder+'/Diffuse.jpg',vec=v,box=not flat); hs=G.N(t,'ShaderNodeHueSaturation'); hs.inputs['Saturation'].default_value=sat; hs.inputs['Value'].default_value=gain; L(d.outputs[0],hs.inputs['Color'])
        mu=G.N(t,'ShaderNodeMix',data_type='RGBA',blend_type='MULTIPLY'); mu.inputs[0].default_value=1; mu.inputs[7].default_value=(*tint,1); L(hs.outputs[0],mu.inputs[6]); L(mu.outputs[2],b.inputs['Base Color'])
        r=tex(t,folder+'/Rough.jpg',True,v,not flat); mr=G.N(t,'ShaderNodeMapRange'); mr.inputs[3].default_value,mr.inputs[4].default_value=rough
        sm=G.N(t,'ShaderNodeTexNoise'); sm.inputs['Scale'].default_value=.55; sm.inputs['Detail'].default_value=9; sm.inputs['Roughness'].default_value=.62; L(co.outputs['Object'],sm.inputs['Vector'])       # smears and wiped patches
        ad=G.N(t,'ShaderNodeMath',operation='MULTIPLY_ADD'); ad.inputs[1].default_value=.30; L(sm.outputs[0],ad.inputs[0]); L(r.outputs[0],mr.inputs[0]); sb=G.N(t,'ShaderNodeMath',operation='SUBTRACT'); sb.inputs[1].default_value=.15; L(mr.outputs[0],sb.inputs[0]); L(sb.outputs[0],ad.inputs[2]); L(ad.outputs[0],b.inputs['Roughness'])
        if flat: n=tex(t,folder+'/nor_gl.jpg',True,v); nm_=G.N(t,'ShaderNodeNormalMap',space='OBJECT'); nm_.inputs['Strength'].default_value=bump*4; L(n.outputs[0],nm_.inputs['Color']); L(nm_.outputs[0],b.inputs['Normal'])
        else: bp=G.N(t,'ShaderNodeBump'); bp.inputs['Strength'].default_value=bump; bp.inputs['Distance'].default_value=.02; L(d.outputs[0],bp.inputs['Height']); L(bp.outputs[0],b.inputs['Normal'])
        b.inputs['Coat Weight'].default_value=coat; b.inputs['Coat Roughness'].default_value=.18; return m
    def use(n,m):
        for o in D.objects:
            if o.name==n or o.name.startswith(n+'.'): o.data.materials[0]=m
    def model(name):
        before=set(D.objects); bpy.ops.import_scene.gltf(filepath=os.path.join(AS,name,name+'.gltf')); return [o for o in D.objects if o not in before]
    def desklamp(x,y,at,scale,power,spot,z=.12):                          # worn articulated lamp, repainted black, on a round foot
        o=model('desk_lamp_arm_01')[0]; me=o.data; li=[i for i,m in enumerate(me.materials) if m.name.startswith('desk_lamp_arm_01_light')][0]
        ids={v for q in me.polygons if q.material_index==li for v in q.vertices}; pts=[me.vertices[i].co.copy() for i in ids]; c=sum(pts,Vector())/len(pts)
        o.rotation_mode='XYZ'; yaw=math.atan2(at[1]-y,at[0]-x)-math.atan2(c.y,c.x); o.rotation_euler=(0,0,yaw); o.scale=(scale,)*3; o.location=(x,y,z); bpy.context.view_layer.update(); bl=o.matrix_world@c
        m=me.materials[1-li]; t=m.node_tree; b=next(n for n in t.nodes if n.type=='BSDF_PRINCIPLED'); src=b.inputs['Base Color'].links[0].from_socket
        sp=G.N(t,'ShaderNodeSeparateColor',mode='HSV'); t.links.new(src,sp.inputs[0]); mr=G.N(t,'ShaderNodeMapRange'); mr.inputs[1].default_value=.55; mr.inputs[2].default_value=.75; t.links.new(sp.outputs[1],mr.inputs[0])
        mx=G.N(t,'ShaderNodeMix',data_type='RGBA'); mx.inputs[7].default_value=(.014,.014,.015,1); t.links.new(mr.outputs[0],mx.inputs[0]); t.links.new(src,mx.inputs[6]); t.links.new(mx.outputs[2],b.inputs['Base Color'])
        me.materials[li]=G.emit('glowbulb',(1,.60,.27),42)
        ft,t,b=G.mat('foot',(.013,.013,.014),.36,.3); G.noisebump(t,b,16,.06,.01); G.lathe('foot',[(1e-4,0),(.80,0),(.85,.03),(.85,.13),(.80,.19),(.30,.24),(.24,.30),(.20,.62),(.16,.66),(1e-4,.66)],ft,(x,y,0),seg=160)
        d=(Vector(at)-bl).normalized(); print('LAMP bulb',tuple(round(v,2) for v in bl)); G.light('POINT',tuple(bl+d*.12),power,(1,.55,.23),shadow_soft_size=.16)
        if spot: G.light('SPOT',tuple(bl+d*.30),spot,(1,.61,.29),at,shadow_soft_size=.13,spot_size=math.radians(84),spot_blend=.8)
        return bl
    def dust(n,x0,x1,y0,y1,z,r=.0065):                                   # tiny specks that catch the light
        v=[];f=[]
        for _ in range(n):
            x,y=rng.uniform(x0,x1),rng.uniform(y0,y1); q=r*rng.lognormal(0,.45); a=rng.uniform(0,pi); e=rng.uniform(1,1)*(4 if rng.random()<.08 else 1); k=len(v)
            for u,w_ in((-1,-1),(1,-1),(1,1),(-1,1)): v.append((x+q*(u*e*math.cos(a)-w_*math.sin(a)),y+q*(u*e*math.sin(a)+w_*math.cos(a)),z+rng.uniform(.001,.004)))
            f.append((k,k+1,k+2,k+3))
        G.obj('dust',v,f,dustm)
    dustm=G.mat('dustm',(.55,.51,.45),1)[0]

    def wearplate():
        t=G.CREAM.node_tree; b=t.nodes['Principled BSDF']; co=G.N(t,'ShaderNodeTexCoord'); ns=G.N(t,'ShaderNodeTexNoise'); ns.inputs['Scale'].default_value=1.7; ns.inputs['Detail'].default_value=10; ns.inputs['Roughness'].default_value=.68; mr=G.N(t,'ShaderNodeMapRange'); mr.inputs[1].default_value=.3; mr.inputs[2].default_value=.7; mr.inputs[3].default_value=.26; mr.inputs[4].default_value=.52
        t.links.new(co.outputs['Object'],ns.inputs['Vector']); t.links.new(ns.outputs[0],mr.inputs[0]); t.links.new(mr.outputs[0],b.inputs['Roughness']); bn=G.N(t,'ShaderNodeTexNoise'); bn.inputs['Scale'].default_value=.9; bn.inputs['Detail'].default_value=12; bn.inputs['Roughness'].default_value=.72; t.links.new(co.outputs['Object'],bn.inputs['Vector']); br=G.ramp(t,[(.34,(.40,.345,.265)),(.50,(.54,.488,.40)),(.68,(.60,.55,.465))]); t.links.new(bn.outputs[0],br.inputs[0]); t.links.new(br.outputs[0],b.inputs['Base Color'])

    if name=='rain':
        # city: haze, buildings with lit windows, street lights
        h,w=1100,2200; y,x=np.mgrid[0:h,0:w]; v=y/h
        a=G.lerp((.016,.070,.082),(.003,.015,.023),np.clip(v*1.15,0,1)); a+=np.exp(-((x-1500)/420)**2-((v-.42)/.20)**2)[...,None]*np.array((.012,.062,.066))
        for layer,(cnt,lo,hi,haze) in enumerate([(34,.42,.80,.62),(26,.30,.62,.34),(15,.18,.42,.12)]):
            for _ in range(cnt):
                x0=int(rng.integers(-60,w)); bw=int(rng.integers(50,170)); top=int(h*rng.uniform(lo,hi)); x1=min(w,x0+bw); x0=max(0,x0)
                if x1-x0<20: continue
                a[:top,x0:x1]=np.array((.012,.046,.053))*haze*(.55+.45*np.linspace(1,.3,top))[:,None,None]+.001; litp=rng.uniform(.03,.22); tint=np.array([(1,.55,.20),(1,.72,.40),(.55,.95,1)][rng.integers(3)])
                for wy in range(12,top-10,15):
                    for wx in range(x0+6,x1-8,12):
                        if rng.random()<litp: a[wy:wy+7,wx:wx+6]=tint*rng.uniform(.10,.9)
        near=np.zeros_like(a); pal=[(1,.42,.10),(1,.55,.18),(1,.30,.08),(.10,.90,.80),(.20,.75,.95),(1,.12,.06)]
        for _ in range(40):
            cx,cy=int(rng.normal(1430,430)),int(h*np.clip(rng.normal(.27,.085),.08,.6))
            if 4<cx<w-4: near[cy-2:cy+3,cx-2:cx+3]+=np.array(pal[rng.choice(6,p=[.28,.24,.12,.14,.12,.10])])*rng.uniform(6,12)*rng.choice([.6,1,1.8,4.2])
        a=blur(a,8)+blur(near,21)+blur(blur(near,60),60)*1.6
        view(a,42,21,(1.5,15,6.6),1.5)
        # window: dark painted timber, one wide post
        fr=G.wood('frame',[(.2,(.018,.012,.009)),(.55,(.040,.026,.018)),(.85,(.075,.047,.030))],1.2,.42,axis='y')
        X0,X1,XM=-7.4,9.4,1.55; YW=3.3
        for xx,ww in((X0,.55),(X1,.55),(XM,.42)): G.box('post',(ww,.42,14),fr,(xx,YW,7.3),bev=.035); G.box('bead',(ww+.20,.16,14),fr,(xx,YW+.02,7.3),bev=.03)
        G.box('rail',(18,.42,.42),fr,(1,YW,.92),bev=.035); G.box('railb',(18,.16,.62),fr,(1,YW+.02,.98),bev=.03)
        sill=G.wood('sill',[(.2,(.035,.017,.009)),(.5,(.085,.040,.020)),(.85,(.15,.075,.038))],.8,.40); G.box('sill',(20,.95,.16),sill,(1,2.95,.66),bev=.04); G.box('apron',(20,.12,.7),sill,(1,3.35,.32),bev=.01)
        pane(17,13,(1,3.33,7.2),.075)
        # rain: solid drops on the glass
        gm,t,b=G.mat('water',(1,1,1),0,Transmission_Weight=1.0,IOR=1.33); lp=G.N(t,'ShaderNodeLightPath'); tr=G.N(t,'ShaderNodeBsdfTransparent'); mx=G.N(t,'ShaderNodeMixShader'); t.links.new(lp.outputs['Is Shadow Ray'],mx.inputs[0]); t.links.new(b.outputs[0],mx.inputs[1]); t.links.new(tr.outputs[0],mx.inputs[2]); t.links.new(mx.outputs[0],t.nodes['Material Output'].inputs[0])
        cap=[(1e-4,.55)]+[(math.sin(q),.55*math.cos(q)) for q in np.linspace(.15,pi/2,9)]+[(1e-4,0)]
        proto=G.lathe('dropp',cap[::-1],gm,(0,0,-50),seg=20); me=proto.data
        def bead(x,z,r,st=1.12): o=D.objects.new('drop',me); S.collection.objects.link(o); o.location=(x,3.325,z); o.rotation_euler=(pi/2,0,rng.uniform(-.25,.25)); o.scale=(r,r*st,r*.75)
        for _ in range(3600): bead(rng.uniform(-6.5,8.9),rng.uniform(1.3,9.5),float(np.clip(rng.lognormal(-4.05,.45),.008,.05)))
        for _ in range(330): bead(rng.uniform(-6.5,8.9),rng.uniform(1.3,9.5),rng.uniform(.035,.075),rng.uniform(1.05,1.4))
        for _ in range(17):
            px,pz=rng.uniform(-6.3,8.7),rng.uniform(1.6,7.5); bead(px,pz,rng.uniform(.06,.085),1.5); q=px
            for k in range(int(rng.integers(12,40))):
                q+=rng.normal(0,.016)
                if rng.random()<.6: bead(q,pz+.14+k*.11+rng.uniform(-.05,.05),rng.uniform(.008,.024)*(1-.4*k/40),1.6)
        # desk and things
        G.box('desk',(40,13,.8),G.wood('deskr',[(.2,(.040,.016,.008)),(.5,(.100,.042,.019)),(.85,(.17,.078,.036))],.7,.30,coat=.3),(0,-3.1,-.4),bev=.05)
        vel,t,b=G.mat('velvet',(.020,.032,.034),.95); b.inputs['Sheen Weight'].default_value=.5; G.noisebump(t,b,30,.2,.01); curtain(-8.2,-5.35,2.55,-.2,13,vel,5,.22)
        lamp(-4.15,1.35,(-2.62,.93,3.72),(-.35,-.15,1.1),520,(.022,.030,.030))
        place('now',(4.55,1.75,.02+1.575*math.sin(math.radians(76))),(math.radians(76),0,-.20))
        for i,(px,py,r) in enumerate([(-4.55,-1.75,.30),(-4.42,-1.85,.05),(-4.50,-1.80,.16)]): place(f's{i}',(px,py,.026+i*.05),(0,0,r))
        mug(3.35,-1.35,-.5,(.34,.38,.36))
        cov=G.light('AREA',(-1.2,-4.2,5.2),150,(1,.66,.36),(4.5,1.6,1.6),size=1.2); only=D.collections.new('cover'); [only.objects.link(o) for o in D.objects['now'].children]; cov.light_linking.receiver_collection=only
        G.light('AREA',(3,3.0,6.5),130,(.16,.72,.85),(1,-1.5,.6),size=6); sky=S.collection.objects[-1]; sky.visible_glossy=sky.visible_transmission=False
        G.light('AREA',(4,-9,6),46,(.55,.80,.90),(2,0,1.2),size=4); G.rim.location=(1.2,3.0,3.6); G.rim.data.color=(.35,.85,.95); G.rim.data.energy=70
        world((.02,.05,.06),.35); camera((-1.6,-14.6,6.0),(.55,.6,2.35),42,(.2,-.7,1.1),.20); return .35

    if name=='city':
        # the view: a real night photograph of Manhattan (Luca Bravo, CC0), cropped clear of shop signs
        im=D.images.load(os.path.join(AS,'city','city.jpg')); W_,H_=im.size; a=np.empty(W_*H_*4,np.float32); im.pixels.foreach_get(a); a=a.reshape(H_,W_,4)[...,:3].astype(np.float64); D.images.remove(im)
        PH=19.2; hz=.63; zh=2.52; z0=zh-hz*PH; cut=int(max(0,(-3.2-z0)/PH)*H_); a=a[cut:,:int(W_*.785)]
        a=np.where(a<=.04045,a/12.92,((a+.055)/1.055)**2.4); lum=a.max(-1,keepdims=True); a=a*(1.0+1.5*lum**1.5)                  # give lit windows back their real brightness
        hh,ww=a.shape[:2]; q0=int(.71*H_)-cut; q1,q2=int(.598*W_),int(.628*W_); m_=a[q0:,q1:q2]; red=np.clip((m_[...,:1]-m_[...,1:2]*1.6)*6,0,1); a[q0:,q1:q2]=m_*(1-red)+red*m_.max(-1,keepdims=True)*np.array((.62,.56,.48))   # red mast lights to warm white
        vz=(np.arange(hh)+cut)/H_; haze=np.exp(-np.abs(vz-hz)/.055)[:,None,None]*np.array((.030,.022,.018))+np.clip(vz-hz,0,1)[:,None,None]*np.array((.010,.018,.034))
        a=.94*blur(a,2)+.07*blur(a,42)+haze; pw=PH*W_/H_*.785; ph=PH*hh/H_; view(a,pw,ph,(2.03,13,z0+PH*cut/H_+ph/2),1.15)
        # tall black sash windows in old paint
        fr,t,b=G.mat('blackpaint',(.030,.030,.033),.36); b.inputs['Coat Weight'].default_value=.25; G.noisebump(t,b,4,.22,.03); YW=3.3
        for xx,wd in((-6.5,.80),(1.55,.95),(9.6,.80)):
            G.box('post',(wd,.55,16),fr,(xx,YW,7),bev=.05)
            for sgn in(-1,1): G.box('stile',(.20,.30,16),fr,(xx+sgn*(wd/2+.08),YW+.06,7),bev=.03)
        G.box('meet',(16.4,.30,.24),fr,(1.55,YW+.04,5.35),bev=.03); G.box('meet',(16.4,.16,.10),fr,(1.55,YW-.06,5.22),bev=.02)
        G.cyl('latch',.16,.09,G.BRASS,(-2.5,YW-.14,5.46),bev=.02); G.box('latcharm',(.42,.07,.06),G.BRASS,(-2.36,YW-.14,5.58),(0,0,.3),.02)
        G.box('rail',(17,.45,.46),fr,(1.55,YW,.92),bev=.04); G.box('sill',(26,.95,.16),fr,(1.55,2.95,.64),bev=.045); G.box('apron',(26,.12,.7),fr,(1.55,3.3,.3),bev=.01)
        wl,t,b=G.mat('plaster',(.060,.056,.054),.88); G.noisebump(t,b,3.5,.5,.05)
        for xx in(-12.9,16): G.box('side',(12,.3,16),wl,(xx,YW+.05,7),bev=0)
        pane(16.4,14,(1.55,3.40,7.4),.05)
        gm,t,b=G.mat('smudge',(.55,.60,.66),1); ot=t.nodes['Material Output']; tr=G.N(t,'ShaderNodeBsdfTransparent'); mx=G.N(t,'ShaderNodeMixShader'); co=G.N(t,'ShaderNodeTexCoord'); ns=G.N(t,'ShaderNodeTexNoise'); ns.inputs['Scale'].default_value=.8; ns.inputs['Detail'].default_value=10; ns.inputs['Roughness'].default_value=.7
        rr=G.ramp(t,[(.48,(0,0,0)),(.80,(.045,.045,.045))]); L=t.links.new; L(co.outputs['Object'],ns.inputs['Vector']); L(ns.outputs[0],rr.inputs[0]); L(rr.outputs[0],mx.inputs[0]); L(tr.outputs[0],mx.inputs[1]); L(b.outputs[0],mx.inputs[2]); L(mx.outputs[0],ot.inputs[0]); G.plane('smudge',16.4,14,gm,(1.55,3.37,7.4),(pi/2,0,0))
        # bare worn desk, turntable in real walnut
        G.box('desk',(40,13,.8),scan('deskc','wood_table_worn',7.5,(.92,.86,.80),1.15,.82,(.20,.55),rot=(0,0,.55),flat=True,coat=.12,bump=.22),(0,-3.1,-.4),bev=.05)
        use('plinth',scan('walnutc','walnut_veneer_02',4.2,(.80,.62,.48),.42,1.0,(.28,.55),coat=.15,bump=.10))
        wearplate()
        dust(700,-8,9,-7,2.3,.001,.0032); dust(70,-2.25,2.25,-1.7,1.7,.862,.003); dust(60,-1.45,.6,-1.0,1.0,1.106,.0026)
        desklamp(4.05,1.15,(-.40,-.45,.8),6.6,130,4300)
        for i in range(3): place(f's{i}',(0,40,-30),(0,0,0))
        # the cover leans at the edge of the lamp's pool of light
        place('now',(-4.35,1.35,.02+1.575*math.sin(math.radians(77))),(math.radians(77),0,.24)); cov=G.light('AREA',(-.6,-1.9,5.0),46,(1,.70,.42),(-4.3,1.3,1.3),size=.9); cov.visible_glossy=False
        only=D.collections.new('cover'); [only.objects.link(o) for o in D.objects['now'].children]; cov.light_linking.receiver_collection=only
        sky=G.light('AREA',(1,3.0,5),60,(.40,.58,1),(0,-1.5,.6),size=7); sky.visible_glossy=sky.visible_transmission=False
        fl=G.light('AREA',(3,-9,7),280,(1,.74,.50),(1,2,2),size=6); fl.visible_glossy=fl.visible_transmission=False; G.rim.location=(-2.2,3.0,3.6); G.rim.data.color=(.50,.70,1); G.rim.data.energy=60
        world((.03,.04,.06),.28); camera((-.5,-14.8,5.6),(.45,.5,2.75),37,(-.1,-.6,1.1),1.0); return .35

    if name=='gold':
        # the view: a real Brooklyn street in low sun (CityLimitsJunction, CC0), mirrored so the sun is on the left, far out of focus
        im=D.images.load(os.path.join(AS,'street','street.jpg')); W_,H_=im.size; a=np.empty(W_*H_*4,np.float32); im.pixels.foreach_get(a); a=a.reshape(H_,W_,4)[...,:3].astype(np.float64); D.images.remove(im)
        a=a[:H_//2*2,:W_//2*2].reshape(H_//2,2,W_//2,2,3).mean((1,3)).transpose(1,0,2)[::-1][:,::-1];   # stored sideways, so turn it upright; then mirror it
        a=np.where(a<=.04045,a/12.92,((a+.055)/1.055)**2.4); H_,W_=a.shape[:2]
        PW=13.6; u=W_/PW; sx,sz=-3.7,4.2; x0=sx-.11*PW; z0=sz-(1-.47)*H_/u; pl=int(4.5*u); a=np.pad(a,((0,0),(pl,0),(0,0)),mode='reflect'); x0-=pl/u; lo=int(max(0,(-3.0-z0)*u)); hi=int((10.5-z0)*u); a=a[lo:hi]; z0+=lo/u; h,w=a.shape[:2]
        y,x=np.mgrid[0:h,0:w]; X=x0+x/u; Z=z0+y/u; d=np.hypot(X-sx,Z-sz); lum=a.max(-1,keepdims=True)
        a=a*np.array((1.12,.92,.70))*(1.5+6*lum**2)*(1+1.6*np.exp(-d/.8))[...,None]                   # open the shadows, give the bright sky and sun their real strength
        a+=np.exp(-d/1.1)[...,None]*np.array((1.5,.86,.36))+np.exp(-d/6)[...,None]*np.array((.13,.08,.035)); a=np.minimum(a,60)
        a=blur(a,11); a=.95*a+.06*blur(a,60); vw=view(a,w/u,h/u,(x0+w/u/2,13,z0+h/u/2),1.25); vw.visible_shadow=False
        # white window with small panes, set in a dim warm wall
        wt,t,b=G.mat('whitepaint',(.74,.71,.65),.38); G.noisebump(t,b,6,.10,.015); b.inputs['Coat Weight'].default_value=.2; YW=3.4; X0,X1,Z0,Z1=-5.5,4.9,1.02,8.7
        for xx in(X0,X1): G.box('jamb',(.42,.55,Z1-Z0),wt,(xx,YW,(Z0+Z1)/2),bev=.04)
        for zz in(Z0+.10,Z1): G.box('head',(X1-X0+.4,.55,.40),wt,((X0+X1)/2,YW,zz),bev=.04)
        G.box('mull',(.62,.50,Z1-Z0),wt,(-.3,YW,(Z0+Z1)/2),bev=.05)
        for cx in(-2.9,2.3):
            for sgn in(-1,1): G.box('sash',(.30,.36,Z1-Z0-.5),wt,(cx+sgn*2.16,YW-.05,(Z0+Z1)/2),bev=.05)
            G.box('sashb',(4.4,.36,.34),wt,(cx,YW-.05,Z0+.42),bev=.05)
            for q in(-.69,.69): G.box('munt',(.115,.16,Z1-Z0-.6),wt,(cx+q,YW,(Z0+Z1)/2),bev=.025)
            for zz in(3.15,4.85,6.55): G.box('muntz',(4.2,.15,.115),wt,(cx,YW,zz),bev=.025)
        G.cyl('hinge',.07,.5,G.BRASS,(-.62,YW-.30,4.0),bev=.02); G.box('handle',(.11,.10,.62),G.BRASS,(.02,YW-.33,4.15),(0,0,0),.03)
        G.box('sill',(X1-X0+1.5,1.25,.17),wt,((X0+X1)/2,2.95,.84),bev=.05); pane(X1-X0,Z1-Z0,((X0+X1)/2,YW+.02,(Z0+Z1)/2),.04).visible_shadow=False
        wl,t,b=G.mat('wallw',(.46,.33,.20),.9); G.noisebump(t,b,3.2,.55,.05)
        G.box('wl',(12,.5,18),wl,(X0-6.2,YW+.05,6),bev=0); G.box('wr',(12,.5,18),wl,(X1+6.2,YW+.05,6),bev=0); G.box('wt',(12,.5,6),wl,(-.3,YW+.05,Z1+3.1),bev=0); G.box('wb',(12,.5,3),wl,(-.3,YW+.05,-.62),bev=0)
        # sheer linen curtains that glow against the light
        m=D.materials.new('sheer'); m.use_nodes=True; t=m.node_tree; L=t.links.new; t.nodes.remove(t.nodes['Principled BSDF']); tr=G.N(t,'ShaderNodeBsdfTransparent'); tl=G.N(t,'ShaderNodeBsdfTranslucent'); df=G.N(t,'ShaderNodeBsdfDiffuse'); tl.inputs[0].default_value=(.92,.74,.50,1); df.inputs[0].default_value=(.80,.70,.55,1)
        m1=G.N(t,'ShaderNodeMixShader'); m1.inputs[0].default_value=.38; L(tl.outputs[0],m1.inputs[1]); L(df.outputs[0],m1.inputs[2]); m2=G.N(t,'ShaderNodeMixShader'); co=G.N(t,'ShaderNodeTexCoord'); mp=G.N(t,'ShaderNodeMapping'); mp.inputs['Scale'].default_value=(14,14,.35); nn=G.N(t,'ShaderNodeTexNoise'); nn.inputs['Scale'].default_value=2.5; nn.inputs['Detail'].default_value=6
        mr=G.N(t,'ShaderNodeMapRange'); mr.inputs[1].default_value=.3; mr.inputs[2].default_value=.7; mr.inputs[3].default_value=.50; mr.inputs[4].default_value=.80; L(co.outputs['Object'],mp.inputs[0]); L(mp.outputs[0],nn.inputs['Vector']); L(nn.outputs[0],mr.inputs[0]); sz_=G.N(t,'ShaderNodeSeparateXYZ'); L(co.outputs['Object'],sz_.inputs[0]); hm=G.N(t,'ShaderNodeMapRange'); hm.inputs[1].default_value=1.27; hm.inputs[2].default_value=1.24; hm.inputs[3].default_value=0; hm.inputs[4].default_value=.22; L(sz_.outputs[2],hm.inputs[0]); ad=G.N(t,'ShaderNodeMath',operation='ADD'); L(mr.outputs[0],ad.inputs[0]); L(hm.outputs[0],ad.inputs[1]); L(ad.outputs[0],m2.inputs[0]); L(tr.outputs[0],m2.inputs[1]); L(m1.outputs[0],m2.inputs[2]); L(m2.outputs[0],t.nodes['Material Output'].inputs[0])
        curtain(-7.1,-4.0,2.62,.95,10,m,7,.17); curtain(4.0,6.9,2.62,.95,10,m,6.5,.17)
        pp=model('potted_plant_04'); pe=D.objects.new('plant',None); S.collection.objects.link(pe); [setattr(o,'parent',pe) for o in pp if o.parent is None]; pe.scale=(6.6,)*3; pe.rotation_euler=(0,0,.9); pe.location=(-2.75,2.72,.925)
        # bare worn desk and turntable
        G.box('desk',(40,13,.8),scan('deskg','wood_table_worn',7.5,(1,.86,.70),2.5,.85,(.24,.60),rot=(0,0,.55),flat=True,coat=.10,bump=.22),(0,-3.1,-.4),bev=.05)
        use('plinth',scan('walnutg','walnut_veneer_02',4.2,(.90,.72,.55),.75,1.0,(.28,.55),coat=.15,bump=.10)); wearplate()
        dust(900,-8,9,-7,2.0,.001,.0032); dust(80,-2.25,2.25,-1.7,1.7,.862,.003); dust(70,-1.45,.6,-1.0,1.0,1.106,.0026)
        place('now',(4.35,1.45,.02+1.575*math.sin(math.radians(77))),(math.radians(77),0,-.24)); cov=G.light('AREA',(.6,-1.7,4.6),62,(1,.74,.48),(4.35,1.4,1.5),size=1.4); cov.visible_glossy=False
        only=D.collections.new('cover'); [only.objects.link(o) for o in D.objects['now'].children]; cov.light_linking.receiver_collection=only
        for i in range(3): place(f's{i}',(0,40,-30),(0,0,0))
        # the low sun, coming from exactly where it is seen in the window
        to=Vector((-.42,1,.36)).normalized(); sun=G.light('SUN',(0,0,10),27,(1,.56,.22),angle=.016); sun.rotation_euler=to.to_track_quat('Z','Y').to_euler()
        fl=G.light('AREA',(3,-10,8),290,(1,.70,.44),(0,2,2),size=7); fl.visible_glossy=False; G.rim.data.energy=0
        world((.24,.16,.10),.40); camera((-.5,-14.8,5.6),(.35,.5,2.85),37,(-.1,-.6,1.1),.75); return -.15

    if name=='sun':
        # garden: bright low sky through leaves and trunks
        h,w=1100,2200; y,x=np.mgrid[0:h,0:w]; v=y/h; sx,sy=1390,.50
        glow=np.exp(-np.hypot((x-sx)/620,(v-sy)/.36)**1.3); a=G.lerp((.50,.20,.040),(.62,.33,.105),np.clip(v*1.2,0,1))*(.36+5.5*glow**1.6)[...,None]
        def noise(n,b,o,sx_=1,sy_=1): f=G.fbm(n,b,o,sx_,sy_); return f[np.ix_(np.linspace(0,n-1,h).astype(int),np.linspace(0,n-1,w).astype(int))]
        for (dens,col,sc,k) in((.465,(.42,.17,.020),30,.42),(.485,(.22,.12,.014),44,.26),(.50,(.050,.036,.008),60,.12)):
            f=.42*noise(1100,4,3)+.58*noise(1100,sc,3,1.6,1); th=dens+.10*np.clip(1-abs(v-.45)*2,0,1)-.10*np.clip(.35-v,0,1)*3; m=np.clip((f-th)*60,0,1)*(.88)
            lit=(k+1.5*glow)*(.5+noise(1100,60,2,2,1)); a=a*(1-m[...,None])+(np.array(col)*2.1*lit[...,None])*m[...,None]
        for tx,tw,sl in((420,34,.10),(980,20,-.06),(1240,46,.05),(1890,28,-.12)):
            m=np.clip((tw*(1.15-.5*v)-abs(x-tx-sl*(y-300)+9*np.sin(y/70)))/3,0,1)[...,None]; a=a*(1-m)+np.array((.035,.016,.006))*(.6+1.6*glow)[...,None]*m
        spark=np.zeros_like(a)
        for _ in range(420):
            cx,cy=int(rng.normal(sx,520)),int(rng.normal(sy*h,200))
            if 4<cx<w-4 and 4<cy<h-4: spark[cy-2:cy+3,cx-2:cx+3]+=np.array((1,.56,.17))*rng.uniform(1,5)*rng.choice([.6,1,1,2.6])
        a=blur(a,9)+blur(spark,14); a=.80*a+.28*blur(blur(a,70),70); view(a,40,20,(1.0,13,6.0),1.0)
        # old painted timber window with small panes
        pt=G.wood('oldpaint',[(.2,(.20,.105,.045)),(.5,(.33,.18,.080)),(.85,(.46,.27,.13))],1.4,.50,axis='z',coat=.05); ptx=G.wood('oldpaintx',[(.2,(.20,.105,.045)),(.5,(.33,.18,.080)),(.85,(.46,.27,.13))],1.4,.50,coat=.05); YW=3.4
        for xx,ww in((-6.6,.6),(1.35,.55),(9.2,.6)): G.box('post',(ww,.55,14),pt,(xx,YW,7),bev=.04)
        for xx in(-2.62,5.28): G.box('munt',(.17,.22,14),pt,(xx,YW,7),bev=.03)
        for zz in(4.15,7.3): G.box('muntz',(17,.19,.17),ptx,(1,YW,zz),bev=.03)
        G.box('rail',(18,.62,.50),ptx,(1,YW,1.0),bev=.04); G.box('sill',(20,1.15,.18),ptx,(1,2.95,.70),bev=.05); G.box('apron',(20,.12,.7),ptx,(1,3.3,.32),bev=.01); pane(17,13,(1,3.42,7.2),.04)
        dk=G.wood('desks',[(.2,(.12,.052,.021)),(.5,(.24,.115,.048)),(.85,(.37,.20,.092))],.7,.36,coat=.2); G.box('desk',(40,13,.8),dk,(0,-3.1,-.4),bev=.05)
        # low sun from the right, through a side window with its own bars
        to=Vector((.88,.20,.40)).normalized(); sun=G.light('SUN',(0,0,10),15,(1,.50,.17),angle=.011); sun.rotation_euler=to.to_track_quat('Z','Y').to_euler(); black=G.mat('blk',(.02,.02,.02),1)[0]
        qv=to.to_track_quat('Z','Y'); M=qv.to_matrix(); base=Vector((0,-.3,1.0))+to*16
        def gobo(u,vv,ww,hh): o=G.plane('gobo',ww,hh,black,base+M@Vector((u,vv,0)),qv.to_euler()); o.visible_camera=o.visible_glossy=o.visible_diffuse=False
        gobo(0,8.8,40,12); gobo(0,-8.7,40,12)
        for u in(-6.6,-3.7,-.9,1.9,4.8,7.7): gobo(u,0,.42,14)
        gobo(0,.55,40,.34)
        for _ in range(46): gobo(rng.uniform(-8,8),rng.uniform(-1.6,3.0),rng.uniform(.12,.42),rng.uniform(.08,.26))       # leaf shadows
        # things on the desk
        records(-7.0,1.55,0,27,3.0)
        place('now',(-3.55,1.72,.02+1.575*math.sin(math.radians(77))),(math.radians(77),0,.36))
        for i,(px,py,r) in enumerate([(4.75,-1.55,-.22),(4.62,-1.62,.10),(4.70,-1.58,-.06)]): place(f's{i}',(px,py,.026+i*.05),(0,0,r))
        for i,(c_,ww,dd,hh,r) in enumerate([((.20,.05,.025),2.5,1.75,.36,.12),((.05,.09,.06),2.3,1.6,.28,-.05),((.36,.24,.10),2.15,1.5,.22,.20)]): book(4.55+.05*i,1.70,sum((.36,.28,.22)[:i]),ww,dd,hh,r,c_)
        mug(-3.35,-1.75,2.7,(.62,.52,.40),(.10,.035,.010))
        G.light('AREA',(1.5,3.0,6),150,(1,.62,.28),(0,-2,.6),size=6).visible_glossy=False; G.light('AREA',(-5,-10,8),70,(.95,.78,.70),(-1,0,1),size=6)
        G.rim.location=(1.4,3.0,4.2); G.rim.data.color=(1,.72,.40); G.rim.data.energy=110; world((.30,.20,.12),.35)
        camera((1.5,-14.2,8.2),(.05,.35,1.85),42,(0,-.6,1.1),.22); return -.1
    raise SystemExit('unknown scene '+name)
