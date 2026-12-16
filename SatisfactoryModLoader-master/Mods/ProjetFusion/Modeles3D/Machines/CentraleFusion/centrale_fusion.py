"""Centrale à fusion du Projet Fusion — v2 (2026-12-15), 32 × 32 m : tokamak (chambre torique, 16 bobines en D,
anneaux poloïdaux, solénoïde central), trois injecteurs de neutres, usine cryogénique d'hélium, chargeur de pastilles,
anneau de passerelle, bâtiment de commande, mâts d'éclairage. Raccords déplacés ; port thermique face +Y Unreal.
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
D = 1550
RAC = {"FGFactoryConnection1": {"pos": [-1600, 600, 100], "yaw": 180},
       "FGFactoryConnection": {"pos": [-1600, 0, 100], "yaw": 180},
       "FGPipeConnectionFactory": {"pos": [-1600, -600, 175], "yaw": 180},
       "FGPowerConnection": {"pos": [0, -1600, 300], "yaw": -90}}
PORT = ((0, D + 24, 150), 90)

pieds(D + 25, D + 25, pas=200)
Z0 = dalle(D + 35, D + 35)
raccords(NOM, RAC)
B = 300.0
box((2 * D, 2 * D, B - Z0), (0, 0, (B + Z0) / 2), "primaire", 6)
for sx in (-1, 1):
    for sy in (-1, 1):
        box((60, 60, B - Z0 + 10), (sx * (D - 5), sy * (D - 5), (B + Z0) / 2), "acier", 3)
for x in (-900, -300, 300, 900):
    grille((x, -D - 1, 180), 400, 160, "-Y")
box((2 * D + 10, 2 * D + 10, 16), (0, 0, B + 8), "acier", 4)
# socle du tore et tokamak
ZT, RT, rt = 1000.0, 650.0, 290.0
lathe([(B, 1000), (B + 200, 900), (B + 200, 400), (B, 350)], 56, "gris", axe="Z", lisse=False)
for k in range(8):
    a = 2 * math.pi * k / 8
    box((80, 80, ZT - rt - B - 200 + 20), (RT * math.cos(a), RT * math.sin(a), (ZT - rt + B + 200) / 2), "acier", 3)
tore(RT, rt, (0, 0, ZT), "secondaire", segs=(64, 24))
for k in range(16):
    a = 2 * math.pi * k / 16 + math.pi / 16
    tore(rt + 55, 42, (RT * math.cos(a), RT * math.sin(a), ZT), "primaire", rot=(math.pi / 2, 0, a), segs=(28, 8))
    box((60, 60, 120), ((RT + rt + 70) * math.cos(a), (RT + rt + 70) * math.sin(a), ZT), "acier", 2, rot=(0, 0, a))
for z, r in ((ZT + rt + 90, RT + 40), (ZT - rt - 90, RT + 40)):              # anneaux poloïdaux
    tore(r, 34, (0, 0, z), "primaire", segs=(64, 8))
for k in range(6):                                                           # hublots
    a = 2 * math.pi * k / 6
    cyl(50, 30, ((RT + rt - 10) * math.cos(a), (RT + rt - 10) * math.sin(a), ZT + 40), "lumiere", 1, rot=(0, math.pi / 2, a), verts=16)
# solénoïde central
cyl(200, 1500, (0, 0, B + 750), "gris", 4, verts=40)
for z in range(int(B + 250), int(B + 1450), 140):
    cyl(208, 26, (0, 0, z), "acier", 1, verts=40)
lathe([(B + 1500, 200), (B + 1560, 140), (B + 1600, 40), (B + 1604, 0.1)], 40, "chrome", axe="Z")
cyl(50, 80, (0, 0, B + 1640), "lumiere", 1, verts=16)
# trois injecteurs de neutres (boîtes radiales vers le tore) + sources d'ions
for a in (math.radians(30), math.radians(150), math.radians(270)):
    c, s = math.cos(a), math.sin(a)
    L = 400                                                                  # (16/12) 600 → 400 : la source sortait du gabarit
    box((L, 260, 260), ((RT + rt + 60 + L / 2) * c, (RT + rt + 60 + L / 2) * s, ZT), "secondaire", 6, rot=(0, 0, a))
    box((180, 320, 320), ((RT + rt + 60 + L + 60) * c, (RT + rt + 60 + L + 60) * s, ZT), "primaire", 6, rot=(0, 0, a))
    box((40, 200, 20), ((RT + rt + 60 + L / 2) * c, (RT + rt + 60 + L / 2) * s, ZT + 140), "lumiere", 1, rot=(0, 0, a))
    for sgn in (-1, 1):
        for rr in (RT + rt + 200, RT + rt + 60 + L + 60):                         # poteaux sous le conduit ET sous la source d'ions
            poutre((rr * c + sgn * 100 * -s, rr * s + sgn * 100 * c, B + 16),
                   (rr * c + sgn * 100 * -s, rr * s + sgn * 100 * c, ZT - (130 if rr < RT + rt + 300 else 160)), 40, "acier")
# usine cryogénique d'hélium (coin +X,-Y Blender) : boîte froide + 3 réservoirs
box((400, 300, 500), (1150, -1150, B + 250), "gris", 5)
for k in range(3):
    x, y = 1350 - k * 260, -1380
    cyl(110, 600, (x, y, B + 300), "secondaire", 3, verts=28)
    lathe([(B + 600, 110), (B + 660, 60), (B + 680, 0.1)], 28, "secondaire", axe="Z").location = (x, y, 0)
    cyl(114, 20, (x, y, B + 520), "primaire", 1, verts=28)
tuyauterie([(1150, -1000, B + 480), (1150, -1000, ZT - 60), (700, -560, ZT - 60)], 22, "chrome")   # passe au-dessus de la passerelle (3,4 m)
# chargeur de pastilles (côté entrée -X) relié au tore
box((500, 900, 400), (-1250, 300, B + 200), "primaire", 6)
box((510, 910, 20), (-1250, 300, B + 405), "acier", 3)
tuyauterie([(-1180, 300, B + 400), (-1180, 300, ZT - 60), (-RT - rt - 20, 300, ZT - 60)], 30, "gris")   # monte à l'extérieur de la passerelle
# anneau de passerelle autour du tore
# (16/12) passerelle à 6 m : 1,50 m de large, hors des bobines, 2,6 m de passage sous les injecteurs
# (avant : à 8 m, 1,40 m dont la moitié prise par les bobines, injecteurs à 60 cm du plancher)
ZW, RW0, RW1 = ZT - 400, 1000.0, 1150.0
anneau_z(0, 0, ZW, 10, RW0, RW1, 56, "acier")
rambarde([((RW1 - 5) * math.cos(2 * math.pi * k / 32), (RW1 - 5) * math.sin(2 * math.pi * k / 32), ZW + 5) for k in range(33)], pas=250)
rambarde([((RW0 + 5) * math.cos(2 * math.pi * k / 32), (RW0 + 5) * math.sin(2 * math.pi * k / 32), ZW + 5) for k in range(33)], pas=250)
for k in range(8):
    a = 2 * math.pi * k / 8 + 0.2
    box((40, 40, ZW - B), ((RW0 + RW1) / 2 * math.cos(a), (RW0 + RW1) / 2 * math.sin(a), (ZW + B) / 2), "acier", 2)
echelle(-RW1 - 4, -150, B + 16, ZW, 0)
# bâtiment de commande (côté prise, Blender +Y)
box((900, 400, 600), (500, 1250, B + 300), "primaire", 6)
box((800, 8, 140), (500, 1049, B + 420), "lumiere", 1)
box((910, 410, 20), (500, 1250, B + 610), "acier", 3)
for x in (300, 700):
    cyl(30, 200, (x, 1300, B + 720), "gris", 1, verts=16)
# mâts d'éclairage aux coins
for sx in (-1, 1):
    for sy in (-1, 1):
        x, y = sx * (D - 80), sy * (D - 80)
        box((30, 30, 900), (x, y, B + 450), "acier", 2)
        lumiere((x, y, B + 900), math.degrees(math.atan2(-y, -x)))
embase_port(*PORT)

CLEAR = [[-1600, -1600, 0], [1600, 1600, 2000]]
fiche_bp(OUT, NOM, "Cylinder", [], RAC, CLEAR, PORT)
finir("SM_" + NOM, P, [((2 * D, 2 * D, B - Z0 + 16), (0, 0, (B + Z0 + 16) / 2)), ((2 * D + 60, 2 * D + 60, Z0), (0, 0, Z0 / 2)),
                       ((2 * (RT + rt), 2 * (RT + rt), 2 * rt + 180), (0, 0, ZT)), ((420, 420, 1600), (0, 0, B + 800))],
      OUT, [("vue_avant", (4600, -4200, 3400)), ("vue_arriere", (-4300, 4500, 3200))], cible=(0, 0, 800), port=PORT)
print("FINI")
