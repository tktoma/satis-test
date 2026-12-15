"""Centrale à fusion du Projet Fusion (2026-12-15) : tokamak (chambre torique, 12 bobines de champ, solénoïde central),
réservoirs d'hélium des aimants, salle de contrôle côté prise, sur une grande plateforme.
Raccords du BP : tapis d'entrée -X (y 400 et 0), tuyau d'entrée (-800,-400,175), prise (0,-800,300).
Port thermique face +Y Unreal (0,774,150).
"""
import sys, os, math
ICI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(ICI, "..", "..", "commun"))
from pf_commun import *
import pf_commun as C
from pf_machines import *

NOM = "CentraleFusion"
OUT = debut(sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/home/claude/m3d/machines/" + NOM)
P = C.body_parts
PORT = ((0, 774, 150), 90)

pieds(775, 775, pas=150)
Z0 = dalle(785, 785)
raccords(NOM)
# plateforme (x ±750, y ±750, z 45..200)
B = 200.0
box((1500, 1500, B - Z0), (0, 0, (B + Z0) / 2), "primaire", 5)
for s in (-1, 1):
    box((1510, 24, 24), (0, s * 750, B - 10), "acier", 2)
    box((24, 1510, 24), (s * 750, 0, B - 10), "acier", 2)
box((1500, 1500, 12), (0, 0, B + 6), "acier", 3)
# couronne de support du tore
lathe([(B, 520), (B + 120, 470), (B + 120, 290), (B, 250)], 48, "gris", axe="Z", lisse=False)
# chambre torique (secondaire) et bobines (primaire)
ZT, RT, rt = 470.0, 380.0, 170.0
tore(RT, rt, (0, 0, ZT), "secondaire", segs=(56, 20))
for k in range(12):
    a = 2 * math.pi * k / 12 + math.pi / 12
    tore(rt + 28, 22, (RT * math.cos(a), RT * math.sin(a), ZT), "primaire", rot=(math.pi / 2, 0, a), segs=(24, 6))
for k in range(4):                                  # hublots lumineux
    a = 2 * math.pi * k / 4
    cyl(34, 20, ((RT + rt - 4) * math.cos(a), (RT + rt - 4) * math.sin(a), ZT + 60), "lumiere", 1, rot=(0, math.pi / 2, a), verts=16)
# solénoïde central
cyl(120, 820, (0, 0, B + 410), "gris", 3, verts=32)
for z in range(int(B + 120), int(B + 800), 110):
    cyl(126, 18, (0, 0, z), "acier", 1, verts=32)
lathe([(B + 820, 120), (B + 860, 80), (B + 880, 30), (B + 882, 0.1)], 32, "chrome", axe="Z", lisse=False)
cyl(40, 60, (0, 0, B + 900), "lumiere", 1, verts=16)
# réservoirs d'hélium des aimants (coins +X)
for sy in (-1, 1):
    cyl(90, 380, (560, sy * 560, B + 190), "gris", 3, verts=24)
    lathe([(B + 380, 90), (B + 420, 50), (B + 430, 0.1)], 24, "gris", axe="Z", lisse=False).location = (560, sy * 560, 0)
    for z in (B + 60, B + 320):
        cyl(94, 14, (560, sy * 560, z), "primaire", 1, verts=24)
    cyl(14, 380, (380, sy * 380, ZT + 150), "chrome", 1, rot=(0, math.pi / 2, math.copysign(math.pi / 4, sy)), verts=12)
# alimentation pastilles : trémie côté entrée (-X)
box((220, 520, 260), (-560, -200, B + 130), "primaire", 4)
box((230, 530, 20), (-560, -200, B + 270), "acier", 2)
cyl(30, 380, (-380, -200, ZT), "gris", 1, rot=(0, math.pi / 2, 0), verts=16)
# salle de contrôle (côté prise, Blender +Y)
box((380, 150, 260), (0, 670, B + 130), "primaire", 4)
box((300, 8, 70), (0, 596, B + 190), "lumiere", 1)
box((390, 160, 16), (0, 670, B + 268), "acier", 2)
for x in (-640, 640):
    lumiere((x, 752, B - 30), 90)
embase_port(*PORT)
decal((300, 22), (0, -751.6, 120), LOGO, "-Y")
decal_tri(60, (751.6, 0, 120), "attention", "+X")

finir("SM_" + NOM, P, [((1500, 1500, B - Z0 + 12), (0, 0, (B + Z0 + 12) / 2)), ((1560, 1560, Z0), (0, 0, Z0 / 2)),
                       ((1100, 1100, 2 * rt), (0, 0, ZT)), ((260, 260, 700), (0, 0, B + 450))],
      OUT, [("vue_avant", (2400, -2200, 1800)), ("vue_arriere", (-2300, 2300, 1700))], cible=(0, 0, 450), port=PORT)
print("FINI")
