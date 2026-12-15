"""Électrolyseur du Projet Fusion (2026-12-15) : empilement de cellules serré par des tirants, barres de courant,
redresseur (armoire de la prise), deux dômes de gaz (une sortie +X chacun). Correction du BP : prise (-400,-400,300) →
(0,-400,300). Port thermique face +Y Unreal (0,374,150).
"""
import sys, os, math
ICI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(ICI, "..", "..", "commun"))
from pf_commun import *
import pf_commun as C
from pf_machines import *

NOM = "Electrolyseur"
OUT = debut(sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/home/claude/m3d/machines/" + NOM)
P = C.body_parts
CORR = {"FGPowerConnection": {"pos": [0, -400, 300], "yaw": -90}}
PORT = ((0, 374, 150), 90)

pieds(375, 375)
Z0 = dalle(385, 385)
raccords(NOM, CORR)
# socle (x ±350, y ±350, z 45..150)
B = 150.0
box((700, 700, B - Z0), (0, 0, (B + Z0) / 2), "acier", 3)
for s in (-1, 1):
    box((710, 18, 18), (0, s * 350, B - 8), "primaire", 1.5)
    box((18, 710, 18), (s * 350, 0, B - 8), "primaire", 1.5)
# empilement de cellules (x -300..120), plaques alternées, plaques de bout primaires
X0, X1, H = -300, 120, 420
n = 15
for k in range(n):
    x = X0 + 30 + k * (X1 - X0 - 60) / (n - 1)
    box((14, 420, H - B - 40), (x, 0, (H + B) / 2 - 10), "secondaire" if k % 2 else "gris", 1)
for x in (X0 + 10, X1 - 10):
    box((24, 470, H - B + 10), (x, 0, (H + B) / 2), "primaire", 3)
for y in (-200, 200):                                  # tirants
    for z in (B + 40, H - 30):
        cyl(7, X1 - X0 + 40, ((X0 + X1) / 2, y, z), "chrome", 0.5, rot=(0, math.pi / 2, 0), verts=12)
# barres de courant (composite) du redresseur vers les plaques de bout
box((40, 40, 120), (X0 + 10, 150, H + 40), "composite", 2)
box((40, 40, 120), (X1 - 10, 150, H + 40), "composite", 2)
box((X1 - X0 + 40, 30, 20), ((X0 + X1) / 2, 150, H + 110), "composite", 2)
# redresseur (armoire primaire) sous la prise, côté Blender +Y
box((200, 100, 260), (0, 295, B + 130), "primaire", 3)
box((150, 6, 60), (0, 346, B + 170), "lumiere", 0.5)
for k in range(4):
    box((160, 4, 6), (0, 347, B + 60 + k * 14), "gris", 0.3)
# deux dômes de gaz (x 250, Blender y ±200 = sorties +X)
for y in (-200, 200):
    cyl(85, 260, (255, y, B + 130), "gris", 2, verts=28)
    lathe([(B + 260, 85), (B + 300, 60), (B + 320, 20), (B + 322, 0.1)], 28, "gris", axe="Z", lisse=False).location = (255, y, 0)
    cyl(88, 12, (255, y, B + 200), "primaire", 1, verts=28)
    cyl(18, 30, (255, y, B + 330), "chrome", 1, verts=12)
    cyl(16, 140, (190, y, H - 10), "gris", 1, rot=(0, math.pi / 2, 0), verts=14)     # collecteur des cellules
lumiere((352, 0, B + 220), 0)
embase_port(*PORT)
decal((140, 18), (0, -350.6, 97), LOGO, "-Y")
decal_tri(40, (X1 + 2.5, 0, H - 40), "attention", "+X")

finir("SM_" + NOM, P, [((700, 700, B - Z0), (0, 0, (B + Z0) / 2)), ((760, 760, Z0), (0, 0, Z0 / 2)),
                       ((460, 500, H - B + 150), (-90, 0, (H + B + 150) / 2)), ((180, 580, 330), (255, 0, B + 165))],
      OUT, [("vue_avant", (1300, -1100, 950)), ("vue_arriere", (-1200, 1200, 900))], cible=(0, 0, 260), port=PORT)
print("FINI")
