# The clip for everybody, 128 BPM. Every scene: from beat, to beat, what is on. t = seconds since its cut; A, B = the two takes
from clip import *
A, B = Take('/tmp/film/ta'), Take('/tmp/film/tb')
P = Take('/tmp/film/tp')   # P0RT4L, filmed live (portal_film.py)
CARD = np.asarray(Image.open(f'{HERE}/clip_logo.png').convert('RGB'))
b = BEAT
def stage(t, k, sec, h=1330, x=None, y=-70, hot=CY, flip=False):
    """her, big, on the dark stage; she grows a little all the time"""
    i = backdrop(t, hot); h = int(h * (1 + .05 * t)); p = her(k, sec + t, h, flip); light(i, p, (x if x is not None else W * (.19 if flip else .80)) - p.shape[1] / 2, y - .03 * h * t, 1, .55); return i
def question(t, k, sec, a, c, hot, flip=False, px=300, d=b / 2):
    """what somebody thinks who has never made music"""
    i = stage(t, k, sec, hot=hot, flip=flip); x = W - 70 if flip else 70; slam(i, a, x, 500 - px * 1.22, px, t, right=flip); slam(i, c, x, 530, px, t - d, BK, hot, right=flip); return i   # (never in front of her hips)

def s_open(t):
    i = stage(t, 9, 3.2, 1420, W * .5, -60); slam(i, 'THIS IS', 80, 380, 245, t - .10); slam(i, 'D4WN', W - 60, 340, 290, t - b, CY, right=True); return i
def s_studio(t):
    i, to = B.shot(4 * b + t, glide([(0, (0, 0, 1920)), (4 * b, (150, 40, 1500))], t), False); i = cv2.convertScaleAbs(i, alpha=.62)
    p = her(10, 3.3 + t, 1400); light(i, p, W * .83 - p.shape[1] / 2, -90, 1, .75)
    slam(i, 'YOUR COMPUTER', 80, 250, 190, t); slam(i, 'IS NOW A', 80, 480, 190, t - b); slam(i, 'MUSIC STUDIO', 80, 720, 215, t - 2 * b, BK, CY); return i
def q1(t): return question(t, 12, 2.4, 'NO SONG', 'IDEA?', BL)
def s_idea(t):
    i, to = A.shot(t, glide([(0, (520, 50, 800)), (1.45, (500, 50, 860)), (1.85, (520, 130, 1020)), (2.2, (520, 130, 1020)), (2.6, (0, 0, 1920)), (4.7, (60, 30, 1700))], t))
    if t < 1.62: slam(i, 'JUST TYPE ONE.', 80, 790, 215, t - .05, BK, CY, out=1.60); arrow(i, (1560, 560), to(1010, 150), -.25, t - .25, BL, 20)
    if 1.62 <= t < 2.14: slam(i, 'CLICK.', 90, 560, 260, t - 1.62, BK, CY, out=2.14); arrow(i, (980, 720), to(960, 672), -.15, t - 1.68, BL, 20)
    if t >= 2.12: x, y = to(1009, 683) if t < 2.2 else (W / 2, H / 2); sparks(i, x, y, t - 2.12, 3, 90)
    if t >= 2.5:
        p = her(9, 6.0 + t, 1260); light(i, p, W * .87 - p.shape[1] / 2, -20, min(1, (t - 2.5) * 5), .75); slam(i, 'THERE IS', 80, 560, 200, t - 2.6); slam(i, 'YOUR MUSIC.', 80, 790, 215, t - 2.6 - b / 2, BK, CY)
    return i
def q2(t): return question(t, 10, 5.2, 'NO', 'PIANO?', PK, True, 330)
def s_keys(t):   # (the macros of 4AM above, the words over its FX, the keys below)
    i, to = B.shot(22 * b + t, glide([(0, (528, 498, 1000)), (6 * b, (538, 502, 988))], t)); slam(i, 'CLICK ONE.', 90, 545, 214, t - .03, BK, PK); arrow(i, (1230, 610), (1400, 850), -.25, t - .3, CY, 22)
    return i
def q3(t): return question(t, 16, 12.0, 'NO', 'DRUMMER?', BL, px=262)
def s_beat(t):
    i, to = B.shot(30 * b + t, glide([(0, (600, 190, 1000)), (6 * b, (640, 210, 960))], t)); slam(i, 'TAP A BEAT.', 80, 780, 240, t - .03, BK, BL)
    for n in B.downs:
        q = 30 * b + t - n / 30
        if 0 <= q < .7: sparks(i, *to(*B.log[n][1:3]), q, n, 34, BL)
    return i
def q4(t): return question(t, 9, 8.0, "CAN'T", 'SING?', PK, True, 350)
def s_voice(t):
    i, to = B.shot(38 * b + t, glide([(0, (265, 332, 1330)), (4 * b, (265, 332, 1330)), (5.2 * b, (275, 480, 1010)), (8 * b, (290, 482, 985))], t)); q = t - 4 * b
    if q < 0: slam(i, 'SING ANYWAY.', 60, 20, 205, t - .03, BK, PK); slam(i, 'WOBBLY', 330, 815, 190, t - b, BL); arrow(i, (470, 830), (400, 640), -.2, t - b * 1.2, BL, 20)
    if t < 4 * b: arrow(i, (1420, 560), to(1350, 548), -.25, t - 2 * b, CY, 22)
    if q >= 0: sparks(i, *to(1353, 526), q, 5, 90, PK); slam(i, 'PERFECT.', 80, 765, 250, q, BK, CY); arrow(i, (1130, 900), (1420, 660), .25, q - 1.6 * b, BL, 22)
    return i
def q5(t): return question(t, 12, 9.5, 'SOUNDS', 'THIN?', BL, px=310)
def s_master(t):
    i, to = B.shot(48 * b + t, glide([(0, (420, 90, 1180)), (1.9 * b, (440, 90, 1160)), (3 * b, (300, 365, 1260)), (6 * b, (330, 385, 1210))], t)); q = t - 2 * b
    if q < 0: slam(i, 'ONE CLICK.', 80, 760, 260, t - .03, BK, CY); arrow(i, (1000, 760), to(1268, 240), -.22, t - .2, BL, 22)
    else: sparks(i, *to(1280, 229), q, 8, 90); slam(i, 'SOUNDS LIKE A RECORD.', W / 2, 50, 188, q, BK, CY, True); slam(i, 'BEFORE', 150, 890, 120, q - b, (255, 150, 90)); slam(i, 'AFTER', W - 150, 890, 120, q - 1.5 * b, CY, right=True)
    return i
def q6(t): return question(t, 10, 8.6, 'WANT TO', 'PERFORM?', PK, True, px=275)
def s_live(t):
    i, to = B.shot(56 * b + t, glide([(0, (230, 540, 900)), (3 * b, (250, 560, 900)), (3.6 * b, (230, 60, 1690)), (6 * b, (230, 100, 1600))], t)); slam(i, 'PLAY IT LIKE A DJ.', W / 2, 50, 230, t - .03, BK, CY, True); return i
MORE = ['100 FREE PLUGINS', 'RECORD YOUR GUITAR', 'DRUM MACHINES', 'SYNTHESIZERS', 'PLUG IN YOUR HARDWARE', 'SAVE YOUR OWN TEMPLATES', 'MUSIC STEPS BACK WHEN YOU TALK', 'EFFECTS YOU PLAY BY HAND', 'TYPE IDEAS IN ENGLISH OR GERMAN', 'ANY TIME SIGNATURE']
def s_more(t):
    i = backdrop(t, PK)
    for r in range(6):
        pl = words('   /   '.join(MORE[(r * 3 + q) % len(MORE)] for q in range(5)), 118, (70, 92, 104) if r % 2 else (36, 120, 138)); x = -300 - r * 130 - (420 * t if r % 2 else -420 * t + 900); put(i, pl, x, 30 + r * 176, .9)
    p = her(9, 4.6 + t, 1480); light(i, p, W / 2 - p.shape[1] / 2, -90, 1, .95); slam(i, 'A LOT', 80, 400, 240, t - .03); slam(i, 'MORE.', W - 40, 430, 215, t - b, BK, PK, right=True); return i
def s_free(t):
    k = min(3, int(t / b)); q = t - k * b; w1, w2, c, d, s, px = [('IT IS', 'FREE.', CY, 9, 9.6, 400), ('NO', 'ADS.', BL, 12, 5.0, 400), ('NO', 'ACCOUNT.', PK, 10, 3.4, 265), ('WORKS', 'OFFLINE.', CY, 16, 12.6, 280)][k]
    return question(q, d, s, w1, w2, c, k % 2 == 1, px, .06)
def along(t, way):
    """way: [(second here, second of the take), ...]: waiting for a download takes no time"""
    for (a, p), (c, q) in zip(way, way[1:]):
        if t < c: return p + (q - p) * (t - a) / (c - a)
    return way[-1][1]
def q_portal(t): return question(t, 9, 5.6, 'JUST GET', 'P0RT4L.', CY, True, 330)
def s_shelf(t):
    i, to = P.shot(along(t, [(0, .35), (4 * b, 3.1)]), glide([(0, (0, 0, 1920)), (4 * b, (60, 40, 1780))], t), False); slam(i, 'EVERYTHING IN ONE PLACE.', W / 2, 800, 178, t - .03, BK, CY, True); return i
def s_install(t):
    i, to = P.shot(along(t, [(0, 3.75), (1.5 * b, 4.37), (1.7 * b, 4.5), (3.4 * b, 6.9), (5 * b, 7.5)]), glide([(0, (0, 0, 1920)), (5 * b, (100, 90, 1800))], t)); q = t - 1.5 * b
    slam(i, 'ONE CLICK:', 80, 548, 200, t - .03); slam(i, 'D4WN IS YOURS.', 80, 820, 200, q - .1, BK, CY); arrow(i, (1180, 660), to(1610, 330), .2, t - .15 if q < b else -1, BL, 22); sparks(i, *to(1704, 279), q, 11, 90); return i
def s_update(t):
    i, to = P.shot(along(t, [(0, 11.65), (1.5 * b, 12.12), (4 * b, 15.7), (5 * b, 16.2)]), glide([(0, (200, 0, 1720)), (5 * b, (260, 0, 1660))], t)); q = t - 1.5 * b
    slam(i, 'ALWAYS', 80, 548, 200, t - .03); slam(i, 'UP TO DATE.', 80, 820, 200, t - b, BK, PK); arrow(i, (1230, 640), to(1700, 115), .22, t - .15 if q < b else -1, BL, 22); sparks(i, *to(1746, 66), q, 12, 90); return i
def s_end(t):
    i = backdrop(t); p = her(9, 3.2 + t, 1290); light(i, p, W * .815 - p.shape[1] / 2, -20, 1, .4)
    z = ease(t / .4); h, w = CARD.shape[:2]; r = i[80:80 + h, 60:60 + w]; r[:] = cv2.add(r, cv2.convertScaleAbs(CARD, alpha=z))
    slam(i, 'DOWNLOAD', 90, 545, 150, t - b); slam(i, 'P0RT4L.', 735, 545, 150, t - 1.5 * b, BK, CY); slam(i, 'D4WN AND ALL PLUGINS INSIDE. FREE.', 104, 800, 74, t - 2.5 * b); slam(i, 'WINDOWS, MAC AND LINUX', 104, 910, 56, t - 3 * b, CY); return i
CUTS = [(0, s_open), (4, s_studio), (8, q1), (10, s_idea), (20, q2), (22, s_keys), (28, q3), (30, s_beat), (36, q4), (38, s_voice), (46, q5), (48, s_master), (54, q6), (56, s_live), (62, s_more), (66, s_free), (70, q_portal), (72, s_shelf), (76, s_install), (81, s_update), (86, s_end)]
SECONDS = 94 * b
def draw(t):
    n, (c, f) = [x for x in enumerate(CUTS) if x[1][0] * b <= t + 1e-6][-1]; q = max(0, t - c * b); i = f(q); pulse = math.exp(-9 * ((t / b) % 1) * b)
    i = punch(i, 1 + .014 * pulse + (.10 * (1 - ease(q / .2)) if n else 0))
    if n and q < .12: i = glitch(i, 1 - q / .12, int(t * 1000)); i = cv2.addWeighted(i, 1, np.full_like(i, 255), .28 * (1 - q / .12), 0)
    left = (CUTS[n + 1][0] * b if n + 1 < len(CUTS) else 1e9) - t
    if left < .07: i = glitch(i, .55, int(t * 1000))
    if t < .25: i = cv2.convertScaleAbs(i, alpha=t / .25)
    if t > SECONDS - .35: i = cv2.convertScaleAbs(i, alpha=max(0, (SECONDS - t) / .35))
    return i
