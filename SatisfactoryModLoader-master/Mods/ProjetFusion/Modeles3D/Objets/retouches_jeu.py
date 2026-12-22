"""Retouches des objets tirés du jeu (22/12, choix de tktoma sur la page d'analyse : pistes + remarques).
Le maillage du jeu reste celui de maillages_jeu.py ; la texture est repeinte (couleur franche, symbole chimique, marquages),
une carte T_<Nom>_MRE est peinte ici (R métal, G rugosité, B lumière) et l'icône est rendue depuis le modèle :
l'icône et l'objet en jeu montrent la même chose.
python3 retouches_jeu.py -- <extraction PFExtract (dossier objets/)> <icônes de sortie> [Nom ...]
"""
import os, sys, json
A_ = sys.argv[sys.argv.index("--") + 1:]; EXT, ICO, CHOIX = A_[0], A_[1], A_[2:]
ICI_R = os.path.dirname(os.path.abspath(__file__)); SRC = os.path.join(ICI_R, "design_objets.py")
sys.argv = [SRC]; __file__ = SRC
exec(compile(open(SRC, encoding="utf-8").read().split("# ================================================================== boucle")[0], SRC, "exec"))
import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter
ICI = ICI_R; T_ = 1024
GRAS = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"

def lit(nom, mode="RGB"): return np.asarray(Image.open(os.path.join(EXT, "tex", nom + ".png")).convert(mode).resize((T_, T_), Image.LANCZOS)).astype(np.float32) / 255
def lum(a): return a @ np.array([.299, .587, .114], np.float32)
def degrade(L, s, m, c, lo=0.0, hi=1.0):
    L = np.clip((L - lo) / (hi - lo), 0, 1); P = [0, .55, 1]; K = np.array([s, m, c], np.float32) / 255
    return np.stack([np.interp(L, P, K[:, k]) for k in range(3)], -1).astype(np.float32)
def zone(x0, y0, x1, y1):
    m = np.zeros((T_, T_), np.float32); m[int(y0 * T_):int(y1 * T_), int(x0 * T_):int(x1 * T_)] = 1; return m
def melange(a, b, m): return a * (1 - m[..., None]) + b * m[..., None]
def bruit(graine, taille):
    r = np.random.RandomState(graine).rand(taille, taille); return np.asarray(Image.fromarray((r * 255).astype("uint8")).resize((T_, T_), Image.BICUBIC)).astype(np.float32) / 255
def pose(bc, mre, vign, cx, cy, rot=0, met=0.05, rug=0.55, lumi=0.0, use=0.25):
    """Colle une vignette RGBA (marquage) sur la texture, légèrement usée."""
    v = vign.rotate(rot, expand=True, resample=Image.BICUBIC); a = np.asarray(v).astype(np.float32) / 255; h, w = a.shape[:2]; x, y = int(cx * T_ - w / 2), int(cy * T_ - h / 2)
    x0, y0, x1, y1 = max(x, 0), max(y, 0), min(x + w, T_), min(y + h, T_); a = a[y0 - y:y1 - y, x0 - x:x1 - x]
    al = a[..., 3] * (1 - use * (bruit(7, 180)[y0:y1, x0:x1] > .72))
    bc[y0:y1, x0:x1] = bc[y0:y1, x0:x1] * (1 - al[..., None]) + a[..., :3] * al[..., None]
    for k, val in enumerate((met, rug, lumi)): mre[y0:y1, x0:x1, k] = mre[y0:y1, x0:x1, k] * (1 - al) + val * al
def symbole(texte, h, encre, fond=None, bord=None, marge=.28, exposant=None):
    """Texte chimique : les chiffres après une lettre passent en indice ; exposant = nombre de masse devant."""
    G, P = ImageFont.truetype(GRAS, h), ImageFont.truetype(GRAS, int(h * .6)); morceaux = [(exposant, P, -.02)] if exposant else []
    for i, c in enumerate(texte): morceaux.append((c, P, .42) if c.isdigit() and i else (c, G, 0))
    w = sum(f.getlength(t) for t, f, _ in morceaux); m = int(h * marge); im = Image.new("RGBA", (int(w + 2 * m), int(h * 1.25 + m)), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    if fond: d.rounded_rectangle((0, 0, im.width - 1, im.height - 1), h * .14, fill=(*fond, 255), outline=(*(bord or encre), 255), width=max(2, h // 14))
    x = m
    for t, f, dy in morceaux: d.text((x, m * .35 + dy * h), t, font=f, fill=(*encre, 255)); x += f.getlength(t)
    return im
def trefle(r, encre=(20, 18, 10), fond=(250, 200, 40)):
    K = 4; R = r * K; im = Image.new("RGBA", (2 * R, 2 * R), (0, 0, 0, 0)); d = ImageDraw.Draw(im); d.ellipse((0, 0, 2 * R - 1, 2 * R - 1), fill=(*fond, 255), outline=(*encre, 255), width=R // 12)
    for a in (30, 150, 270): d.pieslice((R * .2, R * .2, R * 1.8, R * 1.8), a - 30 + 0, a + 30, fill=(*encre, 255))
    d.ellipse((R * .7, R * .7, R * 1.3, R * 1.3), fill=(*fond, 255)); d.ellipse((R * .8, R * .8, R * 1.2, R * 1.2), fill=(*encre, 255)); return im.resize((2 * r, 2 * r), Image.LANCZOS)

# ---------------------------------------------------------------- bouteilles de gaz (TX_PressureTank : corps x 0-0,66 / y 0,06-0,62, épaules et col sombres)
def bouteille(sombre, vif, clair, texte, exposant=None, encre=(250, 250, 248), bande=None, radio=False):
    a = lit("TX_PressureTank_Albedo"); L = lum(a); S = a.max(-1) - a.min(-1)
    # retirer le losange « NITROGEN » du jeu (0,496 ; 0,472)
    yy, xx = np.mgrid[0:T_, 0:T_] / T_; los = (np.abs(xx - .496) + np.abs(yy - .472)) < .052
    haut = yy < .4925; a[los & haut] = (.83, .83, .83); a[los & ~haut] = (.17, .175, .18); L = lum(a); S = a.max(-1) - a.min(-1)
    corps = np.clip((L - .42) / .12, 0, 1) * np.clip((.16 - S) / .05, 0, 1); corps[int(.64 * T_):, :int(.37 * T_)] = 0
    ray = np.clip(bruit(3, 40) * .5 + bruit(5, 220) * .5, 0, 1)
    b = degrade(np.clip((L - .5) / .4, 0, 1) * .72 + .2 * ray, sombre, vif, clair)
    use = np.clip((bruit(11, 26) - .70) * 8, 0, 1) * np.clip((bruit(12, 300) - .35) * 3, 0, 1) * .5; b = melange(b, np.full_like(b, .42), use)
    bc = melange(a, b, corps); mre = np.stack([np.where(corps > .5, .15 + .6 * use, np.where(S > .16, .9, .35)), np.where(corps > .5, .42 + .12 * ray, .5), np.zeros((T_, T_))], -1).astype(np.float32)
    # le corps est en deux moitiés : x 0-1/3 à l'endroit, x 1/3-2/3 tête en bas (y' = 0,68 - y)
    def tour(y0, y1): return (zone(0, y0, 1 / 3, y1) + zone(1 / 3, .68 - y1, 2 / 3, .68 - y0)) * corps
    for y0, y1, c in ((.212, .246, bande or (236, 236, 230)), (.555, .575, (40, 42, 46))):
        m = tour(y0, y1); bc = melange(bc, np.broadcast_to(np.array(c, np.float32) / 255, bc.shape) * (.86 + .14 * ray[..., None]), m)
    if bande:                                        # chevrons sur la bande des gaz radioactifs
        m = tour(.212, .246) * (((xx * 28 + yy * 28) % 1) < .5); bc = melange(bc, np.full_like(bc, .07), m)
    v = symbole(texte, 104, encre, exposant=exposant); v = v if v.width < 230 else v.resize((230, int(v.height * 230 / v.width)), Image.LANCZOS)
    for x, r, sy in ((.205, 0, 1), (.495, 180, -1)):
        pose(bc, mre, v, x, .34 + sy * (.0 if not radio else -.02), r)
        if radio: pose(bc, mre, trefle(56), x, .34 + sy * .12, r)
    return bc, mre
def eau_lourde():
    a = lit("TX_PackagedWater_BC"); L = lum(a); L = np.asarray(Image.fromarray((L * 255).astype("uint8")).filter(ImageFilter.GaussianBlur(3))).astype(np.float32) / 255
    bc = degrade(L, (6, 12, 44), (30, 62, 168), (150, 184, 255), float(np.percentile(L, 2)), float(np.percentile(L, 99)))
    mre = np.stack([np.full((T_, T_), .05), .3 + .15 * bruit(3, 60), np.zeros((T_, T_))], -1).astype(np.float32)
    for y in (.72, .22): pose(bc, mre, symbole("D2O", 110, (18, 30, 84), (240, 243, 250), (18, 30, 84)), .22, y, 90)
    return bc, mre
# ---------------------------------------------------------------- sacs : le rond du logo est à (0,659 ; 0,618), rayon 0,127
def sac(tex, s, m, c, texte, encre, bande, exposant=None):
    a = lit(tex); yy, xx = np.mgrid[0:T_, 0:T_] / T_; r = np.hypot(xx - .659, yy - .618); L = lum(a); dedans = r < .137
    flou = np.asarray(Image.fromarray((L * 255).astype("uint8")).filter(ImageFilter.GaussianBlur(5))).astype(np.float32) / 255; med = float(np.median(L[(r > .14) & (r < .2)]))
    L = np.where(dedans, med + (bruit(5, 128) - .5) * .05, L)
    bc = degrade(L, s, m, c, float(np.percentile(L, 3)), float(np.percentile(L, 98))); K = np.array(bande, np.float32) / 255
    mre = np.stack([np.full((T_, T_), .02), .78 + .1 * bruit(4, 90), np.zeros((T_, T_))], -1).astype(np.float32)
    for y0, y1 in ((.335, .365), (.785, .815)): bc = melange(bc, np.broadcast_to(K, bc.shape) * (.75 + .5 * (L[..., None] - med) + .12), zone(.42, y0, .93, y1))
    im = Image.new("RGBA", (290, 290), (0, 0, 0, 0)); d = ImageDraw.Draw(im); d.ellipse((6, 6, 283, 283), outline=(*encre, 255), width=12)
    v = symbole(texte, 84, encre, exposant=exposant); k = min(1, 236 / v.width); v = v.resize((int(v.width * k), int(v.height * k)), Image.LANCZOS); im.alpha_composite(v, (145 - v.width // 2, 145 - v.height // 2))
    pose(bc, mre, im, .659, .618, use=.35); return bc, mre
def tige_cuivre():
    a = lit("TX_IronRod_BC"); L = lum(a); bc = degrade(np.asarray(Image.fromarray((L * 255).astype('uint8')).filter(ImageFilter.GaussianBlur(7))).astype(np.float32) / 255 * .75 + .25 * L, (150, 70, 38), (224, 126, 74), (255, 200, 160), float(np.percentile(L, 1)) - .05, float(np.percentile(L, 99)) + .05)
    pat = np.clip((bruit(8, 14) - .72) * 5, 0, 1) * .35; bc = melange(bc, np.full_like(bc, 1) * np.array([.30, .44, .36], np.float32), pat)      # un peu de vert-de-gris
    return bc, np.stack([1 - pat, .26 + .2 * bruit(4, 200) + .4 * pat, np.zeros((T_, T_))], -1).astype(np.float32)
def uranium():
    a = lit("TX_UraniumPellets_BC"); L = lum(a); yy, xx = np.mgrid[0:T_, 0:T_] / T_; bc = degrade(L, (6, 16, 8), (38, 74, 40), (120, 170, 96), .15, .78)
    veine = np.clip(1 - np.abs(bruit(21, 9) * .6 + bruit(22, 26) * .3 + bruit(23, 70) * .1 - .5) * 26, 0, 1); bc = melange(bc, np.full_like(bc, 1) * np.array([.42, .95, .30], np.float32), veine * .28)
    lu = np.zeros((T_, T_), np.float32)
    for cx, cy, r in ((.188, .19, .184), (.743, .282, .215), (.37, .683, .302)):       # tranche des pastilles : liseré qui luit
        d = np.hypot(xx - cx, yy - cy); an = np.clip(1 - np.abs(d - r * .955) / .007, 0, 1); lu = np.maximum(lu, an); bc = melange(bc, np.full_like(bc, 1) * np.array([.55, 1, .35], np.float32), an)
    mre = np.stack([np.full((T_, T_), .55), .42 + .25 * bruit(4, 120), np.maximum(lu * .30, veine * .015)], -1).astype(np.float32)
    v = symbole("HEU", 78, (225, 255, 205), marge=.1)
    for cx, cy in ((.188, .19), (.743, .282)): pose(bc, mre, v, cx, cy, 180, lumi=.12, use=.4)
    return bc, mre
def cellule():
    a = lit("TX_UraniumCell_BC"); r_ = lit("TX_UraniumCell_Relf"); L = lum(a); jaune = np.clip((a[..., 0] - a[..., 2] - .25) * 6, 0, 1); yy, xx = np.mgrid[0:T_, 0:T_] / T_
    bc = melange(a, degrade(L, (52, 60, 56), (176, 186, 176), (238, 244, 236), .15, .85), jaune); fente = np.clip((r_[..., 2] - .35) * 4, 0, 1) * (yy > .4)
    m = zone(0, .74, 1, .775) * jaune; bc = melange(bc, np.full_like(bc, 1) * np.array([.36, .55, .30], np.float32), m)        # bande thorium
    fente = np.asarray(Image.fromarray((fente * 255).astype("uint8")).filter(ImageFilter.MaxFilter(5))).astype(np.float32) / 255; bc = melange(bc, np.full_like(bc, 1) * np.array([.45, 1, .55], np.float32), fente)
    haut = np.zeros((T_, T_), np.float32)
    for cx, cy, r in ((.314, .125, .062), (.115, .273, .085)): haut = np.maximum(haut, np.clip(1 - np.abs(np.hypot(xx - cx, yy - cy) - r) / .008, 0, 1))
    bc = melange(bc, np.full_like(bc, 1) * np.array([.45, 1, .55], np.float32), haut)
    mre = np.stack([np.clip(1 - jaune, 0, 1) * .85, .38 + .2 * bruit(4, 120), np.maximum(fente, haut) * .8], -1).astype(np.float32)
    for x in (.36, .86): pose(bc, mre, symbole("Th", 58, (24, 40, 26), marge=.1), x, .665)
    return bc, mre
def bobine():
    a = lit("TX_QuickWire_BC"); L = lum(a); yy, xx = np.mgrid[0:T_, 0:T_] / T_; fil = (yy > .565).astype(np.float32) * np.clip((L - .25) * 6, 0, 1)
    w = degrade(L * .7 + .3 * bruit(3, 200), (92, 30, 12), (206, 98, 48), (255, 186, 134), .3, .95); sill = .62 + .38 * np.abs(np.sin(yy * T_ * np.pi / 9)); bc = melange(a * 1.35, w * sill[..., None], np.where(yy > .565, np.maximum(fil, .75 * (yy > .64)), 0))
    lu = np.zeros((T_, T_), np.float32)
    for cx, cy, r in ((.223, .413, .195), (.765, .398, .19)):
        an = np.clip(1 - np.abs(np.hypot(xx - cx, yy - cy) - r) / .012, 0, 1); bc = melange(bc, np.full_like(bc, 1) * np.array([.92, .42, .16], np.float32), an)
    for y in (.74, .88): m = zone(0, y - .008, 1, y + .008); bc = melange(bc, np.full_like(bc, 1) * np.array([1, .30, .20], np.float32), m); lu = np.maximum(lu, m)
    return bc, np.stack([np.where(yy > .565, 1.0, .25) * (1 - lu), .3 + .22 * bruit(4, 150), lu * .55], -1).astype(np.float32)

OBJ = {   # nom : (fabrication, relief du jeu, rotation de l'objet pour l'icône)
    "BidonOxygene": (lambda: bouteille((14, 50, 110), (44, 128, 226), (150, 206, 255), "O2"), "TX_PressureTank_Normal", 0),
    "BidonArgon": (lambda: bouteille((50, 18, 84), (138, 62, 200), (214, 164, 250), "Ar"), "TX_PressureTank_Normal", 0),
    "BidonMethane": (lambda: bouteille((6, 40, 42), (20, 104, 102), (110, 190, 180), "CH4"), "TX_PressureTank_Normal", 0),
    "BidonHelium": (lambda: bouteille((112, 76, 6), (240, 184, 26), (255, 232, 140), "He", encre=(38, 30, 12)), "TX_PressureTank_Normal", 0),
    "BidonDeuterium": (lambda: bouteille((110, 26, 66), (228, 84, 150), (255, 188, 216), "D2"), "TX_PressureTank_Normal", 0),
    "BidonTritium": (lambda: bouteille((14, 74, 34), (48, 176, 88), (164, 240, 180), "T2", bande=(248, 196, 36), radio=True), "TX_PressureTank_Normal", 0),
    "BidonEauLourde": (eau_lourde, "TX_PackagedWater_N", 0),
    "CarbonateLithium": (lambda: sac("TX_Silica_BC", (112, 68, 100), (232, 186, 216), (255, 240, 250), "Li2CO3", (84, 30, 74), (196, 92, 160)), "TX_Silica_N", 180),
    "OxydeTerresRares": (lambda: sac("TX_CopperDust_Albedo", (38, 18, 46), (112, 66, 130), (196, 150, 214), "Nd2O3", (246, 226, 250), (238, 150, 60)), "TX_CopperDust_Normal", 180),
    "TigeCuivre": (tige_cuivre, "TX_IronRod_N", 0), "UraniumEnrichi": (uranium, "TX_UraniumPellets_N", 0),
    "CelluleThorium": (cellule, "TX_UraniumCell_N", 0), "BobineMonopolaire": (bobine, "TX_QuickWire_N", 0),
}
jp = os.path.join(ICI, "objets_jeu.json"); D = json.load(open(jp, encoding="utf-8"))
for nom, (f, relief, tourne) in OBJ.items():
    if CHOIX and nom not in CHOIX: continue
    bc, mre = f(); fic = {}
    for suf, a in (("BC", bc), ("MRE", mre)): fic[suf] = os.path.join(ICI, "T_%s_%s.png" % (nom, suf)); Image.fromarray((np.clip(a, 0, 1) * 255).astype("uint8")).save(fic[suf])
    e = D[nom]["emplacements"][0]; e.update({"texture": "T_%s_BC" % nom, "refl_mod": "T_%s_MRE" % nom, "lumiere": 4.0, "mode": "retouche"}); D[nom]["retouche"] = True
    SC = scene_vide(); bpy.ops.import_scene.fbx(filepath=os.path.join(ICI, "SM_%s.fbx" % nom)); o = [x for x in bpy.context.selected_objects if x.type == "MESH"][0]
    o.data.transform(Matrix.Rotation(math.radians(tourne), 4, "Z")); imgs = {k: bpy.data.images.load(p) for k, p in fic.items()}; imgs["MRE"].colorspace_settings.name = "Non-Color"
    p = os.path.join("/tmp", "n_%s.png" % nom); n = lit(relief); n[..., 1] = 1 - n[..., 1]; q = n[..., :2] * 2 - 1; n[..., 2] = np.sqrt(np.clip(1 - (q ** 2).sum(-1), 0, 1)) * .5 + .5; Image.fromarray((n * 255).astype("uint8")).save(p); imgs["N"] = bpy.data.images.load(p); imgs["N"].colorspace_settings.name = "Non-Color"
    m = mat_cuit(nom, imgs)
    for i in range(len(o.data.materials)): o.data.materials[i] = m
    cam = eclairage(); icone(o, nom, cam, os.path.join(ICO, "T_%s.png" % nom), 512, 40); print("RETOUCHE", nom)
json.dump(D, open(jp, "w", encoding="utf-8"), indent=1, ensure_ascii=False)
