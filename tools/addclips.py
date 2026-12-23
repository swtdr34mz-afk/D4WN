"""Puts more of Dawn's clips into the pack (res/hologram_clips_1..4.bin), the ones already in it stay byte for byte.
   addclips.py <first number> <pools>=<clip.mp4> ...      pools as in tools/bake.py (sum: 1 idle, 2 calm, 4 groove, 8 dance,
   16 wild, 32 = it does not begin and end in her standing pose: cut in and out with a glitch)"""
import io, os, struct, subprocess, sys
import numpy as np
from PIL import Image, ImageFilter
RES = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'res')
part = lambda k: os.path.join(RES, f'hologram_clips_{k}.bin')
d = b''.join(open(part(k), 'rb').read() for k in (1, 2, 3, 4))
magic, n, FPS, W, H, x0, x1, y1 = struct.unpack('<4sHHHHfff', d[:24]); assert magic == b'HOLO'
at = 24; clips = []
for _ in range(n):
    i, pool, fr = struct.unpack('<HHI', d[at:at + 8]); at += 8
    clips.append([i, pool, struct.unpack('<%dI' % fr, d[at:at + 4 * fr])]); at += 4 * fr
for c in clips:
    j = []
    for z in c[2]: j.append(d[at:at + z]); at += z
    c[2] = j
num = int(sys.argv[1])
clips = [c for c in clips if c[0] < num]
for a in sys.argv[2:]:
    pool, f = a.split('=', 1)
    raw = subprocess.run(['ffmpeg', '-v', 'error', '-i', f, '-vf', f'fps={FPS},crop=720:1050:0:0,scale={W}:{H}:flags=lanczos,unsharp=5:5:0.6',
                          '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-'], capture_output=True, check=True).stdout
    jp = []
    for p in np.frombuffer(raw, np.uint8).reshape(-1, H, W, 3):
        keep = np.asarray(Image.fromarray(p.max(axis=2)).filter(ImageFilter.MedianFilter(3))) > 16   # the grain of the black goes
        b = io.BytesIO(); Image.fromarray((p * keep[:, :, None]).astype(np.uint8)).save(b, 'JPEG', quality=52, subsampling=2); jp.append(b.getvalue())
    clips.append([num, int(pool), jp]); print(num, pool, len(jp), 'pictures', sum(map(len, jp)) // 1024, 'KB'); num += 1
out = bytearray(struct.pack('<4sHHHHfff', b'HOLO', len(clips), FPS, W, H, x0, x1, y1))
for i, pool, jp in clips: out += struct.pack('<HHI', i, pool, len(jp)) + b''.join(struct.pack('<I', len(x)) for x in jp)
for c in clips: out += b''.join(c[2])
q = (len(out) + 3) // 4
for k in range(4): open(part(k + 1), 'wb').write(out[k * q:(k + 1) * q])
print(len(clips), 'clips,', len(out) // 1024, 'KB')
