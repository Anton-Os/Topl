"""Generates the Topl menu icons that Rasteron's icon set does not cover.

Style matches Rasteron/assets/icons (Streamline line icons): black ink on a
transparent 1024x1024 canvas, 64 px strokes with round caps and joins.
Drawn 4x larger and filtered down for clean antialiasing.

    python gen_icons.py <output dir>
"""
import math, random, sys, os
from PIL import Image, ImageDraw, ImageFilter

OUT = 1024
SS = 4
N = OUT * SS
W = 64 * SS  # stroke width
INK = (0, 0, 0, 255)


def P(x, y):  # icon units (0..1024) to supersampled pixels
    return (x * SS, y * SS)


class Icon:
    def __init__(self):
        self.img = Image.new("RGBA", (N, N), (0, 0, 0, 0))
        self.d = ImageDraw.Draw(self.img)

    def dot(self, x, y, r=32):
        cx, cy = P(x, y)
        rr = r * SS
        self.d.ellipse([cx - rr, cy - rr, cx + rr, cy + rr], fill=INK)

    def line(self, pts, closed=False):
        pts = [P(*p) for p in pts]
        if closed: pts = pts + [pts[0]]
        self.d.line(pts, fill=INK, width=W, joint="curve")
        for p in pts:  # round caps and joins
            self.d.ellipse([p[0] - W / 2, p[1] - W / 2, p[0] + W / 2, p[1] + W / 2], fill=INK)

    def arc(self, cx, cy, rx, ry, a0, a1, steps=96):  # degrees, 0 = +x, clockwise on screen
        pts = []
        for i in range(steps + 1):
            a = math.radians(a0 + (a1 - a0) * i / steps)
            pts.append((cx + rx * math.cos(a), cy + ry * math.sin(a)))
        self.line(pts)

    def ellipse(self, cx, cy, rx, ry):
        self.arc(cx, cy, rx, ry, 0, 360, 192)

    def rect(self, x0, y0, x1, y1, fill=False):
        if fill: self.d.rectangle([*P(x0, y0), *P(x1, y1)], fill=INK)
        else: self.line([(x0, y0), (x1, y0), (x1, y1), (x0, y1)], closed=True)

    def frame(self, r=110):  # rounded square used by the texture icons
        x0, y0, x1, y1 = 64, 64, 960, 960
        self.d.rounded_rectangle([*P(x0, y0), *P(x1, y1)], radius=r * SS, outline=INK, width=W)

    def clip_to_frame(self, layer, inset=96):  # keep a pattern inside the frame
        mask = Image.new("L", (N, N), 0)
        ImageDraw.Draw(mask).rounded_rectangle([*P(inset, inset), *P(OUT - inset, OUT - inset)], radius=70 * SS, fill=255)
        out = Image.new("RGBA", (N, N), (0, 0, 0, 0))
        out.paste(layer, (0, 0), mask)
        self.img.alpha_composite(out)

    def save(self, path):
        self.img.resize((OUT, OUT), Image.LANCZOS).save(path)


def pattern_layer():
    layer = Image.new("RGBA", (N, N), (0, 0, 0, 0))
    return layer, ImageDraw.Draw(layer)


# Meshes

def orb():
    i = Icon()
    i.ellipse(512, 512, 448, 448)
    i.arc(512, 512, 448, 150, 0, 180)  # equator, front half
    i.arc(512, 512, 150, 448, -90, 90)  # meridian, front half
    return i


def torus():
    i = Icon()
    i.ellipse(512, 512, 460, 330)
    smile = [(x, 450 + 150 * (1 - ((x - 512) / 270) ** 2)) for x in range(242, 783, 6)]  # lower lip of the hole
    frown = [(x, 545 - 70 * (1 - ((x - 512) / 180) ** 2)) for x in range(332, 693, 6)]  # upper lip of the hole
    i.line(smile)
    i.line(frown)
    return i


def prism_triangle():
    i = Icon()
    i.line([(80, 940), (580, 940), (330, 500)], closed=True)  # front face
    i.line([(330, 500), (700, 110), (950, 550), (580, 940)])  # ridge, far edge and base
    return i


# Camera

def fov(angle):
    i = Icon()
    i.d.rounded_rectangle([*P(48, 380), *P(300, 644)], radius=48 * SS, outline=INK, width=W)  # camera body
    i.line([(300, 470), (380, 430), (380, 594), (300, 554)])  # lens
    a = math.radians(angle)
    ox, oy, length = 380, 512, 580
    ex1, ey1 = ox + length * math.cos(a), oy - length * math.sin(a)
    ex2, ey2 = ox + length * math.cos(a), oy + length * math.sin(a)
    i.line([(ex1, ey1), (ox, oy), (ex2, ey2)])
    i.arc(ox, oy, length, length, -angle, angle, 48)  # far plane
    return i


def zoom(plus):
    i = Icon()
    i.ellipse(400, 400, 330, 330)
    i.line([(645, 645), (955, 955)])
    i.line([(260, 400), (540, 400)])
    if plus: i.line([(400, 260), (400, 540)])
    return i


# Textures

def texture_none():
    i = Icon()
    i.frame()
    i.line([(220, 804), (804, 220)])
    return i


def texture_checker():
    i = Icon()
    i.frame()
    layer, d = pattern_layer()
    cells, x0, size = 4, 64, 896
    step = size / cells
    for r in range(cells):
        for c in range(cells):
            if (r + c) % 2 == 0:
                d.rectangle([*P(x0 + c * step, x0 + r * step), *P(x0 + (c + 1) * step, x0 + (r + 1) * step)], fill=INK)
    i.clip_to_frame(layer, 64)
    return i


def texture_stripes():
    i = Icon()
    i.frame()
    layer, d = pattern_layer()
    for k in range(-6, 8):
        off = k * 190
        d.line([*P(off, 1024), *P(off + 1024, 0)], fill=INK, width=72 * SS)
    i.clip_to_frame(layer)
    return i


def texture_gradient():
    i = Icon()
    i.frame()
    layer = Image.new("RGBA", (N, N), (0, 0, 0, 0))
    px = layer.load()
    grad = Image.linear_gradient("L").rotate(90).resize((N, N))  # dark on the left, fading right
    layer = Image.new("RGBA", (N, N), (0, 0, 0, 255))
    layer.putalpha(grad.point(lambda v: int(v * 0.95)))
    i.clip_to_frame(layer)
    return i


def texture_noise(seed=7):
    i = Icon()
    i.frame()
    layer, d = pattern_layer()
    rnd = random.Random(seed)
    for _ in range(30):
        x, y = rnd.uniform(130, 894), rnd.uniform(130, 894)
        r = rnd.choice([34, 46, 60])
        d.ellipse([*P(x - r, y - r), *P(x + r, y + r)], fill=INK)
    i.clip_to_frame(layer)
    return i


def texture_octaves():
    i = Icon()
    i.frame()
    layer, d = pattern_layer()
    for k, (amp, freq, y0) in enumerate([(120, 1.0, 330), (70, 2.0, 560), (36, 4.0, 760)]):
        pts = []
        for s in range(161):
            x = 64 + 896 * s / 160
            y = y0 + amp * math.sin(freq * 2 * math.pi * (s / 160) + k)
            pts.append(P(x, y))
        d.line(pts, fill=INK, width=W - 8 * SS * k, joint="curve")
    i.clip_to_frame(layer)
    return i


def texture_tiles():
    i = Icon()
    i.frame()
    i.line([(512, 64), (512, 960)])
    i.line([(64, 512), (960, 512)])
    layer, d = pattern_layer()
    rnd = random.Random(3)
    blobs = [(rnd.uniform(60, 330), rnd.uniform(60, 330), rnd.choice([24, 32, 44])) for _ in range(7)]
    for ty in (64, 512):
        for tx in (64, 512):
            for (bx, by, r) in blobs:  # same pattern repeated in every tile
                x, y = tx + bx + 24, ty + by + 24
                d.ellipse([*P(x - r, y - r), *P(x + r, y + r)], fill=INK)
    i.clip_to_frame(layer)
    return i


ICONS = {
    "orb": orb, "torus": torus, "prism-triangle": prism_triangle,
    "fov-narrow": lambda: fov(14), "fov-wide": lambda: fov(38),
    "zoom-in": lambda: zoom(True), "zoom-out": lambda: zoom(False),
    "texture-none": texture_none, "texture-checker": texture_checker, "texture-stripes": texture_stripes,
    "texture-gradient": texture_gradient, "texture-noise": texture_noise, "texture-octaves": texture_octaves,
    "texture-tiles": texture_tiles,
}

if __name__ == "__main__":
    out = sys.argv[1] if len(sys.argv) > 1 else "."
    os.makedirs(out, exist_ok=True)
    for name, fn in ICONS.items():
        fn().save(os.path.join(out, name + ".png"))
        print(name)
