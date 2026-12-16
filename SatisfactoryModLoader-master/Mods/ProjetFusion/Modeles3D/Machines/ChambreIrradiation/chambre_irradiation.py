"""Chambre d'irradiation du Projet Fusion — v2 (2026-12-15), 14 × 14 m : cellule chaude en béton, hublot en verre
au plomb avec deux télémanipulateurs, sas des tapis à rideaux, pont roulant sur rails, château de transport,
ventilation à filtres et cheminée, bandeaux « attention ». Raccords déplacés ; port thermique face +Y Unreal.
"""
import sys, os, math
ICI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(ICI, "..", "..", "commun"))
from pf_commun import *
import pf_commun as C
from pf_machines import *

NOM = "ChambreIrradiation"
OUT = debut(sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/home/claude/m3d/machines/" + NOM)
P = C.body_parts
D = 650
RAC = {"FGFactoryConnection": {"pos": [-700, -300, 100], "yaw": 180},
       "FGFactoryConnection1": {"pos": [-700, 300, 100], "yaw": 180},
       "FGFactoryConnection2": {"pos": [700, 300, 100], "yaw": 0},
       "FGPipeConnectionFactory": {"pos": [700, -300, 175], "yaw": 0},
       "FGPowerConnection": {"pos": [0, -700, 300], "yaw": -90}}
PORT = ((0, D + 24, 150), 90)

pieds(D + 25, D + 25, pas=150)
Z0 = dalle(D + 35, D + 35)
raccords(NOM, RAC)
HB = 640.0
box((2 * D, 2 * D, HB - Z0), (0, 0, (HB + Z0) / 2), "gris", 6)                 # bunker
for sx in (-1, 1):
    for sy in (-1, 1):
        box((60, 60, HB - Z0 + 10), (sx * (D - 5), sy * (D - 5), (HB + Z0) / 2), "primaire", 3)
for z in (Z0 + 15, HB - 15):
    for s in (-1, 1):
        box((2 * D + 20, 30, 30), (0, s * D, z), "primaire", 2)
        box((30, 2 * D + 20, 30), (s * D, 0, z), "primaire", 2)
for s in (-1, 1):                                                                # bandeaux « attention »
    decal((2 * D - 200, 40), (0, s * (D + 0.6), Z0 + 60), HAZARD, "+Y" if s > 0 else "-Y")
    decal((2 * D - 200, 40), (s * (D + 0.6), 0, Z0 + 60), HAZARD, "+X" if s > 0 else "-X")
# sas des tapis : rideaux (caoutchouc) sur la paroi, dans le dos du module de tapis (16/12 : le bloc plein du sas
# remplissait l'intérieur du module et cachait les rideaux)
for x, y in ((-D, 300), (-D, -300), (D, -300)):
    s = 1 if x > 0 else -1
    for k in range(6):
        box((6, 36, 150), (x + s * 3, y - 100 + k * 40, Z0 + 90), "caoutchouc", 0.5)
# hublot en verre au plomb + télémanipulateurs + pupitre, à côté de la prise (16/12 : ils étaient sur le mât de la prise
# et les bras sortaient de 1,3 m hors du gabarit) ; tout reste dans y ≤ D + 35
XH = -330
box((420, 50, 260), (XH, D + 10, 380), "acier", 4)
box((340, 8, 190), (XH, D + 36, 390), "lumiere", 1)
for x in (XH - 130, XH + 130):
    tube((x, D - 40, 500), (x, D + 22, 500), 18, "chrome")                      # rotule dans le hublot
    sphere(24, (x, D + 22, 500), "gris")
    tube((x, D + 22, 500), (x, D + 26, 405), 14, "chrome")                      # bras qui descend devant la vitre
    box((40, 26, 30), (x, D + 26, 392), "primaire", 2)                         # poignée au bout du bras
box((300, 30, 110), (XH, D + 15, Z0 + 55), "primaire", 2)                       # pupitre contre la paroi
box((300, 40, 10), (XH, D + 15, Z0 + 115), "acier", 1)
# pont roulant sur rails (dessus) avec chariot et crochet
for y in (-480, 480):
    box((1200, 40, 40), (0, y, HB + 80), "acier", 2)
    for x in (-560, 0, 560):
        box((40, 40, 80), (x, y, HB + 40), "acier", 2)
box((60, 1000, 70), (-150, 0, HB + 135), "primaire", 3)
box((60, 1000, 70), (-30, 0, HB + 135), "primaire", 3)
box((200, 180, 90), (-90, 120, HB + 215), "secondaire", 3)
tube((-90, 120, HB + 170), (-90, 120, HB + 60), 4, "acier")
box((40, 40, 30), (-90, 120, HB + 50), "primaire", 1)
# château de transport (cylindre à ailettes) sur le toit
cyl(150, 300, (300, -250, HB + 150), "gris", 4, verts=32)
for k in range(16):
    a = 2 * math.pi * k / 16
    box((40, 8, 260), (165 * math.cos(a) + 300, 165 * math.sin(a) - 250, HB + 150), "acier", 0.5, rot=(0, 0, a))
cyl(160, 30, (300, -250, HB + 315), "primaire", 2, verts=32)
# ventilation : caissons de filtres + cheminée
box((260, 180, 160), (-380, -320, HB + 80), "secondaire", 4)
for k in range(4):
    box((50, 6, 120), (-470 + k * 60, -320 - 91, HB + 80), "gris", 0.5)
cyl(60, 600, (-380, -320, HB + 460), "gris", 2, verts=24)
cyl(66, 30, (-380, -320, HB + 760), "primaire", 1, verts=24)
cyl(36, 4, (-380, -320, HB + 776), "caoutchouc", 0, verts=24)   # bouche de la cheminée
for k in range(3):
    a = 2 * math.pi * k / 3
    poutre((-380 + 60 * math.cos(a), -320 + 60 * math.sin(a), HB + 775), (-380 + 66 * math.cos(a), -320 + 66 * math.sin(a), HB + 805), 6, "acier")
cyl(10, 14, (-380 + 66, -320, HB + 812), "lumiere", 0.5, verts=10)
effet("fumee", (-380, -320, HB + 780), echelle=0.8)
rambarde([(-D + 20, -D + 20, HB), (D - 20, -D + 20, HB), (D - 20, D - 20, HB), (-D + 20, D - 20, HB), (-D + 20, -D + 20, HB)], pas=200)
echelle(-D - 12, 0, Z0, HB, 0)
lumiere((D + 2, 0, HB - 60), 0)
embase_port(*PORT)

CLEAR = [[-700, -700, 0], [700, 700, 1420]]
fiche_bp(OUT, NOM, "Cube", [], RAC, CLEAR, PORT)
finir("SM_" + NOM, P, [((2 * D, 2 * D, HB - Z0), (0, 0, (HB + Z0) / 2)), ((2 * D + 60, 2 * D + 60, Z0), (0, 0, Z0 / 2)),
                       ((340, 340, 330), (300, -250, HB + 165))],
      OUT, [("vue_avant", (2300, -2100, 1900)), ("vue_arriere", (-2100, 2300, 1800))], cible=(0, 0, 500), port=PORT)
print("FINI")
