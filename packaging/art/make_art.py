"""Renders the installer artwork (icon, welcome and header bitmaps) from the plug-in's own fonts
and colours. Run: python3 packaging/art/make_art.py  (needs Pillow). Output: packaging/windows/."""
import colorsys
import math
import os

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..'))
OUT = os.path.join(ROOT, 'packaging', 'windows')
FONT_BOLD = os.path.join(ROOT, 'Resources', 'Fonts', 'ChakraPetch-Bold.ttf')
FONT_SEMI = os.path.join(ROOT, 'Resources', 'Fonts', 'Oxanium-SemiBold.ttf')

BG = (12, 15, 20)
S = 8  # shapes are drawn this much larger and scaled down: smooth edges, lines thinner than a pixel


def rainbow(t):
    """The plug-in's rainbow (AudioColorView::rainbow): red, orange, yellow, green, cyan, blue, violet, magenta."""
    t = max(0.0, min(1.0, t))
    return tuple(int(round(255 * c)) for c in colorsys.hsv_to_rgb(0.86 * t, 0.9, 1.0))


def rainbow_image(w, h, x0, x1):
    row = Image.new('RGB', (w, 1))
    row.putdata([rainbow((x - x0) / max(1.0, x1 - x0)) for x in range(w)])
    return row.resize((w, h))


def spaced(font, text, extra):
    """x of every letter, and the width of the whole, with 'extra' between the letters"""
    xs, x = [], 0.0
    for c in text:
        xs.append(x)
        x += font.getlength(c) + extra
    return xs, x - extra


def edged(size, draw_shape, weight, line, x0, x1):
    """A white shape with a thin rainbow line around it, as the plug-in draws its name. draw_shape (draw, grow)
    draws the shape in white, 'grow' larger on every side."""
    outer, inner = Image.new('L', size, 0), Image.new('L', size, 0)
    draw_shape(ImageDraw.Draw(outer), weight + line)
    draw_shape(ImageDraw.Draw(inner), weight)
    img = Image.new('RGBA', size, (0, 0, 0, 0))
    img.paste(rainbow_image(size[0], size[1], x0, x1), (0, 0), outer)
    img.paste((255, 255, 255, 255), (0, 0), inner)
    return img


def logo(width, bar_left):
    """AUDIOCOLOR over UTILITYZER and the bar under them. width: of the name, in pixels; bar_left: how far the bar
    starts to the left of it. Returns the picture and the place of the name's top left corner in it."""
    name, sub = 'AUDIOCOLOR', 'UTILITYZER'
    px = 10 * S
    while True:  # the size of the letters that gives this width
        big = ImageFont.truetype(FONT_BOLD, px)
        xs, w = spaced(big, name, 0.13 * px)
        if w >= width * S:
            break
        px += 1
    small = ImageFont.truetype(FONT_BOLD, int(0.52 * px))
    plain = spaced(small, sub, 0.0)[1]
    sub_xs, _ = spaced(small, sub, (w - plain) / (len(sub) - 1))

    left, top = (bar_left + 2) * S, 2 * S
    size = (int(left + w + 14 * S), int(top + 2.1 * px))
    base_big, base_small, low = top + 0.75 * px, top + 1.39 * px, top + 1.78 * px

    def letters(font, places, text, baseline):
        def draw(d, grow):
            for x, c in zip(places, text):
                d.text((left + x, baseline), c, font=font, fill=255, anchor='ls', stroke_width=int(round(grow)), stroke_fill=255)
        return draw

    def bar(d, grow):
        t, up, r = 0.035 * px + grow, 0.2 * px, left + w + 8 * S
        a, b = r - 1.35 * px, r - 1.35 * px + up
        d.polygon([(0, low - t), (a, low - t), (b, low - up - t), (r + grow, low - up - t),
                   (r + grow, low - up + t), (b + 0.4 * t, low - up + t), (a + 0.4 * t, low + t), (0, low + t)], fill=255)

    img = Image.new('RGBA', size, (0, 0, 0, 0))
    line = max(0.6 * S, 0.036 * px)  # (thinner than that, it would vanish in a bitmap this small)
    for shape, weight, x1 in ((letters(big, xs, name, base_big), 0.012 * px, left + w),
                              (letters(small, sub_xs, sub, base_small), 0.014 * px, left + w), (bar, 0.0, left + w + 8 * S)):
        img.alpha_composite(edged(size, shape, weight, line, left if x1 == left + w else 0, x1))
    img = img.resize((size[0] // S, size[1] // S), Image.LANCZOS)
    return img, (bar_left + 2, 2)


def paste_logo(base, x, y, width):
    img, (dx, dy) = logo(width, x)
    layer = Image.new('RGBA', base.size, (0, 0, 0, 0))
    layer.paste(img, (x - dx, y - dy))
    return Image.alpha_composite(base.convert('RGBA'), layer).convert('RGB')


def icon_frame(size):
    s = size * S
    r = s // 6
    mask, ring = Image.new('L', (s, s), 0), max(S, s // 26)
    ImageDraw.Draw(mask).rounded_rectangle([0, 0, s - 1, s - 1], radius=r, fill=255)
    img = Image.new('RGBA', (s, s), (0, 0, 0, 0))
    img.paste(rainbow_image(s, s, 0, s), (0, 0), mask)
    inside = Image.new('L', (s, s), 0)
    ImageDraw.Draw(inside).rounded_rectangle([ring, ring, s - 1 - ring, s - 1 - ring], radius=r - ring, fill=255)
    img.paste(BG + (255,), (0, 0), inside)
    font = ImageFont.truetype(FONT_BOLD, int(s * 0.74))
    box = font.getbbox('U')
    at = ((s - box[0] - box[2]) / 2, (s - box[1] - box[3]) / 2)

    def letter(d, grow):
        d.text(at, 'U', font=font, fill=255, stroke_width=int(round(grow)), stroke_fill=255)
    img.alpha_composite(edged((s, s), letter, 0.0, max(0.8 * S, s / 34), at[0] + box[0], at[0] + box[2]))
    return img.resize((size, size), Image.LANCZOS)


def make_icon():
    sizes = [256, 128, 64, 48, 32, 24, 16]
    frames = [icon_frame(s) for s in sizes]
    frames[0].save(os.path.join(OUT, 'UTILITYZER.ico'), sizes=[(s, s) for s in sizes], append_images=frames[1:])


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
    # a spectrum-like curve near the bottom, in the rainbow
    curve = Image.new('L', (w * S, h * S), 0)
    pts = []
    for x in range(0, w * S + S, S):
        t = x / (w * S)
        pts.append((x, S * (h - 70 - 40 * math.exp(-((t - 0.18) ** 2) / 0.01) - 12 * math.sin(t * 19) * (1 - t) - 8 * t)))
    ImageDraw.Draw(curve).line(pts, fill=255, width=2 * S, joint='curve')
    img.paste(rainbow_image(w, h, 0, w), (0, 0), curve.resize((w, h), Image.LANCZOS))
    img = paste_logo(img, 14, 36, 126)
    d = ImageDraw.Draw(img)
    font = ImageFont.truetype(FONT_SEMI, 11)
    d.text((14, 92), 'master-bus analyzer', font=font, fill=(140, 152, 168))
    d.text((14, 107), 'and utility', font=font, fill=(140, 152, 168))
    img.save(os.path.join(OUT, 'welcome.bmp'))


def make_header():
    # MUI2 header image: 150 x 57
    img = paste_logo(Image.new('RGB', (150, 57), BG), 12, 13, 112)
    img.save(os.path.join(OUT, 'header.bmp'))


if __name__ == '__main__':
    os.makedirs(OUT, exist_ok=True)
    make_icon()
    make_welcome()
    make_header()
    print('written to', OUT)
