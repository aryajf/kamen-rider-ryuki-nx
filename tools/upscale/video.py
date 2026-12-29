"""Video pembuka HD.
  video.py extract <fmv.raw> <folder>       rekaman KRR_FMV_DUMP -> f00000.png ... + hash.txt
  video.py pack <folder> <video.h264> <video.pak>
Baris hitam di atas dan bawah (30 baris) dibuang: gambar videonya 320x180."""
import sys, os, struct, re
TOP, ROWS = 30, 180
if sys.argv[1] == 'extract':
    from PIL import Image
    f, d = open(sys.argv[2], 'rb'), sys.argv[3]
    os.makedirs(d, exist_ok=True)
    n, hs = 0, []
    while True:
        h = f.read(12)
        if len(h) < 12: break
        H, w, hh = struct.unpack('<3I', h)
        p = f.read(w * hh * 4)
        if len(p) < w * hh * 4: break
        if (w, hh) != (320, 240): continue
        Image.frombytes('RGB', (w, ROWS), p[TOP * w * 4:(TOP + ROWS) * w * 4], 'raw', 'BGRX').save(f'{d}/f{n:05d}.png', compress_level=1)
        hs.append('%08x' % H); n += 1
    open(f'{d}/hash.txt', 'w').write('\n'.join(hs))
    print(n, 'frame')
else:
    hs = [int(x, 16) for x in open(f'{sys.argv[2]}/hash.txt').read().split()]
    b = open(sys.argv[3], 'rb').read()
    at = [m.start() for m in re.finditer(rb'\x00\x00\x00\x01\x09', b)] + [len(b)]     # access unit delimiter
    if len(at) - 1 != len(hs): sys.exit(f'{len(at) - 1} paket untuk {len(hs)} frame')
    base = 24 + 16 * len(hs)
    tab = b''
    for i, h in enumerate(hs):
        u = b[at[i]:at[i + 1]]
        tab += struct.pack('<4I', h, len(u), base + at[i], 1 if re.search(rb'\x00\x00\x01[\x65\x45\x25]', u) else 0)
    w, h = 1280, 720
    with open(sys.argv[4], 'wb') as o:
        o.write(b'KRRFMV1\0' + struct.pack('<4I', len(hs), w, h, 0) + tab + b)
    print(len(hs), 'frame', round((base + len(b)) / 1048576, 1), 'MB')
