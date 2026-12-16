"""Tour de refroidissement du Projet Fusion — v2 (2026-12-15) : vraie tour à tirage naturel de 18 m (10 × 10 m au sol) :
coque hyperbolique en béton sur une couronne de poteaux en V, bassin d'eau froide, colonne montante d'eau chaude,
station de pompage, prise sur poteau libre, échelle à crinoline, passerelle et feux de balisage au sommet.
"""
import sys, os, math
ICI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(ICI, "..", "..", "commun"))
from pf_commun import *
import pf_commun as C
from pf_machines import *

NOM = "TourRefroidissement"
OUT = debut(sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/home/claude/m3d/machines/" + NOM)
P = C.body_parts
RAC = {"FGPipeConnectionFactory": {"pos": [-500, 0, 175], "yaw": 180},
       "FGPipeConnectionFactory1": {"pos": [500, 0, 175], "yaw": 0},
       "FGPowerConnection": {"pos": [0, -500, 300], "yaw": -90}}

pieds(475, 475, pas=140)
Z0 = dalle(485, 485)
raccords(NOM, RAC)
# bassin d'eau froide (anneau de béton) + eau
lathe([(Z0, 460), (Z0 + 90, 460), (Z0 + 90, 430)], 48, "gris", axe="Z", lisse=False)
lathe([(Z0 + 90, 430), (Z0 + 10, 430)], 48, "gris", axe="Z", interieur=True)
cyl(430, 6, (0, 0, Z0 + 60), "secondaire", 0, verts=48)
# persiennes d'entrée d'air entre les poteaux (avant : une fente où l'on voyait à travers la tour)
ZB = 300.0
for z in range(int(Z0 + 115), int(ZB), 38):
    cyl(418, 20, (0, 0, z), "acier", 0, verts=48, tube=4)
# couronne de poteaux en V
for k in range(24):
    a = 2 * math.pi * k / 24; b = a + 2 * math.pi / 48 * (1 if k % 2 else -1)
    poutre((440 * math.cos(a), 440 * math.sin(a), Z0 + 90), (420 * math.cos(b), 420 * math.sin(b), ZB + 5), 22, "gris", 1)
# coque hyperbolique
HT = 1780.0
prof = []
for i in range(17):
    t = i / 16
    z = ZB + t * (HT - ZB)
    r = 300 + 135 * (1 - t / 0.72) ** 2 if t < 0.72 else 300 + 40 * ((t - 0.72) / 0.28) ** 2
    prof.append((z, r))
R = lambda z: next(r1 + (r2 - r1) * (z - z1) / (z2 - z1) for (z1, r1), (z2, r2) in zip(prof[:-1], prof[1:]) if z1 <= z <= z2)
lathe([(ZB, prof[0][1] - 20)] + prof, 48, "gris", axe="Z")
lathe([(HT, prof[-1][1]), (HT, prof[-1][1] - 18)], 48, "gris", axe="Z", lisse=False)
lathe([(z, r - 18) for z, r in prof], 48, "acier", axe="Z", interieur=True)        # paroi intérieure (visible d'en haut)
lathe([(ZB, prof[0][1] - 20), (ZB, prof[0][1] - 18)], 48, "gris", axe="Z", lisse=False)
# intérieur : garnissage d'échange (lattes) au-dessus de l'entrée d'air, rampes d'arrosage, moyeu central
ZG = ZB + 70
RG = R(ZG) - 22
for k in range(-11, 12):
    x = k * 36
    if abs(x) < RG - 5:
        c = 2 * math.sqrt(RG * RG - x * x)
        box((7, c, 46), (x, 0, ZG), "gris", 0.5)
for k in (-2, -1, 0, 1, 2):
    x = k * 150
    c = 2 * math.sqrt(max(RG * RG - x * x, 1))
    box((c, 14, 14), (0, x, ZG + 30), "acier", 1, rot=(0, 0, 0))
ZA = 700.0                                                                       # rampes d'arrosage (eau chaude)
cyl(46, 60, (0, 0, ZA), "gris", 2, verts=20)
for rr in (150, 280):
    anneau_z(0, 0, ZA, 14, rr - 7, rr + 7, 40, "gris")
for k in range(8):
    a = 2 * math.pi * k / 8 + math.pi / 8
    tube((40 * math.cos(a), 40 * math.sin(a), ZA), ((R(ZA) - 24) * math.cos(a), (R(ZA) - 24) * math.sin(a), ZA), 7, "gris")
    for d in range(90, int(R(ZA) - 40), 60):                                     # buses sous les rampes
        cyl(5, 12, (d * math.cos(a), d * math.sin(a), ZA - 12), "chrome", 0, verts=8)
# bandeaux et joints en ANNEAUX (des cylindres pleins fermaient l'intérieur tous les 3 m)
for z in (ZB + 40, HT - 60):                                                     # bandeaux peints
    anneau_z(0, 0, z, 30, R(z) - 6, R(z) + 4, 48, "primaire")
for z in range(int(ZB + 300), int(HT - 150), 300):                               # joints de coffrage
    anneau_z(0, 0, z, 6, R(z) - 6, R(z) + 2, 48, "acier")
# passerelle et garde-corps au sommet, feux
rt = prof[-1][1]
effet("vapeur_tour", (0, 0, HT - 20), echelle=0.7)          # panache (effet de la centrale nucléaire du jeu)
effet("vapeur_geo", (0, 0, HT - 120), echelle=1.5)          # vapeur continue (puits géothermique du jeu)
plateforme_ronde(0, 0, HT - 66, rt - 4, rt + 140, 8, "acier")
pts = [((rt + 136) * math.cos(2 * math.pi * k / 24), (rt + 136) * math.sin(2 * math.pi * k / 24), HT - 66) for k in range(25)]
rambarde(pts, pas=200)
for k in (3, 9, 15, 21):                                                         # feux posés sur des poteaux du garde-corps
    a = 2 * math.pi * k / 24
    cyl(9, 14, ((rt + 136) * math.cos(a), (rt + 136) * math.sin(a), HT - 66 + 107), "lumiere", 0.5, verts=10)
# échelle à crinoline (côté +X Blender, hors raccord) jusqu'à la passerelle
for z0, z1 in ((ZB - 200, HT - 70),):
    echelle(0, -490, Z0 + 20, HT - 66, 90)
    # crinoline en U : 90 cm de large, 95 cm de profondeur (passage du joueur), accrochée aux montants
    arceau = [(-28, -490), (-46, -492), (-46, -540)] + [(46 * math.cos(math.pi + math.pi * k / 6), -540 + 46 * math.sin(math.pi + math.pi * k / 6)) for k in range(1, 6)] + [(46, -540), (46, -492), (28, -490)]
    arceau = [(x, y) for x, y in arceau]
    zc = range(int(Z0 + 260), int(HT - 120), 100)
    for z in zc:
        for (x0, y0), (x1, y1) in zip(arceau[:-1], arceau[1:]):
            poutre((x0, y0, z), (x1, y1, z), 5, "primaire", 0.3)
    for x, y in ((-46, -515), (46, -515), (0, -586)):                              # montants de la crinoline
        poutre((x, y, zc[0]), (x, y, zc[-1]), 5, "primaire", 0.3)
    for z in range(int(Z0 + 400), int(HT - 100), 300):                            # pattes : des montants à la coque
        for x in (-28, 28):
            poutre((x, -492, z), (x, -math.sqrt(max(R(max(z, ZB + 1)) ** 2 - x * x, 1)) + 5, z), 8, "acier")
# colonne montante d'eau chaude (depuis l'entrée -X) jusqu'à 6 m, puis dans la coque
YC = 150                                                                        # (16/12) y 120 → 150 : la colonne mordait de 20 cm dans le tambour du raccord d'entrée
tuyauterie([(-450, 0, 175), (-470, YC, 175), (-470, YC, ZA), (-R(ZA) + 10, YC, ZA)], 40, "gris", coudes="cintre")   # coudes cintrés (plus de boules)
tube((-R(ZA) + 10, YC, ZA), (-30, 10, ZA), 30, "gris")                         # jusqu'au moyeu des rampes
for z in (450, 600):                                                             # colliers tenus à la coque
    cyl(48, 14, (-470, YC, z), "chrome", 1, verts=20)
    poutre((-424, YC, z), (-math.sqrt(R(z) ** 2 - YC ** 2) + 6, YC, z), 10, "acier")
# station de pompage (+X) ; la prise (côté Blender +Y) est un poteau libre, sans plaque ni armoire (15/12 16:23)
box((220, 280, 260), (370, 0, Z0 + 130), "primaire", 4)
box((230, 290, 14), (370, 0, Z0 + 265), "acier", 2)
cyl(50, 90, (370, 0, Z0 + 310), "gris", 2, verts=24)
box((80, 60, 70), (370, 0, Z0 + 390), "primaire", 2)
lumiere((481, 60, Z0 + 248), 0)                                                 # au-dessus de l'anneau du raccord de sortie (haut à z 275)
decal((220, 18), (475.6, 0, Z0 + 15), LOGO, "+X") if False else None
decal_tri(50, (481.6, 0, Z0 + 200), "attention", "+X") if False else None

CLEAR = [[-500, -600, 0], [500, 500, 1830]]
fiche_bp(OUT, NOM, "Cylinder", [], RAC, CLEAR)
for (z1, r1), (z2, r2) in zip(prof[:-1], prof[1:]):                             # coque en troncs (plus de grosse boîte)
    col_tronc(0, 0, z1, r1, z2, r2)
col_boite((220, 280, 400), (370, 0, Z0 + 200))
finir("SM_" + NOM, P, [((960, 960, Z0 + 90), (0, 0, (Z0 + 90) / 2))],
      OUT, [("vue_avant", (2600, -2300, 1800)), ("vue_bas", (1300, -1100, 500))], cible=(0, 0, 850))
print("FINI")
