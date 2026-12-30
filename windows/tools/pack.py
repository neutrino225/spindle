"""Puts the app behind the installer:  pack.py SETUP.exe FOLDER OUT.exe   (src/core/pack.cpp reads it)"""
import lzma, os, struct, sys, zlib
from concurrent.futures import ThreadPoolExecutor

def pack(path):
    b = open(path, 'rb').read(); numbers = path.endswith('.f16') and len(b) % 2 == 0
    how = [{'id': lzma.FILTER_LZMA1, 'preset': 9 | lzma.PRESET_EXTREME, 'lc': 3, 'lp': 0, 'pb': 0, 'dict_size': 1 << 24}]
    c = lzma.compress(b[1::2] + b[0::2] if numbers else b, format=lzma.FORMAT_RAW, filters=how)
    return (b, 0, b) if len(c) >= len(b) * .98 else (c, 2 if numbers else 1, b)

def main(setup, folder, out):
    names = sorted(os.path.relpath(os.path.join(d, f), folder).replace(os.sep, '/') for d, _, fs in os.walk(folder) for f in fs)
    with ThreadPoolExecutor(4) as pool: files = list(pool.map(lambda n: pack(os.path.join(folder, n)), names))
    listing = b''.join(struct.pack('<5I', len(b), len(c), zlib.crc32(b), kind, len(n.encode())) + n.encode() for n, (c, kind, b) in zip(names, files))
    with open(out, 'wb') as f:
        f.write(open(setup, 'rb').read() if setup != '-' else b'')
        f.write(b'SPINDLE1' + struct.pack('<3I', len(names), len(listing), zlib.crc32(listing)) + listing)
        for c, _, _ in files: f.write(c)

main(*sys.argv[1:])
