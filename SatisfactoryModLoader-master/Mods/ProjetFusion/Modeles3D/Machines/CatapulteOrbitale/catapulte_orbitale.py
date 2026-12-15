"""Catapulte orbitale du Projet Fusion (2026-12-15) : lanceur électromagnétique vertical (tube à anneaux
d'accélération, bouche lumineuse) tenu par quatre jambes en treillis, sur un bâtiment de chargement.
Raccords du BP : tapis ±Y en -X (entrées) et +X (sorties), tuyau (600,0,175). Corrections : 2e tuyau
(500,0,175) → (600,-400,175) ; prise z 100 → 300. Port thermique face +Y Unreal (0,574,150).
"""
import sys, os, math
ICI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(ICI, "..", "..", "commun"))
from pf_commun import *
import pf_commun as C
from pf_machines import *

NOM = "CatapulteOrbitale"
OUT = debut(sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/home/claude/m3d/machines/" + NOM)
P = C.body_parts
CORR = {"FGPipeConnectionFactory1": {"pos": [600, -400, 175]}, "FGPowerConnection": {"pos": [0, -600, 300], "yaw": -90}}
PORT = ((0, 574, 150), 90)

pieds(575, 575, pas=150)
Z0 = dalle(585, 585)
raccords(NOM, CORR)
B = 420.0
box((1100, 1100, B - Z0), (0, 0, (B + Z0) / 2), "primaire", 5)
for sx in (-1, 1):
    for sy in (-1, 1):
        box((40, 40, B - Z0 + 10), (sx * 548, sy * 548, (B + Z0) / 2), "acier", 2)
for s in (-1, 1):
    for z in (Z0 + 10, B - 10):
        box((1110, 24, 22), (0, s * 550, z), "acier", 2)
        box((24, 1110, 22), (s * 550, 0, z), "acier", 2)
box((1110, 1110, 16), (0, 0, B + 8), "acier", 3)
# culasse et tube de lancement
lathe([(B, 260), (B + 120, 230), (B + 160, 150)], 40, "gris", axe="Z", lisse=False)
HT = 2050.0
cyl(130, HT - B - 160, (0, 0, (HT + B + 160) / 2), "gris", 3, verts=36)
for z in range(int(B + 260), int(HT - 100), 140):
    tore(150, 22, (0, 0, z), "primaire", segs=(36, 8))
    cyl(140, 10, (0, 0, z + 40), "acier", 1, verts=36)
anneau(HT - 20, 50, 110, 175, 36, "chrome", axe="Z")
tore(118, 8, (0, 0, HT + 5), "lumiere", segs=(36, 6))
# quatre jambes en treillis du bâtiment au tube (à z 1500)
for sx in (-1, 1):
    for sy in (-1, 1):
        A = Vector((sx * 470, sy * 470, B + 10)); Bt = Vector((sx * 150, sy * 150, 1500))
        d = Bt - A; L = d.length
        rot = Vector((0, 0, 1)).rotation_difference(d.normalized()).to_euler()
        box((40, 40, L), tuple((A + Bt) / 2), "acier", 2, rot=rot)
        box((60, 60, 30), (sx * 470, sy * 470, B + 20), "gris", 2)
        cyl(150, 12, (0, 0, 1500), "acier", 1, verts=36) if sx == 1 and sy == 1 else None
# chargeur de capsules (côté entrée -X) et salle de contrôle (côté prise, Blender +Y)
box((260, 300, 220), (-330, 0, B + 110), "secondaire", 4)
box((270, 310, 16), (-330, 0, B + 225), "acier", 2)
cyl(40, 260, (-200, 0, B + 150), "gris", 1, rot=(0, math.pi / 2, 0), verts=16)
box((300, 140, 200), (0, 460, B + 100), "primaire", 4)
box((240, 8, 60), (0, 389, B + 140), "lumiere", 1)
for sx in (-1, 1):
    lumiere((sx * 552, -300, B - 40), 0 if sx > 0 else 180)
embase_port(*PORT)
decal((220, 22), (0, -551.6, 120), LOGO, "-Y")
decal_tri(60, (552, 0, 320), "attention", "+X")

finir("SM_" + NOM, P, [((1100, 1100, B - Z0 + 16), (0, 0, (B + Z0 + 16) / 2)), ((1160, 1160, Z0), (0, 0, Z0 / 2)),
                       ((340, 340, HT - B), (0, 0, (HT + B) / 2))],
      OUT, [("vue_avant", (3000, -2700, 2000)), ("vue_bas", (1300, -1200, 900))], cible=(0, 0, 900), port=PORT)
print("FINI")
