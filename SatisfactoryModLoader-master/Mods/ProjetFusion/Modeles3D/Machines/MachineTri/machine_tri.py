"""Machine de tri du Projet Fusion — v2 (2026-12-15), 16 × 16 m : cascade de 12 centrifugeuses sous un portique
(enrichissement), trois colonnes de distillation à plateaux (une par sortie), rebouilleurs, condenseur, rack de tuyaux,
salle de contrôle vitrée. Raccords déplacés ; port thermique face +Y Unreal.
"""
import sys, os, math
ICI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(ICI, "..", "..", "commun"))
from pf_commun import *
import pf_commun as C
from pf_machines import *

NOM = "MachineTri"
OUT = debut(sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/home/claude/m3d/machines/" + NOM)
P = C.body_parts
D = 750
RAC = {"FGPipeConnectionFactory": {"pos": [-800, 0, 175], "yaw": 180},
       "FGFactoryConnection": {"pos": [-800, -400, 100], "yaw": 180},
       "FGPowerConnection": {"pos": [0, -800, 300], "yaw": -90},
       "FGPipeConnectionFactory1": {"pos": [800, -400, 175], "yaw": 0},
       "FGPipeConnectionFactory2": {"pos": [800, 0, 175], "yaw": 0},
       "FGPipeConnectionFactory3": {"pos": [800, 400, 175], "yaw": 0}}
PORT = ((0, D + 24, 150), 90)

pieds(D + 25, D + 25, pas=150)
Z0 = dalle(D + 35, D + 35)
raccords(NOM, RAC)
H1 = 360.0
box((2 * D, 2 * D, H1 - Z0), (0, 0, (H1 + Z0) / 2), "primaire", 5)
for sx in (-1, 1):
    for sy in (-1, 1):
        box((40, 40, H1 - Z0 + 8), (sx * (D - 2), sy * (D - 2), (H1 + Z0) / 2), "acier", 2)
for x in (-450, 450):
    grille((x, -D - 1, 210), 300, 180, "-Y")
grille((-300, D + 1, 210), 300, 180, "+Y")
box((2 * D + 10, 2 * D + 10, 14), (0, 0, H1 + 7), "acier", 3)
# ---- cascade de centrifugeuses (moitié -X) sous portique
for i in range(4):
    for j in range(3):
        x, y = -620 + i * 130, -260 + j * 260
        cyl(34, 420, (x, y, H1 + 225), "chrome", 1.5, verts=20)
        cyl(40, 30, (x, y, H1 + 30), "gris", 1, verts=20)
        cyl(38, 20, (x, y, H1 + 440), "primaire", 1, verts=20)
        tube((x, y, H1 + 455), (x, y, H1 + 520), 6, "gris")
for y in (-420, 420):
    for x in (-700, -200):
        box((30, 30, 560), (x, y, H1 + 280), "acier", 2)
    box((540, 30, 30), (-450, y, H1 + 560), "acier", 2)
for y in (-260, 0, 260):
    tube((-640, y, H1 + 520), (-240, y, H1 + 520), 10, "gris")
box((40, 880, 40), (-450, 0, H1 + 580), "primaire", 2)
box((120, 90, 60), (-450, 120, H1 + 540), "primaire", 2)            # palan
# ---- trois colonnes de distillation (+X), une par sortie (Blender y 400, 0, -400)
HC = 1260.0
for y in (400, 0, -400):
    x = 520
    cyl(85, HC - H1 - 40, (x, y, (HC + H1 - 40) / 2), "gris", 3, verts=28)
    lathe([(HC - 40, 85), (HC, 50), (HC + 10, 0.1)], 28, "gris", axe="Z", lisse=True).location = (x, y, 0)
    for z in range(int(H1 + 120), int(HC - 60), 110):
        cyl(89, 8, (x, y, z), "acier", 0.5, verts=28)
    for z in (H1 + 60, HC - 120):
        cyl(90, 22, (x, y, z), "primaire", 1, verts=28)
    box((10, 16, 600), (x + 86, y, H1 + 450), "lumiere", 0.5)
    cyl(55, 140, (x + 140, y, H1 + 80), "secondaire", 2, rot=(0, math.pi / 2, 0), verts=20)   # rebouilleur
    tuyauterie([(x, y, HC + 5), (x, y, HC + 40), (x - 160, y, HC + 40), (x - 160, y, HC - 200)], 14, "chrome")
    for zp in (H1 + 400, H1 + 800):
        anneau_z(x, y, zp, 6, 84, 140, 24, "acier")
        rambarde([(x + 136 * math.cos(2 * math.pi * k / 10), y + 136 * math.sin(2 * math.pi * k / 10), zp + 3) for k in range(11)], h=80, pas=120)
echelle(520, -555, H1 + 14, H1 + 800, 90)
# condenseur commun et rack de tuyaux (cascade → colonnes)
cyl(70, 760, (360, 0, HC - 140), "secondaire", 2, rot=(math.pi / 2, 0, 0), verts=24)
for y in (-300, 0, 300):
    box((30, 30, HC - 140 - H1), (360, y, (HC - 140 + H1) / 2), "acier", 1.5)
for z in (H1 + 300, H1 + 360):
    tube((-200, -200, z), (440, -200, z), 12, "gris")
    tube((-200, 200, z), (440, 200, z), 12, "gris")
for x in (-200, 120):
    box((24, 440, 24), (x, 0, H1 + 280), "acier", 1)
    for y in (-200, 200):
        box((24, 24, 280), (x, y, H1 + 140), "acier", 1)
# salle de contrôle vitrée (côté prise, Blender +Y, entre cascade et colonnes)
box((360, 200, 260), (60, 600, H1 + 130), "primaire", 4)
box((300, 6, 90), (60, 499, H1 + 170), "lumiere", 1)
box((370, 210, 16), (60, 600, H1 + 268), "acier", 2)
for x in (-D - 2, D + 2):
    lumiere((x, 0, H1 - 40), 0 if x > 0 else 180)
embase_port(*PORT)
decal((300, 22), (D + 0.6, -200, Z0 + 50), LOGO, "+X") if False else None
decal_tri(60, (D + 0.6, 200, 250), "attention", "+X") if False else None

CLEAR = [[-800, -800, 0], [800, 800, 1300]]
fiche_bp(OUT, NOM, "Cube", [], RAC, CLEAR, PORT)
finir("SM_" + NOM, P, [((2 * D, 2 * D, H1 - Z0 + 14), (0, 0, (H1 + Z0 + 14) / 2)), ((2 * D + 60, 2 * D + 60, Z0), (0, 0, Z0 / 2)),
                       ((560, 900, 580), (-450, 0, H1 + 290)), ((220, 1000, HC - H1), (520, 0, (HC + H1) / 2))],
      OUT, [("vue_avant", (2700, -2400, 2100)), ("vue_arriere", (-2500, 2600, 2000))], cible=(0, 0, 600), port=PORT)
print("FINI")
