"""Cheminée de dégazage du Projet Fusion (2026-12-15) : socle à deux entrées de tuyau (±X), cheminée effilée de 11 m
avec cerclages, bandes de balisage, échelle, plateforme qui porte la prise (0,-200,800) et feu de balisage au sommet.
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

pieds(175, 175)
Z0 = dalle(185, 185)
raccords(NOM)
# socle (collecteur des deux entrées)
TOP = 290.0
box((300, 260, TOP - Z0), (0, 0, (TOP + Z0) / 2), "primaire", 4)
for sy in (-1, 1):
    box((310, 16, 16), (0, sy * 130, TOP - 6), "acier", 1.5)
    box((310, 16, 16), (0, sy * 130, Z0 + 8), "acier", 1.5)
lathe([(TOP, 120), (TOP + 40, 95)], 32, "acier", axe="Z", lisse=False)
# fût effilé (gris), cerclages acier, bandes primaires vers le haut
HAUT = 1150.0
lathe([(TOP + 40, 95), (HAUT, 62)], 32, "gris", axe="Z")
r_at = lambda z: 95 + (62 - 95) * (z - TOP - 40) / (HAUT - TOP - 40)
for z in range(int(TOP + 140), int(HAUT - 80), 150):
    cyl(r_at(z) + 4, 10, (0, 0, z), "acier", 1, verts=32)
for z in (HAUT - 130, HAUT - 60):
    cyl(r_at(z) + 3, 30, (0, 0, z), "primaire", 1, verts=32)
# couronne et intérieur sombre
anneau(HAUT + 6, 12, 50, 72, 32, "chrome", axe="Z")
lathe([(HAUT - 80, 50), (HAUT + 12, 50)], 32, "caoutchouc", axe="Z", interieur=True)
cyl(50, 3, (0, 0, HAUT - 78), "caoutchouc", 0, verts=32)
# plateforme de la prise (Blender +Y = Unreal -Y) à z 660, garde-corps
box((150, 120, 10), (0, 140, 655), "acier", 1.5)
for x in (-50, 50):
    box((8, 8, 140), (x, 140, 600), "acier", 1, rot=(-0.6, 0, 0))     # jambes de force vers le fût
box((150, 6, 6), (0, 200, 700), "primaire", 0.5)
box((60, 14, 120), (0, 160, 720), "primaire", 2)
# échelle côté -X
echelle(-r_at(500) - 10, 0, TOP, 900, 0)
# feu de balisage
cyl(10, 16, (0, 0, HAUT + 20), "lumiere", 0.5, verts=12)
decal((120, 14), (0, -130.6, 120), LOGO, "-Y")
decal_tri(40, (150.6, 0, 240), "attention", "+X")

finir("SM_" + NOM, P, [((300, 260, TOP - Z0), (0, 0, (TOP + Z0) / 2)), ((360, 360, Z0), (0, 0, Z0 / 2)), ((170, 170, HAUT - TOP), (0, 0, (HAUT + TOP) / 2))],
      OUT, [("vue_avant", (1300, -1200, 900)), ("vue_haut", (450, -400, 1300))], cible=(0, 0, 560))
print("FINI")
