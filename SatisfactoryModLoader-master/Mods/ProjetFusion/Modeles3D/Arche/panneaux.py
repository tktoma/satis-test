"""Texture de panneaux de l'Arche (jeu/T_PFArche_Panneaux.png, 1024, répétable) : R = ton, G = rugosité, B = fenêtres."""
import os, random
from PIL import Image, ImageDraw, ImageFilter
r = random.Random(7); N = 1024
R, G, B = (Image.new("L", (N, N), v) for v in (225, 190, 0)); dR, dG, dB = map(ImageDraw.Draw, (R, G, B))
def coupe(x, y, w, h, n):
    if n and max(w, h) > 90 and (n > 2 or r.random() < 0.8):
        t = r.choice((0.33, 0.5, 0.66))
        if w >= h: k = int(w * t); coupe(x, y, k, h, n - 1); coupe(x + k, y, w - k, h, n - 1)
        else: k = int(h * t); coupe(x, y, w, k, n - 1); coupe(x, y + k, w, h - k, n - 1)
        return
    v = r.choice((255, 245, 230, 215, 200, 170)); q = (x, y, x + w - 1, y + h - 1)
    dR.rectangle(q, fill=v); dG.rectangle(q, fill=r.randint(150, 235)); dR.rectangle(q, outline=95, width=3)
    if r.random() < 0.3 and w > 50 and h > 50:             # bouche / trappe
        dR.rectangle((x + w * .25, y + h * .25, x + w * .75, y + h * .75), fill=v - 50, outline=80, width=2)
        for i in range(4): yy = y + h * (.33 + .11 * i); dR.line((x + w * .3, yy, x + w * .7, yy), fill=70, width=3)
    elif r.random() < 0.45:                                  # rangée de fenêtres
        yy = y + int(h * r.uniform(.25, .7))
        for xx in range(x + 12, x + w - 14, 14):
            if r.random() < 0.7: dB.rectangle((xx, yy, xx + 6, yy + 4), fill=r.randint(140, 255))
coupe(0, 0, N, N, 8)
R = Image.blend(R, R.filter(ImageFilter.GaussianBlur(3)), 0.35)
Image.merge("RGB", (R, G, B)).save(os.path.join(os.path.dirname(os.path.abspath(__file__)), "jeu", "T_PFArche_Panneaux.png"))
