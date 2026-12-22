"""Piège magnétique du Projet Fusion — v2 (2026-12-15), 8 × 10 m : piège de Penning — enceinte à vide horizontale,
six bobines supraconductrices, cryostats aux extrémités, têtes de cryoréfrigérateurs, pompes à vide, armoire
d'alimentation de secours (le courant ne doit jamais couper) et gyrophare. Raccords déplacés ; pas de port thermique.
"""
import sys, os, math
ICI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(ICI, "..", "..", "commun"))
from pf_commun import *
import pf_commun as C
from pf_machines import *

NOM = "PiegeMagnetique"
OUT = debut(sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/home/claude/m3d/machines/" + NOM)
P = C.body_parts
DX, DY = 350, 325          # 16/12 14:11 : 9 m → 6,5 m de large, pour ne pas dépasser de l'accumulateur
# 16/12 13:40 (tktoma) : module de l'accumulateur → plus d'entrée tapis (l'antimatière vient de l'accumulateur par la
# liaison), une seule sortie. Le piège se pose nez (-X local) vers l'accumulateur : voir PFBalance::TrapAttachOffset.
# 16/12 13:59 : collé à l'accumulateur, plus de poteau électrique (la prise reste dans le BP, cachée : le C++ la relie
# à celle de l'accumulateur, les 500 MW passent par le câble de l'accumulateur).
RAC = {"FGFactoryConnection": None, "FGFactoryConnection1": {"pos": [400, 0, 100], "yaw": 0},
       "FGPowerConnection": None}

# 16/12 14:11 : le piège RENTRE dans le flanc de l'accumulateur (sa paroi -X contre celle de l'accumulateur) → côté -X, la
# dalle s'arrête où commence celle de l'accumulateur (x -315) et les pieds en retrait : pas de dalles l'une sur l'autre.
gd, gf = [], []
pieds(DX + 25 - 35, DY + 25, pas=130, group=gf)
Z0 = dalle(DX + 35 - 35, DY + 35, group=gd)
for o in gd + gf:
    o.location.x += 35
    P.append(o)
raccords(NOM, RAC)
B = 270.0
# 22/12 : étage technique ouvert à la place du bloc uni (la face -X est contre l'accumulateur : fermée)
socle_ouvert(DX, DY, Z0, B, RAC, None, retrait=70, pas=230, graine=8, pleins=[("-X", 0, 2 * DY - 100)])
box((2 * DX + 10, 2 * DY + 10, 12), (0, 0, B + 6), "acier", 3)
# enceinte à vide (le long de X), bobines, cryostats
ZC, RC = B + 230, 120.0
for x in (-180, 0, 180, -290, 290):                                               # berceaux (± 290 : sous les cryostats)
    box((60, 280, ZC - RC - B + 20), (x, 0, (ZC - RC + B + 20) / 2), "acier", 2)
# enceinte à vide TOURNANTE (16/12 13:40 : « fais tourner le cylindre gris quand il est alimenté ») : maillage à part,
# bandes et voyants pour qu'on voie la rotation entre les bobines ; ses bouts tournent dans les cryostats
g = []
cyl(RC, 520, (0, 0, 0), "chrome", 2, verts=40, group=g)
for k in range(8):
    a = 2 * math.pi * k / 8
    box((4, 10, 500), ((RC + 1) * math.cos(a), (RC + 1) * math.sin(a), 0), "secondaire", 0.3, rot=(0, 0, a), group=g)
for z in (-160, -80, 0, 80, 160):
    for k in range(4):
        a = math.pi / 2 * k + (math.pi / 4 if (z // 80) % 2 else 0) + math.pi / 8
        box((6, 30, 30), ((RC + 2) * math.cos(a), (RC + 2) * math.sin(a), z), "lumiere", 0.5, rot=(0, 0, a), group=g)
rotor(g, (0, 0, ZC), "X", vitesse=0.4)
for x in (-200, -120, -40, 40, 120, 200):
    tore(RC + 40, 28, (x, 0, ZC), "primaire", rot=(0, math.pi / 2, 0), segs=(40, 10))
for s in (-1, 1):
    cyl(RC + 50, 80, (s * 290, 0, ZC), "secondaire", 3, rot=(0, math.pi / 2, 0), verts=40)
    lathe([(0, RC + 50), (30, RC + 20), (45, 40), (48, 0.1)] if s > 0 else [(-48, 0.1), (-45, 40), (-30, RC + 20), (0, RC + 50)],
          40, "gris", axe="X").location = (s * 330, 0, ZC)
# 22/12 (tktoma : « détail sur bout de cuve lisse ») : bride boulonnée, trappe de visite à volant, piquages cryogéniques,
# nervures et plaque de danger sur le fond côté sortie ; côté accumulateur, seulement la bride (la liaison s'y raccorde)
for s in (-1, 1):
    cyl(RC + 56, 14, (s * 330, 0, ZC), "acier", 1.5, rot=(0, math.pi / 2, 0), verts=36)
    for k in range(20): a = 2 * math.pi * k / 20; cyl(6, 26, (s * 331, (RC + 47) * math.cos(a), ZC + (RC + 47) * math.sin(a)), "chrome", 0, rot=(0, math.pi / 2, 0), verts=6)
cyl(64, 20, (374, 0, ZC), "acier", 2, rot=(0, math.pi / 2, 0), verts=28); cyl(54, 26, (376, 0, ZC), "gris", 2, rot=(0, math.pi / 2, 0), verts=28)
for k in range(10): a = 2 * math.pi * k / 10; cyl(5, 10, (387, 59 * math.cos(a), ZC + 59 * math.sin(a)), "chrome", 0, rot=(0, math.pi / 2, 0), verts=6)
tore(27, 4, (398, 0, ZC), "primaire", rot=(0, math.pi / 2, 0), segs=(22, 6)); cyl(8, 26, (392, 0, ZC), "chrome", 0, rot=(0, math.pi / 2, 0), verts=8)
for k in range(3): a = 2 * math.pi * k / 3 + .5; poutre((398, 0, ZC), (398, 26 * math.cos(a), ZC + 26 * math.sin(a)), 5, "primaire", 0)
for k in range(8):
    a = 2 * math.pi * k / 8 + math.pi / 8; poutre((377, 66 * math.cos(a), ZC + 66 * math.sin(a)), (352, 138 * math.cos(a), ZC + 138 * math.sin(a)), 10, "acier", 0)
for y, z in ((-112, 48), (112, 48), (0, -122)):                                      # piquages : hélium entrée / sortie, vide
    cyl(17, 34, (372, y, ZC + z), "chrome", 1, rot=(0, math.pi / 2, 0), verts=14); cyl(24, 7, (386, y, ZC + z), "acier", 0, rot=(0, math.pi / 2, 0), verts=14)
for y in (-112, 112): cable([(388, y, ZC + 48), (404, y * 1.05, ZC + 60), (396, y * 1.25, ZC + 130), (330, y * 1.2, ZC + 178), (190, y * .55, ZC + RC + 95), (152, y * .3, ZC + RC + 110)], 7, "gris")
cable([(388, 0, ZC - 122), (402, -20, ZC - 150), (380, -120, B + 40), (300, -240, B + 26), (170, -262, B + 40)], 8)
# halos bleus entre les bobines (tktoma / revue : voir que le piège est alimenté) : pulsation douce, éteints dès que le courant tombe
g = []; tore(RC + 13, 5, (0, 0, 0), "lumiere_vive", rot=(0, math.pi / 2, 0), segs=(40, 6), group=g); maillage_anime("Halo", g, copies=[Matrix.Translation((x, 0, ZC)) for x in (-160, -80, 0, 80, 160)])
CHENILLARD.update(lumieres=[dict(mesh="SM_%s_Halo" % NOM, pos=b2ue((x, 0, ZC)), yaw=0, angle=72.0 * k, couleur=[0.08, 0.35, 1.0], base=0.45) for k, x in enumerate((-160, -80, 0, 80, 160))], vitesse=0.4, queue=200.0)
# têtes de cryoréfrigérateurs (dessus) et lignes d'hélium
for x in (-150, 0, 150):
    cyl(36, 100, (x, 0, ZC + RC + 90), "gris", 2, verts=16)
    cyl(42, 20, (x, 0, ZC + RC + 150), "chrome", 1, verts=16)
ZH = ZC + RC + 230
# ligne d'hélium d'un seul tenant, coudes cintrés aux deux bouts (16/12 13:30 : angle droit à bout plat) ; piquage central en T
tuyauterie([(-150, 0, ZC + RC + 158), (-150, 0, ZH), (150, 0, ZH), (150, 0, ZC + RC + 158)], 8, "chrome")
tube((0, 0, ZC + RC + 158), (0, 0, ZH), 6, "chrome")
for x in (-150, 0, 150):
    cyl(12, 8, (x, 0, ZC + RC + 164), "acier", 1, verts=12)                     # bride sur le chapeau
cyl(14, 24, (0, 0, ZH), "acier", 1, rot=(0, math.pi / 2, 0), verts=12)          # manchon du té
# pompes à vide (côté -Y Blender)
for x in (-120, 120):
    cyl(50, 160, (x, -260, B + 80), "gris", 2, verts=20)
    tuyauterie([(x, -260, B + 160), (x, -260, B + 200), (x, -RC - 10, ZC - 40)], 14, "acier")
# armoire d'alimentation de secours (Blender +Y), y 190..320 (16/12 14:11 : piège plus étroit) ; face avant FY
YA, FY = 255, 320
box((420, 130, 300), (0, YA, B + 150), "secondaire", 4)
box((430, 140, 16), (0, YA, B + 305), "acier", 2)
# face avant : 3 portes, poignées, grilles d'aération, voyants, pictogramme (16/12 13:30 : face nue)
for i, x in enumerate((-140, 0, 140)):
    box((128, 3, 250), (x, FY + 1.5, B + 150), "secondaire", 1)
    box((5, 6, 50), (x + 48, FY + 5, B + 165), "chrome", 1)                       # poignée
    for z in (B + 150 - 70, B + 150 + 70):
        box((8, 4, 14), (x - 62, FY + 4.5, z), "acier", 0.5)                      # charnières
    grille((x, FY + 3.5, B + 60), 96, 56, "+Y", n=6)
    if i == 1:
        decal_tri(46, (0, FY + 3.6, B + 215), "attention", "+Y")
    else:
        for k in range(3):
            box((14, 4, 10), (x - 30 + k * 26, FY + 4.5, B + 240), "lumiere", 0.5)  # voyants
        box((60, 3, 34), (x, FY + 4, B + 200), "caoutchouc", 0.5)                 # écran
        box((52, 2, 26), (x, FY + 5.5, B + 200), "lumiere", 0.5)
for x in (-70, 70):
    box((12, 2, 250), (x, FY + 0.8, B + 150), "caoutchouc", 0.5)                  # joints entre portes
# grilles latérales et chapeaux d'aération sur le toit
grille((213.5, YA, B + 200), 100, 90, "+X", n=7)
grille((-213.5, YA, B + 200), 100, 90, "-X", n=7)
for x in (-120, 120):
    cyl(20, 30, (x, YA, B + 328), "acier", 1, verts=16)
    cyl(30, 6, (x, YA, B + 346), "gris", 1, verts=16)
box((40, 40, 260), (300, -290, B + 130), "acier", 1)                                 # gyrophare
# 22/12 (deuxième revue) : vrai gyrophare d'alarme. Dans le modèle : socle, verre éteint, chapeau. Le C++ (PFMachineSignals) y pose le
# verre allumé (Gyrophare) et deux faisceaux (Faisceau), qui tournent en rouge dès que le piège n'a plus de courant.
cyl(30, 12, (300, -290, B + 266), "acier", 0, verts=18); cyl(17, 34, (300, -290, B + 289), "plastique", 0, verts=16); cyl(28, 6, (300, -290, B + 309), "acier", 0, verts=18)
for k in range(4): a = math.pi / 2 * k + .4; tube((300 + 25 * math.cos(a), -290 + 25 * math.sin(a), B + 270), (300 + 25 * math.cos(a), -290 + 25 * math.sin(a), B + 308), 1.6, "chrome", 6)
g = []; cyl(18.5, 30, (0, 0, 0), "lumiere_vive", 0, verts=16, group=g); maillage_anime("Gyrophare", g); g = []
for s_ in (-1, 1): o = lathe([(18, 9), (190, 62)], 16, "lumiere_vive", group=g, axe="X"); o.data.transform(Matrix.Rotation(0 if s_ > 0 else math.pi, 4, "Z"))
maillage_anime("Faisceau", g)
box((90, 6, 90), (0, -DY - 2, B - 90), "primaire", 1.5)
decal((150, 24), (DX + 0.8, -190, B - 17), LOGO, "+X")
voyant("+X", -(DY - 45), B - 64, DX)
lumiere((DX + 2, 200, B - 40), 0)

# liaison avec l'accumulateur (maillage à part SM_PiegeMagnetique_Liaison, affiché par le C++ quand le piège est rattaché).
# 16/12 14:11 : piège rentré dans le flanc (PFBalance::TrapAttachOffset (423, -1100)) → dans le repère du piège, la paroi de
# l'accumulateur est à x -350, son pont (z 374) va jusqu'à -355. Le nez du cryostat passe au-dessus du pont : berceau sous le
# nez, bride, conduit court à 1 bobine, socle sur le pont (y Unreal -600 de l'accumulateur, devant le pylône).
g = []
box((50, 140, 100), (-380, 0, 424), "acier", 2, group=g)                             # berceau du nez sur le bord du pont
cyl(46, 10, (-376, 0, ZC), "acier", 1, rot=(0, math.pi / 2, 0), verts=24, group=g)
tube((-372, 0, ZC), (-475, 0, ZC), 30, "gris", verts=20, group=g)
tore(48, 10, (-428, 0, ZC), "primaire", rot=(0, math.pi / 2, 0), segs=(28, 8), group=g)
tore(32, 2.5, (-450, 0, ZC), "lumiere", rot=(0, math.pi / 2, 0), segs=(24, 6), group=g)
box((110, 130, 8), (-500, 0, 378), "acier", 1, group=g)                               # socle sur le pont de l'accumulateur
box((70, 90, 186), (-500, 0, 467), "secondaire", 2, group=g)
box((80, 100, 10), (-500, 0, 565), "acier", 1, group=g)
cyl(40, 8, (-461, 0, ZC), "acier", 1, rot=(0, math.pi / 2, 0), verts=24, group=g)
box((3, 50, 20), (-463.5, 0, 420), "lumiere", 0.5, group=g)
piece_a_part("Liaison", g, [((50, 140, 100), (-380, 0, 424)), ((100, 70, 70), (-422, 0, ZC)), ((80, 100, 200), (-500, 0, 470))])

CLEAR = [[-295, -360, 0], [400, 360, 700]]           # 16/12 14:11 : -X s'arrête 5 cm avant celle de l'accumulateur (le piège rentre dans son flanc)
fiche_bp(OUT, NOM, "Cube", ["Sphere", "FGFactoryConnection (entrée tapis)"], RAC, CLEAR)   # FGPowerConnection : GARDÉE (cachée)
finir("SM_" + NOM, P, [((2 * DX, 2 * DY, B - Z0 + 12), (0, 0, (B + Z0 + 12) / 2)), ((2 * DX, 2 * DY + 60, Z0), (35, 0, Z0 / 2)),
                       ((760, 400, 400), (0, 0, ZC + 40))],
      OUT, [("vue_avant", (1400, -1300, 1100)), ("vue_arriere", (-1300, 1400, 1000))], cible=(0, 0, 400))
print("FINI")
