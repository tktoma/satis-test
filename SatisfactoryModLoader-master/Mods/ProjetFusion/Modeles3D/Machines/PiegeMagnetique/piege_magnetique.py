"""Piège magnétique du Projet Fusion (2026-12-15) : chambre à vide horizontale entourée de bobines, cœur lumineux,
sur un socle de machinerie. Raccords du BP : tapis d'entrée -X, de sortie +X. Correction : prise z 100 → 300.
Pas de port thermique.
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
CORR = {"FGPowerConnection": {"pos": [0, -200, 300]}}

pieds(175, 175)
Z0 = dalle(185, 185)
raccords(NOM, CORR, prise="PowerConnector_Compact")
B = 230.0
box((300, 300, B - Z0), (0, 0, (B + Z0) / 2), "primaire", 3)
for sx in (-1, 1):
    for sy in (-1, 1):
        box((20, 20, B - Z0 + 6), (sx * 149, sy * 149, (B + Z0) / 2), "acier", 1.5)
box((310, 310, 12), (0, 0, B + 6), "acier", 2)
# berceaux et chambre à vide (le long de X)
ZC = B + 110
for x in (-90, 90):
    box((30, 160, 80), (x, 0, B + 40), "gris", 2)
cyl(62, 250, (0, 0, ZC), "chrome", 2, rot=(0, math.pi / 2, 0), verts=32)
for x in (-125, 125):
    cyl(72, 14, (x, 0, ZC), "acier", 1, rot=(0, math.pi / 2, 0), verts=32)
for x in (-75, -25, 25, 75):                          # bobines
    tore(90, 16, (x, 0, ZC), "primaire", rot=(0, math.pi / 2, 0), segs=(32, 8))
tore(66, 6, (0, 0, ZC), "lumiere", rot=(0, math.pi / 2, 0), segs=(32, 6))
for k in range(4):                                    # hublots
    a = math.pi / 2 * k + math.pi / 4
    cyl(14, 8, (0, 62 * math.cos(a), ZC + 62 * math.sin(a)), "lumiere", 0.5, rot=(math.pi / 2 - a, 0, 0) if False else (0, 0, 0), verts=12)
# panneau de danger
box((70, 6, 70), (0, -152, B - 70), "primaire", 1.5)
decal_tri(56, (0, -155.5, B - 70), "attention", "-Y")
lumiere((152, 0, B - 20), 0)

finir("SM_" + NOM, P, [((300, 300, B - Z0 + 12), (0, 0, (B + Z0 + 12) / 2)), ((360, 360, Z0), (0, 0, Z0 / 2)), ((260, 200, 200), (0, 0, ZC))],
      OUT, [("vue_avant", (650, -600, 550)), ("vue_arriere", (-600, 650, 550))], cible=(0, 0, 220))
print("FINI")
