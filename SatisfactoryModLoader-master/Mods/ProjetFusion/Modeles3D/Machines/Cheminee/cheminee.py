"""Cheminée de dégazage du Projet Fusion — v2 (2026-12-15) : torchère de 24 m sur 8 × 8 m : ballon séparateur,
bâtiment de vannes, fût effilé avec ligne d'injection de vapeur, deux plateformes, échelle, tête de torchère
avec brûleurs pilotes et anneau incandescent, feux de balisage.
"""
import sys, os, math
ICI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(ICI, "..", "..", "commun"))
from pf_commun import *
import pf_commun as C
from pf_machines import *

NOM = "Cheminee"
OUT = debut(sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/home/claude/m3d/machines/" + NOM)
P = C.body_parts
D = 350
RAC = {"FGPipeConnectionFactory": {"pos": [-400, 0, 175], "yaw": 180},
       "FGPipeConnectionFactory1": {"pos": [400, 0, 175], "yaw": 0},
       "FGPowerConnection": {"pos": [0, -400, 300], "yaw": -90}}

pieds(D + 25, D + 25, pas=130)
Z0 = dalle(D + 35, D + 35)
raccords(NOM, RAC)
H1 = 300.0
box((2 * D, 2 * D, H1 - Z0), (0, 0, (H1 + Z0) / 2), "primaire", 4)
for sx in (-1, 1):
    for sy in (-1, 1):
        box((34, 34, H1 - Z0 + 8), (sx * (D - 2), sy * (D - 2), (H1 + Z0) / 2), "acier", 2)
box((2 * D + 10, 2 * D + 10, 12), (0, 0, H1 + 6), "acier", 3)
grille((0, -D - 1, 190), 260, 140, "-Y")
# ballon séparateur (côté +Y Blender... = -Y Unreal, avec la prise) et vannes
cyl(150, 420, (-160, 180, H1 + 210), "secondaire", 3, verts=32)
lathe([(H1 + 420, 150), (H1 + 470, 100), (H1 + 490, 0.1)], 32, "secondaire", axe="Z").location = (-160, 180, 0)
for z in (H1 + 80, H1 + 340):
    cyl(156, 14, (-160, 180, z), "primaire", 1, verts=32)
box((10, 14, 300), (-160 + 150, 180, H1 + 210), "lumiere", 0.5)
for x in (120, 230):
    cyl(30, 60, (x, 200, H1 + 40), "gris", 1, verts=16)
    cyl(46, 10, (x, 200, H1 + 85), "primaire", 1, verts=16)
    cyl(6, 50, (x, 200, H1 + 110), "chrome", 0.3, verts=8)
tuyauterie([(-160, 180, H1 + 490), (-160, 180, H1 + 560), (60, 60, H1 + 560)], 40, "gris")
# fût effilé
HT = 2300.0
lathe([(H1, 170), (H1 + 80, 140), (HT - 100, 95), (HT, 95)], 32, "gris", axe="Z")
Rz = lambda z: 140 + (95 - 140) * (z - H1 - 80) / (HT - 100 - H1 - 80)
for z in range(int(H1 + 300), int(HT - 300), 250):
    cyl(Rz(z) + 4, 12, (0, 0, z), "acier", 1, verts=32)
for z in (HT - 260, HT - 160):
    cyl(Rz(z) + 3, 50, (0, 0, z), "primaire", 1, verts=32)
tube((Rz(500) + 20, -40, H1 + 100), (Rz(HT - 200) + 20, -40, HT - 120), 12, "chrome")   # injection de vapeur
for z in range(int(H1 + 300), int(HT - 200), 400):
    poutre((Rz(z) + 20, -40, z), (Rz(z) - 4, -40, z), 8, "acier")
# tête de torchère : brûleurs pilotes, pare-vent, anneau incandescent
lathe([(HT, 95), (HT + 30, 120), (HT + 90, 120), (HT + 100, 105)], 32, "chrome", axe="Z", lisse=False)
lathe([(HT + 100, 105), (HT + 20, 105)], 32, "caoutchouc", axe="Z", interieur=True)
cyl(105, 3, (0, 0, HT + 30), "caoutchouc", 0, verts=32)
anneau_z(0, 0, HT + 95, 10, 90, 104, 32, "lumiere")
effet("flamme", (0, 0, HT + 100), echelle=1.5)         # flamme de torchère quand du gaz est relâché
effet("fumee_torchere", (0, 0, HT + 250), echelle=1.0)
for k in range(3):
    a = 2 * math.pi * k / 3
    tube((130 * math.cos(a), 130 * math.sin(a), HT - 150), (112 * math.cos(a), 112 * math.sin(a), HT + 110), 7, "acier")
    cyl(10, 14, (112 * math.cos(a), 112 * math.sin(a), HT + 115), "lumiere", 0.5, verts=8)
# plateformes à 12 m et 21 m, échelle côté -X
for zp in (1200, HT - 220):
    r0 = Rz(zp)
    anneau_z(0, 0, zp, 8, r0 - 2, r0 + 90, 32, "acier")
    rambarde([((r0 + 86) * math.cos(2 * math.pi * k / 20), (r0 + 86) * math.sin(2 * math.pi * k / 20), zp + 4) for k in range(21)], pas=200)
    for k in range(4):
        a = math.pi / 2 * k + math.pi / 4
        poutre((r0 * math.cos(a), r0 * math.sin(a), zp - 120), ((r0 + 80) * math.cos(a), (r0 + 80) * math.sin(a), zp - 6), 10, "acier")
echelle(-Rz(800) - 40, 0, H1 + 12, HT - 220, 0)
for z in (HT + 10, 1220):
    for k in range(2):
        cyl(9, 14, (0, (Rz(z) + 92) * (1 if k else -1), z + 105), "lumiere", 0.5, verts=10)
lumiere((D + 2, 250, H1 - 40), 0)
decal((200, 18), (D + 0.6, -150, Z0 + 40), LOGO, "+X")

CLEAR = [[-400, -400, 0], [400, 400, 2420]]
fiche_bp(OUT, NOM, "Cylinder", [], RAC, CLEAR)
finir("SM_" + NOM, P, [((2 * D, 2 * D, H1 - Z0 + 12), (0, 0, (H1 + Z0 + 12) / 2)), ((2 * D + 60, 2 * D + 60, Z0), (0, 0, Z0 / 2)),
                       ((300, 300, HT - H1), (0, 0, (HT + H1) / 2)), ((320, 320, 500), (-160, -180 * -1, H1 + 250))],
      OUT, [("vue_avant", (2600, -2400, 2000)), ("vue_haut", (700, -650, 2500))], cible=(0, 0, 1100))
print("FINI")
