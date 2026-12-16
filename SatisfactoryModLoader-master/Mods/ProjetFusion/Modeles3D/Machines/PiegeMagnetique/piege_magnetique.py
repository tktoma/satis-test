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
box((2 * DX, 2 * DY, B - Z0), (0, 0, (B + Z0) / 2), "primaire", 4)
for sx in (-1, 1):
    for sy in (-1, 1):
        box((34, 34, B - Z0 + 8), (sx * (DX - 2), sy * (DY - 2), (B + Z0) / 2), "acier", 2)
box((2 * DX + 10, 2 * DY + 10, 12), (0, 0, B + 6), "acier", 3)
grille((0, -DY - 1, 170), 300, 130, "-Y")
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
cyl(26, 40, (300, -290, B + 280), "lumiere", 1, verts=16)
box((90, 6, 90), (0, -DY - 2, B - 90), "primaire", 1.5)
decal_tri(70, (0, -DY - 5.5, B - 90), "attention", "-Y")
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
