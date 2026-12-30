"""Turns a full-size scene export into the website's layers. blender -b -P site/make_assets.py -- SCENE"""
import bpy, numpy as np, json, os, sys
H = os.path.dirname(os.path.abspath(__file__)); SC = sys.argv[sys.argv.index('--')+1]; D = f'{H}/../app/Sources/Spindle/Resources/{SC}/2560x1664'; K = float(os.environ.get('K', .75)); O = os.environ.get('OUT') or f'{H}/img/{SC}'; os.makedirs(O, exist_ok=True)
J = json.load(open(D+'/scene.json')); W, HH = J['width'], J['height']
def load(p, ch=3): i = bpy.data.images.load(p, check_existing=False); i.colorspace_settings.name = 'Non-Color'; a = np.empty(len(i.pixels), np.float32); i.pixels.foreach_get(a); a = a.reshape(i.size[1], i.size[0], 4)[..., :ch]; bpy.data.images.remove(i); return a.astype(float)
arts = [load(f'{H}/art/{n}.jpg') for n in range(4)]     # real album covers, 1024 square
def small(a):
    h, w = a.shape[:2]; nh, nw = max(1, round(h*K)), max(1, round(w*K)); o = a
    for ax, n in ((0, nh), (1, nw)):     # area average
        m = o.shape[ax]; c = np.concatenate([np.zeros_like(np.take(o, [0], ax)), np.cumsum(o, ax)], ax); e = np.linspace(0, m, n+1); f = np.floor(e).astype(int).clip(0, m-1); t = (e-f).reshape([-1 if i == ax else 1 for i in range(o.ndim)]); v = np.take(c, f, ax)*(1-t)+np.take(c, f+1, ax)*t; o = np.diff(v, axis=ax)*n/m
    return o
def save(a, name, q=84):
    png = name.endswith('png'); h, w = a.shape[:2]; i = bpy.data.images.new('o', w, h, alpha=a.shape[2] == 4); i.colorspace_settings.name = 'sRGB'; b = np.ones((h, w, 4), np.float32); b[..., :a.shape[2]] = np.clip(a, 0, 1); i.pixels.foreach_set(b.ravel()); s = bpy.context.scene.render.image_settings
    i.filepath_raw = f'{O}/{name}'; i.file_format = 'PNG' if png else 'JPEG'; i.save(quality=q) if not png else i.save(); bpy.data.images.remove(i)
T = np.fromfile(D+'/look.f16', np.float16).reshape(48, 48, 48, 4)[..., :3].astype(float)
def look(c):
    p = np.clip((np.log2(np.maximum(c, 1e-9))+10)/16.5, 0, 1)*47; i = np.minimum(p.astype(int), 46); f = p-i; o = 0
    for x in (0, 1):
        for y in (0, 1):
            for z in (0, 1): o = o+T[i[..., 2]+z, i[..., 1]+y, i[..., 0]+x]*(np.where(x, f[..., 0], 1-f[..., 0])*np.where(y, f[..., 1], 1-f[..., 1])*np.where(z, f[..., 2], 1-f[..., 2]))[..., None]
    return o
lin = lambda c: np.where(c <= .04045, c/12.92, ((c+.055)/1.055)**2.4)
f16 = lambda n, r: np.fromfile(f'{D}/{n}.f16', np.float16).reshape(r[3], r[2], 4)[..., :3].astype(float)
def hom(q):
    A = []
    for (X, Y), (u, v) in zip(q, [(0,0),(1,0),(1,1),(0,1)]): A += [[X,Y,1,0,0,0,-u*X,-u*Y,-u], [0,0,0,X,Y,1,-v*X,-v*Y,-v]]
    return np.linalg.svd(np.array(A, float))[2][-1].reshape(3, 3)
def warp(M, r, art, ss=3):
    n = art.shape[0]; mean = art.mean((0, 1)); out = 0; Y, X = np.mgrid[0:r[3], 0:r[2]]
    for a in range(ss):
        for b in range(ss):
            x, y = X+r[0]+(a+.5)/ss, Y+r[1]+(b+.5)/ss; d = M[2,0]*x+M[2,1]*y+M[2,2]; u, v = (M[0,0]*x+M[0,1]*y+M[0,2])/d, (M[1,0]*x+M[1,1]*y+M[1,2])/d
            out = out+np.where(((u < -.01)|(u > 1.01)|(v < -.01)|(v > 1.01))[..., None], mean, art[(v.clip(0, .9999)*n).astype(int), (u.clip(0, .9999)*n).astype(int)])
    return out/ss**2
box = lambda r: [round(r[0]*K, 2), round((HH-r[1]-r[3])*K, 2), round(r[2]*K, 2), round(r[3]*K, 2)]
quad = lambda q: [[round(q[i][0]*K, 2), round((HH-q[i][1])*K, 2)] for i in (3, 2, 1, 0)]      # top left, top right, bottom right, bottom left
base = load(D+'/base.png'); r = J['rects']['display']; x, y, w, h = r; db, dl = f16('display_base', r), f16('display_light', r); base[y:y+h, x:x+w] = look(db)
save(small(base), 'base.jpg', 80); r = J['rects']['now']; M = hom(J['quads']['now']); nb, nl = f16('now_base', r), f16('now_light', r)
for i, a in enumerate(arts):
    save(small(look(nb+nl*warp(M, r, lin(a)))), f'cover{i}.jpg', 84); s = lin(a).reshape(256, 4, 256, 4, 3).mean((1, 3)); save(look(np.array(J['labelMeanBlack'])+np.array(J['labelMeanLight'])*s), f'label{i}.jpg', 86)
save(small(load(D+'/label_fixed.png', 4)), 'shade.png'); arm = np.concatenate([small(load(f'{D}/arm_{i:02d}.png')) for i in (0, 1, 3, 5, 7, 9, 11)], 0); save(arm, 'arm.jpg', 82)
d = J['rects']['display']; q = np.array(J['quads']['display']); c = q.mean(0); cx, cy = int(c[0]-d[0]), int(c[1]-d[1]); b0, l0 = db[cy-2:cy+3, cx-20:cx+20].mean((0, 1)), dl[cy-2:cy+3, cx-20:cx+20].mean((0, 1)); hexa = lambda c: '#'+''.join(f'{int(round(v*255)):02x}' for v in np.clip(look(c[None])[0], 0, 1))
json.dump({'now': box(J['rects']['now']), 'arm': box(J['rects']['arm']), 'shade': box(J['rects']['label']), 'label': quad(J['quads']['label']), 'display': quad(J['quads']['display']), 'lit': hexa(b0+l0), 'dim': hexa(b0+l0*.045)}, open(O+'/scene.json', 'w')); print('SITE', SC, open(O+'/scene.json').read())
