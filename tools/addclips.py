"""Puts more of Dawn's clips into the pack (res/dawn_clips.bin), the ones already in it stay byte for byte.
   addclips.py <first number> <pools>=<clip.mp4> ...      pools as in tools/bake.py (sum: 1 idle, 2 calm, 4 groove, 8 dance,
   16 wild, 32 = it does not begin and end in her standing pose: cut in and out with a glitch)
   The clips are AV1 video, full range, BT.601, 15 pictures a second, a key picture every second (she enters clips in the
   middle). Needs ffmpeg with libsvtav1. Pack: 'HOL2', count, fps, width, height, x0, x1, y1, then per clip id, pool,
   picture count and the picture sizes (highest bit: key picture), then the pictures. Read by src/ui/DawnClips.h."""
import os, struct, subprocess, sys, tempfile
import numpy as np
from PIL import Image, ImageFilter
PACK = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'res', 'dawn_clips.bin')
KEY = 1 << 31

def load():
    d = open(PACK, 'rb').read()
    magic, n, fps, w, h, x0, x1, y1 = struct.unpack('<4sHHHHfff', d[:24]); assert magic == b'HOL2'
    at = 24; clips = []
    for _ in range(n):
        i, pool, fr = struct.unpack('<HHI', d[at:at + 8]); at += 8
        clips.append([i, pool, struct.unpack('<%dI' % fr, d[at:at + 4 * fr])]); at += 4 * fr
    for c in clips:
        j = []
        for z in c[2]: j.append((z & KEY, d[at:at + (z & ~KEY)])); at += z & ~KEY
        c[2] = j
    return (fps, w, h, x0, x1, y1), clips

def save(head, clips):
    out = bytearray(struct.pack('<4sHHHHfff', b'HOL2', len(clips), *head))
    for i, pool, p in clips: out += struct.pack('<HHI', i, pool, len(p)) + b''.join(struct.pack('<I', len(x) | k) for k, x in p)
    for c in clips: out += b''.join(x for _, x in c[2])
    open(PACK, 'wb').write(out); print(len(clips), 'clips,', len(out) // 1024, 'KB')

def encode(pics, fps, w, h):
    """pics: n x h x w x 3 bytes -> [(key flag, data)]"""
    with tempfile.TemporaryDirectory() as t:
        f = os.path.join(t, 'c.ivf')
        subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', f'{w}x{h}', '-r', str(fps), '-i', '-',
                        '-vf', 'scale=out_range=pc:out_color_matrix=bt601:flags=lanczos+accurate_rnd,format=yuv420p', '-color_range', 'pc',
                        '-c:v', 'libsvtav1', '-preset', '4', '-crf', '36', '-g', str(fps),
                        '-svtav1-params', 'pred-struct=2:hierarchical-levels=2:enable-restoration=0:fast-decode=1', f],
                       input=pics.tobytes(), check=True)
        d = open(f, 'rb').read()
        flags = subprocess.run(['ffprobe', '-v', 'error', '-show_entries', 'packet=flags', '-of', 'csv=p=0', f], capture_output=True, text=True, check=True).stdout.split()
    at = 32; out = []
    while at < len(d):
        z = struct.unpack('<I', d[at:at + 4])[0]; at += 12
        out.append((KEY if 'K' in flags[len(out)] else 0, d[at:at + z])); at += z
    assert len(out) == len(pics) and out[0][0], (len(out), len(pics))
    return out

def clip(f, fps, w, h):
    raw = subprocess.run(['ffmpeg', '-v', 'error', '-i', f, '-vf', f'fps={fps},crop=720:1050:0:0,scale={w}:{h}:flags=lanczos,unsharp=5:5:0.6',
                          '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-'], capture_output=True, check=True).stdout
    p = np.frombuffer(raw, np.uint8).reshape(-1, h, w, 3).copy()
    for k in range(len(p)):
        p[k][np.asarray(Image.fromarray(p[k].max(axis=2)).filter(ImageFilter.MedianFilter(3))) <= 16] = 0   # the grain of the black goes
    return p

if __name__ == '__main__':
    head, clips = load()
    num = int(sys.argv[1])
    clips = [c for c in clips if c[0] < num]
    for a in sys.argv[2:]:
        pool, f = a.split('=', 1)
        p = encode(clip(f, *head[:3]), *head[:3])
        clips.append([num, int(pool), p]); print(num, pool, len(p), 'pictures', sum(len(x) for _, x in p) // 1024, 'KB', sum(k > 0 for k, _ in p), 'keys', flush=True); num += 1
    save(head, clips)
