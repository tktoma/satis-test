"""Refroidisseur à fluide du Projet Fusion (2026-12-15). Échangeur : caisson peint, réservoir de fluide sur le dessus,
serpentins chromés derrière des grilles, raccords du Blueprint (tapis + tuyau en -X, tuyau en +X, prise en -Y Unreal),
port thermique sur la face +Y Unreal (point (0, 174, 150), sortie +Y).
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
PORT = ((0, 174, 150), 90)

pieds(175, 175)
Z0 = dalle(185, 185)                                  # 45
raccords(NOM)
# ---- caisson (x ±150, y ±150)
TOP = 300.0
box((300, 300, TOP - Z0), (0, 0, (TOP + Z0) / 2), "primaire", 3)
for sx in (-1, 1):
    for sy in (-1, 1):
        box((22, 22, TOP - Z0 + 10), (sx * 148, sy * 148, (TOP + Z0) / 2), "acier", 2)        # montants
for z in (Z0 + 8, TOP - 6):
    for s in (-1, 1):
        box((316, 18, 16), (0, s * 150, z), "acier", 2)
        box((18, 316, 16), (s * 150, 0, z), "acier", 2)
# grilles d'échange sur les faces ±Y (Blender), serpentins chromés derrière
for sy in (-1, 1):
    for x0, x1 in ((-132, -52), (52, 132)):
        cx = (x0 + x1) / 2
        box((x1 - x0, 6, 150), (cx, sy * 147, 185), "secondaire", 1.5)                    # creux sombre
        for k in range(5):
            x = x0 + 8 + k * (x1 - x0 - 16) / 4
            cyl(4.5, 150, (x, sy * 151, 185), "chrome", 0.5, verts=10)                      # tubes du serpentin
        for z in (115, 255):
            box((x1 - x0 + 6, 8, 8), (cx, sy * 153, z), "gris", 1)
# ---- réservoir de fluide sur le dessus (secondaire), cerclages acier, couvercle
cyl(95, 30, (0, 0, TOP + 10), "acier", 2, verts=32)
cyl(82, 95, (0, 0, TOP + 70), "secondaire", 2, verts=32)
for z in (TOP + 45, TOP + 95):
    cyl(85, 8, (0, 0, z), "acier", 1, verts=32)
cyl(60, 14, (0, 0, TOP + 124), "gris", 2, verts=32)
cyl(16, 22, (0, 0, TOP + 140), "chrome", 1, verts=16)                                       # soupape
# jauge du fluide (fente lumineuse) sur la face +X du réservoir
box((8, 18, 60), (82, 0, TOP + 70), "lumiere", 1)
# ---- façade +X : armoire de commande + écran, au-dessus du tuyau de sortie
box((12, 110, 80), (152, 0, 268), "gris", 2)
box((4, 70, 40), (158, 0, 272), "lumiere", 0.5)
lumiere((156, -110, 286), 0)
# ---- conduites internes visibles : tuyau d'entrée → réservoir (côté -X)
cyl(14, 120, (-120, -100, 240), "gris", 1, verts=16)
cyl(14, 140, (-55, -100, TOP + 10), "gris", 1, rot=(0, math.pi / 2, 0), verts=16)
# ---- port thermique (face +Y Unreal = -Y Blender) et décalques
embase_port(*PORT)
decal((90, 14), (0, 152.6, 90), LOGO, "+Y")
decal_tri(34, (152.8, 0, 120), "attention", "+X")

finir("SM_" + NOM, P, [((300, 300, TOP - Z0), (0, 0, (TOP + Z0) / 2)), ((190, 190, 140), (0, 0, TOP + 70)), ((360, 360, Z0), (0, 0, Z0 / 2))],
      OUT, [("vue_avant", (700, -650, 520)), ("vue_arriere", (-700, 650, 520))], cible=(0, 0, 190), port=PORT)
print("FINI")
