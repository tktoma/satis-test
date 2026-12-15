"""Turbine à vapeur du Projet Fusion (2026-12-15) : corps de turbine horizontal (révolution le long de X, du petit
étage haute pression côté entrée -X au gros carter d'échappement), alternateur peint à l'arrière, sur un châssis.
Raccords du Blueprint : tuyau d'entrée (-300,0,175), sortie (300,0,175), prise (0,-200,300). Pas de port thermique.
"""
import sys, os, math
ICI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(ICI, "..", "..", "commun"))
from pf_commun import *
import pf_commun as C
from pf_machines import *

NOM = "TurbineVapeur"
OUT = debut(sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/home/claude/m3d/machines/" + NOM)
P = C.body_parts
AX = 175.0          # axe de la turbine (hauteur des tuyaux)

pieds(275, 175)
Z0 = dalle(285, 185)
raccords(NOM)
# berceaux sous la turbine
for x in (-170, 0, 170):
    box((40, 220, AX - Z0 - 60), (x, 0, Z0 + (AX - Z0 - 60) / 2), "acier", 2)
# corps de turbine : révolution le long de X (lathe), carter gris, brides chromées
prof = [(-255, 70), (-200, 72), (-200, 88), (-120, 95), (-120, 108), (-20, 115), (-20, 128), (90, 132), (90, 118), (110, 118)]
lathe(prof, 36, "gris", axe="X", lisse=False).location = (0, 0, AX)
for x in (-200, -120, -20, 90):
    cyl(prof[[p[0] for p in prof].index(x)][1] + 8 if x != 90 else 140, 10, (x, 0, AX), "chrome", 1, rot=(0, math.pi / 2, 0), verts=36)
# moitié haute du carter peinte (capot primaire) : demi-coques
for x0, x1, r in ((-200, -120, 97), (-120, -20, 117), (-20, 90, 134)):
    o = cyl(r, x1 - x0, ((x0 + x1) / 2, 0, AX), "primaire", 1.5, rot=(0, math.pi / 2, 0), verts=36)
    bm = bmesh.new(); bm.from_mesh(o.data)
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if v.co.x * 0 + (o.matrix_world @ v.co).z < AX - 5], context="VERTS")
    bm.to_mesh(o.data); bm.free()
# alternateur (secondaire) : x 110..250, ailettes de refroidissement
box((140, 230, 210), (180, 0, Z0 + 105 + 20), "secondaire", 4)
for k in range(7):
    box((6, 240, 150), (122 + k * 20, 0, Z0 + 125), "acier", 0.8)
box((150, 150, 30), (180, 0, Z0 + 250), "gris", 3)
cyl(40, 30, (180, 0, Z0 + 275), "gris", 2, verts=24)
# arbre et accouplement
cyl(30, 30, (100, 0, AX), "chrome", 1, rot=(0, math.pi / 2, 0), verts=24)
# armoire et plaque de la prise (Blender +Y = Unreal -Y)
box((90, 16, 200), (0, 140, 230), "primaire", 2)
box((60, 30, 70), (-60, 120, Z0 + 35), "gris", 2)
box((40, 4, 24), (-60, 136, Z0 + 45), "lumiere", 0.5)
# conduite de vapeur entrée → carter
cyl(60, 50, (-270, 0, AX), "gris", 1, rot=(0, math.pi / 2, 0), verts=24)
lumiere((250, 0, Z0 + 245), 0)
decal((90, 14), (0, -180.6, Z0 - 10), LOGO, "-Y")
decal_tri(34, (180, -116, Z0 + 160), "attention", "-Y")

finir("SM_" + NOM, P, [((560, 360, Z0), (0, 0, Z0 / 2)), ((520, 280, 300 - Z0), (0, 0, (300 + Z0) / 2))],
      OUT, [("vue_avant", (800, -800, 520)), ("vue_arriere", (-800, 800, 520))], cible=(0, 0, 160))
print("FINI")
