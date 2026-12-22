"""Icônes des objets du mod dans le style du jeu (2026-12-21, 2e version).
Chaque icône part de l'icône d'un objet du jeu proche (extraite par PFExtract, 256 px) et la recolore :
  grad   : dégradé appliqué sur la luminance (ombres -> tons moyens -> reflets) dans un masque ;
  teinte : nouvelle teinte et saturation, luminance gardée ;
  ton    : rotation de teinte + saturation / valeur.
Masques : h (teinte, degrés), s / v (saturation / valeur 0-1), rect (zone 0-1), avec bords adoucis.
python3 icones_jeu.py <dossier des icônes du jeu (png)> <sortie> [Nom ...]
"""
import sys, os, colorsys
import numpy as np
from PIL import Image, ImageFilter

SRC = OUT = None

def hsv(a):
    r, g, b = a[..., 0], a[..., 1], a[..., 2]
    mx = a[..., :3].max(-1); mn = a[..., :3].min(-1); d = mx - mn
    h = np.zeros_like(mx)
    m = d > 1e-6
    rc = np.where(m, (mx - r) / np.where(m, d, 1), 0); gc = np.where(m, (mx - g) / np.where(m, d, 1), 0); bc = np.where(m, (mx - b) / np.where(m, d, 1), 0)
    h = np.where(r == mx, bc - gc, np.where(g == mx, 2 + rc - bc, 4 + gc - rc))
    h = (h / 6.0) % 1.0; h = np.where(m, h, 0)
    s = np.where(mx > 1e-6, d / np.where(mx > 1e-6, mx, 1), 0)
    return h * 360, s, mx

def rgb_from_hsv(h, s, v):
    h = (h / 360.0) % 1.0
    i = np.floor(h * 6); f = h * 6 - i; i = i.astype(int) % 6
    p = v * (1 - s); q = v * (1 - f * s); t = v * (1 - (1 - f) * s)
    r = np.choose(i, [v, q, p, p, t, v]); g = np.choose(i, [t, v, v, q, p, p]); b = np.choose(i, [p, p, t, v, v, q])
    return np.stack([r, g, b], -1)

def lisse(x, a, b, w):
    """1 dans [a, b], 0 hors, transition de largeur w."""
    return np.clip(np.minimum((x - a) / w + 1, (b - x) / w + 1), 0, 1)

def masque(img, spec):
    H, S, V = hsv(img)
    m = (img[..., 3] > 0.02).astype(float)
    if spec is None: return m
    if "h" in spec:
        h0, h1 = spec["h"]
        if h0 <= h1: mh = lisse(H, h0, h1, 12)
        else: mh = np.maximum(lisse(H, h0, 360 + 12, 12), lisse(H, -12, h1, 12))
        m *= mh
    if "s" in spec: m *= lisse(S, spec["s"][0], spec["s"][1], 0.08)
    if "v" in spec: m *= lisse(V, spec["v"][0], spec["v"][1], 0.08)
    if "rect" in spec:
        x0, y0, x1, y1 = spec["rect"]; hgt, wid = img.shape[:2]
        yy, xx = np.mgrid[0:hgt, 0:wid]; xx = xx / wid; yy = yy / hgt
        m *= lisse(xx, x0, x1, 0.02) * lisse(yy, y0, y1, 0.02)
    if "poly" in spec:
        from PIL import ImageDraw
        hgt, wid = img.shape[:2]
        p = Image.new("L", (wid, hgt), 0)
        ImageDraw.Draw(p).polygon([(x * wid, y * hgt) for x, y in spec["poly"]], fill=255)
        m *= np.asarray(p.filter(ImageFilter.GaussianBlur(1))).astype(float) / 255.0
    if "sans_orange" in spec:
        # retire les bagues orange du tube et leur cerclage métallique (orange dilaté)
        r, g, b = img[..., 0], img[..., 1], img[..., 2]
        orange = (S > 0.35) & (r > g) & (g > b) & (V > 0.25)
        od = Image.fromarray((orange * 255).astype(np.uint8)).filter(ImageFilter.MaxFilter(spec["sans_orange"]))
        m *= 1 - np.asarray(od.filter(ImageFilter.GaussianBlur(1))).astype(float) / 255.0
    if spec.get("inv"): m = (img[..., 3] > 0.02) * (1 - m)
    return np.clip(m, 0, 1)

def c(rgb): return np.array(rgb, float) / 255.0

def op_grad(img, ramp, m, normalise=True, garde=0.0):
    L = img[..., 0] * 0.299 + img[..., 1] * 0.587 + img[..., 2] * 0.114
    if normalise and (m > 0.5).sum() > 50:
        lo, hi = np.percentile(L[m > 0.5], [1, 99]); L = np.clip((L - lo) / max(hi - lo, 1e-3), 0, 1)
    pos = np.array([p for p, _ in ramp]); cols = np.array([c(col) for _, col in ramp])
    out = np.stack([np.interp(L, pos, cols[:, k]) for k in range(3)], -1)
    out = out * (1 - garde) + img[..., :3] * garde
    img[..., :3] = img[..., :3] * (1 - m[..., None]) + out * m[..., None]

def op_teinte(img, rgb, m, sat=None, val=1.0):
    H, S, V = hsv(img)
    th, ts, tv = colorsys.rgb_to_hsv(*c(rgb))
    out = rgb_from_hsv(np.full_like(H, th * 360), np.full_like(S, ts if sat is None else sat) * np.clip(S * 0 + 1, 0, 1), np.clip(V * val, 0, 1))
    img[..., :3] = img[..., :3] * (1 - m[..., None]) + out * m[..., None]

def op_ton(img, dh, m, sm=1.0, vm=1.0):
    H, S, V = hsv(img)
    out = rgb_from_hsv(H + dh, np.clip(S * sm, 0, 1), np.clip(V * vm, 0, 1))
    img[..., :3] = img[..., :3] * (1 - m[..., None]) + out * m[..., None]

def op_lueur(img, rgb, m, force=0.8, rayon=6):
    """Halo lumineux ajouté autour des zones du masque (les lumières du jeu ont un léger halo)."""
    g = Image.fromarray((m * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(rayon))
    g = np.asarray(g).astype(float) / 255.0 * force
    img[..., :3] = np.clip(img[..., :3] + g[..., None] * c(rgb), 0, 1)
    img[..., 3] = np.maximum(img[..., 3], np.clip(g * 1.2, 0, 1) * 0.9)

def op_trounoir(img, cx, cy, r):
    """Trou noir peint à la place du cristal : halo violet, disque d'accrétion incliné, sphère noire."""
    from PIL import ImageDraw
    W = img.shape[1]; K = 4; N = W * K
    def calque(dessin, flou=0):
        l = Image.new("RGBA", (N, N), (0, 0, 0, 0)); dessin(ImageDraw.Draw(l))
        l = l.resize((W, W), Image.LANCZOS)
        if flou: l = l.filter(ImageFilter.GaussianBlur(flou))
        return np.asarray(l).astype(float) / 255.0
    def pose(l, ajout=False):
        al = l[..., 3:4]
        if ajout: img[..., :3] = np.clip(img[..., :3] + l[..., :3] * al, 0, 1); img[..., 3] = np.maximum(img[..., 3], al[..., 0] * 0.8); return
        img[..., :3] = img[..., :3] * (1 - al) + l[..., :3] * al; img[..., 3] = np.maximum(img[..., 3], al[..., 0])
    X, Y, R = cx * N, cy * N, r * N
    def disque(d, demi):
        for i in range(14, 0, -1):
            t = i / 14.0; rx = R * (1.25 + 1.35 * t); ry = rx * 0.28
            col = (int(255 * (1 - t * 0.5)), int(150 * (1 - t) + 60 * t), int(90 + 165 * t), int(255 * (1 - t * 0.75)))
            box = (X - rx, Y - ry, X + rx, Y + ry)
            if demi == "arriere": d.pieslice(box, 180, 360, fill=col)
            else: d.pieslice(box, 0, 180, fill=col)
        rx = R * 1.15; ry = rx * 0.28
        d.ellipse((X - rx, Y - ry, X + rx, Y + ry), fill=(0, 0, 0, 0))
    pose(calque(lambda d: d.ellipse((X - R * 2.6, Y - R * 2.6, X + R * 2.6, Y + R * 2.6), fill=(120, 60, 255, 150)), 10), True)
    pose(calque(lambda d: disque(d, "arriere"), 0.6))
    pose(calque(lambda d: d.ellipse((X - R * 1.12, Y - R * 1.12, X + R * 1.12, Y + R * 1.12), fill=(255, 200, 150, 255)), 1.5), True)
    pose(calque(lambda d: d.ellipse((X - R, Y - R, X + R, Y + R), fill=(0, 0, 0, 255))))
    pose(calque(lambda d: disque(d, "avant"), 0.6))
    pose(calque(lambda d: d.ellipse((X - R * 3.2, Y - R * 0.5, X + R * 3.2, Y + R * 0.5), fill=(255, 170, 110, 90)), 4), True)

def _bruit(graine, n, etire=1.0):
    r = np.random.RandomState(graine).rand(n, max(2, int(n * etire)))
    return np.asarray(Image.fromarray((r * 255).astype(np.uint8)).resize((256, 256), Image.BICUBIC)).astype(float) / 255.0

def op_filets(img, rgb, m, force=0.6, graine=1):
    """Filets nuageux le long du tube (gaz), 22/12."""
    yy, xx = np.mgrid[0:256, 0:256] / 256.0; u = xx * 0.86 + yy * 0.5; v = yy * 0.86 - xx * 0.5      # u : en travers, v : le long
    n = _bruit(graine, 7) * 0.6 + _bruit(graine + 1, 17) * 0.4
    f = np.clip(1 - np.abs(np.sin(u * 26 + 5 * n + 2.2 * np.sin(v * 7 + graine))) * 1.7, 0, 1) * np.clip(n * 1.6, 0, 1) * m * force
    img[..., :3] = img[..., :3] * (1 - f[..., None]) + c(rgb) * f[..., None]

def op_bulles(img, rgb, m, nombre=16, graine=3):
    """Bulles rondes dans le liquide : contour clair, reflet, 22/12."""
    from PIL import ImageDraw
    K = 4; l = Image.new("L", (256 * K, 256 * K), 0); d = ImageDraw.Draw(l); r_ = np.random.RandomState(graine); ys, xs = np.nonzero(m > 0.6)
    for _ in range(nombre):
        k = r_.randint(len(xs)); r = r_.uniform(2.2, 6.5) * K; x, y = xs[k] * K, ys[k] * K
        d.ellipse((x - r, y - r, x + r, y + r), fill=60, outline=235, width=K); d.ellipse((x - r * .55, y - r * .6, x - r * .1, y - r * .15), fill=255)
    a = np.asarray(l.resize((256, 256), Image.LANCZOS)).astype(float) / 255.0 * m
    img[..., :3] = img[..., :3] * (1 - a[..., None]) + c(rgb) * a[..., None]

def op_givre(img, rgb, m, force=0.9, graine=5):
    """Givre : plaques blanches découpées qui partent des bords du tube, 22/12."""
    plein = Image.fromarray(((img[..., 3] > 0.5) * 255).astype(np.uint8)); bord = 1 - np.asarray(plein.filter(ImageFilter.GaussianBlur(11))).astype(float) / 255.0
    n = _bruit(graine, 24) * 0.55 + _bruit(graine + 1, 70) * 0.45; f = np.clip((bord * 2.1 + n * 0.75 - 0.95) * 7, 0, 1) * (img[..., 3] > 0.5) * force
    img[..., :3] = img[..., :3] * (1 - f[..., None]) + (c(rgb) * (0.80 + 0.28 * _bruit(graine + 2, 60)[..., None])).clip(0, 1) * f[..., None]

def op_coeur(img, rgb, m, force=0.9):
    """Cœur lumineux au milieu du tube, 22/12."""
    d = np.asarray(Image.fromarray((m * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(16))).astype(float) / 255.0
    f = np.clip((d - 0.62) * 3.4, 0, 1) * m * force; img[..., :3] = img[..., :3] * (1 - f[..., None]) + c(rgb) * f[..., None]

def applique(nom, base, ops):
    im = Image.open(os.path.join(SRC, base + ".png")).convert("RGBA").resize((256, 256), Image.LANCZOS)
    a = np.asarray(im).astype(float) / 255.0
    ref = a.copy()                      # les masques se calculent sur l'icône d'origine
    for o in ops:
        kind = o[0]; spec = o[-1] if isinstance(o[-1], dict) or o[-1] is None else None
        m = masque(ref, spec if isinstance(o[-1], dict) else None)
        if kind == "grad": op_grad(a, o[1], m, garde=o[2] if len(o) > 3 and not isinstance(o[2], dict) else 0.0)
        elif kind == "teinte": op_teinte(a, o[1], m, val=o[2] if len(o) > 3 and not isinstance(o[2], dict) else 1.0)
        elif kind == "ton": op_ton(a, o[1], m, o[2], o[3])
        elif kind == "lueur": op_lueur(a, o[1], m, o[2], o[3])
        elif kind in ("filets", "bulles", "givre", "coeur"): {"filets": op_filets, "bulles": op_bulles, "givre": op_givre, "coeur": op_coeur}[kind](a, o[1], m, *o[2:-1])
        elif kind == "trounoir": op_trounoir(a, *o[1:4])
    out = Image.fromarray((np.clip(a, 0, 1) * 255).astype(np.uint8), "RGBA")
    out.save(os.path.join(OUT, "T_%s.png" % nom))

# rampes utiles (ombre, ton, reflet)
def rampe(sombre, moyen, clair, blanc=None):
    r = [(0, sombre), (0.55, moyen), (0.92, clair)]
    r.append((1, blanc or clair))
    return r

TOUT = None
FLUIDE = {"h": (70, 175), "s": (0.18, 1)}          # le liquide vert du tube de biocarburant
def tube(rgb, lum=False, plus=()):
    r, g, b = rgb
    sombre = tuple(int(x * 0.25) for x in rgb); clair = tuple(min(255, int(x * 0.6 + 255 * 0.4)) for x in rgb)
    ops = [("grad", rampe(sombre, rgb, clair, (255, 255, 255)), FLUIDE)]
    if lum: ops.append(("lueur", rgb, 0.7, 7, {"h": (70, 175), "s": (0.3, 1)}))
    return ("LiquidBiofuel", ops + list(plus))

# gaz : tube de l'azote du jeu (remplissage nuageux), corps du tube sans les bagues
GAZ = {"poly": ((0.230, 0.309), (0.557, 0.176), (0.820, 0.703), (0.459, 0.840)), "sans_orange": 9}
def gaz(rgb, lum=False, plus=()):
    sombre = tuple(int(x * 0.3) for x in rgb); clair = tuple(min(255, int(x * 0.55 + 255 * 0.45)) for x in rgb)
    ops = [("grad", rampe(sombre, rgb, clair, (255, 255, 255)), GAZ)]
    if lum: ops.append(("lueur", rgb, 0.6, 7, GAZ))
    return ("NitrogenGas", ops + list(plus))

CORPS_BOUTEILLE = {"rect": (0.3, 0.3, 0.7, 0.98), "s": (0, 0.25), "v": (0.45, 1)}
def bouteille(rgb, bande=None):
    ops = [("grad", rampe(tuple(int(x * 0.35) for x in rgb), rgb, tuple(min(255, int(x * 0.5 + 128)) for x in rgb)), CORPS_BOUTEILLE)]
    if bande:
        ops.append(("grad", rampe((40, 30, 10), bande, (255, 240, 200)), {"rect": (0.3, 0.52, 0.7, 0.6), "s": (0, 0.25), "v": (0.45, 1)}))
    return ("PackagedNitrogenGas", ops)

ICONES = {
    # ---------------- minerais et matières brutes
    "Lithium": ("OreIron", [("grad", rampe((55, 40, 58), (196, 168, 192), (246, 236, 244)), TOUT)]),
    "TerresRares": ("OreBauxite", [("grad", rampe((30, 15, 38), (120, 70, 140), (220, 170, 235)), TOUT)]),
    "Bore": ("PolymerResin", [("grad", rampe((10, 8, 6), (58, 44, 34), (175, 150, 120)), TOUT)]),
    "Thorium": ("OreUranium", [("grad", rampe((28, 32, 28), (128, 138, 126), (220, 232, 210)), TOUT),
                               ("lueur", (120, 255, 140), 0.25, 3, {"v": (0.85, 1)})]),
    "Iridium": ("OreGold", [("grad", rampe((40, 44, 58), (165, 172, 190), (245, 248, 255)), TOUT)]),
    "Laitier": ("Coal", [("grad", rampe((22, 20, 19), (92, 86, 80), (175, 165, 150)), TOUT)]),
    "BoueRouge": ("PetroleumCoke", [("grad", rampe((40, 10, 4), (150, 55, 28), (235, 150, 110)), TOUT)]),
    "Gypse": ("Stone", [("grad", rampe((92, 84, 72), (222, 214, 196), (255, 252, 244)), TOUT)]),
    "Glace": ("Crystal", [("grad", rampe((60, 110, 150), (170, 220, 245), (245, 252, 255)), TOUT)]),
    "GlaceCarbonique": ("AluminumIngot", [("grad", rampe((120, 130, 140), (225, 232, 238), (255, 255, 255)), TOUT)]),
    # ---------------- poudres (sacs, comme la silice du jeu)
    "CarbonateLithium": ("Silica", [("grad", rampe((95, 55, 85), (236, 196, 224), (255, 242, 250)), {"s": (0, 0.3)})]),
    "NitrureBore": ("Silica", [("grad", rampe((30, 70, 85), (160, 214, 230), (236, 252, 255)), {"s": (0, 0.3)})]),
    "OxydeTerresRares": ("CopperDust", [("grad", rampe((40, 18, 48), (150, 95, 170), (230, 200, 240)), TOUT)]),
    "PoussiereEtoile": ("CopperDust", [("grad", rampe((10, 12, 35), (45, 55, 120), (150, 170, 255)), TOUT),
                                        ("lueur", (200, 210, 255), 0.5, 2, {"v": (0.8, 1)})]),
    # ---------------- lingots, barres, plaques
    "LingotLithium": ("AluminumIngot", [("grad", rampe((70, 66, 60), (200, 196, 186), (252, 250, 244)), TOUT)]),
    "LingotNeodyme": ("IronIngot", [("grad", rampe((18, 20, 30), (82, 88, 112), (200, 210, 240)), TOUT)]),
    "AlliageIrNeutronium": ("FicsiteIngot", [("grad", rampe((20, 12, 36), (95, 70, 140), (215, 200, 255)), TOUT)]),
    "TigeCuivre": ("IronRod", [("grad", rampe((45, 18, 8), (190, 105, 60), (255, 210, 170)), TOUT)]),
    "Graphite": ("IronPlate", [("grad", rampe((5, 5, 6), (28, 28, 32), (105, 107, 114)), TOUT)]),
    "PlaqueNeutronium": ("IronPlate", [("grad", rampe((6, 8, 18), (30, 36, 70), (120, 160, 255)), TOUT)]),
    "CarbureBore": ("SteelIngot", [("grad", rampe((8, 8, 10), (40, 40, 46), (140, 140, 150)), TOUT)]),
    "BlocCompresse": ("CompactedCoal", [("grad", rampe((30, 26, 22), (105, 96, 86), (200, 190, 175)), TOUT)]),
    "VerreNucleaire": ("Plastic", [("grad", rampe((10, 40, 25), (60, 160, 105), (200, 255, 220)), TOUT)]),
    "LaineRoche": ("Fabric", [("grad", rampe((70, 52, 25), (205, 175, 115), (255, 240, 205)), TOUT)]),
    # ---------------- nucléaire
    "UraniumEnrichi": ("UraniumPellet", [("grad", rampe((15, 30, 12), (70, 120, 60), (200, 255, 170)), {"s": (0, 1)}),
                                         ("lueur", (120, 255, 100), 0.35, 3, {"v": (0.8, 1)})]),
    "CelluleThorium": ("UraniumCell", [("grad", rampe((40, 42, 46), (165, 170, 178), (245, 248, 252)), {"h": (40, 75), "s": (0.4, 1)}),
                                       ("ton", 20, 1.0, 1.0, {"h": (100, 180), "s": (0.3, 1)})]),
    "DechetsIrradies": ("PlutoniumWaste", [("grad", rampe((40, 20, 0), (230, 140, 20), (255, 220, 150)), {"h": (40, 75), "s": (0.4, 1)})]),
    "PastilleFusion": ("PlutoniumPellet", [("ton", 140, 1.0, 1.0, {"h": (160, 220), "s": (0.2, 1)}),
                                           ("grad", rampe((25, 20, 24), (90, 80, 88), (190, 180, 186)), {"s": (0, 0.35)})]),
    "PastilleDHe3": ("PlutoniumPellet", [("grad", rampe((60, 64, 70), (200, 208, 215), (255, 255, 255)), {"s": (0, 0.35)}),
                                         ("ton", -20, 1.1, 1.0, {"h": (160, 220), "s": (0.2, 1)})]),
    # ---------------- aimants, bobines, stabilisateurs
    "AimantPermanent": ("Rotor", [("grad", rampe((30, 6, 6), (170, 30, 28), (255, 150, 140)), {"v": (0, 0.6)})]),
    "AimantSupra": ("Stator", [("grad", rampe((10, 20, 40), (70, 130, 200), (210, 240, 255)), {"s": (0, 1), "v": (0, 0.7)}),
                               ("ton", 180, 1.0, 1.1, {"h": (15, 45), "s": (0.4, 1)})]),
    "StabilisateurPlasma": ("CoolingSystem", [("ton", 190, 1.0, 1.05, {"h": (10, 50), "s": (0.35, 1)})]),
    "Monopole": ("Ficsonium", [("grad", rampe((40, 4, 4), (220, 40, 30), (255, 190, 170)), {"h": (35, 80), "s": (0.4, 1)}),
                               ("lueur", (255, 60, 40), 0.35, 5, {"h": (35, 80), "s": (0.4, 1)})]),
    "BobineMonopolaire": ("HighSpeedWire", [("grad", rampe((40, 10, 5), (200, 90, 45), (255, 205, 160)), {"h": (25, 80), "s": (0.2, 1)})]),   # flasques noirs gardés
    "StabilisateurChamp": ("QuantumOscillator", [("ton", 0, 1.0, 1.0, TOUT), ("lueur", (110, 170, 255), 0.35, 6, {"v": (0.85, 1), "s": (0, 0.3)})]),
    # ---------------- matières étranges et cristaux
    "Neutronium": ("ExoticMatter", [("grad", rampe((4, 6, 16), (24, 30, 64), (110, 150, 255)), TOUT)]),
    "MatiereEtrange": ("SAM", [("ton", 190, 1.0, 1.0, {"h": (240, 320)}), ("ton", 190, 1.0, 1.0, {"h": (320, 340)})]),
    "MatiereExotique": ("DarkMatter", [("ton", 50, 1.1, 1.0, {"h": (230, 330), "s": (0.2, 1)})]),
    "CristalStellaire": ("RawQuartz", [("grad", rampe((60, 40, 10), (235, 190, 90), (255, 250, 230)), {"s": (0.1, 1)}),
                                       ("lueur", (255, 220, 140), 0.45, 6, {"v": (0.9, 1)})]),
    "BlindageEtrange": ("SteelPlateReinforced", [("grad", rampe((6, 20, 22), (30, 110, 105), (160, 240, 225)), {"s": (0.15, 1)})]),
    "ProcesseurQuarks": ("TemporalProcessor", [("ton", 230, 1.0, 1.0, {"h": (230, 320), "s": (0.2, 1)})]),
    # ---------------- énergie et trous noirs
    "TrouNoir": ("QuantumCrystal", [("grad", rampe((1, 1, 3), (8, 5, 14), (22, 14, 40), (50, 34, 80)), {"rect": (0.36, 0.15, 0.66, 0.62), "s": (0, 0.6), "v": (0, 0.75)}),
                                    ("trounoir", 0.5, 0.37, 0.08)]),
    "TrouNoirEncapsule": ("SingularityCell", [("grad", rampe((4, 2, 10), (60, 30, 90), (200, 160, 255)), {"rect": (0.15, 0.0, 0.85, 0.72), "s": (0, 0.25)})]),
    "CapsuleTrouNoir": ("SingularityCell", [("grad", rampe((20, 22, 26), (120, 124, 130), (230, 232, 236)), {"rect": (0.15, 0.0, 0.85, 0.72), "s": (0, 0.25)})]),
    "Antimatiere": ("SingularityCell", [("grad", rampe((10, 30, 40), (90, 200, 230), (240, 255, 255)), {"rect": (0.15, 0.0, 0.85, 0.72), "s": (0, 0.25)}),
                                        ("lueur", (140, 240, 255), 0.4, 8, {"rect": (0.3, 0.15, 0.7, 0.6), "v": (0.8, 1)})]),
    "ChargeNeutrons": ("ElectromagneticControlRod", [("ton", 140, 1.0, 1.0, {"h": (40, 75), "s": (0.4, 1)})]),
    "EmetteurLaser": ("CrystalOscillator", [("ton", 140, 1.0, 1.0, {"h": (30, 70), "s": (0.35, 1)})]),
    "BatteriePhotonique": ("Battery", [("grad", rampe((60, 40, 5), (240, 180, 40), (255, 245, 200)), {"s": (0, 0.2), "v": (0.55, 1)})]),
    "ChargePropulsion": ("PackagedIonizedFuel", [("ton", 190, 1.0, 1.0, {"h": (330, 30), "s": (0.4, 1)})]),
    # ---------------- espace et Arche
    "CapsuleOrbitale": ("SpaceElevatorPart_12", [("ton", 0, 1.0, 1.0, TOUT)]),
    "SondeExtraction": ("SpaceElevatorPart_5", [("ton", 0, 1.0, 1.0, TOUT)]),
    "ArcheCoque": ("SpaceElevatorPart_1", [("grad", rampe((14, 8, 26), (80, 60, 120), (200, 190, 240)), {"s": (0, 0.25)})]),
    "ArchePropulseur": ("SpaceElevatorPart_11", [("ton", 230, 1.0, 1.0, {"h": (20, 70), "s": (0.35, 1)}),
                                                 ("lueur", (190, 80, 255), 0.3, 6, {"h": (250, 280), "s": (0.4, 1)})]),
    "ArcheMoteur": ("SpaceElevatorPart_6", [("ton", -110, 1.0, 1.0, {"h": (100, 180), "s": (0.3, 1)})]),
    "ArcheCoeur": ("SpaceElevatorPart_10", [("ton", 180, 1.0, 1.05, {"h": (330, 30), "s": (0.4, 1)})]),
    # ---------------- bidons
    "BidonOxygene": bouteille((90, 160, 240)),
    "BidonArgon": bouteille((170, 100, 230)),
    "BidonMethane": bouteille((120, 190, 225)),
    "BidonHelium": bouteille((245, 205, 90)),
    "BidonDeuterium": bouteille((240, 130, 185)),
    "BidonTritium": bouteille((100, 220, 130), bande=(240, 190, 30)),
    "BidonAzoteLiquide": ("PackagedWater", [("grad", rampe((60, 90, 110), (190, 225, 245), (250, 255, 255)), {"h": (180, 240), "s": (0.2, 1)})]),
    "BidonEauLourde": ("PackagedWater", [("grad", rampe((8, 16, 50), (40, 70, 170), (150, 180, 255)), {"h": (180, 240), "s": (0.2, 1)})]),
    # ---------------- fluides : le tube du jeu, rempli de la couleur du fluide
    "EauLourde": tube((60, 100, 200)), "AzoteLiquide": tube((120, 205, 250), plus=[("givre", (240, 250, 255), 0.95, None)]), "EauChaude": tube((222, 96, 74), plus=[("bulles", (255, 226, 214), 22, FLUIDE)]),
    "SaumureLithium": tube((244, 196, 214)), "SolutionTerresRares": tube((170, 105, 195)), "AcideBorique": tube((206, 226, 70)),
    "CarburantOxygene": tube((226, 62, 34)), "AirAmbiant": gaz((206, 212, 218), plus=[("filets", (255, 255, 255), 0.85, 2, GAZ)]), "Oxygene": gaz((110, 180, 255)),
    "Plasma": gaz((255, 80, 220), True), "Hydrogene": gaz((255, 226, 232)), "Ammoniac": gaz((165, 220, 195)),
    "Argon": gaz((185, 110, 255)), "GazToxique": gaz((150, 205, 55)), "Deuterium": gaz((255, 140, 195)),
    "Tritium": gaz((110, 255, 145), True), "Helium": gaz((255, 222, 40)), "GazHelium": gaz((158, 122, 62), plus=[("filets", (96, 74, 40), 0.7, 6, GAZ)]),
    "CO2": gaz((104, 108, 114)), "Methane": gaz((22, 128, 126)), "UF6": gaz((138, 158, 82)),
    "MethaneBrut": gaz((96, 104, 50), plus=[("filets", (52, 54, 26), 0.7, 9, GAZ)]), "PlasmaQG": gaz((255, 128, 22), True, plus=[("coeur", (255, 246, 214), 0.95, GAZ)]), "Helium3": gaz((190, 255, 225), True),
}

if __name__ == "__main__":
    SRC, OUT = sys.argv[1], sys.argv[2]
    SEULS = set(sys.argv[3:])
    os.makedirs(OUT, exist_ok=True)
    n = 0
    import json
    jp = os.path.join(os.path.dirname(os.path.abspath(__file__)), "objets_jeu.json")
    DESSINES = {k for k, v in json.load(open(jp, encoding="utf-8")).items() if v.get("base") == "design" or v.get("retouche")} if os.path.exists(jp) else set()
    for nom, (base, ops) in ICONES.items():
        if SEULS and nom not in SEULS: continue
        if nom in DESSINES: continue          # icône faite par design_objets.py ou retouches_jeu.py
        applique(nom, base, ops); n += 1
    print("icônes :", n)
