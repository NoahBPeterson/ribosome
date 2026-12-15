"""Draws paint mode's four tab pictures (Ribosome's own art) and writes them into src/flora/tab_icons.h and
tools/flora/tabs/. The game never shipped the picture its plant paint tabs name. A tab's picture is a strip of six
64 x 64 pictures, one for each state of the button. Needs Pillow:  python3 tools/flora/draw_tabs.py"""
import io, math, os
from PIL import Image, ImageChops, ImageDraw, ImageEnhance, ImageFilter
HERE = os.path.dirname(os.path.abspath(__file__))
Z = 8; N = 64 * Z                        # drawn 8 times as large
STATES = (1.0, 1.18, 0.82, 1.22, 1.22, 1.0)   # normal, pointed at, pressed, and the selected ones
GREY, GREEN, GOLD, PLUM = (214, 216, 210), (112, 186, 84), (246, 186, 66), (150, 92, 190)

def ell(d, cx, cy, rx, ry, fill): d.ellipse([(cx - rx) * Z, (cy - ry) * Z, (cx + rx) * Z, (cy + ry) * Z], fill=fill)

def stub():                              # the start plant's outline: a wide foot, a leaning top
    m = Image.new('L', (N, N), 0); d = ImageDraw.Draw(m)
    ell(d, 30, 46, 17, 14, 255); ell(d, 34, 22, 12, 16, 255)
    d.polygon([(x * Z, y * Z) for x, y in ((18, 40), (24, 24), (45, 26), (45, 42))], fill=255)
    return m

def icon(kind):
    m = stub(); p = Image.new('RGB', (N, N), GREEN if kind in ('theme', 'base') else GREY); d = ImageDraw.Draw(p)
    if kind in ('theme', 'coat'):        # a coat: a cap running down in drips
        c = GOLD
        d.rectangle([0, 0, N, 27 * Z], fill=c)
        for x, l in ((19, 8), (28, 15), (37, 9), (46, 14)): ell(d, x, 27, 4.6, l, c)
    if kind in ('theme', 'detail'):      # detail: spots
        for x, y, r in ((24, 42, 3.4), (36, 50, 3.8), (27, 54, 2.6), (40, 40, 2.6), (32, 14, 3.0), (39, 23, 2.6), (30, 28, 2.4)):
            ell(d, x, y, r, r, PLUM)
    g = Image.new('L', (N, N))           # shaded from the upper left
    g.putdata([int(max(0, min(255, 168 + 90 * math.cos((x / N - .38) * 2.6) * (1.15 - y / N) - 60 * (x / N)))) for y in range(N) for x in range(N)])
    p = ImageChops.multiply(p, Image.merge('RGB', (g, g, g)).point(lambda v: min(255, int(v * 1.12))))
    edge = m.filter(ImageFilter.MaxFilter(2 * Z + 1)).resize((64, 64), Image.LANCZOS)
    out = Image.new('RGBA', (64, 64), (18, 30, 44, 0)); out.putalpha(edge)
    top = p.resize((64, 64), Image.LANCZOS).convert('RGBA'); top.putalpha(m.resize((64, 64), Image.LANCZOS))
    return Image.alpha_composite(out, top)

def main():
    os.makedirs(os.path.join(HERE, 'tabs'), exist_ok=True)
    h = ['// Made by tools/flora/draw_tabs.py: paint mode\'s tab pictures (PNG; Ribosome\'s own art). Don\'t edit.', '#pragma once', '', '#include <cstdint>', '', 'namespace flora {', '']
    for kind in ('theme', 'base', 'coat', 'detail'):
        i = icon(kind); s = Image.new('RGBA', (384, 64), (0, 0, 0, 0))
        for k, f in enumerate(STATES):
            a = i.getchannel('A'); t = ImageEnhance.Brightness(i.convert('RGB')).enhance(f).convert('RGBA'); t.putalpha(a); s.paste(t, (64 * k, 0))
        b = io.BytesIO(); s.save(b, 'PNG', optimize=True); b = b.getvalue()
        open(os.path.join(HERE, 'tabs', kind + '.png'), 'wb').write(b)
        h.append('const uint8_t kTab%s[] = {' % kind.capitalize())
        h += ['    ' + ' '.join('%d,' % c for c in b[q:q + 28]) for q in range(0, len(b), 28)] + ['};', '']
    open(os.path.join(HERE, '..', '..', 'src', 'flora', 'tab_icons.h'), 'w').write('\n'.join(h + ['}  // namespace flora', '']))
if __name__ == '__main__': main()
