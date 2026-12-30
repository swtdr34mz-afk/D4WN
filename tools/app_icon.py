#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""The program icon: the D and the neon 4 of the start screen (src/ui/StartPicture.h) on the dark tile. Writes resources/d4wn-icon.png (Mac, Linux)
and resources/d4wn.ico (Windows, every size drawn for itself: small ones get thicker strokes and no fine lines).

    pip install cairosvg pillow && python3 tools/app_icon.py [--sheet preview.png]
"""
import io, os, sys
import cairosvg
from PIL import Image, ImageChops, ImageFilter

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "resources")
SIZES = [16, 20, 24, 32, 40, 48, 64, 96, 128, 256]
D = "M-14 12H86L112 38V66L86 92H12V30"      # as in StartPicture::strokes
FOUR = "M76 100V4L12 72H112"


def look(n):
    """what a size can show: how wide the letters stand, how thick, which details"""
    if n <= 24: return dict(wide=0.97, tall=1.42, d=27, tube=20, glow=0.30, fine=0, ghost=0, r=0.17)
    if n <= 48: return dict(wide=0.94, tall=1.32, d=25, tube=17.5, glow=0.50, fine=0, ghost=4, r=0.19)
    if n <= 96: return dict(wide=0.93, tall=1.28, d=24, tube=16.5, glow=0.60, fine=0, ghost=4, r=0.20)
    if n <= 256: return dict(wide=0.92, tall=1.25, d=24, tube=15.5, glow=0.65, fine=8.7, ghost=4, r=0.20)
    return dict(wide=0.92, tall=1.25, d=24, tube=15, glow=0.65, fine=5.2, ghost=4, r=0.20)


def render(n):
    k = look(n); px = max(1024, n * 4)

    def draw(body, defs=""):
        svg = f'<svg xmlns="http://www.w3.org/2000/svg" width="{px}" height="{px}" viewBox="0 0 1024 1024"><defs>{defs}</defs>{body}</svg>'
        return Image.open(io.BytesIO(cairosvg.svg2png(bytestring=svg.encode(), output_width=px, output_height=px))).convert("RGBA")

    # the 4: as tall as the D from edge to edge, its corner under the D's shoulder
    t = k["tube"]; s = (104 - t) / 96.0; gap = 11 if n > 24 else 12
    top = t / 2 - 4 * s; left = 124 + gap + t / 2 - 12 * s - 5
    four = f'translate({left:.2f} {top:.2f}) scale({s * 1.02:.4f} {s:.4f})'
    right = left + 112 * s * 1.02 + t / 2
    skew = 0.17633; x0, x1 = -14 - 104 * skew, right - 0.1 * 104 * skew
    scale = 1024 * 0.94 * k["wide"] / (x1 - x0)
    place = f'translate({512 - scale * (x0 + x1) / 2:.2f} {512 - scale * k["tall"] * 52:.2f}) scale({scale:.4f} {scale * k["tall"]:.4f}) matrix(1 0 {-skew} 1 0 0)'

    def d(color, dx=0, extra=""): return f'<g transform="{place}"><path transform="translate({dx} 0)" d="{D}" fill="none" stroke="{color}" stroke-width="{k["d"]}" stroke-miterlimit="4" {extra}/></g>'
    def f(color, w): return f'<g transform="{place}"><path transform="{four}" d="{FOUR}" fill="none" stroke="{color}" stroke-width="{w / s:.2f}" stroke-linecap="round" stroke-linejoin="round"/></g>'

    r = 1024 * 0.03; w = 1024 - 2 * r; rx = 1024 * k["r"]
    if n <= 48: r = 0; w = 1024
    tile = draw(f'<rect x="{r}" y="{r}" width="{w}" height="{w}" rx="{rx}" fill="url(#t)"/><rect x="{r + 3}" y="{r + 3}" width="{w - 6}" height="{w - 6}" rx="{rx - 3}" fill="none" stroke="#5a6472" stroke-opacity=".75" stroke-width="{max(6, 1024 / n * 0.6):.1f}"/>',
                '<linearGradient id="t" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#0d121b"/><stop offset="1" stop-color="#030507"/></linearGradient>')
    shape = tile.getchannel("A")

    def glow(img, radius, gain):      # light around it: added, not laid over
        a = img.getchannel("A"); black = Image.new("RGB", img.size); black.paste(img.convert("RGB"), mask=a)
        return black.filter(ImageFilter.GaussianBlur(px * radius)).point(lambda v: min(255, int(v * gain)))

    rgb = tile.convert("RGB")
    lightD, lightF = draw(d("#24d8f4")), draw(f("#ff2bd6", t))
    for radius, gain in ((0.045, 1.0), (0.016, 0.9)):
        rgb = ImageChops.add(rgb, glow(lightD, radius, gain * k["glow"])); rgb = ImageChops.add(rgb, glow(lightF, radius, gain * k["glow"] * 1.25))

    def over(img):
        rgb.paste(img.convert("RGB"), mask=img.getchannel("A"))
    if k["ghost"]:                    # the two shadows, their mix shines through the cuts
        over(draw(d("#04707f", -k["ghost"]))); over(draw(d("#5a2f74", k["ghost"])))
    mid = draw(d("#3f79ad")); mask = ImageChops.multiply(draw(d("#fff", -4)).getchannel("A"), draw(d("#fff", 4)).getchannel("A"))
    if k["ghost"]: rgb.paste(mid.convert("RGB"), mask=mask)
    face = draw(d("#b8f9fc")); cut = Image.new("L", face.size, 255)
    if k["fine"]:
        g = f'<g transform="{place}">'
        lines = draw(g + '<rect x="-30" y="48.2" width="180" height="3.6"/><path d="M40 -10L20 120" stroke="#000" stroke-width="3.6"/><rect x="-60" y="-4" width="220" height="7.6"/><rect x="-60" y="100.4" width="220" height="8"/></g>')
        cut = ImageChops.invert(lines.getchannel("A"))
        step = k["fine"]
        scan = draw(g + "".join(f'<rect x="-60" y="{y * step + 1:.2f}" width="220" height="{step * 0.32:.2f}" fill="#0b4650" fill-opacity=".6"/>' for y in range(0, int(104 / step) + 1)) + "</g>")
        base = face.convert("RGB"); base.paste(scan.convert("RGB"), mask=scan.getchannel("A")); a = face.getchannel("A"); face = base.convert("RGBA"); face.putalpha(a)
    rgb.paste(face.convert("RGB"), mask=ImageChops.multiply(face.getchannel("A"), cut))

    for color, part in (("#ff34cf", 1.0), ("#ff96ea", 0.62), ("#fff6fe", 0.34)) if n > 24 else (("#ff45d3", 1.0), ("#ffc4f3", 0.42)):
        over(draw(f(color, t * part)))
    if n >= 128:                      # the glass has its holders and its two black caps
        q = t / 7.4
        over(draw(f'<g transform="{place}"><g transform="{four}"><rect x="{76 - 4.6 * q}" y="{100 + 0.2 * q}" width="{9.2 * q}" height="{4.4 * q}" rx="1.5" fill="#151015"/><rect x="{112 + 0.2 * q}" y="{72 - 4.6 * q}" width="{4.4 * q}" height="{9.2 * q}" rx="1.5" fill="#151015"/>'
                  f'<g fill="#8a8f96" fill-opacity=".8"><rect x="{76 - 3.9 * q}" y="38" width="{7.8 * q}" height="2.6"/><rect x="58" y="{72 - 3.9 * q}" width="2.6" height="{7.8 * q}"/><rect x="93" y="{72 - 3.9 * q}" width="2.6" height="{7.8 * q}"/></g></g></g>'))
    out = rgb.convert("RGBA"); out.putalpha(shape)
    return out.resize((n, n), Image.LANCZOS)


if __name__ == "__main__":
    big = render(1024); small = {n: render(n) for n in SIZES}
    if "--sheet" in sys.argv:
        sheet = Image.new("RGB", (1500, 760), (32, 32, 32)); sheet.paste((238, 238, 238), (860, 380, 1500, 760))
        b = big.resize((700, 700), Image.LANCZOS); sheet.paste(b, (30, 30), b)
        for y in (30, 410):
            x = 890
            for n in (16, 24, 32, 48, 64, 128, 256): 
                sheet.paste(small[n], (x if n < 128 else 890 + (n == 256) * 150, y if n < 128 else y + 80), small[n]); x += n + 18
        for n, x, y in ((16, 1300, 20), (24, 1300, 125)): b = small[n].resize((96, 96) if n == 16 else (192, 192), Image.NEAREST); sheet.paste(b, (x, y), b)
        sheet.save(sys.argv[sys.argv.index("--sheet") + 1]); sys.exit()
    big.save(os.path.join(ROOT, "d4wn-icon.png"), optimize=True)
    small[256].save(os.path.join(ROOT, "d4wn.ico"), sizes=[(n, n) for n in SIZES], append_images=[small[n] for n in SIZES if n != 256])
