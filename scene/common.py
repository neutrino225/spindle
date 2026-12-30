import bpy, os, runpy, numpy as np
from bpy_extras.object_utils import world_to_camera_view
from mathutils import Vector
HERE=os.path.dirname(os.path.abspath(__file__)); TMP=os.path.join(HERE,'out'); os.makedirs(TMP,exist_ok=True)
SCENE=os.environ.get('SCENE','dusk'); RES=os.path.join(os.environ.get('RES') or os.path.join(HERE,'..','app','Sources','Turntable','Resources'),SCENE)
import sys; sys.path.insert(0,HERE); from finish import finish
SLOTS={'now':('nowf',(3.15-.015)/2),'pile':('s2f',(3.0-.015)/2),'label':('label',.52)}; ARTMAT={'now':'now','pile':'s2','label':'label','display':'display'}
def pixels(im): a=np.empty(len(im.pixels),np.float32); im.pixels.foreach_get(a); return a.reshape(im.size[1],im.size[0],-1)[...,:3].astype(np.float64)
def new(name,rgb,fl=False,alpha=None):
    h,w=rgb.shape[:2]; im=bpy.data.images.new(name,w,h,float_buffer=fl,alpha=alpha is not None); a=np.ones((h,w,4),np.float32); a[...,:3]=rgb
    if alpha is not None: a[...,3]=alpha; im.alpha_mode='STRAIGHT'
    im.pixels.foreach_set(a.ravel()); im.update(); return im
def load(p,raw=True):
    im=bpy.data.images.load(p,check_existing=False)
    if raw: im.colorspace_settings.name='Non-Color'
    a=pixels(im); bpy.data.images.remove(im); return a
class Scene:
    def __init__(s,w,h,spp,arm):
        import sys
        os.environ['ARM']=str(arm); os.environ['ASPECT']=str(w/h); old=sys.argv; sys.argv=['x','--',str(w),str(spp),'0.3']
        s.S=runpy.run_path(os.path.join(HERE,'scene.py'))['S']; sys.argv=old; s.w,s.h=w,h
        s.S.render.resolution_y=h; bpy.context.view_layer.update(); s.K=new('K',np.zeros((8,8,3))); s.W=new('W',np.ones((8,8,3)))
        s.quads={k:[s.px(bpy.data.objects[o].matrix_world@Vector((a,b,0))) for a,b in((-q,-q),(q,-q),(q,q),(-q,q))] for k,(o,q) in SLOTS.items() if bpy.data.objects[o].matrix_world.translation.z>-5}   # a cover kept under the floor is not in this scene
        s.quads['display']=[s.px(bpy.data.objects['displayf'].matrix_world@v.co) for v in bpy.data.objects['displayf'].data.vertices]
    def px(s,v): c=world_to_camera_view(s.S,s.S.camera,v); return [c.x*s.w,c.y*s.h]
    def rect(s,pts,m):
        p=np.array(pts); x0,y0=np.maximum(np.floor(p.min(0)-m),0).astype(int); x1,y1=np.minimum(np.ceil(p.max(0)+m),(s.w,s.h)).astype(int); return [int(x0),int(y0),int(x1-x0),int(y1-y0)]
    def render(s,rect=None,**art):
        for k,m in ARTMAT.items(): next(n for n in bpy.data.materials[m].node_tree.nodes if n.type=='TEX_IMAGE').image=art.get(k,s.K)
        r=s.S.render; r.use_border=r.use_crop_to_border=rect is not None
        if rect: x,y,w,h=rect; r.border_min_x,r.border_min_y,r.border_max_x,r.border_max_y=(x+.01)/s.w,(y+.01)/s.h,(x+w+.01)/s.w,(y+h+.01)/s.h
        r.image_settings.file_format='OPEN_EXR'; r.image_settings.color_depth='32'; r.filepath=os.path.join(TMP,f'pass{os.getpid()}.exr'); bpy.ops.render.render(write_still=True)
        a=load(r.filepath,False); assert rect is None or a.shape[:2]==(rect[3],rect[2]),(a.shape,rect); return a
    def display(s,lin,dither=0,depth='8',path=None):
        p=path or os.path.join(TMP,f'disp{os.getpid()}.png'); im=new('d',lin,True); f=s.S.render.image_settings; f.file_format='PNG'; f.color_depth=depth; f.color_mode='RGB'; s.S.render.dither_intensity=dither
        im.save_render(p,scene=s.S); bpy.data.images.remove(im); return load(p)
def homography(q):
    A=[]
    for (X,Y),(u,v) in zip(q,[(0,0),(1,0),(1,1),(0,1)]): A+=[[X,Y,1,0,0,0,-u*X,-u*Y,-u],[0,0,0,X,Y,1,-v*X,-v*Y,-v]]
    return np.linalg.svd(np.array(A,float))[2][-1].reshape(3,3)
def uv(M,rect,ox=.5,oy=.5):
    x,y,w,h=rect; Y,X=np.mgrid[0:h,0:w]; X=X+x+ox; Y=Y+y+oy; d=M[2,0]*X+M[2,1]*Y+M[2,2]; return (M[0,0]*X+M[0,1]*Y+M[0,2])/d,(M[1,0]*X+M[1,1]*Y+M[1,2])/d
def lin(c): return np.where(c<=.04045,c/12.92,((c+.055)/1.055)**2.4)
def warp(M,rect,art,ss=4):
    n=art.shape[0]; out=0; mean=art.mean((0,1))
    for i in range(ss):
        for j in range(ss):
            u,v=uv(M,rect,(i+.5)/ss,(j+.5)/ss); c=art[(np.clip(v,0,.9999)*n).astype(int),(np.clip(u,0,.9999)*n).astype(int)]
            out=out+np.where(((u<-.02)|(u>1.02)|(v<-.02)|(v>1.02))[...,None],mean,c)
    return out/ss**2
