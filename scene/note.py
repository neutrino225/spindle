"""The sticky note on a record that someone sent. SCENE=rain blender -b -P scene/note.py -- WIDTH HEIGHT SAMPLES
The paper is bent and lit here, without words: note.jpg holds its pictures one above the other, and note_mask.png says how much of the sleeve each one covers or shades.
First it lands, then come two older notes that peek out from under it. note.json says where every part of the paper is in each picture, so that the app can lay the words on it."""
import sys,os,math; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from common import *; import finish as F, json
W,H,SPP=map(int,sys.argv[sys.argv.index('--')+1:][:3]); D=os.path.join(RES,f'{W}x{H}'); data=bpy.data; rad=math.radians
L,n,FPS,N,EVERY=1.28,72,24,30,6       # 12.8 cm wide, and the landing lasts a second and a quarter
s=Scene(W,H,SPP,1)
def paper(top=.24,end=rad(50),power=1.7,tilt=rad(18)):
    """Paper bends one way at a time, so it rolls up along lines. They are tilted a little, so one corner lifts first."""
    c,q=math.cos(tilt),math.sin(tilt); S=np.linspace(0,1.7,800); th=end*np.clip(S-top,0,1.25)**power; d=S[1]-S[0]
    Y=np.concatenate([[0],np.cumsum(np.cos(th[:-1])*d)]); Z=np.concatenate([[0],np.cumsum(np.sin(th[:-1])*d)]); v=[]
    for j in range(n+1):
        for i in range(n+1):
            x,y=(i/n-.5)*L,j/n*L; w=x*c-y*q; u=y*c+(x+.5*L)*q; b=np.interp(u,S,Y)
            v.append((w*c+b*q-.5*L*q*q,.5*L-(b*c-w*q-.5*L*q*c),np.interp(u,S,Z)+.003+.004*math.sin(x*5+y*2)*min(1,y*2)))
    return np.array(v)
def landing(t):
    """It comes in, its top sticks, it is pressed flat, and the bottom springs back. `t` is in seconds."""
    fly=max(0,1-t/.34)**2; go=max(0,t-.50); press=min(1,max(0,(t-.30)/.20)); spring=1-math.exp(-5.2*go)*math.cos(15*go)
    v=paper(.24 if t>.30 else .02,rad(5+45*spring if go else 72*(1-press)+5*press),.9+.8*min(1,go*3)); v[:,1]+=fly*.25; v[:,2]+=fly*.9; return v
faces=[(j*(n+1)+i,(j+1)*(n+1)+i,(j+1)*(n+1)+i+1,j*(n+1)+i+1) for j in range(n) for i in range(n)]
def add(v,colour,dx=0,dy=0,dz=0,turn=-3.5):
    me=data.meshes.new('note'); me.from_pydata(v.tolist(),[],faces); uvs=me.uv_layers.new()
    for p in me.loops: j,i=divmod(p.vertex_index,n+1); uvs.data[p.index].uv=(i/n,1-j/n)
    me.polygons.foreach_set('use_smooth',[True]*len(me.polygons)); o=data.objects.new('note',me); s.S.collection.objects.link(o); o.parent=data.objects['now']; o.location=(.78+dx,-.80+dy,.0236+dz); o.rotation_euler=(0,0,rad(turn))
    if 'cover' in data.collections: data.collections['cover'].objects.link(o)      # the light that falls only on the sleeve
    m=data.materials.new('note'); m.use_nodes=True; t=m.node_tree; b=t.nodes['Principled BSDF']; K=t.links.new; at=t.nodes.new('ShaderNodeUVMap')
    f=t.nodes.new('ShaderNodeTexNoise'); f.inputs['Scale'].default_value=260; f.inputs['Detail'].default_value=5; K(at.outputs[0],f.inputs['Vector'])
    r=t.nodes.new('ShaderNodeValToRGB'); e=r.color_ramp.elements; e[0].position,e[1].position=.3,.7; e[0].color=(*[k*.92 for k in colour],1); e[1].color=(*colour,1); K(f.outputs[0],r.inputs[0]); K(r.outputs[0],b.inputs['Base Color'])
    b.inputs['Roughness'].default_value=.82; b.inputs['Specular IOR Level'].default_value=.25; bp=t.nodes.new('ShaderNodeBump'); bp.inputs['Strength'].default_value=.12; bp.inputs['Distance'].default_value=.004; K(f.outputs[0],bp.inputs['Height']); K(bp.outputs[0],b.inputs['Normal'])
    back=t.nodes.new('ShaderNodeBsdfTranslucent'); K(r.outputs[0],back.inputs[0]); mix=t.nodes.new('ShaderNodeMixShader'); mix.inputs[0].default_value=.16; K(b.outputs[0],mix.inputs[1]); K(back.outputs[0],mix.inputs[2]); K(mix.outputs[0],t.nodes['Material Output'].inputs[0]); me.materials.append(m)
    x=o.modifiers.new('t','SOLIDIFY'); x.thickness=.0035; x.offset=1; return o
Q=s.rect(s.quads['now'],4); x,y,w,h=Q; crop=lambda a:a[y:y+h,x:x+w]
raw=s.render(); seen=crop(finish(raw)); v=1 if SCENE=='dusk' else crop(F._c[H,W][1])*.93
def show(cover): return s.display(seen+(s.render(Q,now=cover)-crop(raw))*v)      # the glow in the room does not change for a piece of paper
bare=[show(c).mean(-1) for c in(s.K,s.W)]; gap=bare[1]-bare[0]; inside=gap>.5*np.percentile(gap,90)
def cut():
    """Seen on a black sleeve and on a white one, which tells the paper and its shadow from whatever is behind."""
    k,l=show(s.K),show(s.W); through=np.where(inside,np.clip((l-k).mean(-1)/np.maximum(gap,.02),0,1),1); through[through>.97]=1
    c=np.clip(k-through[...,None]*bare[0][...,None],0,1)*inside[...,None]; return c*np.clip((c.max(-1,keepdims=True)-.03)/.04,0,1),1-through     # no trace of anything where there is no paper
pictures=[]; points=[]
top=add(landing(1/FPS),(.90,.77,.40)); mark=[j*(n+1)+i for j in range(0,n+1,EVERY) for i in range(0,n+1,EVERY)]
for f in range(N):
    t=(f+1)/FPS if f<N-1 else 9; p=landing(t); top.data.vertices.foreach_set('co',p.astype(np.float32).ravel()); top.data.update(); bpy.context.view_layer.update()
    points.append([s.px(top.matrix_world@Vector(p[i])) for i in mark]); pictures.append(cut()); print('DONE',f,flush=True)
top.hide_render=True
for colour,place in(((.50,.64,.62),(.05,.10,.035,-10)),((.78,.44,.38),(-.17,.15,0,4))): o=add(paper(end=rad(1.3)),colour,*place); bpy.context.view_layer.update(); pictures.append(cut()); o.hide_render=True
rows,cols=np.where(np.max([a for _,a in pictures],0)>.02); x0,x1,y0,y1=max(0,cols.min()-1),min(w,cols.max()+2),max(0,rows.min()-1),min(h,rows.max()+2); print('EDGE',x0,y0,w-x1,h-y1)
def save(name,a,kind):
    im=new(name,np.repeat(a,3,-1) if a.shape[-1]==1 else a,True); f=s.S.render.image_settings; f.file_format=kind; f.color_depth='8'; f.color_mode='BW' if kind=='PNG' else 'RGB'; f.quality=93; im.filepath_raw=os.path.join(D,name); s.S.view_settings.view_transform='Raw'; im.save_render(im.filepath_raw,scene=s.S); s.S.view_settings.view_transform=old
old=s.S.view_settings.view_transform; down=lambda k:np.concatenate([p[k][y0:y1,x0:x1] for p in pictures][::-1],0)       # rows run upwards here, so the first picture comes out on top
save('note.jpg',down(0),'JPEG'); save('note_mask.png',down(1)[...,None],'PNG')
json.dump({'rect':[int(x+x0),int(y+y0),int(x1-x0),int(y1-y0)],'frames':N,'fps':FPS,'across':n//EVERY+1,'points':[[round(float(c),1) for X,Y in p for c in(X-x-x0,y+y1-Y)] for p in points]},open(D+'/note.json','w'),separators=(',',':'))
print('DONE note',flush=True)
