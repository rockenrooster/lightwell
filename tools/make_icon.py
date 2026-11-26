"""LIGHTWELL app icon (P6): a glass piece with a burning core in a shaft of light, in the vault's dark, Track 1's colours.
Android adaptive icon layers and legacy PNGs, and the browser's icons.

    python -I -B tools/make_icon.py

Writes android/app/src/main/res/mipmap-*/ (ic_launcher.png, ic_launcher_foreground.png, ic_launcher_background.png),
mipmap-anydpi-v26/ic_launcher.xml, web/icon-180.png, icon-192.png, icon-512.png, and captures/icon_512.png for review.
"""
import os

import numpy as np
from PIL import Image, ImageDraw

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RES = os.path.join(ROOT, "android", "app", "src", "main", "res")
S = 1024  # working size of a 108 dp layer

BG0, BG1 = np.array([0.0009, 0.0004, 0.0056]), np.array([0.0082, 0.0005, 0.0270])  # ultraviolet's bg0, bg1 (linear)
ACCENT = np.array([0.804, 0.336, 0.945])
HUE_A, HUE_B = np.array([0.708, 0.159, 0.962]), np.array([0.368, 0.418, 0.968])  # magenta to its partner

_fy = np.fft.fftfreq(S)[:, None]
_fx = np.fft.rfftfreq(S)[None, :]


def blur(a, r):
    """Gaussian blur (sigma r px) in float, by FFT; a is HxW or HxWx3."""
    k = np.exp(-2 * (np.pi * r) ** 2 * (_fx ** 2 + _fy ** 2))
    if a.ndim == 2:
        return np.fft.irfft2(np.fft.rfft2(a) * k, s=a.shape)
    return np.dstack([np.fft.irfft2(np.fft.rfft2(a[..., c]) * k, s=a.shape[:2]) for c in range(a.shape[2])])


def tonemap(c):
    m = np.maximum(c.max(axis=2, keepdims=True), 1e-6)
    tm = np.minimum(1.0, m * (1 + m / 36.0) / (1 + m))
    out = c * tm / m
    t = np.clip((m - 1) / 7.0, 0, 1)
    t = t * t * (3 - 2 * t) * 0.7
    out = out * (1 - t) + tm * t
    return (np.clip(out, 0, 1) ** (1 / 2.2) * 255 + 0.5).astype(np.uint8)


def mask(draw_fn):
    im = Image.new("L", (S, S), 0)
    draw_fn(ImageDraw.Draw(im))
    return np.asarray(im, np.float64) / 255.0


def background():
    yy, xx = np.mgrid[0:S, 0:S].astype(np.float64) / S
    c = BG0 + BG1 * np.exp(-((xx - 0.5) ** 2) * 4 - ((yy - 0.6) ** 2) * 3)[..., None] * 1.2
    # The shaft: a soft cone from the top.
    half = 0.12 + 0.20 * yy
    u = (xx - 0.5) / half
    shaft = 0.06 * np.exp(-u * u * 2.0) * (1.1 - 0.7 * yy)
    c = c + shaft[..., None] * (ACCENT * 0.6 + 0.4)
    # The vault's lattice, faint and fading out from the middle.
    g = 1.0 / 6.0
    line = lambda v: np.exp(-((((v + g / 2) % g) - g / 2) * S / 2.2) ** 2)
    lat = np.maximum(line(xx - 0.5), line(yy - 0.5)) * np.exp(-((xx - 0.5) ** 2 + (yy - 0.5) ** 2) * 5)
    c = c + lat[..., None] * np.array([0.09, 0.05, 0.36]) * 0.12
    return c


def piece():
    """Three fused glass cells (an elbow), a neon bar through them, inside the 66 dp safe circle."""
    cell = S * 0.185
    x0, y0 = S * 0.5 - cell, S * 0.5 - cell
    cells = [(0, 0), (0, 1), (1, 1)]
    rad = int(cell * 0.16)
    pad = cell * 0.035

    def cells_fn(d, inset=0.0):
        for cx, cy in cells:
            d.rounded_rectangle([x0 + cx * cell + pad + inset, y0 + cy * cell + pad + inset,
                                 x0 + (cx + 1) * cell - pad - inset, y0 + (cy + 1) * cell - pad - inset],
                                radius=max(1, int(rad - inset)), fill=255)

    body = mask(cells_fn)
    inner = mask(lambda d: cells_fn(d, cell * 0.06))
    rim = np.clip(body - inner, 0, 1)
    w = cell * 0.13
    ax, ay = x0 + cell * 0.5, y0 + cell * 0.5
    bx, by = ax, y0 + cell * 1.5
    ex = x0 + cell * 1.5

    def bar(width):
        return lambda d: (d.rounded_rectangle([ax - width, ay - width, bx + width, by + width], radius=int(width), fill=255),
                          d.rounded_rectangle([bx - width, by - width, ex + width, by + width], radius=int(width), fill=255))

    core = blur(mask(bar(w)), 2.0)
    hot = blur(mask(bar(w * 0.45)), 1.5)
    yy, xx = np.mgrid[0:S, 0:S].astype(np.float64) / S
    t = np.clip((xx + yy - 0.7) / 0.5, 0, 1)[..., None]
    col = HUE_A * (1 - t) + HUE_B * t
    # Glass: dark tinted body lit from inside (brighter near the core), a rim catching the shaft from above.
    near = blur(mask(bar(w)), cell * 0.35)[..., None]
    top = np.clip(1.2 - (yy - 0.3) * 2.0, 0.3, 1.2)[..., None]
    c = body[..., None] * (col * (0.03 + 0.9 * near) + 0.01)
    c = c + blur(rim, 1.2)[..., None] * (col * 0.35 + 0.25) * top
    c = c + core[..., None] * col * 3.0 + hot[..., None] * np.array([2.6, 2.4, 2.8])
    halo = blur(core, S * 0.035)[..., None]
    c = c + halo * col * 1.6
    alpha = np.clip(body + halo[..., 0] * 1.5, 0, 1)
    return c, alpha


def main():
    bgc = background()
    fgc, fa = piece()
    full = bgc + fgc
    full = full + blur(full, S * 0.015) * 0.35 + blur(full, S * 0.05) * 0.3
    full_img = Image.fromarray(tonemap(full))
    bg_img = Image.fromarray(tonemap(bgc))
    fg_img = Image.fromarray(np.dstack([tonemap(fgc + blur(fgc, S * 0.015) * 0.35), (fa * 255 + 0.5).astype(np.uint8)]), "RGBA")
    os.makedirs(os.path.join(ROOT, "captures"), exist_ok=True)
    full_img.resize((512, 512), Image.LANCZOS).save(os.path.join(ROOT, "captures", "icon_512.png"))
    dens = {"mdpi": 1.0, "hdpi": 1.5, "xhdpi": 2.0, "xxhdpi": 3.0, "xxxhdpi": 4.0}
    crop = full_img.crop((int(S * 18 / 108), int(S * 18 / 108), int(S * 90 / 108), int(S * 90 / 108))).convert("RGBA")
    m = Image.new("L", crop.size, 0)
    ImageDraw.Draw(m).rounded_rectangle([0, 0, crop.size[0] - 1, crop.size[1] - 1], radius=crop.size[0] // 5, fill=255)
    crop.putalpha(m)
    for name, k in dens.items():
        out = os.path.join(RES, "mipmap-" + name)
        os.makedirs(out, exist_ok=True)
        layer = int(round(108 * k))
        bg_img.resize((layer, layer), Image.LANCZOS).save(os.path.join(out, "ic_launcher_background.png"))
        fg_img.resize((layer, layer), Image.LANCZOS).save(os.path.join(out, "ic_launcher_foreground.png"))
        crop.resize((int(round(48 * k)), int(round(48 * k))), Image.LANCZOS).save(os.path.join(out, "ic_launcher.png"))
    any_dir = os.path.join(RES, "mipmap-anydpi-v26")
    os.makedirs(any_dir, exist_ok=True)
    with open(os.path.join(any_dir, "ic_launcher.xml"), "w", encoding="utf-8") as f:
        f.write('<?xml version="1.0" encoding="utf-8"?>\n'
                '<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android">\n'
                '    <background android:drawable="@mipmap/ic_launcher_background" />\n'
                '    <foreground android:drawable="@mipmap/ic_launcher_foreground" />\n'
                '</adaptive-icon>\n')
    web = os.path.join(ROOT, "web")
    sq = full_img.crop((int(S * 12 / 108), int(S * 12 / 108), int(S * 96 / 108), int(S * 96 / 108)))
    for size in (180, 192, 512):
        sq.resize((size, size), Image.LANCZOS).save(os.path.join(web, "icon-%d.png" % size))
    print("icon: written to", RES, "and", web)


if __name__ == "__main__":
    main()
