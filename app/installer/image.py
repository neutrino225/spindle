#!/usr/bin/env python3
"""Makes the disk image people download: image.py Spindle.app window.png Spindle.dmg

Finder keeps a window's look in a file called .DS_Store. The usual way to make one is to have Finder open the window and
arrange it; this writes the file directly, so nothing opens on screen and every build comes out the same."""
import ctypes as C, os, plistlib, shutil, struct, subprocess, sys, tempfile, time

WIDTH, HEIGHT, TITLE_BAR = 720, 560, 28
ICONS = {'Spindle.app': (190, 432), 'Applications': (530, 432)}

def run(*a, tries=1):
    for n in range(tries):
        r = subprocess.run(a, capture_output=True)
        if r.returncode == 0: return r.stdout
        if n + 1 < tries: time.sleep(3)
    sys.exit(f"{' '.join(a[:2])} failed: {r.stderr.decode().strip()}")

def alias(path):
    """The reference to the picture, in the form Finder stores."""
    cs = C.CDLL('/System/Library/Frameworks/CoreServices.framework/CoreServices'); P = C.c_void_p
    cs.FSPathMakeRef.argtypes = [C.c_char_p, P, P]; cs.FSNewAlias.argtypes = [P, P, P]; cs.GetAliasSize.argtypes = [P]; cs.GetAliasSize.restype = C.c_long
    ref, h = (C.c_ubyte * 80)(), P()
    if cs.FSPathMakeRef(path.encode(), ref, None) or cs.FSNewAlias(None, ref, C.byref(h)) or not h: sys.exit('No reference to ' + path)
    return C.string_at(C.cast(h, C.POINTER(P))[0], cs.GetAliasSize(h))

def store(records):
    """A .DS_Store holding (file, code, type, data) records: one leaf of a B-tree inside a buddy-allocated file."""
    body = b''
    for name, code, kind, data in sorted(records, key=lambda r: (r[0].lower(), r[1])):
        n = name.encode('utf-16-be'); body += struct.pack('>I', len(n) // 2) + n + code + kind + (struct.pack('>I', len(data)) if kind == b'blob' else b'') + data
    leaf = struct.pack('>II', 0, len(records)) + body
    free = {n: [] for n in range(32)}; free[31] = [0]
    def take(size):
        want = max(5, (size - 1).bit_length()); n = next(n for n in range(want, 32) if free[n]); at = free[n].pop(0)
        while n > want: n -= 1; free[n].append(at + (1 << n))
        return at, want
    take(32); root, tree, page = take(2048), take(32), take(max(4096, len(leaf)))      # the first 32 bytes are the header
    info = struct.pack('>II', 3, 0) + b''.join(struct.pack('>I', at | n) for at, n in (root, tree, page)) + bytes(4 * 253)
    info += struct.pack('>IB4sI', 1, 4, b'DSDB', 1)
    for n in range(32): info += struct.pack('>I', len(free[n])) + b''.join(struct.pack('>I', at) for at in free[n])
    out = bytearray(4 + page[0] + (1 << page[1]))
    def put(at, b): out[at:at + len(b)] = b
    put(0, struct.pack('>I4sIII', 1, b'Bud1', root[0], 1 << root[1], root[0]) + bytes.fromhex('0000100c00000087 0000200b00000000'))
    put(4 + root[0], info); put(4 + tree[0], struct.pack('>5I', 2, 0, len(records), 1, 4096)); put(4 + page[0], leaf)
    return bytes(out)

def look(picture):
    window = {'ShowStatusBar': False, 'ShowToolbar': False, 'ShowTabView': False, 'ShowSidebar': False, 'ShowPathbar': False, 'ContainerShowSidebar': False, 'PreviewPaneVisibility': False,
              'SidebarWidth': 0, 'WindowBounds': '{{%d, %d}, {%d, %d}}' % (240, 160, WIDTH, HEIGHT + TITLE_BAR)}
    icons = {'viewOptionsVersion': 1, 'backgroundType': 2, 'backgroundImageAlias': alias(picture), 'backgroundColorRed': 1.0, 'backgroundColorGreen': 1.0, 'backgroundColorBlue': 1.0, 'iconSize': 96.0,
             'textSize': 13.0, 'gridSpacing': 100.0, 'gridOffsetX': 0.0, 'gridOffsetY': 0.0, 'labelOnBottom': True, 'showIconPreview': False, 'showItemInfo': False, 'arrangeBy': 'none', 'scrollPositionX': 0.0, 'scrollPositionY': 0.0}
    blob = lambda d: plistlib.dumps(d, fmt=plistlib.FMT_BINARY)
    return store([('.', b'bwsp', b'blob', blob(window)), ('.', b'icvp', b'blob', blob(icons)), ('.', b'icvl', b'type', b'icnv'), ('.', b'vSrn', b'long', struct.pack('>I', 1))]
                 + [(f, b'Iloc', b'blob', struct.pack('>IIII', x, y, 0xffffffff, 0xffff0000)) for f, (x, y) in ICONS.items()])

def main(app, picture, out):
    with tempfile.TemporaryDirectory() as t:
        d = t + '/disk'; os.makedirs(d + '/.background'); run('cp', '-R', app, d + '/Spindle.app'); os.symlink('/Applications', d + '/Applications')
        small = t + '/small.png'; run('sips', '-z', str(HEIGHT), str(WIDTH), '-s', 'dpiWidth', '72', '-s', 'dpiHeight', '72', picture, '--out', small)
        run('tiffutil', '-cathidpicheck', small, picture, '-out', d + '/.background/window.tiff')      # sharp on Retina screens, right-sized on others
        shutil.copy(app + '/Contents/Resources/Icon.icns', d + '/.VolumeIcon.icns')
        run('hdiutil', 'create', '-volname', 'Spindle', '-srcfolder', d, '-fs', 'HFS+', '-format', 'UDRW', '-ov', t + '/rw.dmg', tries=3)
        m = [e for e in plistlib.loads(run('hdiutil', 'attach', '-nobrowse', '-noautoopen', '-owners', 'off', '-plist', t + '/rw.dmg'))['system-entities'] if e.get('mount-point')][0]
        try:
            v = m['mount-point']
            with open(v + '/.DS_Store', 'wb') as f: f.write(look(v + '/.background/window.tiff'))
            run('xattr', '-wx', 'com.apple.FinderInfo', '00' * 8 + '0400' + '00' * 22, v)      # the disk uses its own icon
        finally: run('hdiutil', 'detach', m['dev-entry'], tries=5)
        run('hdiutil', 'convert', t + '/rw.dmg', '-format', 'ULMO', '-ov', '-o', out, tries=3); run('hdiutil', 'verify', out)

if __name__ == '__main__': main(*sys.argv[1:4])
