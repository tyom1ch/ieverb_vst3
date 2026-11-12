"""Builds Assets/Banners/*.png and Assets/Icons/*.png.

    python -I tools/extract_assets.py

Sources (Assets/source):
  mockup.png       - interface reference (1536 x 1024); design coordinates = its pixels
  banner_grid.png  - six algorithm banners (Room, Hall, Plate, Vintage, Shimmer, Infinite)

Ambient and Experimental have no reference art: PLACEHOLDER banners are drawn
procedurally in the same style (clearly listed as missing assets in README).
"""
import math
import os
import random
import sys
from collections import deque
from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "Assets", "source")
BANNERS = os.path.join(ROOT, "Assets", "Banners")
ICONS = os.path.join(ROOT, "Assets", "Icons")
FONTS = os.path.join(os.environ.get("WINDIR", r"C:\Windows"), "Fonts")

# Banner grid cells (detected separators: rows 12-234 / 248-470 / 484-709, cols 11-1079 / 1093-2161).
GRID = {
    "room":     (11, 12, 1080, 235),
    "hall":     (1093, 12, 2162, 235),
    "plate":    (11, 248, 1080, 471),
    "vintage":  (1093, 248, 2162, 471),
    "shimmer":  (11, 484, 1080, 710),
    "infinite": (1093, 484, 2162, 710),
}

# Icons cut from the mockup: name -> (x0, y0, x1, y1, mode). "key" removes the flat background.
ICON_CROPS = {
    "back":       (36, 110, 86, 162, "key"),
    "forward":    (201, 110, 251, 162, "key"),
    "stop":       (380, 103, 431, 151, "key"),
    "refresh":    (496, 100, 547, 151, "key"),
    "home":       (614, 99, 669, 151, "key"),
    "search":     (741, 99, 799, 153, "key"),
    "favorites":  (872, 99, 929, 153, "key"),
    "history":    (1004, 101, 1060, 153, "key"),
    "mail":       (1134, 99, 1186, 152, "key"),
    "ie_small":   (141, 194, 178, 231, "key"),
    "ie_title":   (8, 8, 48, 48, "key"),
    "go":         (1305, 192, 1346, 233, "key"),
    "throbber":   (1462, 56, 1520, 98, "key"),
    "folder":     (50, 451, 84, 480, "key"),
    "star":       (36, 734, 70, 768, "key"),
    "globe_small": (14, 976, 50, 1012, "key"),
    "header":     (12, 240, 1525, 386, "rect"),
    "globe":      (22, 885, 298, 966, "rect"),
}


def dist2(a, b):
    return sum((int(a[i]) - int(b[i])) ** 2 for i in range(3))


def key_out(img, tol=30, soft=24):
    w, h = img.size
    px = img.load()
    border = [px[x, 0] for x in range(w)] + [px[x, h - 1] for x in range(w)] + \
             [px[0, y] for y in range(h)] + [px[w - 1, y] for y in range(h)]
    t2 = tol * tol
    alpha = [[255] * w for _ in range(h)]
    seen = [[False] * w for _ in range(h)]
    q = deque()
    for x in range(w):
        q.append((x, 0, px[x, 0])); q.append((x, h - 1, px[x, h - 1]))
    for y in range(h):
        q.append((0, y, px[0, y])); q.append((w - 1, y, px[w - 1, y]))
    # Flood fill with a *local* reference colour: copes with gradient backgrounds.
    while q:
        x, y, ref = q.popleft()
        if x < 0 or y < 0 or x >= w or y >= h or seen[y][x]:
            continue
        if dist2(px[x, y], ref) > t2:
            continue
        seen[y][x] = True
        alpha[y][x] = 0
        c = px[x, y]
        q.extend(((x + 1, y, c), (x - 1, y, c), (x, y + 1, c), (x, y - 1, c)))
    out = Image.new("RGBA", (w, h))
    op = out.load()
    for y in range(h):
        for x in range(w):
            r, g, b = px[x, y][:3]
            a = alpha[y][x]
            if a == 255:
                n = [px[x + dx, y + dy] for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))
                     if 0 <= x + dx < w and 0 <= y + dy < h and alpha[y + dy][x + dx] == 0]
                if n:
                    d = min(dist2((r, g, b), c) for c in n) ** 0.5
                    a = int(max(0.0, min(1.0, (d - tol * 0.5) / (tol * 0.5 + soft))) * 255)
            op[x, y] = (r, g, b, a)
    box = out.getchannel("A").getbbox()
    return out.crop(box) if box else out


def font(name, size):
    return ImageFont.truetype(os.path.join(FONTS, name), size)


def banner_text(img, title, lines):
    """Title in white italic serif + description in white sans over a dark gradient."""
    w, h = img.size
    shade = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    sd = ImageDraw.Draw(shade)
    for x in range(int(w * 0.5)):
        a = int(170 * (1 - x / (w * 0.5)) ** 1.3)
        sd.line([(x, 0), (x, h)], fill=(8, 10, 40, a))
    img.alpha_composite(shade)
    d = ImageDraw.Draw(img)
    tf = font("georgiaz.ttf", 64)
    df = font("tahoma.ttf", 25)
    x0 = 52
    d.text((x0 + 3, 28 + 3), title, font=tf, fill=(0, 0, 20, 200))
    d.text((x0, 28), title, font=tf, fill=(255, 255, 255, 255))
    y = 112
    for line in lines:
        d.text((x0 + 2, y + 2), line, font=df, fill=(0, 0, 20, 200))
        d.text((x0, y), line, font=df, fill=(255, 255, 255, 255))
        y += 30


def placeholder_ambient(w, h):
    rnd = random.Random(6)
    img = Image.new("RGBA", (w, h))
    d = ImageDraw.Draw(img)
    for y in range(h):
        t = y / h
        d.line([(0, y), (w, y)], fill=(int(20 + 40 * t), int(18 + 30 * t), int(70 + 80 * t), 255))
    # Aurora ribbons
    glow = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    gd = ImageDraw.Draw(glow)
    for band, col in ((0.35, (120, 220, 255)), (0.5, (170, 120, 255)), (0.62, (90, 255, 200))):
        pts = []
        for x in range(0, w + 20, 20):
            y = h * band + 22 * math.sin(x / 140.0 + band * 9) + 12 * math.sin(x / 47.0)
            pts.append((x, y))
        gd.line(pts, fill=col + (150,), width=26)
    glow = glow.filter(ImageFilter.GaussianBlur(18))
    img.alpha_composite(glow)
    for _ in range(160):
        x, y = rnd.randrange(w), rnd.randrange(int(h * 0.7))
        v = rnd.randrange(150, 255)
        d.point((x, y), fill=(v, v, 255, 255))
    # Hills silhouette
    pts = [(0, h)]
    for x in range(0, w + 10, 10):
        pts.append((x, h * 0.78 + 18 * math.sin(x / 90.0) + 10 * math.sin(x / 31.0)))
    pts.append((w, h))
    d.polygon(pts, fill=(14, 12, 40, 255))
    return img


def placeholder_experimental(w, h):
    rnd = random.Random(404)
    img = Image.new("RGBA", (w, h), (12, 10, 40, 255))
    d = ImageDraw.Draw(img)
    for x in range(0, w, 24):
        d.line([(x, 0), (x, h)], fill=(60, 50, 150, 255))
    for y in range(0, h, 24):
        d.line([(0, y), (w, y)], fill=(60, 50, 150, 255))
    for _ in range(70):
        bw, bh = rnd.randrange(20, 160), rnd.randrange(4, 26)
        x, y = rnd.randrange(int(w * 0.3), w), rnd.randrange(h)
        col = rnd.choice([(120, 80, 255), (60, 200, 255), (255, 80, 200), (200, 200, 255)])
        d.rectangle([x, y, x + bw, y + bh], fill=col + (rnd.randrange(90, 220),))
    # Chromatic split and scanlines
    r, g, b, a = img.split()
    img = Image.merge("RGBA", (r.transform(img.size, Image.AFFINE, (1, 0, 6, 0, 1, 0)), g,
                               b.transform(img.size, Image.AFFINE, (1, 0, -6, 0, 1, 0)), a))
    d = ImageDraw.Draw(img)
    for y in range(0, h, 3):
        d.line([(0, y), (w, y)], fill=(0, 0, 0, 60))
    return img


def main():
    os.makedirs(BANNERS, exist_ok=True)
    os.makedirs(ICONS, exist_ok=True)
    grid = Image.open(os.path.join(SRC, "banner_grid.png")).convert("RGBA")
    size = None
    for name, box in GRID.items():
        b = grid.crop(box)
        b.save(os.path.join(BANNERS, name + ".png"))
        size = b.size
        print("banner", name, b.size)
    w, h = size
    a = placeholder_ambient(w, h)
    banner_text(a, "Ambient", ["Drifting echoes and slow, wide", "atmospheric space.", "(placeholder art)"])
    a.save(os.path.join(BANNERS, "ambient.png"))
    e = placeholder_experimental(w, h)
    banner_text(e, "Experimental", ["Reverse swells, granular reflections", "and unstable digital spaces.", "(placeholder art)"])
    e.save(os.path.join(BANNERS, "experimental.png"))
    print("placeholders ambient, experimental", (w, h))

    mock = Image.open(os.path.join(SRC, "mockup.png")).convert("RGB")
    for name, (x0, y0, x1, y1, mode) in ICON_CROPS.items():
        c = mock.crop((x0, y0, x1, y1))
        res = key_out(c) if mode == "key" else c.convert("RGBA")
        res.save(os.path.join(ICONS, name + ".png"))
        print("icon", name, res.size)


if __name__ == "__main__":
    sys.exit(main())
