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
DX, DY = 350, 450
RAC = {"FGFactoryConnection": {"pos": [-400, 0, 100], "yaw": 180}, "FGFactoryConnection1": {"pos": [400, 0, 100], "yaw": 0},
       "FGPowerConnection": {"pos": [0, -500, 300], "yaw": -90}}

pieds(DX + 25, DY + 25, pas=130)
Z0 = dalle(DX + 35, DY + 35)
raccords(NOM, RAC)
B = 270.0
box((2 * DX, 2 * DY, B - Z0), (0, 0, (B + Z0) / 2), "primaire", 4)
for sx in (-1, 1):
    for sy in (-1, 1):
        box((34, 34, B - Z0 + 8), (sx * (DX - 2), sy * (DX + 100 - 2), (B + Z0) / 2), "acier", 2)
box((2 * DX + 10, 2 * DY + 10, 12), (0, 0, B + 6), "acier", 3)
grille((0, -DY - 1, 170), 300, 130, "-Y")
# enceinte à vide (le long de X), bobines, cryostats
ZC, RC = B + 230, 120.0
for x in (-180, 0, 180):
    box((60, 280, ZC - RC - B + 20), (x, 0, (ZC - RC + B + 20) / 2), "acier", 2)
cyl(RC, 520, (0, 0, ZC), "chrome", 2, rot=(0, math.pi / 2, 0), verts=40)
for x in (-200, -120, -40, 40, 120, 200):
    tore(RC + 40, 28, (x, 0, ZC), "primaire", rot=(0, math.pi / 2, 0), segs=(40, 10))
for s in (-1, 1):
    cyl(RC + 50, 80, (s * 290, 0, ZC), "secondaire", 3, rot=(0, math.pi / 2, 0), verts=40)
    lathe([(0, RC + 50), (30, RC + 20), (45, 40), (48, 0.1)] if s > 0 else [(-48, 0.1), (-45, 40), (-30, RC + 20), (0, RC + 50)],
          40, "gris", axe="X").location = (s * 330, 0, ZC)
tore(RC - 6, 10, (0, 0, ZC), "lumiere", rot=(0, math.pi / 2, 0), segs=(40, 6))
for k in range(4):
    a = math.pi / 2 * k + math.pi / 4
    cyl(22, 10, (80 * (1 if k % 2 else -1), RC * math.cos(a), ZC + RC * math.sin(a)), "lumiere", 0.5, verts=12)
# têtes de cryoréfrigérateurs (dessus) et lignes d'hélium
for x in (-150, 0, 150):
    cyl(36, 100, (x, 0, ZC + RC + 90), "gris", 2, verts=16)
    cyl(42, 20, (x, 0, ZC + RC + 150), "chrome", 1, verts=16)
    tube((x, 0, ZC + RC + 158), (x, 0, ZC + RC + 230), 6, "chrome")             # part du chapeau (avant : 25 cm de vide)
tube((-150, 0, ZC + RC + 230), (150, 0, ZC + RC + 230), 8, "chrome")
# pompes à vide (côté -Y Blender)
for x in (-120, 120):
    cyl(50, 160, (x, -260, B + 80), "gris", 2, verts=20)
    tuyauterie([(x, -260, B + 160), (x, -260, B + 200), (x, -RC - 10, ZC - 40)], 14, "acier")
# armoire d'alimentation de secours (côté prise, Blender +Y) avec voyants
box((420, 160, 300), (0, 340, B + 150), "secondaire", 4)
for k in range(6):
    box((40, 6, 40), (-150 + k * 60, 259, B + 230), "lumiere", 0.5)
box((430, 170, 16), (0, 340, B + 305), "acier", 2)
box((40, 40, 260), (300, -360, B + 130), "acier", 1)                                 # gyrophare
cyl(26, 40, (300, -360, B + 280), "lumiere", 1, verts=16)
box((90, 6, 90), (0, -DY - 2, B - 90), "primaire", 1.5)
decal_tri(70, (0, -DY - 5.5, B - 90), "attention", "-Y")
lumiere((DX + 2, 300, B - 40), 0)

CLEAR = [[-400, -500, 0], [400, 500, 700]]
fiche_bp(OUT, NOM, "Cube", ["Sphere"], RAC, CLEAR)
finir("SM_" + NOM, P, [((2 * DX, 2 * DY, B - Z0 + 12), (0, 0, (B + Z0 + 12) / 2)), ((2 * DX + 60, 2 * DY + 60, Z0), (0, 0, Z0 / 2)),
                       ((760, 400, 400), (0, 0, ZC + 40))],
      OUT, [("vue_avant", (1400, -1300, 1100)), ("vue_arriere", (-1300, 1400, 1000))], cible=(0, 0, 400))
print("FINI")
