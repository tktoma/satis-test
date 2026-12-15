"""Collecteur de gaz du Projet Fusion — v2 (2026-12-15) : station de 8 × 8 m et 11 m : bâtiment de compression,
cheminée d'aspiration à trois étages de filtres, chapeau d'aspiration avec grand ventilateur sous une cage,
compresseurs à pistons, refroidisseur intermédiaire, réservoirs-tampons couchés, passerelle et échelle.
"""
import sys, os, math
ICI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(ICI, "..", "..", "commun"))
from pf_commun import *
import pf_commun as C
from pf_machines import *

NOM = "CollecteurGaz"
OUT = debut(sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/home/claude/m3d/machines/" + NOM)
P = C.body_parts
D = 350
RAC = {"FGPipeConnectionFactory": {"pos": [400, 0, 175], "yaw": 0},
       "FGPowerConnection": {"pos": [0, -400, 300], "yaw": -90}}
PORT = ((0, D + 24, 150), 90)

pieds(D + 25, D + 25, pas=130)
Z0 = dalle(D + 35, D + 35)
raccords(NOM, RAC)
H1 = 320.0
box((2 * D, 2 * D, H1 - Z0), (0, 0, (H1 + Z0) / 2), "primaire", 4)
for sx in (-1, 1):
    for sy in (-1, 1):
        box((34, 34, H1 - Z0 + 8), (sx * (D - 2), sy * (D - 2), (H1 + Z0) / 2), "acier", 2)
box((2 * D + 10, 2 * D + 10, 12), (0, 0, H1 + 6), "acier", 3)
grille((-D - 1, 0, 200), 300, 150, "-X")
grille((150, D + 1, 200), 200, 150, "+Y")
# cheminée d'aspiration (secondaire) et étages de filtres
ZT = 870.0
cyl(170, ZT - H1, (0, 0, (ZT + H1) / 2), "secondaire", 3, verts=40)
for z in (H1 + 120, H1 + 300, H1 + 480):
    cyl(185, 50, (0, 0, z), "gris", 2, verts=40)
    for k in range(12):
        a = 2 * math.pi * k / 12
        box((8, 30, 40), (186 * math.cos(a), 186 * math.sin(a), z), "caoutchouc", 0.5, rot=(0, 0, a))
# chapeau d'aspiration, ventilateur et cage
entonnoir((0, 0), [(ZT, 170), (ZT + 30, 240), (ZT + 40, 240)], 40, "acier", fond=False)
anneau_z(0, 0, ZT + 70, 60, 210, 240, 40, "primaire")
helice((0, 0, ZT + 70), 200, 9, "gris", vitesse=0.8)
for k in range(6):
    a = math.pi * k / 6
    poutre((230 * math.cos(a), 230 * math.sin(a), ZT + 105), (-230 * math.cos(a), -230 * math.sin(a), ZT + 105), 8, "acier")
for k in range(4):
    a = math.pi / 2 * k + math.pi / 4
    poutre((235 * math.cos(a), 235 * math.sin(a), ZT + 100), (60 * math.cos(a), 60 * math.sin(a), ZT + 220), 12, "acier")
cyl(60, 20, (0, 0, ZT + 225), "acier", 1, verts=16)
cyl(10, 30, (0, 0, ZT + 245), "lumiere", 0.5, verts=10)
# compresseurs à pistons (4) autour de la cheminée sur le toit
for k, (x, y) in enumerate(((-250, -230), (-250, 230), (250, -230), (250, 230))):
    box((110, 110, 70), (x, y, H1 + 47), "gris", 3)
    for j, dx in enumerate((-28, 28)):
        cyl(24, 90, (x + dx, y, H1 + 125), "acier", 1.5, verts=16)
        cyl(28, 14, (x + dx, y, H1 + 175), "chrome", 1, verts=16)
        cyl(12, 4, (x + dx, y, H1 + 183), "caoutchouc", 0, verts=12)          # presse-étoupe
        piston((x + dx, y, H1 + 172), course=22, freq=1.5, phase=(k * 0.25 + j * 0.5) % 1)   # pompage de l'air
    tube((x, y, H1 + 60), (x * 0.5, y * 0.5, H1 + 60), 10, "chrome")
# refroidisseur intermédiaire (côté -X, au-dessus du bâtiment) et réservoirs-tampons DEBOUT (+X, 2026-12-15 13:18 :
# les réservoirs couchés entraient dans les filtres de la cheminée, et le tuyau de sortie partait du vide)
box((80, 300, 200), (-300, 0, H1 + 110), "primaire", 3)
for k in range(9):
    box((86, 4, 180), (-300, -130 + k * 32, H1 + 110), "chrome", 0.3)
for y in (-105, 105):
    x = 265
    cyl(66, 30, (x, y, H1 + 27), "acier", 2, verts=24)                                   # socle
    cyl(58, 230, (x, y, H1 + 157), "gris", 2, verts=24)
    lathe([(H1 + 272, 58), (H1 + 300, 44), (H1 + 318, 18), (H1 + 322, 0.1)], 24, "gris", axe="Z").location = (x, y, 0)
    for z in (H1 + 90, H1 + 230):
        cyl(60, 10, (x, y, z), "primaire", 1, verts=24)                                   # cerclages
    cyl(9, 26, (x, y, H1 + 330), "chrome", 1, verts=10)                                   # soupape
    tuyauterie([(x - 50, y, H1 + 200), (190, y * 0.5, H1 + 200), (150, y * 0.5, H1 + 200)], 12, "chrome")   # réservoir ↔ cheminée
# collecteur de sortie : des deux réservoirs vers le toit, au-dessus du raccord de tuyau (+X)
tuyauterie([(265, -105 + 58, H1 + 70), (320, -20, H1 + 70)], 14, "gris")
tuyauterie([(265, 105 - 58, H1 + 70), (320, 20, H1 + 70)], 14, "gris")
cyl(30, 60, (320, 0, H1 + 70), "gris", 2, rot=(math.pi / 2, 0, 0), verts=20)
tube((320, 0, H1 + 70), (320, 0, H1 + 6), 16, "gris")
cyl(26, 8, (320, 0, H1 + 14), "acier", 1, verts=20)                                       # bride sur le toit
passerelle(-D, -D, D, -D + 110, H1 + 12, "SW")
echelle(-D - 12, -250, Z0, H1 + 12, 0)
lumiere((D + 2, -250, H1 - 40), 0)
embase_port(*PORT)
decal((200, 18), (D + 0.6, -150, Z0 + 40), LOGO, "+X")

CLEAR = [[-400, -400, 0], [400, 400, 1120]]
fiche_bp(OUT, NOM, "Cylinder", [], RAC, CLEAR, PORT)
finir("SM_" + NOM, P, [((2 * D, 2 * D, H1 - Z0 + 12), (0, 0, (H1 + Z0 + 12) / 2)), ((2 * D + 60, 2 * D + 60, Z0), (0, 0, Z0 / 2)),
                       ((380, 380, ZT - H1 + 240), (0, 0, (ZT + H1 + 240) / 2))],
      OUT, [("vue_avant", (1700, -1500, 1500)), ("vue_arriere", (-1500, 1700, 1400))], cible=(0, 0, 520), port=PORT)
print("FINI")
