"""Accumulateur du Projet Fusion (2026-12-15) : sphère de confinement de l'énergie (fenêtres lumineuses), tenue par
quatre pylônes et des bras, batteries de condensateurs autour, sur un socle de machinerie.
Raccords du BP : tapis ±Y en -X (entrées) et +X (sorties), tuyaux en ±X à z 175. Correction : prise z 100 → 300.
Port thermique face +Y Unreal (0,474,150).
"""
import sys, os, math
ICI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(ICI, "..", "..", "commun"))
from pf_commun import *
import pf_commun as C
from pf_machines import *

NOM = "Accumulateur"
OUT = debut(sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/home/claude/m3d/machines/" + NOM)
P = C.body_parts
CORR = {"FGPowerConnection": {"pos": [0, -500, 300], "yaw": -90}}
PORT = ((0, 474, 150), 90)

pieds(475, 475)
Z0 = dalle(485, 485)
raccords(NOM, CORR)
B = 330.0
box((900, 900, B - Z0), (0, 0, (B + Z0) / 2), "primaire", 4)
for sx in (-1, 1):
    for sy in (-1, 1):
        box((34, 34, B - Z0 + 10), (sx * 448, sy * 448, (B + Z0) / 2), "acier", 2)
for s in (-1, 1):
    box((910, 22, 20), (0, s * 450, B - 8), "acier", 2)
    box((22, 910, 20), (s * 450, 0, B - 8), "acier", 2)
box((910, 910, 14), (0, 0, B + 7), "acier", 3)
# berceau et sphère de confinement
lathe([(B, 260), (B + 60, 200), (B + 70, 150)], 40, "gris", axe="Z", lisse=False)
ZS, RS = B + 280, 220.0
sphere(RS, (0, 0, ZS), "secondaire", segs=(40, 20))
tore(RS + 6, 14, (0, 0, ZS), "chrome", segs=(48, 8))
tore(RS - 30, 12, (0, 0, ZS), "lumiere", rot=(math.pi / 2, 0, 0), segs=(48, 8))
tore(RS - 30, 12, (0, 0, ZS), "lumiere", rot=(math.pi / 2, 0, math.pi / 2), segs=(48, 8))
for k in range(6):                                   # fenêtres lumineuses sur l'équateur
    a = 2 * math.pi * k / 6 + math.pi / 6
    cyl(36, 12, ((RS - 2) * math.cos(a), (RS - 2) * math.sin(a), ZS + 70), "lumiere", 1, rot=(0, math.radians(70), a), verts=16)
# pylônes aux coins et bras vers la sphère
for sx in (-1, 1):
    for sy in (-1, 1):
        x, y = sx * 330, sy * 330
        box((60, 60, 520), (x, y, B + 260), "gris", 3)
        box((70, 70, 20), (x, y, B + 520), "acier", 2)
        a = math.atan2(sy, sx)
        L = math.hypot(x, y) - RS + 20
        box((L, 30, 30), ((x + RS * math.cos(a)) / 2 + 10 * math.cos(a), (y + RS * math.sin(a)) / 2 + 10 * math.sin(a), ZS + 150), "primaire", 2, rot=(0, 0, a))
        cyl(12, 60, (x, y, B + 560), "chrome", 1, verts=10)
        lumiere((x - sx * 35, y, B + 480), 0 if sx > 0 else 180)
# batteries de condensateurs le long des faces ±X (Blender), entre les raccords
for sx in (-1, 1):
    for y in (-330, 330):
        for dz in (0,):
            cyl(45, 160, (sx * 230, y * 0.5, B + 80), "gris", 2, verts=20)
            cyl(48, 10, (sx * 230, y * 0.5, B + 150), "chrome", 1, verts=20)
embase_port(*PORT)
decal((160, 20), (0, -451.6, 110), LOGO, "-Y")
decal_tri(50, (452, -330, 250), "attention", "+X")

finir("SM_" + NOM, P, [((900, 900, B - Z0 + 14), (0, 0, (B + Z0 + 14) / 2)), ((960, 960, Z0), (0, 0, Z0 / 2)),
                       ((460, 460, 460), (0, 0, ZS)), ((740, 740, 560), (0, 0, B + 280))],
      OUT, [("vue_avant", (1600, -1400, 1300)), ("vue_arriere", (-1500, 1500, 1200))], cible=(0, 0, 420), port=PORT)
print("FINI")
