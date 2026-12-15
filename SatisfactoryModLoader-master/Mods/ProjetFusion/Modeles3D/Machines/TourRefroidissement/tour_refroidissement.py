"""Tour de refroidissement du Projet Fusion — v2 (2026-12-15) : vraie tour à tirage naturel de 18 m (10 × 10 m au sol) :
coque hyperbolique en béton sur une couronne de poteaux en V, bassin d'eau froide, colonne montante d'eau chaude,
station de pompage, armoire électrique, échelle à crinoline, passerelle et feux de balisage au sommet.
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
RAC = {"FGPipeConnectionFactory": {"pos": [-500, 0, 175], "yaw": 180},
       "FGPipeConnectionFactory1": {"pos": [500, 0, 175], "yaw": 0},
       "FGPowerConnection": {"pos": [0, -500, 300], "yaw": -90}}

pieds(475, 475, pas=140)
Z0 = dalle(485, 485)
raccords(NOM, RAC)
# bassin d'eau froide (anneau de béton) + eau
lathe([(Z0, 460), (Z0 + 90, 460), (Z0 + 90, 430)], 48, "gris", axe="Z", lisse=False)
lathe([(Z0 + 90, 430), (Z0 + 10, 430)], 48, "gris", axe="Z", interieur=True)
cyl(430, 6, (0, 0, Z0 + 60), "secondaire", 0, verts=48)
cyl(400, 150, (0, 0, Z0 + 140), "caoutchouc", 0, verts=40)                      # intérieur sombre
# couronne de poteaux en V
ZB = 300.0
for k in range(24):
    a = 2 * math.pi * k / 24; b = a + 2 * math.pi / 48 * (1 if k % 2 else -1)
    poutre((440 * math.cos(a), 440 * math.sin(a), Z0 + 90), (420 * math.cos(b), 420 * math.sin(b), ZB + 5), 22, "gris", 1)
# coque hyperbolique
HT = 1780.0
prof = []
for i in range(17):
    t = i / 16
    z = ZB + t * (HT - ZB)
    r = 300 + 135 * (1 - t / 0.72) ** 2 if t < 0.72 else 300 + 40 * ((t - 0.72) / 0.28) ** 2
    prof.append((z, r))
R = lambda z: next(r1 + (r2 - r1) * (z - z1) / (z2 - z1) for (z1, r1), (z2, r2) in zip(prof[:-1], prof[1:]) if z1 <= z <= z2)
lathe([(ZB, prof[0][1] - 20)] + prof, 48, "gris", axe="Z")
lathe([(HT, prof[-1][1]), (HT, prof[-1][1] - 18)], 48, "gris", axe="Z", lisse=False)
lathe([(HT - 300, prof[-1][1] - 22), (HT, prof[-1][1] - 18)], 48, "caoutchouc", axe="Z", interieur=True)
for z in (ZB + 40, HT - 60):                                                     # bandeaux peints
    cyl(R(z) + 4, 30, (0, 0, z), "primaire", 1, verts=48)
for z in range(int(ZB + 300), int(HT - 150), 300):                               # joints de coffrage
    cyl(R(z) + 2, 6, (0, 0, z), "acier", 0.5, verts=48)
# passerelle et garde-corps au sommet, feux
rt = prof[-1][1]
effet("vapeur_tour", (0, 0, HT - 150), echelle=round(rt / 700, 2))   # panache (effet de la centrale nucléaire du jeu)
anneau_z(0, 0, HT - 70, 8, rt - 4, rt + 140, 48, "acier")
pts = [((rt + 136) * math.cos(2 * math.pi * k / 24), (rt + 136) * math.sin(2 * math.pi * k / 24), HT - 66) for k in range(25)]
rambarde(pts, pas=200)
for k in range(4):
    a = math.pi / 2 * k + math.pi / 4
    cyl(9, 14, ((rt + 136) * math.cos(a), (rt + 136) * math.sin(a), HT + 50), "lumiere", 0.5, verts=10)
# échelle à crinoline (côté +X Blender, hors raccord) jusqu'à la passerelle
for z0, z1 in ((ZB - 200, HT - 70),):
    echelle(0, -490, Z0 + 20, HT - 70, 90)
    for z in range(int(Z0 + 300), int(HT - 100), 120):
        anneau_z(0, -515, z, 5, 36, 42, 12, "primaire")
    for z in range(int(Z0 + 400), int(HT - 100), 300):
        poutre((0, -470, z), (0, -R(max(z, ZB + 1)) + 5, z), 10, "acier")
# colonne montante d'eau chaude (depuis l'entrée -X) jusqu'à 6 m, puis dans la coque
tuyauterie([(-450, 0, 175), (-470, 120, 175), (-470, 120, 700), (-R(700) + 10, 120, 700)], 40, "gris")
for z in (300, 450, 600):
    cyl(48, 14, (-470, 120, z), "chrome", 1, verts=20)
# station de pompage (+X) et armoire électrique (côté prise, Blender +Y)
box((220, 280, 260), (370, 0, Z0 + 130), "primaire", 4)
box((230, 290, 14), (370, 0, Z0 + 265), "acier", 2)
cyl(50, 90, (370, 0, Z0 + 310), "gris", 2, verts=24)
box((80, 60, 70), (370, 0, Z0 + 390), "primaire", 2)
box((260, 120, 300), (0, 400, Z0 + 150), "primaire", 4)
box((200, 6, 80), (0, 339, Z0 + 200), "lumiere", 1)
lumiere((475, 160, Z0 + 230), 0)
decal((220, 18), (475.6, 0, Z0 + 15), LOGO, "+X") if False else None
decal_tri(50, (481.6, 0, Z0 + 200), "attention", "+X") if False else None

CLEAR = [[-500, -500, 0], [500, 500, 1800]]
fiche_bp(OUT, NOM, "Cylinder", [], RAC, CLEAR)
finir("SM_" + NOM, P, [((960, 960, Z0 + 90), (0, 0, (Z0 + 90) / 2)), ((860, 860, HT - ZB), (0, 0, (HT + ZB) / 2))],
      OUT, [("vue_avant", (2600, -2300, 1800)), ("vue_bas", (1300, -1100, 500))], cible=(0, 0, 850))
print("FINI")
