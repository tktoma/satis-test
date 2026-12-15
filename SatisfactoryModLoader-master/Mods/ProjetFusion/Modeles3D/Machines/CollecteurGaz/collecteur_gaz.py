"""Collecteur de gaz du Projet Fusion (2026-12-15) : caisson de compression, colonne d'aspiration à volets,
chapeau grillagé au sommet, cartouche filtrante. Tuyau de sortie +X (corrigé à z 175), prise -Y Unreal (0,-150,300),
port thermique face +Y Unreal (0,124,150).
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
CORR = {"FGPipeConnectionFactory": {"pos": [150, 0, 175]}}
PORT = ((0, 124, 150), 90)

pieds(125, 125)
Z0 = dalle(135, 135)
raccords(NOM, CORR, prise="PowerConnector_Compact")
# caisson de compression (x ±100, y ±100)
TOP = 270.0
box((200, 200, TOP - Z0), (0, 0, (TOP + Z0) / 2), "primaire", 3)
for sx in (-1, 1):
    for sy in (-1, 1):
        box((18, 18, TOP - Z0 + 6), (sx * 99, sy * 99, (TOP + Z0) / 2), "acier", 1.5)
box((210, 210, 14), (0, 0, TOP), "acier", 2)
# colonne d'aspiration (secondaire) à volets
cyl(70, 140, (0, 0, TOP + 75), "secondaire", 2, verts=32)
for k in range(5):
    cyl(73, 6, (0, 0, TOP + 25 + k * 25), "acier", 0.5, verts=32)
# chapeau grillagé (révolution) + grille
lathe([(TOP + 145, 70), (TOP + 150, 95), (TOP + 175, 95), (TOP + 180, 60), (TOP + 200, 20), (TOP + 202, 0.1)], 32, "gris", axe="Z", lisse=False)
for k in range(16):
    a = 2 * math.pi * k / 16
    box((4, 6, 28), (92 * math.cos(a), 92 * math.sin(a), TOP + 162), "caoutchouc", 0.3, rot=(0, 0, a))
# cartouche filtrante sur le côté +X, au-dessus du tuyau
cyl(32, 110, (70, 70, TOP + 60), "gris", 2, verts=20)
cyl(34, 10, (70, 70, TOP + 115), "chrome", 1, verts=20)
box((8, 40, 18), (103, 0, 240), "lumiere", 0.5)
lumiere((70, -104, TOP - 10), -90)
embase_port(*PORT, taille=70)
decal((80, 12), (0, 101.6, 90), LOGO, "+Y")

finir("SM_" + NOM, P, [((200, 200, TOP - Z0), (0, 0, (TOP + Z0) / 2)), ((260, 260, Z0), (0, 0, Z0 / 2)), ((180, 180, 205), (0, 0, TOP + 100))],
      OUT, [("vue_avant", (550, -500, 450)), ("vue_arriere", (-500, 550, 450))], cible=(0, 0, 230), port=PORT)
print("FINI")
