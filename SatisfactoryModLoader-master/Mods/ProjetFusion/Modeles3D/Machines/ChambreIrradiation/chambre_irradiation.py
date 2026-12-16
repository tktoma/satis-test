"""Chambre d'irradiation du Projet Fusion — v2 (2026-12-15), 14 × 14 m : cellule chaude en béton, hublot en verre
au plomb avec deux télémanipulateurs, sas des tapis à rideaux, pont roulant sur rails, château de transport,
ventilation à filtres et cheminée, bandeaux « attention ». Raccords déplacés ; port thermique face +Y Unreal.
"""
import sys, os, math
ICI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(ICI, "..", "..", "commun"))
from pf_commun import *
import pf_commun as C
from pf_machines import *

NOM = "ChambreIrradiation"
OUT = debut(sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/home/claude/m3d/machines/" + NOM)
P = C.body_parts
D = 650
RAC = {"FGFactoryConnection": {"pos": [-700, -300, 100], "yaw": 180},
       "FGFactoryConnection1": {"pos": [-700, 300, 100], "yaw": 180},
       "FGFactoryConnection2": {"pos": [700, 300, 100], "yaw": 0},
       "FGPipeConnectionFactory": {"pos": [700, -300, 175], "yaw": 0},
       "FGPowerConnection": {"pos": [0, -700, 300], "yaw": -90}}
PORT = ((0, D + 24, 150), 90)

pieds(D + 25, D + 25, pas=150)
Z0 = dalle(D + 35, D + 35)
raccords(NOM, RAC)
HB = 640.0
# bunker. Face -X (côté des tapis d'entrée, 16/12 15:27 : « un peu plat ») : deux vitrines en verre au plomb de part et
# d'autre de l'échelle, avec vue sur deux cellules de 2,6 m de profondeur (décor, pas accessibles : collision pleine).
# Le bunker est fait de blocs autour des deux ouvertures (pas de chanfrein : les coins sont couverts par les poteaux et
# les ceintures).
XV = -390.0                                    # fond des cellules
YV = (110.0, 520.0)                            # |y| des bords des vitrines (échelle en y 0 ± 31)
ZV = (300.0, 570.0)                            # bas / haut des vitrines (modules de tapis en dessous)
box((D - XV, 2 * D, HB - Z0), ((D + XV) / 2, 0, (HB + Z0) / 2), "gris", 0)
ep = XV + D                                    # épaisseur du mur percé
box((ep, 2 * D, ZV[0] - Z0), (-D + ep / 2, 0, (ZV[0] + Z0) / 2), "gris", 0)
box((ep, 2 * D, HB - ZV[1]), (-D + ep / 2, 0, (HB + ZV[1]) / 2), "gris", 0)
for y0, y1 in ((-D, -YV[1]), (-YV[0], YV[0]), (YV[1], D)):
    box((ep, y1 - y0, ZV[1] - ZV[0]), (-D + ep / 2, (y0 + y1) / 2, (ZV[0] + ZV[1]) / 2), "gris", 0)
for sx in (-1, 1):
    for sy in (-1, 1):
        box((60, 60, HB - Z0 + 10), (sx * (D - 5), sy * (D - 5), (HB + Z0) / 2), "primaire", 3)
for z in (Z0 + 15, HB - 15):
    for s in (-1, 1):
        box((2 * D + 20, 30, 30), (0, s * D, z), "primaire", 2)
        box((30, 2 * D + 20, 30), (s * D, 0, z), "primaire", 2)
for s in (-1, 1):                                                                # bandeaux « attention »
    decal((2 * D - 200, 40), (0, s * (D + 0.6), Z0 + 60), HAZARD, "+Y" if s > 0 else "-Y")
    decal((2 * D - 200, 40), (s * (D + 0.6), 0, Z0 + 60), HAZARD, "+X" if s > 0 else "-X")
# sas des tapis : rideaux (caoutchouc) sur la paroi, dans le dos du module de tapis (16/12 : le bloc plein du sas
# remplissait l'intérieur du module et cachait les rideaux)
for x, y in ((-D, 300), (-D, -300), (D, -300)):
    s = 1 if x > 0 else -1
    for k in range(6):
        box((6, 36, 150), (x + s * 3, y - 100 + k * 40, Z0 + 90), "caoutchouc", 0.5)
# hublot en verre au plomb + télémanipulateurs + pupitre, à côté de la prise (16/12 : ils étaient sur le mât de la prise
# et les bras sortaient de 1,3 m hors du gabarit) ; tout reste dans y ≤ D + 35
XH = -330
box((420, 50, 260), (XH, D + 10, 380), "acier", 4)
box((340, 8, 190), (XH, D + 36, 390), "lumiere", 1)
for x in (XH - 130, XH + 130):
    tube((x, D - 40, 500), (x, D + 22, 500), 18, "chrome")                      # rotule dans le hublot
    sphere(24, (x, D + 22, 500), "gris")
    tube((x, D + 22, 500), (x, D + 26, 405), 14, "chrome")                      # bras qui descend devant la vitre
    box((40, 26, 30), (x, D + 26, 392), "primaire", 2)                         # poignée au bout du bras
box((300, 30, 110), (XH, D + 15, Z0 + 55), "primaire", 2)                       # pupitre contre la paroi
box((300, 40, 10), (XH, D + 15, Z0 + 115), "acier", 1)
# ---- vitrines : cadre, vitre, habillage inox de la cellule, éclairage
LV = YV[1] - YV[0]; HV = ZV[1] - ZV[0]; ZM = (ZV[0] + ZV[1]) / 2
for sy in (-1, 1):
    yc = sy * (YV[0] + YV[1]) / 2
    vitre((12, LV, HV), (-D + 20, yc, ZM))                                         # verre au plomb, 20 cm en retrait
    for z in (ZV[0] - 12, ZV[1] + 12):                                             # cadre d'acier boulonné
        box((12, LV + 48, 24), (-D - 6, yc, z), "acier", 1.5)
    for y in (yc - LV / 2 - 12, yc + LV / 2 + 12):
        box((12, 24, HV), (-D - 6, y, ZM), "acier", 1.5)
    for k in range(7):
        for z in (ZV[0] - 12, ZV[1] + 12):
            cyl(3.5, 4, (-D - 13, yc - LV / 2 + 15 + k * (LV - 30) / 6, z), "chrome", 0.3, rot=(0, math.pi / 2, 0), verts=8)
    for y in (yc - LV / 2 - 12, yc + LV / 2 + 12):
        for k in range(4):
            cyl(3.5, 4, (-D - 13, y, ZV[0] + 25 + k * (HV - 50) / 3), "chrome", 0.3, rot=(0, math.pi / 2, 0), verts=8)
    decal_tri(46, (-D - 12.6, yc + LV / 2 - 46, ZV[1] + 12), "attention", "-X")
    # embrasure (épaisseur du mur devant la vitre) en acier, habillage inox de la cellule
    for y in (yc - LV / 2 + 2, yc + LV / 2 - 2):
        box((ep - 4, 4, HV - 4), (-D + ep / 2, y, ZM), "acier", 0.5)
    box((ep - 4, LV - 8, 4), (-D + ep / 2, yc, ZV[0] + 2), "acier", 0.5)           # sol de la cellule
    box((ep - 4, LV - 8, 4), (-D + ep / 2, yc, ZV[1] - 2), "acier", 0.5)           # plafond
    box((4, LV - 8, HV - 8), (XV - 2, yc, ZM), "chrome", 0.5)                      # fond inox
    for k in (1, 2, 3):                                                             # joints des plaques
        box((3, 3, HV - 8), (XV - 5, yc - LV / 2 + k * LV / 4, ZM), "gris", 0)
    box((3, LV - 8, 3), (XV - 5, yc, ZM), "gris", 0)
    box((40, LV - 60, 8), (XV - 60, yc, ZV[1] - 8), "gris", 1)                      # plafonnier
    box((30, LV - 80, 3), (XV - 60, yc, ZV[1] - 13.5), "lumiere", 0.3)

# ---- cellule +y Blender : carrousel d'irradiation. Une source de neutrons (colonne lumineuse) au centre ; un carrousel
# porte 8 cibles de lithium et les fait tourner autour d'elle pendant la production.
XC = -505.0
YA = (YV[0] + YV[1]) / 2
cyl(42, 24, (XC, YA, ZV[0] + 12), "acier", 1.5, verts=24)                         # socle de la source
cyl(62, 10, (XC, YA, ZV[0] + 5), "gris", 1, verts=32, tube=8)                     # couronne fixe du carrousel
cyl(26, 120, (XC, YA, ZV[0] + 84), "lumiere_vive", 0.5, verts=20)                 # source
for k in range(4):
    a = 2 * math.pi * k / 4 + math.pi / 4
    box((6, 6, 120), (XC + 29 * math.cos(a), YA + 29 * math.sin(a), ZV[0] + 84), "acier", 0.5)   # cage de la source
cyl(34, 14, (XC, YA, ZV[0] + 151), "acier", 1, verts=24)                          # chapeau
tube((XC, YA, ZV[0] + 158), (XC, YA, ZV[1] - 4), 10, "chrome")                    # guide de la source jusqu'au plafond
g = []
cyl(58, 8, (0, 0, 14), "gris", 1, verts=32, tube=8, group=g)                      # moyeu (tourne autour du socle)
cyl(100, 6, (0, 0, 44), "acier", 1, verts=40, tube=14, group=g)                   # plateau annulaire
for k in range(8):
    a = 2 * math.pi * k / 8
    box((44, 8, 6), (78 * math.cos(a), 78 * math.sin(a), 44), "acier", 0.5, rot=(0, 0, a), group=g)   # rayons
    poutre((66 * math.cos(a), 66 * math.sin(a), 16), (90 * math.cos(a), 90 * math.sin(a), 42), 6, "acier", group=g)
    cx, cy = 93 * math.cos(a), 93 * math.sin(a)
    cyl(12, 46, (cx, cy, 70), "gris", 0.8, verts=14, group=g)                       # cible de lithium
    cyl(13, 6, (cx, cy, 96), "lumiere", 0.3, verts=14, group=g)                     # bague activée
rotor(g, (XC, YA, ZV[0]), "Z", vitesse=0.25)

# ---- cellule -y Blender : extraction du tritium. Four de dégazage (porte rougeoyante), pompe à deux pistons qui
# aspire le gaz, bouteille de stockage. Les pistons montent et descendent pendant la production.
YB = -(YV[0] + YV[1]) / 2
box((100, 130, 150), (XV - 58, YB - 120, ZV[0] + 75), "secondaire", 3)            # four
box((6, 90, 70), (XV - 111, YB - 120, ZV[0] + 70), "lumiere_vive", 0.5)           # porte rougeoyante
box((4, 104, 84), (XV - 110, YB - 120, ZV[0] + 70), "acier", 0.5)
for k in range(3):
    box((102, 132, 5), (XV - 58, YB - 120, ZV[0] + 20 + 50 * k), "acier", 0.5)     # cerclages
cyl(34, 140, (XV - 55, YB + 125, ZV[0] + 70), "primaire", 2, verts=24)            # bouteille de tritium
sphere(34, (XV - 55, YB + 125, ZV[0] + 140), "primaire", segs=(24, 12))
cyl(12, 20, (XV - 55, YB + 125, ZV[0] + 180), "chrome", 0.5, verts=12)            # robinet
cyl(16, 4, (XV - 55, YB + 125, ZV[0] + 192), "caoutchouc", 0.3, verts=12)
cyl(36, 8, (XV - 55, YB + 125, ZV[0] + 4), "acier", 0.5, verts=24)
for k, y in enumerate((YB - 30, YB + 30)):                                       # pompe : 2 cylindres + pistons
    cyl(20, 80, (-560, y, ZV[0] + 44), "gris", 1.5, verts=18)
    cyl(24, 8, (-560, y, ZV[0] + 84), "acier", 0.5, verts=18)
    cyl(24, 8, (-560, y, ZV[0] + 8), "acier", 0.5, verts=18)
    piston((-560, y, ZV[0] + 62), course=28, freq=1.1, phase=0.5 * k, r=8)
tuyauterie([(-560, YB - 48, ZV[0] + 22), (-560, YB - 90, ZV[0] + 22), (XV - 106, YB - 90, ZV[0] + 22)], 7, "chrome", rb=16)  # four → pompe
tuyauterie([(-560, YB + 48, ZV[0] + 22), (-560, YB + 125, ZV[0] + 22), (XV - 87, YB + 125, ZV[0] + 22)], 7, "chrome", rb=16)  # pompe → bouteille
tube((-560, YB - 12, ZV[0] + 60), (-560, YB + 12, ZV[0] + 60), 6, "chrome")      # entre les deux cylindres
box((40, 200, 6), (-560, YB, ZV[0] + 2), "acier", 0.5)                            # socle de la pompe
cyl(9, 30, (XV - 58, YB - 120, ZV[0] + 165), "chrome", 0.5, verts=12)            # sortie du four vers le plafond
tube((XV - 58, YB - 120, ZV[0] + 180), (XV - 58, YB - 120, ZV[1] - 4), 7, "chrome")

# pont roulant sur rails (dessus) avec chariot et crochet
for y in (-480, 480):
    box((1200, 40, 40), (0, y, HB + 80), "acier", 2)
    for x in (-560, 0, 560):
        box((40, 40, 80), (x, y, HB + 40), "acier", 2)
box((60, 1000, 70), (-150, 0, HB + 135), "primaire", 3)
box((60, 1000, 70), (-30, 0, HB + 135), "primaire", 3)
box((200, 180, 90), (-90, 120, HB + 215), "secondaire", 3)
tube((-90, 120, HB + 170), (-90, 120, HB + 60), 4, "acier")
box((40, 40, 30), (-90, 120, HB + 50), "primaire", 1)
# château de transport (cylindre à ailettes) sur le toit
cyl(150, 300, (300, -250, HB + 150), "gris", 4, verts=32)
for k in range(16):
    a = 2 * math.pi * k / 16
    box((40, 8, 260), (165 * math.cos(a) + 300, 165 * math.sin(a) - 250, HB + 150), "acier", 0.5, rot=(0, 0, a))
cyl(160, 30, (300, -250, HB + 315), "primaire", 2, verts=32)
# ventilation : caissons de filtres + cheminée
box((260, 180, 160), (-380, -320, HB + 80), "secondaire", 4)
for k in range(4):
    box((50, 6, 120), (-470 + k * 60, -320 - 91, HB + 80), "gris", 0.5)
cyl(60, 600, (-380, -320, HB + 460), "gris", 2, verts=24)
cyl(66, 30, (-380, -320, HB + 760), "primaire", 1, verts=24)
cyl(36, 4, (-380, -320, HB + 776), "caoutchouc", 0, verts=24)   # bouche de la cheminée
for k in range(3):
    a = 2 * math.pi * k / 3
    poutre((-380 + 60 * math.cos(a), -320 + 60 * math.sin(a), HB + 775), (-380 + 66 * math.cos(a), -320 + 66 * math.sin(a), HB + 805), 6, "acier")
cyl(10, 14, (-380 + 66, -320, HB + 812), "lumiere", 0.5, verts=10)
effet("fumee", (-380, -320, HB + 780), echelle=0.8)
rambarde([(-D + 20, -D + 20, HB), (D - 20, -D + 20, HB), (D - 20, D - 20, HB), (-D + 20, D - 20, HB), (-D + 20, -D + 20, HB)], pas=200)
echelle(-D - 12, 0, Z0, HB, 0)
lumiere((D + 2, 0, HB - 60), 0)
embase_port(*PORT)

CLEAR = [[-700, -700, 0], [700, 700, 1420]]
fiche_bp(OUT, NOM, "Cube", [], RAC, CLEAR, PORT)
finir("SM_" + NOM, P, [((2 * D, 2 * D, HB - Z0), (0, 0, (HB + Z0) / 2)), ((2 * D + 60, 2 * D + 60, Z0), (0, 0, Z0 / 2)),
                       ((340, 340, 330), (300, -250, HB + 165))],
      OUT, [("vue_avant", (2300, -2100, 1900)), ("vue_arriere", (-2100, 2300, 1800)), ("vue_vitrines", (-1700, 250, 520))],
      cible=(0, 0, 500), port=PORT)
print("FINI")
