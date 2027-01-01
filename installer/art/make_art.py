"""Draws the installer's icon and background pictures. Needs Pillow and numpy.
   python make_art.py <folder with the in-game pictures> <Cinzel variable font>"""
import sys, pathlib
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont, ImageEnhance
SRC, FONT = pathlib.Path(sys.argv[1]), sys.argv[2]
OUT = pathlib.Path(__file__).parent
W, H = 1194, 864            # twice Setup's 497:360 window shape
DARK = np.array([13, 15, 20], float)

def sword(n):
    """The mark: a blade of light, point up, on a transparent square."""
    s = 4; N = n * s
    def poly(pts, fill):
        ImageDraw.Draw(im).polygon([(x * N, y * N) for x, y in pts], fill=fill)
    im = Image.new('RGBA', (N, N)); c = .5; w = .055
    poly([(c, .05), (c + w, .15), (c + w * .85, .66), (c - w * .85, .66), (c - w, .15)], (255, 246, 220, 255))
    poly([(c, .05), (c + w, .15), (c + w * .85, .66), (c, .66)], (255, 205, 120, 255))
    poly([(.27, .655), (.73, .655), (.70, .715), (.30, .715)], (214, 164, 84, 255))
    poly([(.27, .655), (.73, .655), (.72, .68), (.28, .68)], (255, 224, 160, 255))
    poly([(c - .034, .715), (c + .034, .715), (c + .028, .875), (c - .028, .875)], (110, 70, 42, 255))
    ImageDraw.Draw(im).ellipse([(c - .052) * N, .865 * N, (c + .052) * N, .969 * N], fill=(232, 184, 100, 255))
    return im.resize((n, n), Image.LANCZOS)

def glow(layer, radius, colour, gain):
    a = layer.getchannel('A').filter(ImageFilter.GaussianBlur(radius)).point(lambda v: min(255, int(v * gain)))
    g = Image.new('RGBA', layer.size, colour + (0,)); g.putalpha(a); return g

def icon():
    n = 512; im = Image.new('RGBA', (n, n)); y, x = np.mgrid[0:n, 0:n] / n
    d = np.hypot(x - .5, y - .36)
    k = np.clip(1 - d / .75, 0, 1)[..., None] ** 1.6
    rgb = np.array([12, 16, 26]) * (1 - k) + np.array([64, 74, 104]) * k
    face = Image.fromarray(np.dstack([rgb, np.full((n, n), 255)]).astype('uint8'), 'RGBA')
    m = Image.new('L', (n * 2, n * 2)); ImageDraw.Draw(m).rounded_rectangle([12, 12, 2 * n - 13, 2 * n - 13], 200, fill=255)
    im.paste(face, (0, 0), m.resize((n, n), Image.LANCZOS))
    ring = Image.new('RGBA', (n * 2, n * 2)); ImageDraw.Draw(ring).rounded_rectangle([20, 20, 2 * n - 21, 2 * n - 21], 192, outline=(196, 152, 82, 255), width=14)
    im.alpha_composite(ring.resize((n, n), Image.LANCZOS))
    s = Image.new('RGBA', (n, n)); s.alpha_composite(sword(470), (21, 21))
    for r, g in ((60, 1.5), (18, .9)): im.alpha_composite(glow(s, r, (255, 190, 90), g))
    im.alpha_composite(s); im.save(OUT / 'mark.png')
    im.save(OUT / 'LightBlade.ico', sizes=[(k, k) for k in (16, 20, 24, 32, 40, 48, 64, 128, 256)])

def wordmark(width):
    f = ImageFont.truetype(FONT, 200); f.set_variation_by_axes([600]); text, x, gap = 'LIGHT BLADE', 40, 22
    im = Image.new('L', (2200, 300)); d = ImageDraw.Draw(im)
    for ch in text: d.text((x, 30), ch, font=f, fill=255); x += d.textlength(ch, font=f) + gap
    im = im.crop(im.getbbox()); h = np.linspace(0, 1, im.height)[:, None, None]
    col = np.array([255, 250, 236]) * (1 - h) + np.array([240, 196, 122]) * h
    a = Image.fromarray(np.broadcast_to(col, (im.height, im.width, 3)).astype('uint8')).convert('RGBA'); a.putalpha(im)
    return a.resize((width, round(width * im.height / im.width)), Image.LANCZOS)

def back(name, out, zoom=1.0, cx=.5, top=0.0, light=1.0, title=True):
    im = Image.open(SRC / name).convert('RGB'); h = round(W * zoom * im.height / im.width)
    im = im.resize((round(W * zoom), h), Image.LANCZOS)
    left = round((im.width - W) * cx); im = im.crop((left, round(top * h), left + W, round(top * h) + H))
    im = ImageEnhance.Color(ImageEnhance.Brightness(im).enhance(light)).enhance(1.08)
    a = np.asarray(im, float); y = np.linspace(0, 1, H)[:, None, None]
    # The picture melts into a dark lower panel, where Setup's words and buttons are.
    k = np.clip((y - .34) / .24, 0, 1); k = k * k * (3 - 2 * k)
    a = a * (1 - k) + DARK * k
    if title: a *= 1 - .42 * np.exp(-((y - .15) / .13) ** 2)
    im = Image.fromarray(a.clip(0, 255).astype('uint8')).convert('RGBA')
    if title:
        w = wordmark(620); layer = Image.new('RGBA', im.size); layer.alpha_composite(w, ((W - w.width) // 2, 92))
        im.alpha_composite(glow(layer, 26, (255, 176, 80), .8)); im.alpha_composite(glow(layer, 5, (0, 0, 0), .8)); im.alpha_composite(layer)
        ImageDraw.Draw(im).line([(W * .36, 176), (W * .64, 176)], fill=(226, 184, 112, 255), width=2)
    im.convert('RGB').quantize(256, dither=Image.Dither.FLOYDSTEINBERG).save(OUT / out, optimize=True)

icon()
back('PicValeSunset.jpg', 'back-sunset.png', 1.12, .45)
back('PicLanternNight.jpg', 'back-gate.png', 1.12, .5, light=1.5)
back('PicRiverStreet.jpg', 'back-street.png', 1.12, .5)
back('PicMoorNight.jpg', 'back-moor.png', 1.12, .5, light=1.6)
back('PicWoodHeartDay.jpg', 'back-forest.png', 1.12, .5, light=1.25)
