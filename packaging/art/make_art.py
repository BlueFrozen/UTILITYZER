"""Renders the installer artwork (icon, welcome and header bitmaps) from the plug-in's own fonts
and colours. Run: python3 packaging/art/make_art.py  (needs Pillow). Output: packaging/windows/."""
import os
from PIL import Image, ImageDraw, ImageFont, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..'))
OUT = os.path.join(ROOT, 'packaging', 'windows')
FONT_BOLD = os.path.join(ROOT, 'Resources', 'Fonts', 'ChakraPetch-Bold.ttf')
FONT_SEMI = os.path.join(ROOT, 'Resources', 'Fonts', 'Oxanium-SemiBold.ttf')

BG = (12, 15, 20)
PANEL = (21, 26, 34)
# the AudioColor gradient: red = bass ... green = treble
STOPS = [(0.0, (255, 59, 48)), (0.3, (255, 149, 0)), (0.55, (255, 214, 10)), (0.78, (163, 230, 53)), (1.0, (48, 209, 88))]

def gradient_colour(t):
    t = max(0.0, min(1.0, t))
    for (a, ca), (b, cb) in zip(STOPS, STOPS[1:]):
        if t <= b:
            u = (t - a) / (b - a)
            return tuple(int(ca[i] + (cb[i] - ca[i]) * u) for i in range(3))
    return STOPS[-1][1]

def gradient_image(w, h):
    img = Image.new('RGB', (w, h))
    px = img.load()
    for x in range(w):
        c = gradient_colour(x / max(1, w - 1))
        for y in range(h):
            px[x, y] = c
    return img

def icon_frame(size):
    s = size
    img = Image.new('RGBA', (s, s), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    r = max(2, s // 6)
    d.rounded_rectangle([0, 0, s - 1, s - 1], radius=r, fill=BG + (255,))
    # rainbow ring
    ring = max(1, s // 14)
    mask = Image.new('L', (s, s), 0)
    md = ImageDraw.Draw(mask)
    md.rounded_rectangle([0, 0, s - 1, s - 1], radius=r, fill=255)
    md.rounded_rectangle([ring, ring, s - 1 - ring, s - 1 - ring], radius=max(1, r - ring), fill=0)
    img.paste(gradient_image(s, s), (0, 0), mask)
    # a bold U with the gradient
    font = ImageFont.truetype(FONT_BOLD, int(s * 0.72))
    tm = Image.new('L', (s, s), 0)
    td = ImageDraw.Draw(tm)
    bbox = td.textbbox((0, 0), 'U', font=font)
    tw, th = bbox[2] - bbox[0], bbox[3] - bbox[1]
    td.text(((s - tw) / 2 - bbox[0], (s - th) / 2 - bbox[1]), 'U', font=font, fill=255)
    img.paste(gradient_image(s, s), (0, 0), tm)
    return img

def make_icon():
    sizes = [256, 128, 64, 48, 32, 24, 16]
    frames = [icon_frame(s) for s in sizes]
    frames[0].save(os.path.join(OUT, 'UTILITYZER.ico'), sizes=[(s, s) for s in sizes], append_images=frames[1:])

def logo(draw, x, y, w, big, small):
    """AUDIOCOLOR over UTILITYZER, white letters outlined in the gradient (as in the plug-in)."""
    fb = ImageFont.truetype(FONT_BOLD, big)
    fs = ImageFont.truetype(FONT_SEMI, small)
    return fb, fs

def text_with_gradient_outline(base, xy, text, font, stroke):
    w, h = base.size
    mask = Image.new('L', (w, h), 0)
    ImageDraw.Draw(mask).text(xy, text, font=font, fill=255, stroke_width=stroke, stroke_fill=255)
    base.paste(gradient_image(w, h), (0, 0), mask)
    ImageDraw.Draw(base).text(xy, text, font=font, fill=(245, 247, 250))

def make_welcome():
    # MUI2 welcome / finish page: 164 x 314
    w, h = 164, 314
    img = Image.new('RGB', (w, h), BG)
    d = ImageDraw.Draw(img)
    # faint grid like the analyser
    for gx in range(0, w, 16):
        d.line([(gx, 0), (gx, h)], fill=(18, 23, 30))
    for gy in range(0, h, 16):
        d.line([(0, gy), (w, gy)], fill=(18, 23, 30))
    # a spectrum-like curve in the gradient near the bottom
    import math
    pts = []
    for x in range(w):
        t = x / (w - 1)
        y = h - 70 - 40 * math.exp(-((t - 0.18) ** 2) / 0.01) - 12 * math.sin(t * 19) * (1 - t) - 8 * t
        pts.append((x, y))
    for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
        d.line([(x0, y0), (x1, y1)], fill=gradient_colour(x0 / (w - 1)), width=2)
    fb = ImageFont.truetype(FONT_BOLD, 22)
    fs = ImageFont.truetype(FONT_SEMI, 15)
    text_with_gradient_outline(img, (12, 34), 'AUDIOCOLOR', fb, 2)
    d = ImageDraw.Draw(img)
    d.text((14, 64), 'U T I L I T Y Z E R', font=fs, fill=(200, 210, 222))
    d.line([(12, 92), (w - 12, 92)], fill=(40, 48, 60))
    d.text((14, 100), 'master-bus analyzer', font=ImageFont.truetype(FONT_SEMI, 11), fill=(140, 152, 168))
    d.text((14, 115), 'and utility', font=ImageFont.truetype(FONT_SEMI, 11), fill=(140, 152, 168))
    img.save(os.path.join(OUT, 'welcome.bmp'))

def make_header():
    # MUI2 header image: 150 x 57
    w, h = 150, 57
    img = Image.new('RGB', (w, h), (255, 255, 255))
    d = ImageDraw.Draw(img)
    d.rectangle([0, 0, w, h], fill=BG)
    fb = ImageFont.truetype(FONT_BOLD, 17)
    fs = ImageFont.truetype(FONT_SEMI, 11)
    text_with_gradient_outline(img, (10, 9), 'AUDIOCOLOR', fb, 2)
    ImageDraw.Draw(img).text((11, 33), 'U T I L I T Y Z E R', font=fs, fill=(200, 210, 222))
    img.save(os.path.join(OUT, 'header.bmp'))

if __name__ == '__main__':
    os.makedirs(OUT, exist_ok=True)
    make_icon()
    make_welcome()
    make_header()
    print('written to', OUT)
