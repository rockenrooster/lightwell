# LIGHTWELL concept frame: the look target for phase P1 (docs/PLAN.md, GAME_DESIGN 8).
# Run from the repository root:  python -I -B docs/concept/make_concept.py
# Writes concept_gameplay.png (1080 x 2400) and concept_gameplay.small.png beside this file.
# A 2.5D painting in numpy, not the engine: it fixes composition, colour and light levels, not shading detail.
# Track 1 (OCULUS), RAVEFORM's `ultraviolet` palette; bloom and tone map are RAVEFORM's look.json numbers.
import os
import random

import numpy as np
from PIL import Image, ImageDraw
from scipy.ndimage import gaussian_filter

W, H, S = 1080, 2400, 2
CELL, COLS, ROWS = 96, 9, 18
WX = (W - COLS * CELL) // 2          # the well's left edge, 108
FLOOR = 2060                         # y of the well's floor
TOP = FLOOR - ROWS * CELL            # 332
CX, CY, D = 540.0, 1100.0, 4478.0    # eye: 30 degrees of vertical view
ZF, ZB, ZW = 48.0, -48.0, -106.0     # cell front, cell back, the wall
HERE = os.path.dirname(os.path.abspath(__file__))
rng = random.Random(11)
nrng = np.random.default_rng(11)


def lin(hexs):
    h = hexs.lstrip('#')
    return np.array([int(h[i:i + 2], 16) / 255.0 for i in (0, 2, 4)], np.float32) ** 2.2


PAL = dict(bg0='#030111', bg1='#16012e', grid='#413e96', gridHot='#cfd4ff', accent='#e89df9',
           danger='#fd3f5c', gold='#fdca38')
HUES = [('#db6ffb', '#fc8bb4'), ('#6589fc', '#22b0e2'), ('#2bdcb3', '#57e3fd')]
WHITE = np.ones(3, np.float32)

# The well, top row first. A letter is a piece (or a fragment of one); '.' is empty. No row is full.
STACK = ["qqq....r.",
         ".q..m..rr",
         ".k.mmm.n.",
         "kkk.jj.nn",
         "gghhj.iin",
         "geeh.ffii",
         "aaeebbcc."]
FALLING = [(3, 12), (4, 12), (5, 12), (3, 13)]      # a HOOK-L in flight
LANDING = [(3, 6), (4, 6), (5, 6), (3, 7)]

cells = {}
for i, row in enumerate(STACK):
    for c, ch in enumerate(row):
        if ch != '.':
            cells[(c, len(STACK) - 1 - i)] = ch
for p in FALLING:
    cells[p] = 'F'
names = sorted(set(cells.values()) - {'F'})
hue_of = {n: i % 3 for i, n in enumerate(names)}
hue_of['F'] = 2


def proj(x, y, z):
    s = D / (D - z)
    return (CX + (x - CX) * s, CY + (y - CY) * s)


def cell_colour(c, r):
    n = cells[(c, r)]
    mine = [p for p, v in cells.items() if v == n]
    xs, ys = [p[0] for p in mine], [p[1] for p in mine]
    if max(xs) - min(xs) >= max(ys) - min(ys):
        t = (c - min(xs)) / max(1, max(xs) - min(xs))
    else:
        t = (r - min(ys)) / max(1, max(ys) - min(ys))
    a, b = HUES[hue_of[n]]
    return lin(a) * (1 - t) + lin(b) * t


def to_u8(col):
    return tuple(int(255 * min(1.0, float(v)) ** (1 / 2.2)) for v in col)


def layer(mode='L'):
    im = Image.new(mode, (W * S, H * S), 0)
    return im, ImageDraw.Draw(im)


def sp(pts):
    return [(x * S, y * S) for x, y in pts]


def arr(im):
    a = np.asarray(im, np.float32) / 255.0
    a = a.reshape(H, S, W, S, -1).mean(axis=(1, 3))
    return a[..., 0] if a.shape[-1] == 1 else a


def blur(a, sigma):
    """Gaussian blur; large sigmas are done on a quarter-size copy."""
    if sigma >= 10:
        f = 4
        small = a.reshape(H // f, f, W // f, f, *a.shape[2:]).mean(axis=(1, 3))
        sg = (sigma / f, sigma / f) + ((0,) if a.ndim == 3 else ())
        small = gaussian_filter(small, sg)
        big = np.repeat(np.repeat(small, f, axis=0), f, axis=1)
        return gaussian_filter(big, (2, 2) + ((0,) if a.ndim == 3 else ()))
    return gaussian_filter(a, (sigma, sigma) + ((0,) if a.ndim == 3 else ()))


# ---------------------------------------------------------------- masks drawn with PIL
m_front, d_front = layer()
m_top, d_top = layer()
m_side, d_side = layer()
m_core, d_core = layer()
m_hot, d_hot = layer()
m_rim, d_rim = layer()
m_level, d_level = layer()
m_tint, d_tint = layer('RGB')
m_lat, d_lat = layer()
m_land, d_land = layer()
INSET, RAD = 3, 13


def fused(c, r, dc, dr):
    return cells.get((c + dc, r + dr)) == cells[(c, r)]


def rect_of(c, r):
    x0, x1 = WX + c * CELL, WX + (c + 1) * CELL
    y1, y0 = FLOOR - r * CELL, FLOOR - (r + 1) * CELL
    return (x0 + (0 if fused(c, r, -1, 0) else INSET), y0 + (0 if fused(c, r, 0, 1) else INSET),
            x1 - (0 if fused(c, r, 1, 0) else INSET), y1 - (0 if fused(c, r, 0, -1) else INSET))


for (c, r), n in cells.items():
    x0, y0, x1, y1 = rect_of(c, r)
    col = to_u8(cell_colour(c, r))
    lvl = int(255 * (4.6 if n == 'F' else 1.8) / 8)
    # side, top and bottom faces that the eye can see
    if (c + 1, r) not in cells and (x0 + x1) / 2 < CX:
        q = sp([proj(x1, y0, ZF), proj(x1, y1, ZF), proj(x1, y1, ZB), proj(x1, y0, ZB)])
        d_side.polygon(q, fill=255); d_tint.polygon(q, fill=col); d_level.polygon(q, fill=lvl)
    if (c - 1, r) not in cells and (x0 + x1) / 2 > CX:
        q = sp([proj(x0, y0, ZF), proj(x0, y1, ZF), proj(x0, y1, ZB), proj(x0, y0, ZB)])
        d_side.polygon(q, fill=255); d_tint.polygon(q, fill=col); d_level.polygon(q, fill=lvl)
    if (c, r + 1) not in cells and (y0 + y1) / 2 > CY:
        q = sp([proj(x0, y0, ZF), proj(x1, y0, ZF), proj(x1, y0, ZB), proj(x0, y0, ZB)])
        d_top.polygon(q, fill=255); d_tint.polygon(q, fill=col); d_level.polygon(q, fill=lvl)
    if (c, r - 1) not in cells and (y0 + y1) / 2 < CY:
        q = sp([proj(x0, y1, ZF), proj(x1, y1, ZF), proj(x1, y1, ZB), proj(x0, y1, ZB)])
        d_side.polygon(q, fill=255); d_tint.polygon(q, fill=col); d_level.polygon(q, fill=lvl)

for (c, r), n in cells.items():
    x0, y0, x1, y1 = rect_of(c, r)
    col = to_u8(cell_colour(c, r))
    lvl = int(255 * (4.6 if n == 'F' else 1.8) / 8)
    a, b = proj(x0, y0, ZF), proj(x1, y1, ZF)
    box = sp([a, b])
    d_front.rounded_rectangle([box[0], box[1]], radius=RAD * S, fill=255)
    d_tint.rectangle([box[0], box[1]], fill=col)
    d_level.rectangle([box[0], box[1]], fill=lvl)
    mx, my = (a[0] + b[0]) / 2, (a[1] + b[1]) / 2
    # bridges: fused neighbours are one body
    if fused(c, r, 1, 0):
        d_front.rectangle(sp([(mx, a[1]), (b[0] + CELL / 2, b[1])]), fill=255)
    if fused(c, r, 0, -1):
        d_front.rectangle(sp([(a[0], my), (b[0], b[1] + CELL / 2)]), fill=255)
    # the core: a box inside the glass, one continuous bar through a piece
    cx, cy = WX + (c + 0.5) * CELL, FLOOR - (r + 0.5) * CELL
    for dmask, hw in ((d_core, 0.20 * CELL), (d_hot, 0.07 * CELL)):
        l = cx - (CELL / 2 if fused(c, r, -1, 0) else hw)
        rr = cx + (CELL / 2 if fused(c, r, 1, 0) else hw)
        t = cy - (CELL / 2 if fused(c, r, 0, 1) else hw)
        bb = cy + (CELL / 2 if fused(c, r, 0, -1) else hw)
        dmask.rounded_rectangle(sp([(l, cy - hw), (rr, cy + hw)]), radius=int(hw * S * 0.5), fill=255)
        dmask.rounded_rectangle(sp([(cx - hw, t), (cx + hw, bb)]), radius=int(hw * S * 0.5), fill=255)
    # the bevel's highlights on free edges
    if not fused(c, r, 0, 1):
        d_rim.line(sp([(a[0] + RAD, a[1] + 3), (b[0] - RAD, a[1] + 3)]), fill=255, width=3 * S)
    if not fused(c, r, -1, 0):
        d_rim.line(sp([(a[0] + 3, a[1] + RAD), (a[0] + 3, b[1] - RAD)]), fill=150, width=2 * S)
    if not fused(c, r, 1, 0):
        d_rim.line(sp([(b[0] - 3, a[1] + RAD), (b[0] - 3, b[1] - RAD)]), fill=70, width=2 * S)
    if not fused(c, r, 0, -1):
        d_rim.line(sp([(a[0] + RAD, b[1] - 3), (b[0] - RAD, b[1] - 3)]), fill=60, width=2 * S)
    if not fused(c, r, 0, 1) and not fused(c, r, -1, 0):
        d_rim.ellipse(sp([(a[0] + 9, a[1] + 9), (a[0] + 27, a[1] + 19)]), fill=255)

# the lattice on the wall, one line a cell
for c in range(COLS + 1):
    d_lat.line(sp([proj(WX + c * CELL, FLOOR, ZW), proj(WX + c * CELL, TOP, ZW)]), fill=255, width=3)
for r in range(ROWS + 1):
    d_lat.line(sp([proj(WX, FLOOR - r * CELL, ZW), proj(WX + COLS * CELL, FLOOR - r * CELL, ZW)]), fill=255, width=3)

# the landing light: the outline of where the shard will rest
land = set(LANDING)
for (c, r) in LANDING:
    x0, x1 = WX + c * CELL + 4, WX + (c + 1) * CELL - 4
    y1, y0 = FLOOR - r * CELL - 4, FLOOR - (r + 1) * CELL + 4
    for cond, seg in (((c, r + 1) not in land, [(x0, y0), (x1, y0)]), ((c, r - 1) not in land, [(x0, y1), (x1, y1)]),
                      ((c - 1, r) not in land, [(x0, y0), (x0, y1)]), ((c + 1, r) not in land, [(x1, y0), (x1, y1)])):
        if cond:
            d_land.line(sp([proj(*p, ZF) for p in seg]), fill=255, width=3)

front, top, side = arr(m_front), arr(m_top), arr(m_side)
core, hot, rim = arr(m_core), arr(m_hot), arr(m_rim)
level = arr(m_level) * 8.0
tint = arr(m_tint) ** 2.2
lat, landm = arr(m_lat), arr(m_land)
glass = np.clip(front + top + side, 0, 1)

# ---------------------------------------------------------------- the hall, out of focus
yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
bg0, bg1, grid, accent = lin(PAL['bg0']), lin(PAL['bg1']), lin(PAL['grid']), lin(PAL['accent'])
dist = np.sqrt(((xx - 540) / 900) ** 2 + ((yy - 950) / 1500) ** 2)
glow = np.clip(1 - dist, 0, 1) ** 1.5
hall = bg0[None, None] * 0.9 + bg1[None, None] * glow[..., None] * 1.3
for k, (px, wid) in enumerate([(30, 70), (150, 46), (1050, 70), (930, 46)]):      # pillars, dark against the far glow
    band = np.exp(-((xx - px) / wid) ** 2 * 2.0)
    hall *= (1 - 0.82 * band)[..., None]
bok = np.zeros((H, W, 3), np.float32)
bim = Image.new('RGB', (W, H), 0)
bd = ImageDraw.Draw(bim)
for _ in range(46):
    x = rng.choice([rng.uniform(0, 110), rng.uniform(970, 1080), rng.uniform(0, 1080)])
    y = rng.uniform(40, 2000)
    if 100 < x < 980 and 300 < y < 2100:
        continue
    rad = rng.uniform(5, 20)
    colb = rng.choice([accent, lin(HUES[1][0]), lin(HUES[2][1]), lin(PAL['gridHot'])]) * rng.uniform(0.35, 1.0)
    bd.ellipse([x - rad, y - rad, x + rad, y + rad], fill=to_u8(colb))
bok = (np.asarray(bim, np.float32) / 255.0) ** 2.2
hall = blur(hall, 12) + blur(bok, 3.5) * 1.4

# ---------------------------------------------------------------- the shaft of light
t = np.clip(yy / 2118.0, 0, 1)
halfw = 240 + (432 - 240) * t
u = (xx - 540) / halfw
streak = np.interp(np.clip(u, -1.6, 1.6), np.linspace(-1.6, 1.6, 40), 0.7 + 0.6 * nrng.random(40)).astype(np.float32)
shaft = 0.085 * np.exp(-u * u * 2.6) * (1.0 - 0.55 * t) * streak * (yy < 2130)
shaft_col = accent * 0.5 + 0.5
shaft = blur(shaft, 5)[..., None] * shaft_col[None, None]

# ---------------------------------------------------------------- compose (HDR, linear)
scene = hall + shaft * 0.6

# the wall and its lattice, lit by the cores (the light grid)
wx0, wy0 = proj(WX, TOP, ZW)
wx1, wy1 = proj(WX + COLS * CELL, FLOOR, ZW)
wall = ((xx >= wx0) & (xx <= wx1) & (yy >= wy0 - 40) & (yy <= wy1)).astype(np.float32)
wall = blur(wall, 1.2)
core_light = (core[..., None] * tint * level[..., None])
lightgrid = blur(core_light, 34) * 1.0
heat = np.clip(lightgrid.sum(axis=2) * 2.0, 0, 1)
lat_col = grid[None, None] * (1 - heat[..., None]) + lin(PAL['gridHot'])[None, None] * heat[..., None]
scene = scene * (1 - 0.86 * wall[..., None]) + wall[..., None] * (grid * 0.006 + lightgrid * 0.22)
scene += lat[..., None] * lat_col * (0.24 + 0.8 * heat[..., None]) * wall[..., None]

# the frame: rails, plinth, lintel
fim, fd = layer()
railw = 46
for x0 in (WX - 12 - railw, WX + COLS * CELL + 12):
    fd.rectangle(sp([(x0, TOP - 110), (x0 + railw, FLOOR + 60)]), fill=255)
fd.rectangle(sp([(WX - 12 - railw, FLOOR + 6), (WX + COLS * CELL + 12 + railw, FLOOR + 64)]), fill=255)
fd.rectangle(sp([(WX - 12 - railw, TOP - 110), (WX + COLS * CELL + 12 + railw, TOP - 64)]), fill=255)
frame = arr(fim)
sheen = 0.010 + 0.05 * np.exp(-(((xx - 78) / 5) ** 2)) + 0.05 * np.exp(-(((xx - 1002) / 5) ** 2)) \
    + 0.035 * np.exp(-(((yy - (FLOOR + 10)) / 4) ** 2)) + 0.03 * np.exp(-(((yy - (TOP - 68)) / 4) ** 2))
scene = scene * (1 - frame[..., None]) + frame[..., None] * (sheen[..., None] * (accent * 0.4 + 0.6) + lightgrid * 0.35)

# the strips in the rails: GAIN (gold, 70%) on the left, the Track's rows (45%) on the right; the oculus ring
sim_, sd = layer('RGB')
gold = lin(PAL['gold'])
span = FLOOR - (TOP - 60)
for x, colr, fill in ((WX - 12 - railw / 2, gold, 0.70), (WX + COLS * CELL + 12 + railw / 2, accent, 0.45)):
    sd.line(sp([(x, FLOOR), (x, TOP - 60)]), fill=to_u8(colr * 0.05), width=6 * S)
    sd.line(sp([(x, FLOOR), (x, FLOOR - span * fill)]), fill=to_u8(colr), width=6 * S)
sd.ellipse(sp([(540 - 170, TOP - 100), (540 + 170, TOP - 72)]), outline=to_u8(accent * 0.6 + 0.4), width=3 * S)
strips = arr(sim_) ** 2.2
scene += strips * 3.2

# the top line: a dashed tell in the danger colour
tim, td = layer()
for x in range(WX, WX + COLS * CELL, 36):
    td.line(sp([proj(x, TOP, ZF), proj(x + 20, TOP, ZF)]), fill=255, width=2 * S)
scene += arr(tim)[..., None] * lin(PAL['danger']) * 0.5

# the glass: what is behind shows through, tinted and dimmed; the body, the light inside, the core, the bevel
uu = ((xx - WX) % CELL) / CELL
vv = ((yy - TOP) % CELL) / CELL
band = np.exp(-(((uu + vv) - 0.62) / 0.07) ** 2)
scene = scene * (1 - 0.80 * glass[..., None]) * (1 - 0.0 * tint) + scene * glass[..., None] * tint * 0.9
scene += tint * (front * 0.085 * (0.5 + 0.5 * (1 - vv)) + top * 0.24 + side * 0.10)[..., None]
fb = blur(front, 4)
gy, gx = np.gradient(fb)
bev = np.clip(front - fb, 0, 1) * 2.4                       # a band just inside every free edge: the bevel
lit = np.clip((gx * 0.5 + gy * 0.85) * 14, 0, 1)            # lit from the oculus, up and a little left
scene += (bev * (0.08 + 0.92 * lit))[..., None] * (tint * 0.45 + 0.55) * (0.50 + 0.10 * level[..., None])
scene += front[..., None] * (((1 - vv) ** 3)[..., None] * 0.05 + band[..., None] * 0.035) * (tint * 0.5 + 0.5)
halo = blur(core, 13)
scene += (halo * front)[..., None] * tint * level[..., None] * 0.15
scene += blur(core, 2.0)[..., None] * tint * level[..., None] * 0.55
scene += blur(hot, 1.4)[..., None] * (tint * 0.25 + 0.75) * level[..., None] * 0.8
scene += blur(rim, 0.8)[..., None] * (tint * 0.45 + 0.55) * (0.22 + 0.08 * level[..., None])

# the landing light and its curtain
fall_col = cell_colour(4, 12)
scene += blur(landm, 0.7)[..., None] * (fall_col * 0.6 + 0.4) * 1.9
cur = np.zeros((H, W), np.float32)
x0, x1 = int(proj(WX + 3 * CELL, 0, ZF)[0]), int(proj(WX + 6 * CELL, 0, ZF)[0])
y0, y1 = FLOOR - 12 * CELL, FLOOR - 7 * CELL
cur[y0:y1, x0:x1] = np.linspace(0.03, 0.008, y1 - y0)[:, None]
scene += blur(cur, 4)[..., None] * fall_col

# a burst a moment ago: sparks still in the air, a pool of its colour on the wall
spim = Image.new('RGB', (W * S, H * S), 0)
spd = ImageDraw.Draw(spim)
for _ in range(110):
    ox, oy = rng.uniform(WX + 40, WX + COLS * CELL - 40), FLOOR - 7.4 * CELL + rng.uniform(-30, 30)
    ang, spd_ = rng.uniform(0, 6.283), rng.uniform(60, 420)
    px, py = ox + np.cos(ang) * spd_, oy + np.sin(ang) * spd_ * 0.8 + spd_ * 0.25
    ln = rng.uniform(6, 22)
    a, b = HUES[rng.randrange(3)]
    colr = lin(a) * 0.6 + lin(b) * 0.4
    colr = colr * (1 - 0.4 * rng.random()) + 0.4 * rng.random()
    spd.line(sp([(px, py), (px + np.cos(ang) * ln, py + np.sin(ang) * ln * 0.8 + 3)]), fill=to_u8(colr), width=3)
sparks = arr(spim) ** 2.2
scene += sparks * 3.6
pool = np.exp(-(((xx - 540) / 420) ** 2 + ((yy - (FLOOR - 7.4 * CELL)) / 150) ** 2)) * wall
scene += pool[..., None] * lin(HUES[0][1]) * 0.05

# motes in the shaft, and the shaft's near half over everything
mim = Image.new('L', (W, H), 0)
md = ImageDraw.Draw(mim)
for _ in range(170):
    y = rng.uniform(0, 2100)
    hw_ = 240 + 192 * y / 2118
    x = 540 + rng.gauss(0, 0.45) * hw_
    rad = rng.choice([1, 1, 1.5, 2, 3, 5])
    md.ellipse([x - rad, y - rad, x + rad, y + rad], fill=int(255 * min(1, 0.9 / rad + 0.15)))
scene += blur(np.asarray(mim, np.float32) / 255.0, 0.8)[..., None] * shaft_col * 1.6
scene += shaft * 0.20

# the mirror floor
FT = FLOOR + 64
hgt = H - FT
refl = scene[FT - hgt:FT][::-1].copy()
refl = gaussian_filter(refl, (9, 3, 0))
fade = np.linspace(0.50, 0.03, hgt, dtype=np.float32)[:, None, None]
ripple = 1 + 0.25 * np.sin((yy[FT:] - FT) * 0.21 + np.sin(xx[FT:] * 0.013) * 2.0)
scene[FT:] = scene[FT:] * 0.25 + refl * fade * ripple[..., None]

# ---------------------------------------------------------------- the lens: bloom, tone map, grade, vignette, grain
acc = np.zeros_like(scene)
for sg, wgt in zip([1.5, 3, 6, 12, 24, 48], [0.26, 0.22, 0.18, 0.14, 0.11, 0.09]):
    acc += blur(scene, sg) * wgt
img = scene + 0.95 * acc
r = np.sqrt(((xx - W / 2) / (W / 2)) ** 2 + ((yy - H / 2) / (H / 2)) ** 2) / 1.414
img *= (1 - 0.30 * np.clip((r - 0.55) / 0.6, 0, 1) ** 2 * (3 - 2 * np.clip((r - 0.55) / 0.6, 0, 1)))[..., None]
m = np.maximum(img.max(axis=2), 1e-6)
tm = np.minimum(1.0, m * (1 + m / 36.0) / (1 + m))
out = img * (tm / m)[..., None]
tt = np.clip((m - 1) / 7.0, 0, 1)
tt = tt * tt * (3 - 2 * tt) * 0.7
out = out * (1 - tt[..., None]) + tm[..., None] * tt[..., None]
Y = (out * np.array([0.2126, 0.7152, 0.0722], np.float32)).sum(axis=2, keepdims=True)
sat = (out.max(axis=2, keepdims=True) - out.min(axis=2, keepdims=True)) / np.maximum(out.max(axis=2, keepdims=True), 1e-6)
out = np.clip(Y + (out - Y) * (1.12 + 0.45 * (1 - sat)), 0, 1)
out = out ** (1 / 2.2)

# ---------------------------------------------------------------- the HUD: RAVEFORM's stroke font, after the tone map
FONT = {}
for cand in (os.path.join(HERE, '..', '..', 'design', 'vector_font.txt'),
             os.path.join(HERE, '..', '..', '..', 'Raveform', 'design', 'vector_font.txt')):
    if os.path.exists(cand):
        for line in open(cand, encoding='utf-8'):
            if line.startswith('//') or len(line) < 3 or line[1] != ' ':
                continue
            FONT[line[0]] = [[(int(p[0]), int(p[1])) for p in st.split()] for st in line[2:].strip().split('|') if st.strip()]
        break
hud_m, hud_d = layer()
hud_c = np.zeros((H, W, 3), np.float32)


def text(s, x, y, cap, colr, align='l'):
    """Baseline at y, cap height `cap`; an advance is one cap height."""
    global hud_m, hud_d, hud_c
    unit = cap / 6.0
    wdt = len(s) * cap - unit
    x0 = x - (wdt / 2 if align == 'c' else wdt if align == 'r' else 0)
    lw = max(2, int(round(0.55 * unit * S)))
    m_, d_ = layer()
    for i, ch in enumerate(s.upper()):
        for st in FONT.get(ch, []):
            pts = [((x0 + i * cap + px * unit) * S, (y - py * unit) * S) for px, py in st]
            if len(pts) == 1:
                d_.ellipse([pts[0][0] - lw, pts[0][1] - lw, pts[0][0] + lw, pts[0][1] + lw], fill=255)
            else:
                d_.line(pts, fill=255, width=lw, joint='curve')
                for p in (pts[0], pts[-1]):
                    d_.ellipse([p[0] - lw / 2, p[1] - lw / 2, p[0] + lw / 2, p[1] + lw / 2], fill=255)
    a = arr(m_)
    hud_c += a[..., None] * np.asarray(colr, np.float32)[None, None]


acc_s = lin(PAL['accent']) ** (1 / 2.2)
gold_s = gold ** (1 / 2.2)
text('128,450', 540, 122, 44, WHITE * 0.98, 'c')
text('LEVEL 3   ROWS 24', 540, 158, 16, acc_s, 'c')
text('TRACK 1  OCULUS  100 BPM', 540, 186, 12, acc_s * 0.85, 'c')
text('KEEP', 64, 92, 12, acc_s * 0.8)
text('NEXT', 1016, 92, 12, acc_s * 0.8, 'r')
text('DROP', 540, 2248, 24, gold_s * 0.55, 'c')
# phrase bar: Groove, Build (current), Drop, Break
pb, pd = layer('RGB')
segs = [(0.42, acc_s * 0.35), (0.25, gold_s), (0.21, acc_s * 0.35), (0.12, acc_s * 0.35)]
x = 540 - 150
for frac, colr in segs:
    w_ = 300 * frac
    pd.line(sp([(x + 3, 204), (x + w_ - 3, 204)]), fill=tuple(int(255 * v) for v in colr), width=4 * S)
    x += w_
pd.line(sp([(540 - 150 + 300 * 0.55, 197), (540 - 150 + 300 * 0.55, 211)]), fill=(255, 255, 255), width=2 * S)
# KEEP frame, the DROP ring (not armed: dashed), pause
pd.rounded_rectangle(sp([(48, 100), (200, 212)]), radius=14 * S, outline=tuple(int(255 * v * 0.55) for v in acc_s), width=2 * S)
for k in range(0, 360, 12):
    pd.arc(sp([(540 - 92, 2236 - 92), (540 + 92, 2236 + 92)]), k, k + 7, fill=tuple(int(255 * v * 0.5) for v in gold_s), width=3 * S)
pd.ellipse(sp([(1000, 28), (1044, 72)]), outline=(200, 200, 215), width=2 * S)
pd.line(sp([(1016, 40), (1016, 60)]), fill=(200, 200, 215), width=3 * S)
pd.line(sp([(1028, 40), (1028, 60)]), fill=(200, 200, 215), width=3 * S)
hud_c += arr(pb)


def mini(shape, ox, oy, sz, hue):
    """A small shard for KEEP and NEXT: unlit glass."""
    global hud_c
    im, dd = layer('RGB')
    a, b = HUES[hue]
    for i, (c, r) in enumerate(shape):
        colr = (lin(a) * (1 - i / len(shape)) + lin(b) * i / len(shape)) ** (1 / 2.2)
        box = sp([(ox + c * sz + 2, oy - (r + 1) * sz + 2), (ox + (c + 1) * sz - 2, oy - r * sz - 2)])
        dd.rounded_rectangle(box, radius=int(sz * 0.16 * S), fill=tuple(int(255 * v * 0.22) for v in colr),
                             outline=tuple(int(255 * v * 0.9) for v in colr), width=2 * S)
        k = sz * 0.3
        dd.rounded_rectangle(sp([(ox + c * sz + k, oy - (r + 1) * sz + k), (ox + (c + 1) * sz - k, oy - r * sz - k)]),
                             radius=int(sz * 0.08 * S), fill=tuple(int(255 * min(1, v * 0.7 + 0.3)) for v in colr))
    hud_c += arr(im)


mini([(0, 0), (1, 0), (2, 0), (3, 0)], 60, 172, 32, 0)                      # KEEP: a BEAM
mini([(0, 0), (1, 0), (0, 1), (1, 1)], 944, 172, 36, 1)                     # NEXT: a SLAB
mini([(0, 1), (1, 1), (1, 0), (2, 0)], 884, 214, 19, 0)                     # then a STEP-R
mini([(0, 0), (1, 0), (2, 0)], 960, 214, 19, 2)                             # then a ROD
cov = np.clip(hud_c.max(axis=2, keepdims=True), 0, 1)
out = out * (1 - 0.85 * cov) + hud_c
out += blur(hud_c, 5) * 0.45

out += (nrng.random(out.shape[:2])[..., None] - 0.5) * (3.0 / 255.0)
png = Image.fromarray((np.clip(out, 0, 1) * 255 + 0.5).astype(np.uint8))
png.save(os.path.join(HERE, 'concept_gameplay.png'))
png.resize((W // 2, H // 2), Image.LANCZOS).save(os.path.join(HERE, 'concept_gameplay.small.png'))
g = np.asarray(png, np.float32)
print('dark share %.2f  mean luminance %.3f' % ((g.max(axis=2) < 48).mean(), (g / 255).mean()))
