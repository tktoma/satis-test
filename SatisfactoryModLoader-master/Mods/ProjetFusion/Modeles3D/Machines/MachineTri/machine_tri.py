"""Machine de tri du Projet Fusion (2026-12-15) : socle-machinerie, grosse centrifugeuse (côté entrée -X) et trois
colonnes de séparation (une par sortie de tuyau +X). Corrections du BP : tapis de sortie (-500,-300,100) yaw -90 → 180 ;
prise (-500,-300,300) → (-500,300,300) (le mât tombait sur le cadre du tapis). Port thermique face +Y Unreal (0,474,150).
"""
import sys, os, math
ICI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(ICI, "..", "..", "commun"))
from pf_commun import *
import pf_commun as C
from pf_machines import *

NOM = "MachineTri"
OUT = debut(sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/home/claude/m3d/machines/" + NOM)
P = C.body_parts
CORR = {"FGFactoryConnection": {"yaw": 180}, "FGPowerConnection": {"pos": [-500, 300, 300]}}
PORT = ((0, 474, 150), 90)

pieds(475, 475)
Z0 = dalle(485, 485)
raccords(NOM, CORR)
# socle-machinerie (x ±450, y ±450, z 45..330), panneaux et cerclages
TOP = 330.0
box((900, 900, TOP - Z0), (0, 0, (TOP + Z0) / 2), "primaire", 4)
for sx in (-1, 1):
    for sy in (-1, 1):
        box((30, 30, TOP - Z0 + 8), (sx * 448, sy * 448, (TOP + Z0) / 2), "acier", 2)
for s in (-1, 1):
    box((910, 22, 20), (0, s * 450, TOP - 8), "acier", 2)
    box((22, 910, 20), (s * 450, 0, TOP - 8), "acier", 2)
for sy in (-1, 1):                                  # grilles de ventilation sur les faces ±Y
    for x0 in (-380, 200):
        box((180, 6, 120), (x0 + 90, sy * 451, 250), "secondaire", 1)
        for k in range(8):
            box((180, 4, 5), (x0 + 90, sy * 454, 198 + k * 14), "gris", 0.3)
box((910, 910, 14), (0, 0, TOP + 7), "acier", 3)
# centrifugeuse (côté -X) : cuve, cerclages, moteur au sommet
CX = -210
cyl(180, 330, (CX, 0, TOP + 180), "secondaire", 3, verts=40)
for z in (TOP + 40, TOP + 180, TOP + 320):
    cyl(186, 14, (CX, 0, z), "acier", 1, verts=40)
lathe([(TOP + 345, 180), (TOP + 345, 150), (TOP + 395, 90), (TOP + 400, 0.1)], 40, "gris", axe="Z", lisse=False).location = (CX, 0, 0)
cyl(55, 80, (CX, 0, TOP + 430), "primaire", 2, verts=24)
cyl(60, 10, (CX, 0, TOP + 470), "chrome", 1, verts=24)
for k in range(6):                                  # ailettes du moteur
    a = math.pi * k / 6
    box((120, 4, 60), (CX, 0, TOP + 430), "acier", 0.3, rot=(0, 0, a))
# trois colonnes de séparation (x 230), une par sortie (Blender y 300, 0, -300)
for y in (300, 0, -300):
    cyl(70, 360, (230, y, TOP + 180), "gris", 2, verts=28)
    for z in (TOP + 60, TOP + 180, TOP + 300):
        cyl(74, 10, (230, y, z), "primaire", 1, verts=28)
    lathe([(TOP + 360, 70), (TOP + 395, 30), (TOP + 400, 0.1)], 28, "chrome", axe="Z", lisse=False).location = (230, y, 0)
    box((8, 30, 120), (301, y, TOP + 180), "lumiere", 0.5)              # niveau
    cyl(16, 260, (80, y, TOP + 250), "gris", 1, rot=(0, math.pi / 2, 0), verts=14)   # conduite centrifugeuse → colonne
# passerelle et garde-corps entre centrifugeuse et colonnes
box((120, 820, 8), (60, 0, TOP + 120), "acier", 1)
for y in (-400, -200, 0, 200, 400):
    box((4, 4, 90), (120, y, TOP + 165), "primaire", 0.3)
box((4, 820, 4), (120, 0, TOP + 210), "primaire", 0.3)
echelle(60, -440, TOP + 14, TOP + 120, 0)
lumiere((452, 0, TOP - 30), 0)
lumiere((-452, 0, TOP - 30), 180)
embase_port(*PORT)
decal((160, 20), (0, 451.6, 110), LOGO, "+Y")
decal_tri(50, (452, -300, 250), "attention", "+X")

finir("SM_" + NOM, P, [((900, 900, TOP - Z0 + 14), (0, 0, (TOP + Z0 + 14) / 2)), ((960, 960, Z0), (0, 0, Z0 / 2)),
                       ((380, 380, 480), (CX, 0, TOP + 240)), ((160, 760, 400), (230, 0, TOP + 200))],
      OUT, [("vue_avant", (1600, -1400, 1300)), ("vue_arriere", (-1500, 1500, 1200))], cible=(0, 0, 330), port=PORT)
print("FINI")
