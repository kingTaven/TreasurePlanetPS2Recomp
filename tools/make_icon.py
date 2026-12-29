"""Draws the program's icon, assets/icon.ico: a ringed planet and a solar sail. Our own drawing, nothing of it comes from the game.
python tools/make_icon.py   (needs Pillow)"""
import math
import pathlib
from PIL import Image, ImageDraw, ImageFilter

S = 1024


def curve(a, b, c, n=40):  # a bent line from a to c, pulled toward b
    return [((1 - t) ** 2 * a[0] + 2 * t * (1 - t) * b[0] + t * t * c[0], (1 - t) ** 2 * a[1] + 2 * t * (1 - t) * b[1] + t * t * c[1]) for t in (i / n for i in range(n + 1))]


def ring(size, part):  # the front or the back half of the ring, tilted
    im = Image.new('RGBA', (S, S)); d = ImageDraw.Draw(im); w, h = 470, 150
    box = (S // 2 - w, S // 2 - h, S // 2 + w, S // 2 + h)
    d.arc(box, *((0, 180) if part == 'front' else (180, 360)), fill=(126, 232, 214, 255), width=size)
    return im.rotate(18, resample=Image.BICUBIC, center=(S // 2, S // 2)).transform((S, S), Image.AFFINE, (1, 0, 0, 0, 1, -70))


def draw():
    im = Image.new('RGBA', (S, S)); d = ImageDraw.Draw(im)
    d.rounded_rectangle((24, 24, S - 24, S - 24), 210, fill=(18, 24, 58, 255))
    for x, y, r in ((190, 230, 13), (330, 130, 8), (850, 700, 12), (760, 860, 9), (150, 760, 8), (880, 420, 7)):
        d.ellipse((x - r, y - r, x + r, y + r), fill=(235, 240, 255, 255))
    im.alpha_composite(ring(46, 'back'))
    ball = Image.new('RGBA', (S, S)); b = ImageDraw.Draw(ball); cx, cy, r = S // 2, S // 2 + 70, 250
    for i in range(r, 0, -2):  # lit from the upper left
        t = 1 - i / r; o = (r - i) * 0.35
        b.ellipse((cx - i - o, cy - i - o, cx + i - o, cy + i - o), fill=(int(176 + 74 * t), int(74 + 96 * t), int(34 + 40 * t), 255))
    im.alpha_composite(ball); im.alpha_composite(ring(46, 'front'))
    sail = Image.new('RGBA', (S, S)); d = ImageDraw.Draw(sail)
    mast, tip, foot = (640, 640), (600, 96), (890, 560)
    d.polygon(curve(tip, (930, 230), foot) + curve(foot, (760, 520), mast) + [tip], fill=(226, 52, 96, 255))
    for k in (0.33, 0.66):
        a = (tip[0] + (mast[0] - tip[0]) * k, tip[1] + (mast[1] - tip[1]) * k); e = curve(tip, (930, 230), foot)[int(40 * (k + 0.12))]
        d.line([a, e], fill=(255, 176, 120, 255), width=16)
    d.line([tip, mast], fill=(255, 226, 170, 255), width=26)
    d.line(curve((520, 700), (690, 690), (860, 610)), fill=(255, 226, 170, 255), width=34, joint='curve')
    shadow = Image.new('RGBA', (S, S), (6, 8, 26, 255)); shadow.putalpha(sail.getchannel('A').filter(ImageFilter.GaussianBlur(16)).point(lambda v: v * 3 // 5))
    im.alpha_composite(shadow); im.alpha_composite(sail)
    return im


if __name__ == '__main__':
    out = pathlib.Path(__file__).parents[1] / 'assets' / 'icon.ico'; big = draw()
    sizes = [16, 20, 24, 32, 40, 48, 64, 128, 256]; ims = [big.resize((n, n), Image.LANCZOS) for n in sizes]
    ims[-1].save(out, sizes=[(n, n) for n in sizes], append_images=ims[:-1]); print(out, out.stat().st_size, 'bytes')
