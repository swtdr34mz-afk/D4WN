#!/usr/bin/env python3
"""The film's cut: cut.py <folder with film.mkv/.wav/.json> <cuts.txt> <out.mp4> [--time] [--w 1920] [--sheet out.jpg] [--from s] [--to s]

cuts.txt, one line a shot (window coordinates of the 1920 x 1080 window; a shot lasts until the next one):
    <second>  <x> <y> <width>  [<x> <y> <width>]      the second three: where the picture has moved to when the shot ends
    text <second> <line>                             the line of words from here on ('text 5.6 -' : none)
    hide <second> / show <second>                    the hand"""
import sys, json, subprocess, argparse, numpy as np, cv2
from PIL import Image, ImageDraw, ImageFont
ap = argparse.ArgumentParser(); ap.add_argument('dir'); ap.add_argument('cuts'); ap.add_argument('out'); ap.add_argument('--time', action='store_true'); ap.add_argument('--w', type=int, default=1920)
ap.add_argument('--sheet'); ap.add_argument('--from', dest='a', type=float, default=0); ap.add_argument('--to', dest='z', type=float, default=1e9); ap.add_argument('--crf', type=int, default=18); ap.add_argument('--notext', action='store_true'); ap.add_argument('--textpx', type=int, default=38)
o = ap.parse_args()
W, H, S = o.w, o.w * 9 // 16, 2.0
shots, texts, hides = [], [], []
for l in open(o.cuts):
    l = l.split('#')[0].strip()
    if not l: continue
    p = l.split()
    if p[0] == 'text': texts.append((float(p[1]), '' if p[2] == '-' else ' '.join(p[2:])))
    elif p[0] in ('hide', 'show'): hides.append((float(p[1]), p[0] == 'hide'))
    else: v = [float(x) for x in p]; shots.append((v[0], v[1:4], v[4:7] if len(v) >= 7 else v[1:4]))
log = json.load(open(o.dir + '/film.json')); a = round(o.a * 30); z = min(len(log), round(o.z * 30)); first = log[0][0]
def font(px, w='Bold'):
    for f in (__file__.rsplit('/', 3)[0] + '/fonts/ChakraPetch-Bold.ttf' if __file__.startswith('/') else 'fonts/ChakraPetch-Bold.ttf', '/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf'):
        try:
            t = ImageFont.truetype(f, px)
            try: t.set_variation_by_name(w)
            except Exception: pass
            return t
        except OSError: pass
def plate(text, px, pad=0.62, colour=(236, 240, 244)):          # words on a dark, soft-edged plate: (rgb, alpha)
    f = font(px); x0, y0, x1, y1 = f.getbbox(text); w, h = x1 + int(px * pad * 2), int(px * 1.0 + px * pad * 1.5)
    im = Image.new('RGBA', (w, h), (0, 0, 0, 0)); d = ImageDraw.Draw(im); d.rounded_rectangle((0, 0, w - 1, h - 1), int(px * .28), fill=(8, 10, 13, 205))
    d.text((px * pad, h / 2), text, font=f, fill=colour + (255,), anchor='lm'); q = np.asarray(im); return q[..., :3].copy(), q[..., 3:].astype(np.float32) / 255
def put(img, pl, x, y, k=1.0):
    rgb, al = pl; x, y = int(round(x)), int(round(y)); h, w = al.shape[:2]; xa, ya, xb, yb = max(0, x), max(0, y), min(img.shape[1], x + w), min(img.shape[0], y + h)
    if xb <= xa or yb <= ya: return
    s = (slice(ya - y, yb - y), slice(xa - x, xb - x)); q = al[s] * k; r = img[ya:yb, xa:xb]; r[:] = (r * (1 - q) + rgb[s] * q + .5).astype(np.uint8)
U = W / 1920
def arrow(px):                                                    # the hand
    k = 4; im = Image.new('L', (px * k, px * k), 0); sh = [(0, 0), (0, 17), (4, 13.2), (6.7, 19.4), (9.4, 18.2), (6.8, 12.2), (12.2, 12.2)]
    p = [((x + 2.2) * px * k / 24, (y + 2.2) * px * k / 24) for x, y in sh]; d = ImageDraw.Draw(im); d.polygon(p, fill=255); d.line(p + [p[0], p[1]], fill=255, width=int(px * k / 12), joint='curve'); outer = im.resize((px, px), Image.LANCZOS)
    im2 = Image.new('L', im.size, 0); ImageDraw.Draw(im2).polygon(p, fill=255); inner = np.asarray(im2.resize((px, px), Image.LANCZOS)) / 255.
    al = np.asarray(outer) / 255.; soft = cv2.GaussianBlur(al, (0, 0), px / 18) * .5; soft = np.roll(soft, (px // 16, px // 24), (0, 1)); al2 = np.maximum(al, soft)
    return np.repeat((inner[..., None] * 255).astype(np.uint8), 3, 2), al2[..., None].astype(np.float32)
hand = arrow(int(62 * U)); tip = 62 * U * 2.2 / 24
cap = {t: plate(t, int(o.textpx * U)) for _, t in texts if t}
def at(lst, t, d=None):
    r = d
    for x in lst:
        if x[0] <= t + 1e-6: r = x
    return r
rd = subprocess.Popen(['ffmpeg', '-loglevel', 'error', '-ss', str(max(0, a - first) / 30), '-i', o.dir + '/film.mkv', '-frames:v', str(z - a), '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-'], stdout=subprocess.PIPE, bufsize=1 << 24)
SW, SH = [int(x) for x in subprocess.check_output(['ffprobe', '-v', 'error', '-select_streams', 'v', '-show_entries', 'stream=width,height', '-of', 'csv=p=0', o.dir + '/film.mkv'], text=True).split(',')]; S = SW / 1920
wr = subprocess.Popen(['ffmpeg', '-loglevel', 'error', '-y', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', f'{W}x{H}', '-r', '30', '-i', '-', '-ss', str(a / 30), '-t', str((z - a) / 30), '-i', o.dir + '/film.wav', '-map', '0:v', '-map', '1:a',
    '-af', 'volume=5.5dB,alimiter=limit=0.8:level=disabled', '-c:v', 'libx264', '-preset', 'medium', '-crf', str(o.crf), '-pix_fmt', 'yuv420p', '-colorspace', 'bt709', '-color_primaries', 'bt709', '-color_trc', 'bt709', '-vf', 'scale=out_color_matrix=bt709', '-c:a', 'aac', '-b:a', '192k', '-movflags', '+faststart', o.out], stdin=subprocess.PIPE)
sheet, downs = [], []
for i in range(len(log)):
    if log[i][3] and (i == 0 or not log[i - 1][3]): downs.append(i)
for k in range(a, z):
    b = rd.stdout.read(SW * SH * 3)
    if len(b) < SW * SH * 3: print('the pictures end at', k); break
    src = np.frombuffer(b, np.uint8).reshape(SH, SW, 3); t = k / 30
    n = max(i for i, s in enumerate(shots) if s[0] <= t + 1e-6); s0, p, q = shots[n]; s1 = shots[n + 1][0] if n + 1 < len(shots) else len(log) / 30
    e = min(1, max(0, (t - s0) / max(1e-6, s1 - s0))); e = e * e * (3 - 2 * e)
    x, y, w = [u + (v - u) * e for u, v in zip(p, q)]; m = W / (w * S); M = np.float32([[m, 0, -x * S * m], [0, m, -y * S * m]])
    img = cv2.warpAffine(src, M, (W, H), flags=cv2.INTER_AREA if m < 1 else cv2.INTER_CUBIC) if m >= .75 else cv2.resize(src[int(y * S):int((y + w * 9 / 16) * S), int(x * S):int((x + w) * S)], (W, H), interpolation=cv2.INTER_AREA)
    if not (at(hides, t, (0, False)))[1]:
        hx, hy, dn = log[k][1], log[k][2], log[k][3]; px, py = (hx - x) * W / w, (hy - y) * W / w
        for d in downs:
            g = (k - d) / 9
            if 0 <= g < 1:
                r = int((10 + 34 * g ** .6) * U); ov = img.copy(); cv2.circle(ov, (int(px), int(py)), r, (150, 235, 255), max(2, int(5 * U * (1 - g))), cv2.LINE_AA); img = cv2.addWeighted(ov, .85 * (1 - g), img, 1 - .85 * (1 - g), 0)
        put(img, hand, px - tip, py - tip)
    c = at(texts, t)
    if c and c[1] and not o.notext:
        g = 1 if c[0] == 0 else min(1, (t - c[0]) * 7 + .15); pl = cap[c[1]]; put(img, pl, 56 * U, H - pl[1].shape[0] - 52 * U, g)
    if o.time:
        pl = plate(f'{int(t):02d}.{int(t * 10 % 10)}', int(52 * U), .4, (255, 196, 92)); put(img, pl, W - pl[1].shape[1] - 28 * U, 28 * U)
    wr.stdin.write(img.tobytes())
    if o.sheet and k % 15 == 0: sheet.append(cv2.resize(img, (640, 360), interpolation=cv2.INTER_AREA))
wr.stdin.close(); wr.wait()
if o.sheet:
    while len(sheet) % 4: sheet.append(np.zeros((360, 640, 3), np.uint8))
    for j in range(0, len(sheet), 16):
        g = sheet[j:j + 16]; cv2.imwrite(o.sheet.replace('.jpg', f'{j // 16}.jpg'), cv2.vconcat([cv2.hconcat(g[r:r + 4]) for r in range(0, len(g), 4)])[..., ::-1], [cv2.IMWRITE_JPEG_QUALITY, 80])
