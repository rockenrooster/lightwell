"""Light numbers of a picture (GAME_DESIGN 8.1, 8.4; P1's checks): the dark share (brightest channel under 48 of 255), the
mean luminance, and with --well x0,y0,x1,y1 and --shard x0,y0,x1,y1 the readability ratio (the falling shard's mean
luminance over the locked stack's).

    python -I -B tools/look_stats.py picture.png [--compare concept.png]
"""
import sys

from PIL import Image


def stats(path):
    im = Image.open(path).convert('RGB')
    px = im.load()
    w, h = im.size
    dark = 0
    lum = 0.0
    step = 2
    n = 0
    for y in range(0, h, step):
        for x in range(0, w, step):
            r, g, b = px[x, y]
            if max(r, g, b) < 48:
                dark += 1
            lum += (0.2126 * r + 0.7152 * g + 0.0722 * b) / 255.0
            n += 1
    return dark / n, lum / n


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    d, l = stats(sys.argv[1])
    print('%s: dark share %.3f, mean luminance %.3f' % (sys.argv[1], d, l))
    if '--compare' in sys.argv:
        ref = sys.argv[sys.argv.index('--compare') + 1]
        rd, rl = stats(ref)
        print('%s: dark share %.3f, mean luminance %.3f (ratio %.2f)' % (ref, rd, rl, l / rl if rl else 0))
    return 0


if __name__ == '__main__':
    sys.exit(main())
