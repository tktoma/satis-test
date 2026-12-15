"""Tour de refroidissement du Projet Fusion (2026-12-15) : tour hyperbolique en béton gris sur une couronne de pieds,
bassin d'acier, échelle et passerelle au sommet. Tuyaux du Blueprint à z 200 (entrée -X, sortie +X).
Correction du BP : prise (0,-800,600) → (0,-200,300). Pas de port thermique (la tour ne chauffe pas).
"""
import sys, os, math
ICI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(ICI, "..", "..", "commun"))
from pf_commun import *
import pf_commun as C
from pf_machines import *

NOM = "TourRefroidissement"
OUT = debut(sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/home/claude/m3d/machines/" + NOM)
P = C.body_parts
CORR = {"FGPowerConnection": {"pos": [0, -200, 300]}}

pieds(175, 175)
Z0 = dalle(185, 185)
raccords(NOM, CORR)
# bassin (acier) et socle de la tour
lathe([(Z0, 170), (Z0 + 50, 170), (Z0 + 50, 150)], 40, "acier", axe="Z", lisse=False)
# pieds en V de la coque
for k in range(12):
    a = 2 * math.pi * k / 12
    box((14, 14, 70), (138 * math.cos(a), 138 * math.sin(a), Z0 + 85), "gris", 1, rot=(0, 0.25, a))
# coque hyperbolique (béton gris), bord intérieur sombre
prof = []
for i in range(13):
    t = i / 12
    z = Z0 + 110 + t * (560 - Z0 - 110)
    r = 120 + 34 * ((2 * t - 1.2) ** 2) - 6
    prof.append((z, r))
lathe(prof, 40, "gris", axe="Z")
ztop, rtop = prof[-1]
lathe([(ztop, rtop), (ztop, rtop - 10)], 40, "acier", axe="Z", lisse=False)
lathe([(ztop - 120, rtop - 10), (ztop, rtop - 10)], 40, "caoutchouc", axe="Z", interieur=True)
cyl(rtop - 12, 4, (0, 0, ztop - 110), "caoutchouc", 0, verts=40)
# bandes peintes (primaire) et cerclages
for z in (Z0 + 125, ztop - 30):
    rr = 120 + 34 * ((2 * ((z - Z0 - 110) / (560 - Z0 - 110)) - 1.2) ** 2) - 6
    cyl(rr + 3, 14, (0, 0, z), "primaire", 1, verts=40)
# passerelle au sommet (anneau d'acier + garde-corps)
anneau(ztop - 40, 6, rtop - 2, rtop + 40, 40, "acier", axe="Z")
for k in range(16):
    a = 2 * math.pi * k / 16
    box((4, 4, 50), ((rtop + 36) * math.cos(a), (rtop + 36) * math.sin(a), ztop - 12), "primaire", 0.5)
anneau(ztop + 12, 4, rtop + 33, rtop + 39, 40, "primaire", axe="Z")
# échelle sur la face +Y Unreal (Blender -Y), du bassin à la passerelle
echelle(0, -150, Z0 + 50, ztop - 40, 90)
# conduites des tuyaux vers le bassin
for s in (-1, 1):
    cyl(30, 60, (s * 125, 0, 200), "gris", 1, rot=(0, math.pi / 2, 0), verts=20)
# plaque d'appui de la prise (Blender +Y)
box((70, 14, 220), (0, 138, 230), "primaire", 2)
lumiere((0, -rtop - 40, ztop + 20), 90)
decal((90, 14), (0, -171, Z0 + 25), LOGO, "-Y")

finir("SM_" + NOM, P, [((340, 340, Z0 + 50), (0, 0, (Z0 + 50) / 2)), ((260, 260, 560 - Z0 - 50), (0, 0, (560 + Z0 + 50) / 2))],
      OUT, [("vue_avant", (900, -800, 700)), ("vue_arriere", (-800, 900, 650))], cible=(0, 0, 290))
print("FINI")
