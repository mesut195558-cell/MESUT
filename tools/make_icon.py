#!/usr/bin/env python3
"""Uygulama simgesi: koyu zemin üzerinde eğik 'S' ve şerit (eski + uyarlanabilir simge)."""
import os
from PIL import Image, ImageDraw, ImageFont
ROOT = os.path.join(os.path.dirname(__file__), '..')
RES = os.path.join(ROOT, 'android', 'res')
FONT = os.path.join(ROOT, 'assets', 'font_display.ttf')
INK, ACC = (10, 13, 18), (212, 255, 58)

def mark(size, bg=True, safe=1.0):
    S = size * 4
    im = Image.new('RGBA', (S, S), INK + (255,) if bg else (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    c = S / 2
    k = safe
    # eğik şeritler
    w = S * 0.86 * k
    def para(y, h, col, sk):
        x0 = c - w / 2
        d.polygon([(x0 + sk, y), (x0 + w + sk, y), (x0 + w, y + h), (x0, y + h)], fill=col)
    para(c + S * 0.20 * k, S * 0.055 * k, ACC + (255,), S * 0.04 * k)
    para(c + S * 0.29 * k, S * 0.022 * k, ACC + (150,), S * 0.02 * k)
    f = ImageFont.truetype(FONT, int(S * 0.62 * k))
    tw = d.textlength('S', font=f)
    bb = d.textbbox((0, 0), 'S', font=f)
    d.text((c - tw / 2 - bb[0] * 0.0, c - (bb[3] - bb[1]) * 0.62 - bb[1] + S * 0.02 * k), 'S', font=f, fill=ACC + (255,))
    return im.resize((size, size), Image.LANCZOS)

dens = {'mdpi': 48, 'hdpi': 72, 'xhdpi': 96, 'xxhdpi': 144, 'xxxhdpi': 192}
for d, px in dens.items():
    os.makedirs(os.path.join(RES, 'mipmap-' + d), exist_ok=True)
    im = mark(px)
    # yuvarlatılmış köşe maskesi
    m = Image.new('L', (px * 4, px * 4), 0)
    ImageDraw.Draw(m).rounded_rectangle([0, 0, px * 4 - 1, px * 4 - 1], radius=px * 4 * 0.22, fill=255)
    im.putalpha(m.resize((px, px), Image.LANCZOS))
    im.save(os.path.join(RES, 'mipmap-' + d, 'ic_launcher.png'))
# uyarlanabilir simge (API 26+): ön plan 432 px, güvenli alan %66
os.makedirs(os.path.join(RES, 'drawable'), exist_ok=True)
mark(432, bg=False, safe=0.62).save(os.path.join(RES, 'drawable', 'ic_fg.png'))
os.makedirs(os.path.join(RES, 'mipmap-anydpi-v26'), exist_ok=True)
open(os.path.join(RES, 'mipmap-anydpi-v26', 'ic_launcher.xml'), 'w').write(
    '<?xml version="1.0" encoding="utf-8"?>\n<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android">\n'
    '  <background android:drawable="@color/ic_bg"/>\n  <foreground android:drawable="@drawable/ic_fg"/>\n</adaptive-icon>\n')
os.makedirs(os.path.join(RES, 'values'), exist_ok=True)
open(os.path.join(RES, 'values', 'colors.xml'), 'w').write('<?xml version="1.0" encoding="utf-8"?>\n<resources>\n  <color name="ic_bg">#0A0D12</color>\n</resources>\n')
mark(512).save(os.path.join(ROOT, 'out', 'icon_preview.png'))
print('simgeler yazıldı')
