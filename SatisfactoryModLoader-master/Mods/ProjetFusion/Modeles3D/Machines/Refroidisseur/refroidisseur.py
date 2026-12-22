"""Refroidisseur à fluide du Projet Fusion — v2 (2026-12-15, plus grand, détails du métier).
8 × 8 m (comme le conditionneur du jeu). Échangeur à faisceau tubulaire couché sur ses berceaux, trémie + concasseur
pour la glace (tapis), pompe de circulation, vases d'expansion avec niveau lumineux, ventilateurs de dissipation,
plateforme avec garde-corps. Raccords déplacés (voir RAC) ; port thermique face +Y Unreal.
"""
import sys, os, math
ICI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(ICI, "..", "..", "commun"))
from pf_commun import *
import pf_commun as C
from pf_machines import *

NOM = "Refroidisseur"
OUT = debut(sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/home/claude/m3d/machines/" + NOM)
P = C.body_parts
D = 350                                     # demi-côté du corps ; raccords à 400
RAC = {"FGFactoryConnection": {"pos": [-400, -200, 100], "yaw": 180},
       "FGPipeConnectionFactory": {"pos": [-400, 200, 175], "yaw": 180},
       "FGPipeConnectionFactory1": {"pos": [400, 0, 175], "yaw": 0},
       "FGPowerConnection": {"pos": [0, -400, 300], "yaw": -90}}
PORT = ((0, D + 24, 150), 90)

PLEINS = [("+X", 250, 110), ("-X", 0, 90)]          # échelle, plaque « attention »

pieds(D + 25, D + 25, pas=130)
Z0 = dalle(D + 35, D + 35)
raccords(NOM, RAC)
# ---- caisson bas (machinerie), montants, grilles
H1 = 270.0
# 22/12 : étage technique ouvert à la place du bloc uni
socle_ouvert(D, D, Z0, H1, RAC, PORT, retrait=70, pas=230, graine=3, pleins=PLEINS)
box((2 * D + 10, 2 * D + 10, 12), (0, 0, H1 + 6), "acier", 3)
# ---- échangeur à faisceau tubulaire (le long de X)
ZE, RE = H1 + 180, 145.0
for x in (-190, 190):                                   # berceaux
    box((50, 260, 110), (x, 0, H1 + 55), "acier", 2)
    box((60, 200, 20), (x, 0, H1 + 105), "gris", 1)
cyl(RE, 500, (0, 0, ZE), "secondaire", 3, rot=(0, math.pi / 2, 0), verts=40)
for x in (-160, 0, 160):
    cyl(RE + 5, 20, (x, 0, ZE), "primaire", 1, rot=(0, math.pi / 2, 0), verts=40)
for s in (-1, 1):                                       # plaques tubulaires boulonnées + fonds bombés
    cyl(RE + 18, 16, (s * 258, 0, ZE), "chrome", 1.5, rot=(0, math.pi / 2, 0), verts=40)
    for k in range(16):
        a = 2 * math.pi * k / 16
        cyl(4, 22, (s * 258, (RE + 10) * math.cos(a), ZE + (RE + 10) * math.sin(a)), "acier", 0, rot=(0, math.pi / 2, 0), verts=6)
    lathe([(0, RE), (40, RE * 0.8), (70, RE * 0.35), (76, 0.1)] if s > 0 else [(-76, 0.1), (-70, RE * 0.35), (-40, RE * 0.8), (0, RE)],
          32, "gris", axe="X", lisse=True).location = (s * 266, 0, ZE)
box((260, 8, 40), (0, -RE + 6, ZE + 40), "lumiere", 1, rot=(0.45, 0, 0))   # givre visible (fenêtre)
# ---- trémie + concasseur à glace au-dessus de l'entrée tapis (Blender y +200, côté -X)
box((180, 160, 200), (-250, 250, H1 + 100), "gris", 3)
entonnoir((-250, 250), [(H1 + 200, 60), (H1 + 320, 92), (H1 + 330, 92)], 24, "acier")   # trémie à glace (parois des deux côtés)
# blocs de glace dans la trémie (pour qu'on ne la prenne pas pour une cheminée) et brume froide quand il tourne
import random
random.seed(7)
for k in range(14):
    a = random.uniform(0, 2 * math.pi); d = random.uniform(0, 40); z = H1 + 215 + random.uniform(0, 45) + (40 - d) * 0.6
    box((random.uniform(22, 34),) * 3, (-250 + d * math.cos(a), 250 + d * math.sin(a), z), "chrome", 2,
        rot=(random.uniform(0, 1), random.uniform(0, 1), random.uniform(0, 3)))
effet("brume_froide", (-250, 250, H1 + 290), echelle=0.6)
effet("brume_froide", (150, -RE + 10, H1 + 30), echelle=0.7)          # 22/12 : côté froid de l'échangeur
# 22/12 : givre sur le fond froid (plaques claires en relief) et stalactites sous la cuve
for k in range(46):
    a = random.uniform(0, 2 * math.pi); x = 262 - random.uniform(0, 1) ** 2 * 120; t = random.uniform(12, 30)
    box((t * 1.3, t, 5), (x, (RE + 1.5) * math.cos(a), ZE + (RE + 1.5) * math.sin(a)), "composite", 1, rot=(a - math.pi / 2, 0, 0))
for k in range(16):
    x = random.uniform(120, 250); h = random.uniform(12, 34)
    cyl(random.uniform(3, 5), h, (x, random.uniform(-30, 30), ZE - RE - h / 2 + 5), "chrome", 0, verts=6)
box((50, 70, 90), (-135, 250, H1 + 120), "primaire", 2)                           # moteur du concasseur
cyl(26, 40, (-100, 250, H1 + 120), "chrome", 1, rot=(0, math.pi / 2, 0), verts=16)
# ---- pompe de circulation (+X) et tuyauterie vers la sortie
cyl(55, 120, (250, -220, H1 + 60), "gris", 2, verts=24)
# ventilateur de refroidissement du moteur de pompe, posé sur le dessus du cylindre (sans le caisson jaune, 12:54)
anneau_z(250, -220, H1 + 120, 14, 46, 57, 24, "gris")
helice((250, -220, H1 + 124), 42, 5, "acier", vitesse=4)
tuyauterie([(290, 0, ZE - 40), (330, 0, H1 + 40), (330, -120, H1 + 40), (250, -175, H1 + 40)], 18, "gris")
tuyauterie([(-290, 0, ZE + 40), (-300, -200, ZE + 40), (-300, -200, H1 + 10)], 18, "gris")
# ---- vases d'expansion (niveau lumineux) côté +Y Blender
for x in (90, 230):
    cyl(48, 220, (x, 240, H1 + 110), "secondaire", 2, verts=24)
    lathe([(H1 + 220, 48), (H1 + 245, 30), (H1 + 252, 0.1)], 24, "gris", axe="Z", lisse=False).location = (x, 240, 0)
    box((10, 12, 150), (x, 240 - 48, H1 + 110), "lumiere", 0.5)
    tube((x, 240, H1 + 236), (x, 60, ZE + RE - 45), 9, "chrome")
# ---- ventilateurs de dissipation (sur le dessus du caisson, côté -Y Blender)
for x in (-190, 70):
    cyl(85, 30, (x, -240, H1 + 25), "acier", 2, verts=32)
    anneau_z(x, -240, H1 + 45, 10, 75, 88, 32, "gris")
    helice((x, -240, H1 + 45), 70, 7, "gris", vitesse=2)
# ---- plateforme : garde-corps sur le pourtour du dessus, échelle sur +X
rambarde([(D - 5, 205, H1 + 12), (D - 5, -D + 5, H1 + 12), (-D + 5, -D + 5, H1 + 12), (-D + 5, D - 5, H1 + 12), (D - 5, D - 5, H1 + 12), (D - 5, 295, H1 + 12)])
echelle(D + 14, 250, Z0, H1 + 12, 0)
lumiere((D + 2, -250, H1 - 40), 0)
lumiere((-D - 2, 0, H1 - 25), 180)
embase_port(*PORT)
decal((150, 24), (D + 0.8, -120, H1 - 17), LOGO, "+X")
voyant("+X", -(D - 45), H1 - 64, D)
box((6, 64, 58), (-D - 3, 0, 200), "primaire", 1.5)                          # plaque « attention »
decal_tri(46, (-D - 6.6, 0, 200), "attention", "-X")

CLEAR = [[-400, -400, 0], [400, 400, 700]]
fiche_bp(OUT, NOM, "Cube", [], RAC, CLEAR, PORT)
finir("SM_" + NOM, P, [((2 * D, 2 * D, H1 - Z0 + 12), (0, 0, (H1 + Z0 + 12) / 2)), ((2 * D + 60, 2 * D + 60, Z0), (0, 0, Z0 / 2)),
                       ((700, 300, 300), (0, 0, ZE))],
      OUT, [("vue_avant", (1300, -1200, 1000)), ("vue_arriere", (-1200, 1300, 950)), ("vue_echelle", (1000, 900, 500)), ("vue_dessus", (250, -650, 1300))], cible=(0, 0, 320), port=PORT)
print("FINI")
