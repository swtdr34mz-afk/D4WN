#!/usr/bin/env python3
"""The clip for people who have never heard of a DAW: clip.py <plan.py> <out.mp4> [--from s] [--to s] [--stills dir s s s]
Takes of Film.cpp, D4WN dancing big, words like on a poster, arrows, cuts on the beat. The plan (clip_plan.py) says what comes when."""
import sys, json, subprocess, math, os, functools, numpy as np, cv2
from PIL import Image, ImageDraw, ImageFont
HERE = os.path.dirname(os.path.abspath(__file__)); W, H, FPS = 1920, 1080, 30; BEAT = 60 / 128
CY, BL, PK, WH, BK = (0, 229, 255), (255, 74, 28), (255, 47, 190), (245, 248, 250), (4, 6, 9)
cv2.setNumThreads(2)
def font(px, f='Anton-Regular'): return ImageFont.truetype(f'{HERE}/../../fonts/{f}.ttf', int(px))
def ease(x): x = min(1, max(0, x)); return 1 - (1 - x) ** 3
def back(x): x = min(1, max(0, x)); return 1 + 2.2 * (x - 1) ** 3 + 1.2 * (x - 1) ** 2

# ---- D4WN's own clips (tools/film/README.md: unpacked from res/dawn_clips.bin) ----
DAWN = os.environ.get('DAWN', '/tmp/film/dawn')
@functools.lru_cache(8)
def dance(k): return np.load(f'{DAWN}/{k:02d}.npy', mmap_mode='r')
@functools.lru_cache(4)
def vign(h, w): 
    x = np.minimum(1, np.minimum(np.arange(w), np.arange(w)[::-1]) / (w * .10)); y = np.minimum(1, np.arange(h)[::-1] / (h * .07)); return (x[None] * y[:, None]).astype(np.float32)[..., None]
def her(k, sec, h, flip=False):
    """a picture of her, h high, black around her: to be added as light"""
    a = dance(k); p = min(len(a) - 1.01, max(0, sec * 15)); i = int(p); f = cv2.addWeighted(np.asarray(a[i]), 1 - p + i, np.asarray(a[i + 1]), p - i, 0)
    w = int(h * f.shape[1] / f.shape[0]); f = cv2.resize(f, (w, h), interpolation=cv2.INTER_CUBIC)
    if flip: f = f[:, ::-1]
    s = cv2.resize(cv2.GaussianBlur(cv2.resize(f, (w // 4, h // 4), interpolation=cv2.INTER_AREA), (0, 0), 9), (w, h)); d = cv2.GaussianBlur(f, (0, 0), 2.2)
    f = cv2.addWeighted(cv2.addWeighted(f, 1.75, d, -.55, 0), 1, s, .55, 0)
    f = f.astype(np.float32) * vign(h, w); f[::3] *= .80
    return np.minimum(255, f).astype(np.uint8)
def light(img, pic, x, y, k=1.0, shade=.8):
    """adds her to the picture; what is behind her gets dark, so that she stands in front"""
    x, y = int(x), int(y); h, w = pic.shape[:2]; a, b, c, d = max(0, x), max(0, y), min(W, x + w), min(H, y + h)
    if c <= a or d <= b: return
    q = pic[b - y:d - y, a - x:c - x]; r = img[b:d, a:c]
    if shade:
        m = q.max(2); m = cv2.resize(cv2.GaussianBlur(cv2.dilate(cv2.resize(m, (m.shape[1] // 6 + 1, m.shape[0] // 6 + 1), interpolation=cv2.INTER_AREA), np.ones((9, 9), np.uint8)), (0, 0), 3), (m.shape[1], m.shape[0]))
        m = 1 - np.minimum(1, m.astype(np.float32) / 46) * shade * k; r[:] = (r * m[..., None]).astype(np.uint8)
    r[:] = cv2.add(r, cv2.convertScaleAbs(q, alpha=k))

# ---- words ----
@functools.lru_cache(200)
def words(text, px, col, plate=None, skew=.14):
    """a line of a poster: letters, or black letters cut into a slanted bar of colour. [x] in the text: that word in cyan"""
    f = font(px); parts = []; 
    for t in text.replace('[', '\0[').replace(']', ']\0').split('\0'):
        if t: parts.append((t.strip('[]'), CY if t[0] == '[' else col))
    w = sum(f.getlength(t) for t, _ in parts); pad = px * .26 if plate else px * .08; hh = int(px * 1.32); ww = int(w + 2 * pad + hh * skew + 8)
    im = Image.new('RGBA', (ww, hh), (0, 0, 0, 0)); d = ImageDraw.Draw(im); s = hh * skew
    if plate: d.polygon([(s, 0), (ww - 1, 0), (ww - 1 - s, hh - 1), (0, hh - 1)], fill=plate + (255,))
    x = pad + s / 2 + 2
    for t, c in parts:
        d.text((x, hh / 2), t, font=f, fill=c + (255,), anchor='lm', stroke_width=0); x += f.getlength(t)
    q = np.asarray(im).copy(); al = q[..., 3]
    if not plate:                                             # a hard dark edge, so that they can be read on anything
        m = int(px * .09); q = np.pad(q, ((m, m), (m, m), (0, 0))); al = q[..., 3]; o = cv2.GaussianBlur(cv2.dilate(al, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (m * 2 - 1, m * 2 - 1))), (0, 0), max(1, px * .02))
        a = al[..., None] / 255.; rgb = q[..., :3] * a + np.array(BK) * (1 - a); return rgb.astype(np.uint8), np.maximum(al, o)[..., None].astype(np.float32) / 255
    return q[..., :3], al[..., None].astype(np.float32) / 255
def put(img, pl, x, y, k=1.0, z=1.0):
    rgb, al = pl
    if abs(z - 1) > .004: h, w = al.shape[:2]; n = (max(1, int(w * z)), max(1, int(h * z))); rgb = cv2.resize(rgb, n); al = cv2.resize(al, n)[..., None]; x -= (n[0] - w) / 2; y -= (n[1] - h) / 2
    x, y = int(round(x)), int(round(y)); h, w = al.shape[:2]; a, b, c, d = max(0, x), max(0, y), min(W, x + w), min(H, y + h)
    if c <= a or d <= b: return
    s = (slice(b - y, d - y), slice(a - x, c - x)); q = al[s] * k; r = img[b:d, a:c]; r[:] = (r * (1 - q) + rgb[s] * q).astype(np.uint8)
def slam(img, text, x, y, px, t, col=WH, plate=None, centre=False, right=False, out=None):
    """a line that hits: big to right size in four pictures, its colours apart for a moment, later gone to the side"""
    if t < 0 or (out is not None and t > out): return
    pl = words(text, px, col, plate); w = pl[1].shape[1]; x = x - w / 2 if centre else x - w if right else x
    z = 1 + .55 * (1 - ease(t / .13)); k = min(1, t / .05 + .35)
    if out is not None and t > out - .12: q = (t - out + .12) / .12; x -= 260 * q * q; k *= 1 - q
    if t < .17 and not plate:
        g = int(26 * (1 - t / .17))
        for c, dx in ((BL, -g), (CY, g)): put(img, words(text.replace('[', '').replace(']', ''), px, c, None), x + dx, y, .55 * k, z)
    put(img, pl, x, y, k, z)

# ---- arrows, rings, frames ----
def arrow(img, p0, p1, bend, t, col=CY, wide=15, grow=.24):
    """drawn by hand: grows from p0 to p1, then knocks at what it points to"""
    if t < 0: return
    p0, p1 = np.float32(p0), np.float32(p1); v = p1 - p0; n = np.float32([-v[1], v[0]]); L = np.linalg.norm(v) + 1e-6; u = v / L
    if t > grow: o = 13 * abs(math.sin((t - grow) * math.pi / BEAT)); p0, p1 = p0 - u * o, p1 - u * o
    m = (p0 + p1) / 2 + n * bend; s = np.linspace(0, ease(t / grow), 40)[:, None]; c = (1 - s) ** 2 * p0 + 2 * s * (1 - s) * m + s * s * p1
    d = c[-1] - c[-3]; d /= np.linalg.norm(d) + 1e-6; q = np.float32([-d[1], d[0]]); hd = wide * 3.5; tip = c[-1]; c = c[np.linalg.norm(c - tip, axis=1) > hd * .55]
    head = np.float32([tip, tip - d * hd + q * hd * .62, tip - d * hd * .66, tip - d * hd - q * hd * .62]); k = 16
    for cc, ww in ((BK, wide + 13), (col, wide)):
        if len(c) > 1: cv2.polylines(img, [np.int32(c * k)], False, cc, ww, cv2.LINE_AA, 4)
        if cc == BK: cv2.polylines(img, [np.int32(head * k)], True, cc, 15, cv2.LINE_AA, 4)
        cv2.fillPoly(img, [np.int32(head * k)], cc, cv2.LINE_AA, 4)
def box(img, x, y, w, h, t, col=CY):
    """corners that snap around something"""
    if t < 0: return
    g = 60 * (1 - ease(t / .18)); x, y, w, h = x - g, y - g, w + 2 * g, h + 2 * g; l = min(w, h) * .32 + 12; b = 4 + 3 * abs(math.cos(t * math.pi / BEAT)) 
    for cc, ww in ((BK, int(b + 8)), (col, int(b))):
        for sx, sy in ((0, 0), (1, 0), (0, 1), (1, 1)):
            a = (int(x + sx * w), int(y + sy * h)); cv2.line(img, a, (int(a[0] + (l if sx == 0 else -l)), a[1]), cc, ww, cv2.LINE_AA); cv2.line(img, a, (a[0], int(a[1] + (l if sy == 0 else -l))), cc, ww, cv2.LINE_AA)
def ring(img, x, y, t, col=CY):
    for k in range(3):
        g = (t - k * .07) / .5
        if 0 < g < 1: ov = img.copy(); cv2.circle(ov, (int(x), int(y)), int(20 + 210 * g ** .55), col, max(1, int(13 * (1 - g))), cv2.LINE_AA); cv2.addWeighted(ov, (1 - g) * .8, img, 1 - (1 - g) * .8, 0, img)
def sparks(img, x, y, t, seed=1, n=46, col=CY):
    if not 0 <= t < .8: return
    r = np.random.default_rng(seed)
    for a, v, l, c in zip(r.uniform(0, 6.28, n), r.uniform(300, 1300, n), r.uniform(.3, .8, n), r.integers(0, 3, n)):
        if t > l: continue
        d = v * (1 - math.exp(-4 * t)) / 4 * 1.5; e = v * (1 - math.exp(-4 * max(0, t - .05))) / 4 * 1.5; g = 260 * t * t
        cv2.line(img, (int(x + math.cos(a) * e), int(y + math.sin(a) * e + g)), (int(x + math.cos(a) * d), int(y + math.sin(a) * d + g)), (col, WH, PK)[c], max(1, int(5 * (1 - t / l))), cv2.LINE_AA)

# ---- the whole picture ----
def glitch(img, k, seed):
    """torn lines and colours apart, k 0..1"""
    if k <= .01: return img
    r = np.random.default_rng(seed); g = int(34 * k); o = img.copy(); o[:, g:, 0] = img[:, :-g or None, 0] if g else img[..., 0]
    if g: o[:, :-g, 2] = img[:, g:, 2]
    for _ in range(int(11 * k) + 1):
        y = int(r.integers(0, H - 30)); h = int(r.integers(6, 90)); dx = int(r.normal(0, 190 * k)); o[y:y + h] = np.roll(o[y:y + h], dx, 1)
    return o
def punch(img, z, dx=0, dy=0):
    if z < 1.002 and not dx and not dy: return img
    return cv2.warpAffine(img, np.float32([[z, 0, W / 2 * (1 - z) + dx], [0, z, H / 2 * (1 - z) + dy]]), (W, H), flags=cv2.INTER_LINEAR, borderMode=cv2.BORDER_REFLECT)
def backdrop(t, hot=CY):
    """the dark stage behind her: a floor of light lines that run towards you, a haze in the middle"""
    s = 4; w, h = W // s, H // s; y, x = np.mgrid[0:h, 0:w].astype(np.float32); hz = np.exp(-(((x - w / 2) / (w * .34)) ** 2 + ((y - h * .5) / (h * .5)) ** 2)); b = .55 + .45 * math.exp(-5 * ((t / BEAT) % 1))
    img = (hz[..., None] * np.float32(hot) * .20 * b + np.float32(BK)).astype(np.uint8); img = cv2.resize(img, (W, H), interpolation=cv2.INTER_CUBIC)
    ov = np.zeros_like(img); hy = int(H * .70)
    for k in range(-16, 17): cv2.line(ov, (W // 2 + k * 46, hy), (W // 2 + k * 420, H), hot, 2, cv2.LINE_AA)
    for k in range(12): q = ((k + (t / BEAT) * .5 % 1) / 12) ** 2.4; yy = int(hy + (H - hy) * q); cv2.line(ov, (0, yy), (W, yy), hot, 1 + int(3 * q), cv2.LINE_AA)
    ov[hy:] = (ov[hy:] * np.linspace(.03, .50, H - hy)[:, None, None]).astype(np.uint8); return cv2.add(img, ov)

# ---- takes ----
class Take:
    def __init__(s, d):
        s.d = d; s.log = json.load(open(d + '/film.json')); s.first = s.log[0][0]; s.pos = -1; s.p = None; s.last = None
        s.sw, s.sh = [int(x) for x in subprocess.check_output(['ffprobe', '-v', 'error', '-select_streams', 'v', '-show_entries', 'stream=width,height', '-of', 'csv=p=0', d + '/film.mkv'], text=True).strip().split(',')[:2]]; s.S = s.sw / 1920
        s.start = float(open(d + '/from').read()) if os.path.exists(d + '/from') else 0
        s.downs = [i for i in range(1, len(s.log)) if s.log[i][3] and not s.log[i - 1][3]]
    def frame(s, k):
        k = max(0, k - round(s.start * 30))
        if k == s.pos: return s.last
        if s.p is None or k < s.pos or k > s.pos + 45:
            if s.p: s.p.kill()
            s.p = subprocess.Popen(['ffmpeg', '-loglevel', 'error', '-ss', f'{k / 30:.4f}', '-i', s.d + '/film.mkv', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-'], stdout=subprocess.PIPE, bufsize=1 << 24); s.pos = k - 1
        while s.pos < k:
            b = s.p.stdout.read(s.sw * s.sh * 3)
            if len(b) < s.sw * s.sh * 3: break
            s.last = np.frombuffer(b, np.uint8).reshape(s.sh, s.sw, 3); s.pos += 1
        s.pos = k; return s.last
    def shot(s, t, cam, hand=True):
        """the window at second t, seen by a camera (x, y, width); back come the picture and the way from the window to the picture"""
        k = min(len(s.log) - 1, round(t * 30)); src = s.frame(k); x, y, w = cam; S = s.S; m = W / (w * S)
        if m >= .75: img = cv2.warpAffine(src, np.float32([[m, 0, -x * S * m], [0, m, -y * S * m]]), (W, H), flags=cv2.INTER_CUBIC)
        else: img = cv2.resize(src[int(y * S):int((y + w * 9 / 16) * S), int(x * S):int((x + w) * S)], (W, H), interpolation=cv2.INTER_AREA)
        to = lambda px, py: ((px - x) * W / w, (py - y) * W / w)
        if hand:
            px, py = to(s.log[k][1], s.log[k][2])
            for d in s.downs:
                if 0 <= k - d < 16: ring(img, px, py, (k - d) / 30)
            put(img, HAND, px - TIP, py - TIP)
        return img, to
def _hand(px):
    k = 4; im = Image.new('L', (px * k, px * k), 0); sh = [(0, 0), (0, 17), (4, 13.2), (6.7, 19.4), (9.4, 18.2), (6.8, 12.2), (12.2, 12.2)]; p = [((x + 2.2) * px * k / 24, (y + 2.2) * px * k / 24) for x, y in sh]
    d = ImageDraw.Draw(im); d.polygon(p, fill=255); d.line(p + [p[0], p[1]], fill=255, width=int(px * k / 10), joint='curve'); outer = np.asarray(im.resize((px, px), Image.LANCZOS)) / 255.
    im2 = Image.new('L', im.size, 0); ImageDraw.Draw(im2).polygon(p, fill=255); inner = np.asarray(im2.resize((px, px), Image.LANCZOS)) / 255.; return np.repeat((inner[..., None] * 255).astype(np.uint8), 3, 2), outer[..., None].astype(np.float32)
HAND = _hand(92); TIP = 92 * 2.2 / 24
def glide(cams, t):
    """cams: [(second, (x, y, w)), ...]: from one to the next, soft"""
    for (a, p), (b, q) in zip(cams, cams[1:]):
        if t < b: e = min(1, max(0, (t - a) / (b - a))); e = e * e * (3 - 2 * e); return [u + (v - u) * e for u, v in zip(p, q)]
    return cams[-1][1]

if __name__ == '__main__':
    a = sys.argv; plan = {}; sys.modules['clip'] = sys.modules['__main__']; exec(compile(open(a[1]).read(), a[1], 'exec'), plan); total = plan['SECONDS']; draw = plan['draw']
    if '--stills' in a:
        i = a.index('--stills'); d = a[i + 1]; os.makedirs(d, exist_ok=True)
        for s in a[i + 2:]: cv2.imwrite(f'{d}/{float(s):06.2f}.jpg', draw(round(float(s) * FPS) / FPS)[..., ::-1], [cv2.IMWRITE_JPEG_QUALITY, 90])
        sys.exit()
    f0 = round(float(a[a.index('--from') + 1]) * FPS) if '--from' in a else 0; f1 = round((float(a[a.index('--to') + 1]) if '--to' in a else total) * FPS); tmp = a[2] + '.part.mp4'
    p = subprocess.Popen(['ffmpeg', '-loglevel', 'error', '-y', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', f'{W}x{H}', '-r', str(FPS), '-i', '-', '-vf', 'scale=out_color_matrix=bt709', '-c:v', 'libx264', '-preset', 'veryfast', '-crf', '15', '-pix_fmt', 'yuv420p', '-colorspace', 'bt709', '-color_primaries', 'bt709', '-color_trc', 'bt709', '-movflags', '+faststart', tmp], stdin=subprocess.PIPE)
    for k in range(f0, f1):
        p.stdin.write(draw(k / FPS).tobytes())
        if k % 150 == 0: print(k, '/', f1, flush=True)
    p.stdin.close(); assert p.wait() == 0; os.rename(tmp, a[2])
