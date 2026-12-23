# Range les images de matiere (Art/*.tga, faites par Atelier/textures.cpp et nuages.cpp) en AVIF pour le navigateur.
#   python3 Web/outils/images.py [noms...]
# La plupart portent des donnees : pente en rouge et vert, creux en bleu, nuance en alpha. Chaque plan est donc comprime a part (4:4:4, sans melange de couleurs).
import os, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
import numpy as np
from PIL import Image

ICI = os.path.dirname(os.path.abspath(__file__))
ART, SORTIE = os.path.join(ICI, '..', '..', 'Art'), os.path.join(ICI, '..', 'monde')
# Nom : (reduction, qualite des trois plans, qualite de l'alpha)
IMAGES = dict(Bitume=(2, 50, 45), Herbe=(2, 48, 45), Sable=(2, 50, 45), Terre=(1, 48, 45), Roche=(1, 52, 50), Lave=(1, 54, 50), Canopee=(1, 48, 50), Traces=(1, 58, 55),
              Ecorce=(1, 56, 50), Bois=(1, 50, 50), Toile=(1, 58, 55), Mer=(1, 56, 56), Bruits=(2, 66, 66), Peau=(1, 58, 60), Jersey=(1, 58, 60), Cheveux=(1, 58, 60),
              Feuilles=(1, 60, 60), FeuillesN=(1, 52, 52), Nuages=(2, 62, 62))


def lit(nom):
    b = open(f'{ART}/T_{nom}.tga', 'rb').read()
    w, h = int.from_bytes(b[12:14], 'little'), int.from_bytes(b[14:16], 'little')
    return np.frombuffer(b, np.uint8, w * h * 4, 18).reshape(h, w, 4)[..., [2, 1, 0, 3]].copy()


def range_(nom):
    f, q, qa = IMAGES[nom]
    a = lit(nom)
    if nom == 'Feuilles':
        # Autour des feuilles, la couleur du bord deborde dans le vide : sinon les petites tailles prennent un lisere sombre.
        c, m = a[..., :3].astype(np.float32), (a[..., 3] > 100).astype(np.float32)
        pc, pm = c * m[..., None], m
        for _ in range(9):
            pc, pm = pc.reshape(len(pm) // 2, 2, -1, 2, 3).sum((1, 3)), pm.reshape(len(pm) // 2, 2, -1, 2).sum((1, 3))
            k = 2 ** (_ + 1)
            g = (pc / np.maximum(pm, 1e-6)[..., None]).repeat(k, 0).repeat(k, 1); ou = pm.repeat(k, 0).repeat(k, 1) > 0
            pose = (m == 0) & ou
            c[pose] = g[pose]; m[pose] = 1
        a[..., :3] = np.clip(c + .5, 0, 255)
    if f > 1:
        h, w = a.shape[:2]
        a = np.clip(a.reshape(h // f, f, w // f, f, 4).astype(np.float32).mean((1, 3)) + .5, 0, 255).astype(np.uint8)
    o = f'{SORTIE}/{nom.lower()}.avif'
    with tempfile.TemporaryDirectory() as d:
        Image.fromarray(a, 'RGBA').save(d + '/a.png', compress_level=1)
        subprocess.run(['avifenc', '-q', str(q), '--qalpha', str(qa), '-y', '444', '-r', 'full', '--cicp', '1/13/0', '-s', '3', '-j', '4', d + '/a.png', o], check=True, stdout=subprocess.DEVNULL)
    b = np.asarray(Image.open(o).convert('RGBA')).astype(np.float32)
    e = ((b - a) ** 2).mean((0, 1))
    return nom, a.shape[:2], os.path.getsize(o), ' '.join('%.0f' % (10 * np.log10(65025 / max(x, 1e-9))) for x in e)


if __name__ == '__main__':
    os.makedirs(SORTIE, exist_ok=True)
    noms = sys.argv[1:] or list(IMAGES)
    with ThreadPoolExecutor(5) as x:
        R = list(x.map(range_, noms))
    for n, t, o, q in R:
        print(f'{n:10s} {t[1]:5d} x {t[0]:4d}  {o / 1e6:5.2f} Mo  fidelite {q} dB')
    print(f'total {sum(r[2] for r in R) / 1e6:.2f} Mo')
