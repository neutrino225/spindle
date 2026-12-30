import os,runpy,bpy,numpy as np
H=os.path.dirname(os.path.abspath(__file__)); g=runpy.run_path(H+'/scene.py'); S=g['S']; O=H+'/out/'; os.makedirs(O,exist_ok=True); N=os.environ.get('NAME','draft')
f=S.render.image_settings; f.file_format='OPEN_EXR'; f.color_depth='32'; S.render.filepath=O+'linear.exr'; bpy.ops.render.render(write_still=True)
im=bpy.data.images.load(S.render.filepath); w,h=im.size; a=np.empty(w*h*4,np.float32); im.pixels.foreach_get(a); a=a.reshape(h,w,4)[...,:3].astype(np.float64)
import sys; sys.path.insert(0,H); from finish import finish
a=finish(a); o=bpy.data.images.new('o',w,h,float_buffer=True); px=np.ones((h,w,4),np.float32); px[...,:3]=a; o.pixels.foreach_set(px.ravel()); o.update(); f.file_format='PNG'; f.color_depth='8'; f.color_mode='RGB'; o.save_render(O+N+'.png',scene=S); print('Saved',N)
