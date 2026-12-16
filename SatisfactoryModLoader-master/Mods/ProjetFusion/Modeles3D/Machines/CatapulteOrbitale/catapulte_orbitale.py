"""Catapulte orbitale du Projet Fusion — v2 (2026-12-15), 24 × 24 m, 45 m : lanceur électromagnétique vertical dans une
tour en treillis (croisillons), anneaux d'accélération et blocs de bobines, bouche à anneau lumineux, ascenseur de
chargement des capsules, deux bancs de condensateurs à isolateurs, salle de contrôle avec antenne parabolique.
"""
import sys, os, math
ICI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(ICI, "..", "..", "commun"))
from pf_commun import *
import pf_commun as C
from pf_machines import *

NOM = "CatapulteOrbitale"
OUT = debut(sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/home/claude/m3d/machines/" + NOM)
P = C.body_parts
D = 1150
RAC = {"FGFactoryConnection": {"pos": [-1200, -300, 100], "yaw": 180}, "FGFactoryConnection1": {"pos": [-1200, 300, 100], "yaw": 180},
       "FGFactoryConnection2": {"pos": [1200, -300, 100], "yaw": 0}, "FGFactoryConnection3": {"pos": [1200, 300, 100], "yaw": 0},
       "FGPipeConnectionFactory": {"pos": [1200, 0, 175], "yaw": 0}, "FGPipeConnectionFactory1": {"pos": [1200, -700, 175], "yaw": 0},
       "FGPowerConnection": {"pos": [0, -1200, 300], "yaw": -90}}
PORT = ((0, D + 24, 150), 90)

pieds(D + 25, D + 25, pas=200)
Z0 = dalle(D + 35, D + 35)
raccords(NOM, RAC)
B = 480.0
box((2 * D, 2 * D, B - Z0), (0, 0, (B + Z0) / 2), "primaire", 6)
for sx in (-1, 1):
    for sy in (-1, 1):
        box((60, 60, B - Z0 + 10), (sx * (D - 5), sy * (D - 5), (B + Z0) / 2), "acier", 3)
for x in (-700, 0, 700):
    grille((x, -D - 1, 260), 400, 220, "-Y")
box((2 * D + 10, 2 * D + 10, 16), (0, 0, B + 8), "acier", 4)
# culasse et tube de lancement
HT = 4400.0
lathe([(B, 520), (B + 200, 420), (B + 300, 260)], 48, "gris", axe="Z", lisse=False)
cyl(220, HT - B - 300, (0, 0, (HT + B + 300) / 2), "gris", 4, verts=40)
for z in range(int(B + 500), int(HT - 150), 260):
    tore(250, 34, (0, 0, z), "primaire", segs=(40, 8))
    for k in range(4):
        a = math.pi / 2 * k + math.pi / 4
        box((80, 80, 120), (300 * math.cos(a), 300 * math.sin(a), z + 40), "secondaire", 3, rot=(0, 0, a))
anneau_z(0, 0, HT - 40, 100, 190, 300, 40, "chrome")
tore(205, 14, (0, 0, HT + 12), "lumiere", segs=(40, 6))
# tour en treillis : 4 montants + croisillons
L4 = [(-480, -480), (480, -480), (480, 480), (-480, 480)]
TOPT = HT - 300
for x, y in L4:
    poutre((x, y, B + 16), (x * 0.55, y * 0.55, TOPT), 60, "acier", 2)
niv = [B + 16 + i * (TOPT - B - 16) / 6 for i in range(7)]
for i in range(6):
    za, zb = niv[i], niv[i + 1]
    fa = 1 - 0.45 * (za - B) / (TOPT - B); fb = 1 - 0.45 * (zb - B) / (TOPT - B)
    for (xa, ya), (xb, yb) in zip(L4, L4[1:] + L4[:1]):
        poutre((xa * fa, ya * fa, za), (xb * fb, yb * fb, zb), 26, "acier", 1)
        poutre((xb * fa, yb * fa, za), (xa * fb, ya * fb, zb), 26, "acier", 1)
        poutre((xa * fb, ya * fb, zb), (xb * fb, yb * fb, zb), 30, "primaire", 1)
    for x, y in L4:
        poutre((x * fb, y * fb, zb), (x * fb * 0.62, y * fb * 0.62, zb), 20, "acier", 1)
# ascenseur de chargement des capsules (côté -X)
for y in (-120, 120):
    box((30, 30, 2400), (-700, y, B + 1200), "acier", 2)
box((200, 300, 220), (-700, 0, B + 1300), "secondaire", 4)
box((150, 6, 80), (-599, 0, B + 1340), "lumiere", 1)
box((260, 360, 300), (-700, 0, B + 150), "primaire", 4)
box((60, 300, 40), (-700, 0, B + 2400), "acier", 2)                              # traverse en haut des rails (le tuyau partait du vide)
tuyauterie([(-672, 0, B + 2400), (-300, 0, B + 2400), (-240, 0, B + 2300)], 30, "gris")
# bancs de condensateurs (2)
for y in (-650, 650):
    box((900, 300, 300), (450, y, B + 150), "gris", 5)
    for k in range(5):
        isolateur((130 + k * 160, y, B + 300), 6, 26)
    for k in range(9):
        box((8, 306, 240), (50 + k * 100, y, B + 150), "acier", 0.5)
# salle de contrôle + antenne parabolique (côté prise, Blender +Y)
box((500, 300, 400), (-650, 850, B + 200), "primaire", 5)
box((420, 8, 100), (-650, 699, B + 280), "lumiere", 1)
box((40, 40, 300), (-650, 900, B + 550), "acier", 2)
lathe([(0, 0.1), (40, 120), (70, 180), (75, 180)], 32, "gris", axe="Z", lisse=True).location = (-650, 900, B + 700)
tube((-650, 900, B + 720), (-650, 900, B + 900), 6, "chrome")
for sx in (-1, 1):
    lumiere((sx * (D + 2), 700, B - 60), 0 if sx > 0 else 180)
embase_port(*PORT)

CLEAR = [[-1200, -1200, 0], [1200, 1200, 4450]]
fiche_bp(OUT, NOM, "Cube", ["Cube1", "Sphere"], RAC, CLEAR, PORT)
finir("SM_" + NOM, P, [((2 * D, 2 * D, B - Z0 + 16), (0, 0, (B + Z0 + 16) / 2)), ((2 * D + 60, 2 * D + 60, Z0), (0, 0, Z0 / 2)),
                       ((1000, 1000, TOPT - B), (0, 0, (TOPT + B) / 2)), ((600, 600, HT - TOPT), (0, 0, (HT + TOPT) / 2))],
      OUT, [("vue_avant", (6500, -6000, 4500)), ("vue_bas", (2600, -2400, 1500))], cible=(0, 0, 1800), port=PORT)
print("FINI")
