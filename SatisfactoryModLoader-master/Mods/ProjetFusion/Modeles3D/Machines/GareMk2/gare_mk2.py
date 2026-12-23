"""Gare Mk2 du Projet Fusion (2026-12-23) : gare du jeu (SM_Trainstation_01) couleurs inversées, 2 portiques magnétiques que le train
traverse (bobines et liserés lumineux), bobines autour des 4 montants, grand cardan gyroscopique sur le toit (régulation des quais :
tous les quais de la gare chargent et déchargent 2 fois plus vite), radars tournants aux coins du toit, éclairs entre les bornes."""
import sys, os
ICI = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(ICI, "..", "..", "commun"))
from pf_commun import *
import pf_commun as C
from pf_machines import *
from pf_trains3d import *
NOM = "GareMk2"
OUT = debut(sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/home/claude/m3d/machines/" + NOM)
P = C.body_parts
base_jeu("SM_Trainstation_01", P)
bandes_quai()

# --- portiques magnétiques : pied sur le quai (|y| 640 à 780), linteau sous le toit (dessous du toit à z 1680)
def portique(x):
    Z0, Z1, YP = 92, 1690, 712
    contour = [(-YP, Z0), (-YP, 1400), (-560, 1622), (560, 1622), (YP, 1400), (YP, Z0)]
    for (ya, za), (yb, zb) in zip(contour[:-1], contour[1:]):
        A, B = Vector((x, ya, za)), Vector((x, yb, zb)); d = (B - A); L = d.length; m = (A + B) / 2
        rot = (math.atan2(d.z, d.y), 0, 0)
        box((92, L + 40, 104), m, "secondaire", 8, rot=rot)
        n = Vector((0, -d.z, d.y)).normalized()                                       # vers l'intérieur du portique
        if n.dot(Vector((0, 0, 700)) - Vector((0, m.y, m.z))) < 0: n = -n
        box((34, L - 20, 8), m + n * 54, "lumiere_vive", 0.5, rot=rot)                 # rail lumineux intérieur
        for s in (-1, 1): box((8, L - 40, 16), m + Vector((s * 47, 0, 0)), "lumiere_vive", 0.5, rot=rot)
        k = max(1, int(L // 330))
        for i in range(k):                                                             # bobines
            c = A + d * ((i + 0.5) / k)
            box((132, 92, 144), c, "primaire", 8, rot=rot)
            for e in (-30, 0, 30): box((138, 12, 150), c + d.normalized() * e, "acier", 1, rot=rot)
    for s in (-1, 1):
        box((170, 190, 40), (x, s * YP, Z0 + 18), "acier", 6); box((120, 150, 36), (x, s * YP, Z0 + 52), "primaire", 6)
        PM.col_boite((130, 140, 1090), (x, s * YP, Z0 + 545))
    for y, z in contour[1:-1]: cyl(66, 100, (x, y, z), "acier", 4, rot=(0, math.pi / 2, 0), verts=28); cyl(34, 108, (x, y, z), "lumiere_vive", 0.5, rot=(0, math.pi / 2, 0), verts=20)
    for y in (-330, 0, 330): box((70, 60, 60), (x, y, 1676), "acier", 5)                # attaches sous le toit
    return x
portique(560); portique(-610)
for y in (-330, 330): arc((-500, y, 1555), (450, y, 1555), 1.6)

# --- bobines autour des montants du portail de la gare (x -200..600, |y| 1284..1468)
for s in (-1, 1):
    for z in (1010, 1200, 1390):
        for y in (1270, 1482): box((640, 24, 44), (180, s * y, z), "primaire", 4); box((560, 4, 14), (180, s * (y + (14 if y > 1400 else -14)), z), "lumiere_vive", 0.5)
        for x in (-136, 496): box((24, 236, 44), (x, s * 1376, z), "primaire", 4); box((4, 170, 14), (x + (-14 if x < 0 else 14), s * 1376, z), "lumiere_vive", 0.5)

# --- toit : cardan gyroscopique géant
TX, TZ = 330.0, 1925.0
cyl(330, 70, (TX, 0, TZ + 20), "acier", 8, verts=48); cyl(300, 24, (TX, 0, TZ + 64), "primaire", 5, verts=48); cyl(285, 8, (TX, 0, TZ + 78), "lumiere_vive", 0.5, verts=48)
cyl(200, 26, (TX, 0, TZ + 90), "gris", 4, verts=40); cyl(170, 8, (TX, 0, TZ + 105), "lumiere_vive", 0.5, verts=40)
RC, ZC = 300.0, TZ + 90 + 360
for s in (-1, 1):
    poutre((TX, s * 400, TZ - 40), (TX, s * 380, ZC + 10), 70, "acier", 6); box((120, 90, 60), (TX, s * 392, TZ + 30), "primaire", 6)
    poutre((TX - 210, s * 400, TZ - 20), (TX, s * 392, TZ + 270), 34, "gris", 3); poutre((TX + 210, s * 400, TZ - 20), (TX, s * 392, TZ + 270), 34, "gris", 3)
    cyl(52, 96, (TX, s * 372, ZC), "chrome", 3, rot=(math.pi / 2, 0, 0), verts=28); cyl(60, 20, (TX, s * 420, ZC), "primaire", 3, rot=(math.pi / 2, 0, 0), verts=28)
    cyl(30, 6, (TX, s * 432, ZC), "lumiere_vive", 0.5, rot=(math.pi / 2, 0, 0), verts=20)
c = (TX, 0, ZC)
g = []; tore(RC, 26, c, "secondaire", rot=(0, math.pi / 2, 0), segs=(56, 10), group=g)
for e in (-24, 24): tore(RC, 8, (TX + e, 0, ZC), "lumiere_vive", rot=(0, math.pi / 2, 0), segs=(56, 6), group=g)
for s in (-1, 1): cyl(24, 40, (TX, s * (RC + 30), ZC), "chrome", 2, rot=(math.pi / 2, 0, 0), verts=16, group=g)
for k in range(12):
    a = 2 * math.pi * (k + 0.5) / 12
    box((74, 46, 66), (TX, RC * math.cos(a), ZC + RC * math.sin(a)), "primaire", 4, rot=(a, 0, 0), group=g)
gyro("AnneauA", g, c, (0, 1, 0), 0.12)
R2 = 232; g = []; tore(R2, 20, c, "chrome", segs=(48, 10), group=g); tore(R2, 7, (TX, 0, ZC + 19), "lumiere_vive", segs=(48, 6), group=g); tore(R2, 7, (TX, 0, ZC - 19), "lumiere_vive", segs=(48, 6), group=g)
for s in (-1, 1): cyl(16, RC - R2, (TX, 0, ZC + s * (RC + R2) / 2), "acier", 1.5, verts=14, group=g)
for s in (-1, 1): poutre((TX, 0, ZC + s * (R2 + 6)), (TX, s * R2, ZC), 18, "acier", 1.5, group=g); poutre((TX, 0, ZC + s * (R2 + 6)), (TX, -s * R2, ZC), 18, "acier", 1.5, group=g)
gyro("AnneauB", g, c, (0, 0, 1), 0.2, parent="AnneauA")
R3 = 168; g = []; tore(R3, 16, c, "primaire", rot=(math.pi / 2, 0, 0), segs=(40, 8), group=g); sphere(86, c, "lumiere_vive", segs=(28, 14), group=g)
tore(92, 11, c, "acier", segs=(32, 8), group=g); tore(92, 11, c, "acier", rot=(math.pi / 2, 0, 0), segs=(32, 8), group=g)
for s in (-1, 1): cyl(13, R2 - 86, (TX + s * (R2 + 86) / 2, 0, ZC), "chrome", 1.5, rot=(0, math.pi / 2, 0), verts=14, group=g)
gyro("AnneauC", g, c, (1, 0, 0), 0.35, parent="AnneauB")
PM.col_tronc(TX, 0, TZ - 20, 330, TZ + 100, 330, 14)
for s in (-1, 1): PM.col_boite((110, 90, ZC - TZ + 60), (TX, s * 400, (TZ + ZC) / 2))

# --- radars tournants aux coins avant du toit
for i, s in enumerate((-1, 1)):
    x, y, z = -180.0, s * 960.0, 1925.0
    cyl(62, 60, (x, y, z + 14), "acier", 5, verts=28); cyl(66, 10, (x, y, z + 30), "lumiere_vive", 0.5, verts=28); cyl(18, 130, (x, y, z + 100), "chrome", 2, verts=16)
    g = []; cyl(34, 40, (0, 0, 0), "primaire", 3, verts=24, group=g); box((26, 260, 74), (34, 0, 34), "secondaire", 6, group=g)
    box((5, 236, 52), (49, 0, 34), "lumiere_vive", 0.5, group=g); box((40, 60, 30), (-30, 0, 24), "acier", 3, group=g)
    for k in range(-2, 3): box((8, 6, 78), (50, 47 * k, 34), "acier", 0.5, group=g)
    rotor(g, (x, y, z + 178), vitesse=0.4 * s)
fiche_bp(OUT, NOM, "FGColoredInstanceMeshProxy (Static Mesh = SM_GareMk2)", [], {}, None)
finir("SM_" + NOM, P, [], OUT, [("vue_avant", (3100, -3900, 2300)), ("vue_arriere", (-3600, 3000, 2700)), ("vue_voie", (3600, 0, 900)), ("vue_haut", (2000, -2300, 3400))], cible=(0, 0, 1150))
print("FINI")
