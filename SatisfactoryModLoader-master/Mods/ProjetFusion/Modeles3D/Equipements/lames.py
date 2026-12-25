# -*- coding: utf-8 -*-
"""Blade Runners Mk2 (2026-12-25, tktoma : « un Décathlon Mk2 qui permet un double saut »). Même atelier que equipements.py (repris par exec).
Repère : celui de SK_JumpingStiltLeft_02 du jeu, une jambe (genou à l'origine, pied à z = -55, dos vers +Y ici, -Y dans Unreal).
  Propulseur  bloc à deux tuyères et cœur photonique, au dos du mollet, avec deux chevrons lumineux (les deux sauts). Posé en jeu sur les lames
              du jeu, une fois par jambe (il est symétrique) : PFDoubleJump.cpp.
  Lame        une jambe complète, pour l'objet au sol et l'icône seulement.
python3 lames.py -- <dossier des icônes>   APERCU=1 : aperçu rapide dans /tmp/pf_design"""
import os
_ici = os.path.dirname(os.path.abspath(__file__))
_s = open(os.path.join(_ici, "equipements.py"), encoding="utf-8").read()
_a, _r = _s.split("# nom : dessin, montage", 1)
_b = _r[_r.index("def assemble("):].replace("{\"HoverMk2\": 0.45, \"Bouclier\": 0.6}.get(nom, 1.4)", "1.0")
_b = _b[:_b.index("# ================================================================== effets")]
__file__ = os.path.join(_ici, "equipements.py")
exec(compile(_a, "equipements_a", "exec"))
PROFIL = Matrix(((0, 0, 1, 0), (1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 0, 1)))          # contour (y, z), épaisseur selon X

def ruban(axe, ep):
    """Contour fermé d'épaisseur ep autour d'une ligne (y, z), arrondie."""
    pts = [Vector(p) for p in axe]
    for _ in range(2): pts = [pts[0]] + [p * (1 - t) + q * t for p, q in zip(pts, pts[1:]) for t in (.25, .75)] + [pts[-1]]
    g, d = [], []
    for i, p in enumerate(pts):
        t = (pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]).normalized(); n = Vector((-t.y, t.x)); g.append(tuple(p + n * ep / 2)); d.append(tuple(p - n * ep / 2))
    return g + d[::-1]
def lame(axe, ep, larg, mat, x=0.0, b=0.3): return plaque(ruban(axe, ep), larg, mat, Matrix.Translation((x, 0, 0)) @ PROFIL, bevel=b)
def biais(p, angle): return Matrix.Translation(p) @ Matrix.Rotation(angle, 4, "X")

def LamesMk2():
    lueur = matiere("lueur", (90, 205, 255), lum=3.2, lum_rgb=(70, 200, 255)); coeur = matiere("coeur", (150, 235, 255), lum=4.0, lum_rgb=(90, 215, 255))
    A = math.radians(20)                                 # pente du dos de la lame
    # ------------------------------------------------ propulseur
    piece("Propulseur")
    B = biais((0, 20.5, -11), A)                         # au dos du montant ; Z local le long du montant, Y local vers l'extérieur
    def pose(objs): place(objs, B)
    g = groupe(lambda: (boite(12.5, 3.0, 15, loc=(0, 0.6, 0), mat=SOMBRE, bevel=0.7), boite(9.5, 3.4, 11.5, loc=(0, 2.8, 0.6), mat=ORANGE, bevel=0.8)))
    pose(g)
    for z in (6.2, -6.2): pose(groupe(lambda: boite(5.4, 3.2, 1.7, loc=(0, -1.5, z), mat=ACIER, bevel=0.35)))                                          # pattes de fixation
    for k, z in enumerate((1.0, 4.0)):                   # deux chevrons : le premier saut, puis le second
        c = [(-3.0, z - 1.6), (0, z + 0.7), (3.0, z - 1.6), (3.0, z - 0.2), (0, z + 2.1), (-3.0, z - 0.2)]
        o = prisme(c, 0.7, mat=lueur); o.data.transform(Matrix.Translation((0, 4.75, 0)) @ Matrix.Rotation(PI / 2, 4, "X")); pose([o])
    pose(groupe(lambda: (cyl(1.0, 5.4, loc=(0, 4.4, -2.9), rot=(0, PI / 2, 0), mat=coeur, n=16), cyl(1.35, 1.0, loc=(-2.9, 4.4, -2.9), rot=(0, PI / 2, 0), mat=ACIER, n=16), cyl(1.35, 1.0, loc=(2.9, 4.4, -2.9), rot=(0, PI / 2, 0), mat=ACIER, n=16))))
    for s in (-1, 1):                                    # tuyères
        T = biais((s * 7.6, 22.5, -12.5), A)
        revol([(0, 7.2), (1.8, 7.2), (2.9, 6.2), (3.3, 4.6), (3.3, -2.6), (2.5, -3.6), (0, -3.6)], GRIS, T, n=28)
        revol([(3.25, 3.6), (3.75, 3.2), (3.75, 1.8), (3.25, 1.4)], ORANGE, T, n=28); revol([(3.25, -0.8), (3.7, -1.1), (3.7, -2.0), (3.25, -2.3)], ACIER, T, n=28)
        revol([(1.9, -3.4), (2.5, -4.6), (3.7, -7.4), (3.3, -7.5), (2.1, -4.8), (1.5, -3.5), (1.9, -3.4)], SOMBRE, T, n=28)                                  # cornet
        revol([(3.32, -7.45), (3.72, -7.35), (3.95, -7.9), (3.6, -8.2), (3.32, -7.45)], lueur, T, n=28); revol([(0, -4.2), (1.9, -4.2), (1.9, -4.8), (0, -4.8)], coeur, T, n=20)
        cable([(s * 4.2, 21.8, -4.6), (s * 6.0, 21.2, -3.0), (s * 7.4, 20.6, -4.6)], 0.55, CAOUTCHOUC)
        barre((s * 4.6, 21.6, -13.6), (s * 7.4, 22.6, -13.6), 1.0, ACIER, n=12)
    # ------------------------------------------------ une jambe complète (objet, icône)
    piece("Lame")
    lame([(9, 5), (15, -8), (20, -21)], 3.4, 8.5, SOMBRE); lame([(10.6, 1), (15.4, -9), (18.6, -17)], 3.6, 6.2, GRIS)                                    # montant du dos
    barre((0, 19.6, -20), (0, 24.5, -31), 1.5, ACIER, n=16); barre((0, 19.2, -19), (0, 21.6, -24.5), 2.4, SOMBRE, n=18)                              # vérin
    lame([(23.5, -29), (29, -27), (34.5, -37), (31, -45), (22, -51), (8, -53.6)], 2.0, 6.4, ORANGE); lame([(26.5, -28.4), (28.8, -30), (26, -43), (17, -51.6)], 1.5, 4.0, ACIER)
    for x in (-9.6, 9.6):                                # montants des côtés, en feuille
        lame([(-1, 2), (-7, -14), (-4.5, -30), (0, -42)], 1.7, 1.5, ACIER, x); lame([(4, 2), (7, -14), (5.4, -30), (1.6, -42)], 1.7, 1.5, ACIER, x)
        for z, w in ((-10, 5.6), (-21, 5.6)): barre((x, -w, z - 2), (x, w, z + 1.5), 0.6, ORANGE, n=10)
        cyl(3.6, 2.4, loc=(x * 1.12, 1.5, 1.5), rot=(0, PI / 2, 0), mat=ORANGE, n=24, bevel=0.4); cyl(1.5, 3.2, loc=(x * 1.15, 1.5, 1.5), rot=(0, PI / 2, 0), mat=ACIER, n=16)
    revol([(9.6, -5), (11.4, -5.6), (12.0, 0), (11.4, 5.6), (9.6, 5), (9.6, -5)], SOMBRE, Matrix.Translation((0, 0, 1.0)), n=36)                       # collier du genou
    plaque([(-12.6, -8), (-10.6, -10.4), (-9.0, 6.6), (-13.0, 6.6)], 15, ORANGE, PROFIL, bevel=0.6)
    revol([(6.8, -2), (8.2, -2.2), (8.2, 2.2), (6.8, 2), (6.8, -2)], SOMBRE, Matrix.Translation((0, 0, -37.5)), n=32); revol([(8.15, -.7), (8.7, -.7), (8.7, .7), (8.15, .7)], ORANGE, Matrix.Translation((0, 0, -37.5)), n=32)
    for x in (-8.6, 8.6): boite(2.0, 4.6, 5.0, loc=(x, 0, -39), mat=GRIS, bevel=0.5); barre((x, 0, -41), (x * .72, 1.5, -51), 1.1, ACIER, n=12)         # cheville
    boite(12.5, 14, 2.4, loc=(0, 2.0, -52.3), mat=GRIS, bevel=0.6); boite(9.5, 6, 3.0, loc=(0, -5.6, -50.8), mat=ORANGE, bevel=0.8)                       # semelle
    for k in range(5): boite(11, 1.6, 1.6, loc=(0, -3.4 + 2.9 * k, -54.0), mat=CAOUTCHOUC, bevel=0.3)

def monte(P):
    I = Matrix.Identity(4)
    return [(n, (x, 0, 0), 1, I) for x in (-15.5, 15.5) for n in ("Lame", "Propulseur")]
EQUIPEMENTS = {"LamesMk2": (LamesMk2, monte, 1.0, 0.8, (0.95, 1.25, 0.45))}
exec(compile(_b, "equipements_b", "exec"))
if not APERCU: os.remove(os.path.join(EQ, "SM_LamesMk2_Lame.fbx"))      # la jambe seule ne sert pas en jeu
