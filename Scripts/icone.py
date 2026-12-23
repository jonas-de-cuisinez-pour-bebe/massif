# Icone de l'application : le soleil, le volcan et le lagon de l'affiche d'accueil. Demande Pillow (pip install pillow).
import json, math, pathlib
from PIL import Image, ImageDraw, ImageFilter
D = pathlib.Path(__file__).resolve().parent.parent / 'Build/Mac/Resources/Assets.xcassets/AppIcon.appiconset'
S = 4; N = 1024 * S
hexa = lambda h: tuple(int(h[i:i + 2], 16) for i in (0, 2, 4)) + (255,)
im = Image.new('RGBA', (N, N), hexa('F4E3BE')); d = ImageDraw.Draw(im)
X0, L = 100 * S, 824 * S                       # carre utile d'une icone Mac
px = lambda x, y: (X0 + x * L, X0 + y * L)
disc = lambda x, y, r, c: d.ellipse([*px(x - r, y - r), *px(x + r, y + r)], fill=hexa(c))
for r, c in ((0.47, 'EBC9A0'), (0.41, 'D98A6A'), (0.35, 'C8450F'), (0.285, 'E07A1F'), (0.22, 'E3A72F'), (0.155, 'F6D98B')):
    disc(0.5, 0.46, r, c)
SEA = 0.70
def pic(x):
    a = abs(x - 0.5); z = 0.50 * math.exp(-(a / 0.25) ** 1.3)
    return 0.375 - 0.035 * (1 - (a / 0.105) ** 2) if z > 0.375 else z
for i in range(6):                              # fumee
    disc(0.515 + 0.036 * i + 0.006 * i * i, SEA - 0.37 - 0.048 * i, 0.028 + 0.0085 * i, 'F4E9D5')
P = 700
for k, c in enumerate(('6B7A2A', 'E3A72F', 'D98A6A', 'A93A12', '2B1A12')):
    haut, bas = [], []
    for i in range(P + 1):
        x = i / P; b = 0.0 if k == 0 else 0.03 + 0.072 * k + 0.010 * math.sin(x * 26 + k); z = pic(x)
        if z > b: haut.append(px(x, SEA - z)); bas.append(px(x, SEA - b))
    d.polygon(haut + bas[::-1], fill=hexa(c))
for k, c in enumerate(('2EC4B6', '1F6F78', '15505A')):
    d.polygon([px(i / P, SEA + 0.055 * k + (0.012 * math.sin(i / P * 22 + k * 1.9) if k else 0)) for i in range(P + 1)] + [px(1, 1), px(0, 1)], fill=hexa(c))
for k, c in enumerate(('C8450F', 'E3A72F', '6B7A2A', '1F6F78')):   # la route arc-en-ciel
    e = 0.021; y = lambda x, j: 0.985 - 0.17 * x ** 1.6 + (j - 4) * e
    d.polygon([px(i / P, y(i / P, k)) for i in range(P + 1)] + [px(i / P, y(i / P, k + 1) + 0.001) for i in range(P, -1, -1)], fill=hexa(c))
d.polygon([px(i / P, 0.985 - 0.17 * (i / P) ** 1.6) for i in range(P + 1)] + [px(1, 1.01), px(0, 1.01)], fill=hexa('2B1A12'))
m = Image.new('L', (N, N), 0); ImageDraw.Draw(m).rounded_rectangle([X0, X0, X0 + L, X0 + L], 185 * S, fill=255)
im.putalpha(m)
ombre = Image.new('RGBA', (N, N), (0, 0, 0, 0)); o = Image.new('L', (N, N), 0)
ImageDraw.Draw(o).rounded_rectangle([X0, X0 + 10 * S, X0 + L, X0 + L + 10 * S], 185 * S, fill=80)
petit = o.resize((1024, 1024)).filter(ImageFilter.GaussianBlur(11)); ombre = Image.merge('RGBA', [Image.new('L', (1024, 1024), 0)] * 3 + [petit])
fini = Image.alpha_composite(ombre, im.resize((1024, 1024), Image.LANCZOS))
for i in json.loads((D / 'Contents.json').read_text())['images']:
    t = int(i['size'].split('x')[0]) * int(i['scale'][0])
    fini.resize((t, t), Image.LANCZOS).save(D / i['filename'])
