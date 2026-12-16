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
# bunker (16/12 17:15, tktoma : « rajouter des vitres sur les 3 côtés et adapter l'intérieur ») : une galerie annulaire
# de 2,3 m de large tourne derrière les 4 faces, entre un noyau central plein (|x|, |y| ≤ 390) et des murs de 30 cm
# percés de 2 vitrines par face (8 en tout, verre au plomb). Les postes de la chaîne se suivent le long de la galerie
# et un convoyeur suspendu circulaire porte les paniers de cibles de l'un à l'autre (visible depuis chaque vitrine).
# Décor seulement : la collision de la machine reste pleine.
# petits cylindres et tuyaux de la galerie sans chanfrein (le chanfrein multiplie les triangles ; invisible à cette taille)
_cyl0, _tube0 = cyl, tube
def cyl(r, depth, loc, cell, bevel=1.5, *a, **k):
    return _cyl0(r, depth, loc, cell, 0 if r <= 30 else bevel, *a, **k)
def tube(*a, **k):
    k.setdefault("bevel", 0); k.setdefault("verts", 12); return _tube0(*a, **k)
RN = 390.0                                     # face du noyau
RM = 620.0                                     # face intérieure des murs
ZV = (300.0, 570.0)                            # sol / plafond de la galerie
TV = (110.0, 520.0)                            # |t| des bords des vitrines (t = coordonnée le long de la face)
# repère de chaque face : point(n, t, z) avec n = distance au centre suivant la normale sortante
FACES = {"-X": lambda n, t, z: (-n, t, z), "+X": lambda n, t, z: (n, -t, z),
         "+Y": lambda n, t, z: (-t, n, z), "-Y": lambda n, t, z: (t, -n, z)}
def fb(f, taille_ntz, n, t, z, cell, bevel=0, **kw):
    """Boîte dans le repère d'une face : taille (sens normal, sens t, hauteur)."""
    a, b, c = taille_ntz
    taille = (a, b, c) if f in ("-X", "+X") else (b, a, c)
    return box(taille, FACES[f](n, t, z), cell, bevel, **kw)
XF = ("-X", "+X")                              # faces ±X : sols, plafonds et habillage pleine longueur ; ±Y entre les deux
ZH = {"-X": 570.0, "+X": 570.0, "-Y": 570.0, "+Y": 520.0}   # haut des vitrines (+Y : manipulateurs au-dessus)
box((2 * D, 2 * D, ZV[0] - Z0), (0, 0, (ZV[0] + Z0) / 2), "gris", 0)            # socle plein sous la galerie
box((2 * D, 2 * D, HB - ZV[1]), (0, 0, (HB + ZV[1]) / 2), "gris", 0)            # dalle haute
box((2 * RN, 2 * RN, ZV[1] - ZV[0]), (0, 0, (ZV[0] + ZV[1]) / 2), "gris", 0)    # noyau
ep = D - RM
for f in FACES:
    for t0, t1 in ((-D, -TV[1]), (-TV[0], TV[0]), (TV[1], D)):                    # trumeaux (sans recouvrement :
        fb(f, (ep, t1 - t0, ZH[f] - ZV[0]), (D + RM) / 2, (t0 + t1) / 2, (ZV[0] + ZH[f]) / 2, "gris")   # faces confondues)
    if ZH[f] < ZV[1]:
        fb(f, (ep, 2 * D, ZV[1] - ZH[f]), (D + RM) / 2, 0, (ZV[1] + ZH[f]) / 2, "gris")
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
# sas des tapis : rideaux (caoutchouc) sur la paroi, dans le dos du module de tapis
for x, y in ((-D, 300), (-D, -300), (D, -300)):
    s = 1 if x > 0 else -1
    for k in range(6):
        box((6, 36, 150), (x + s * 3, y - 100 + k * 40, Z0 + 90), "caoutchouc", 0.5)

# ---- vitrines : verre, cadre d'acier boulonné, triangle « attention » ; galerie : sol, plafond, noyau habillé d'inox
LV = TV[1] - TV[0]
for f in FACES:
    HV = ZH[f] - ZV[0]; ZM = (ZV[0] + ZH[f]) / 2
    for sg in (-1, 1):
        tc = sg * (TV[0] + TV[1]) / 2
        vitre((12, LV, HV) if f in ("-X", "+X") else (LV, 12, HV), FACES[f](D - 20, tc, ZM))
        for z in (ZV[0] - 12, ZH[f] + 12):
            fb(f, (12, LV + 48, 24), D + 6, tc, z, "acier", 1.5)
        for t in (tc - LV / 2 - 12, tc + LV / 2 + 12):
            fb(f, (12, 24, HV), D + 6, t, ZM, "acier", 1.5)
        rb = (0, math.pi / 2, 0) if f in ("-X", "+X") else (math.pi / 2, 0, 0)
        for k in range(7):
            for z in (ZV[0] - 12, ZH[f] + 12):
                cyl(3.5, 4, FACES[f](D + 13, tc - LV / 2 + 15 + k * (LV - 30) / 6, z), "chrome", 0, rot=rb, verts=6)
        for t in (tc - LV / 2 - 12, tc + LV / 2 + 12):
            for k in range(4):
                cyl(3.5, 4, FACES[f](D + 13, t, ZV[0] + 25 + k * (HV - 50) / 3), "chrome", 0, rot=rb, verts=6)
        # triangle dans le coin haut, côté extérieur (vu de dehors : à droite pour t > 0 sur -X)
        decal_tri(46, FACES[f](D + 12.6, tc + sg * (LV / 2 - 46), ZH[f] + 12), "attention", f)
        # plafonnier près du noyau (hors du passage des paniers)
        t0, t1 = sorted((sg * 185, sg * 365))
        if f != "+X" or sg < 0:
            fb(f, (40, t1 - t0, 8), RN + 25, (t0 + t1) / 2, ZV[1] - 4, "gris", 1)
            fb(f, (30, t1 - t0 - 20, 3), RN + 25, (t0 + t1) / 2, ZV[1] - 9.5, "lumiere", 0.3)
    lg = 2 * RM if f in XF else 2 * RN
    fb(f, (RM - RN, lg, 4), (RM + RN) / 2, 0, ZV[0] + 2, "acier", 0)              # sol de la galerie
    fb(f, (RM - RN, lg, 4), (RM + RN) / 2, 0, ZV[1] - 2, "acier", 0)              # plafond
    fb(f, (4, 2 * RN + 8 if f in XF else 2 * RN, ZV[1] - ZV[0] - 8), RN + 2, 0, (ZV[0] + ZV[1]) / 2, "chrome", 0)  # noyau en inox
    for t in (-260, -130, 0, 130, 260):
        fb(f, (3, 3, ZV[1] - ZV[0] - 8), RN + 5, t, (ZV[0] + ZV[1]) / 2, "gris", 0)
    fb(f, (3, 2 * RN, 3), RN + 5, 0, (ZV[0] + ZV[1]) / 2, "gris", 0)

# ---- poste A (face -X, Unreal y -315) : carrousel d'irradiation. Une source de neutrons (colonne lumineuse) au centre ;
# un carrousel porte 8 cibles de lithium et les fait tourner autour d'elle pendant la production.
XC = -507.0
YA = 315.0
cyl(42, 24, (XC, YA, ZV[0] + 12), "acier", 1.5, verts=24)                         # socle de la source
cyl(62, 10, (XC, YA, ZV[0] + 5), "gris", 1, verts=32, tube=8)                     # couronne fixe du carrousel
cyl(26, 120, (XC, YA, ZV[0] + 84), "lumiere_vive", 0.5, verts=20)                 # source
for k in range(4):
    a = 2 * math.pi * k / 4 + math.pi / 4
    box((6, 6, 120), (XC + 29 * math.cos(a), YA + 29 * math.sin(a), ZV[0] + 84), "acier", 0.5)   # cage de la source
cyl(34, 14, (XC, YA, ZV[0] + 151), "acier", 1, verts=24)                          # chapeau
cyl(14, 10, (XC, YA, ZV[0] + 163), "lumiere", 0.5, verts=12)                      # voyant sur le chapeau
g = []
cyl(58, 8, (0, 0, 14), "gris", 1, verts=32, tube=8, group=g)                      # moyeu (tourne autour du socle)
cyl(100, 6, (0, 0, 44), "acier", 1, verts=40, tube=8, group=g)                    # plateau annulaire
for k in range(8):
    a = 2 * math.pi * k / 8
    box((44, 8, 6), (78 * math.cos(a), 78 * math.sin(a), 44), "acier", 0.5, rot=(0, 0, a), group=g)   # rayons
    poutre((66 * math.cos(a), 66 * math.sin(a), 16), (90 * math.cos(a), 90 * math.sin(a), 42), 6, "acier", group=g)
    cx, cy = 93 * math.cos(a), 93 * math.sin(a)
    cyl(12, 46, (cx, cy, 70), "gris", 0.8, verts=14, group=g)                       # cible de lithium
    cyl(13, 6, (cx, cy, 96), "lumiere", 0.3, verts=14, group=g)                     # bague activée
rotor(g, (XC, YA, ZV[0]), "Z", vitesse=0.25)

# ---- convoyeur suspendu : rail circulaire (r 585, il passe entre le noyau et les vitres sur les 4 faces) tenu au
# plafond ; 12 chariots portent des paniers de cibles d'un poste à l'autre (tourne pendant la production).
RR, ZR = 585.0, 552.0
tore(RR, 5, (0, 0, ZR), "acier", segs=(96, 8))
for k in range(16):
    a = 2 * math.pi * (k + 0.5) / 16
    poutre((RR * math.cos(a), RR * math.sin(a), ZR + 3), (RR * math.cos(a), RR * math.sin(a), ZV[1] - 2), 6, "acier")
g = []
for k in range(12):
    a = 2 * math.pi * k / 12
    c, s_ = math.cos(a), math.sin(a)
    box((14, 30, 13), (RR * c, RR * s_, ZR - 9.5), "primaire", 1, rot=(0, 0, a), group=g)       # chariot sous le rail
    tube((RR * c, RR * s_, ZR - 16), (RR * c, RR * s_, 505), 2.5, "acier", group=g)          # suspente
    cyl(18, 4, (RR * c, RR * s_, 503), "acier", 0.5, verts=16, group=g)                     # anse du panier
    cyl(18, 28, (RR * c, RR * s_, 489), "gris", 0.3, verts=16, tube=2, group=g)              # panier
    cyl(18, 3, (RR * c, RR * s_, 476.5), "acier", 0.3, verts=16, group=g)                   # fond
    for j in range(3):
        b = a + 2 * math.pi * j / 3
        px, py = RR * c + 8 * math.cos(b), RR * s_ + 8 * math.sin(b)
        cyl(5, 22, (px, py, 489), "gris", 0.3, verts=10, group=g)                          # cibles
        cyl(5.5, 3, (px, py, 501.5), "lumiere", 0.2, verts=10, group=g)
rotor(g, (0, 0, 0), "Z", vitesse=0.02)

# ---- poste B (face -X, Unreal y +315) : extraction du tritium. Four de dégazage (porte rougeoyante), pompe à deux
# pistons qui aspire le gaz, bouteille de stockage. Les pistons montent et descendent pendant la production.
YB = -315.0
XV = -RN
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

# ---- poste C (face Unreal +Y, côté du port thermique, x -315) : refroidissement. Échangeur de chaleur couché contre
# le noyau, pompe de circulation dont le ventilateur du moteur tourne, conduite qui descend vers le port thermique.
YC = -430.0
cyl(40, 205, (-252, YC, 370), "secondaire", 2, rot=(0, math.pi / 2, 0), verts=24)  # calandre
for x in (-355, -150):
    sphere(40, (x, YC, 370), "secondaire", segs=(24, 12))
for x in (-310, -195):
    box((24, 70, 34), (x, YC, ZV[0] + 17), "acier", 1)                             # berceaux
    cyl(42, 6, (x, YC, 370), "acier", 0.5, rot=(0, math.pi / 2, 0), verts=24)       # cerclages
for x in (-300, -210):                                                              # circuit vers le noyau
    tuyauterie([(x, YC, 405), (x, YC, 450), (x, -RN - 2, 450)], 8, "chrome", rb=18)
tuyauterie([(-140, YC, 370), (-115, YC, 370), (-115, YC, ZV[0] + 2)], 8, "chrome", rb=16)   # vers le port thermique
cyl(28, 70, (-200, -545, ZV[0] + 35), "gris", 2, verts=20)                         # pompe
cyl(32, 8, (-200, -545, ZV[0] + 4), "acier", 0.5, verts=20)
cyl(24, 90, (-292, -545, 340), "primaire", 2, rot=(0, math.pi / 2, 0), verts=20)   # moteur
for k in range(6):
    cyl(26, 3, (-322 + k * 12, -545, 340), "acier", 0.3, rot=(0, math.pi / 2, 0), verts=20)   # ailettes
box((80, 50, 25), (-292, -545, ZV[0] + 12), "acier", 1)                           # socle du moteur
tube((-247, -545, 340), (-228, -545, 340), 8, "chrome")                           # accouplement
tore(27, 3, (-339, -545, 340), "acier", rot=(0, math.pi / 2, 0), segs=(24, 6))     # carter du ventilateur
helice((-343, -545, 340), 24, pales=6, cell="gris", axe="X", vitesse=2.0)
tuyauterie([(-200, -545, ZV[0] + 70), (-200, -545, 395), (-200, YC - 31, 395)], 8, "chrome", rb=16)  # pompe → échangeur

# ---- poste D (face Unreal +Y, x +315) : conditionnement des déchets. Convoyeur à rouleaux avec des fûts, qui tourne
# dans le coin vers le sas de sortie (poste E).
def rouleaux(A, B, larg=80):
    """Convoyeur à rouleaux bas de A à B (horizontal, z = 340), pieds au sol."""
    A, B = Vector(A), Vector(B); d = (B - A); L = d.length; u = d / L; v = Vector((-u.y, u.x, 0))
    for s in (-1, 1):
        poutre(A + v * s * larg / 2 + Vector((0, 0, -6)), B + v * s * larg / 2 + Vector((0, 0, -6)), 8, "acier")
    n = int(L // 25)
    for k in range(n + 1):
        P = A + u * (k * L / n)
        tube(P - v * larg / 2, P + v * larg / 2, 3.5, "chrome", verts=8)
    for k in range(int(L // 120) + 2):
        P = A + u * min(L, k * 120)
        for s in (-1, 1):
            poutre(P + v * s * larg / 2 + Vector((0, 0, -10)), Vector((P.x, P.y, ZV[0] + 2)) + v * s * larg / 2, 6, "acier")
def fut(x, y, z0):
    cyl(28, 82, (x, y, z0 + 41), "secondaire", 2, verts=20)
    for dz in (14, 41, 68):
        cyl(29, 4, (x, y, z0 + dz), "acier", 0.3, verts=20)
    cyl(26, 3, (x, y, z0 + 83), "acier", 0.5, verts=20)
    cyl(5, 4, (x, y, z0 + 86), "lumiere", 0.2, verts=8)
rouleaux((150, -470, 340), (470, -470, 340))
rouleaux((470, -510, 340), (470, -350, 340))
for x in (205, 300, 395):
    fut(x, -470, 343.5)
box((10, 60, 40), (145, -470, 340), "primaire", 1)                                  # butée de début
# ---- poste E (face +X, Unreal y +315, au-dessus de la sortie des déchets) : portique de contrôle de la radioactivité
# sur le convoyeur, puis trappe dans le sol vers la sortie tapis.
for x in (420, 520):
    box((14, 14, 150), (x, -420, ZV[0] + 75), "primaire", 1)
box((114, 14, 14), (470, -420, ZV[0] + 152), "primaire", 1)
box((100, 4, 40), (470, -411, ZV[0] + 120), "lumiere", 0.3)                        # écran du portique
box((6, 14, 110), (420, -420, ZV[0] + 70), "lumiere", 0.3)
box((130, 130, 6), (470, -280, ZV[0] + 4), "primaire", 1)                          # cadre de la trappe
box((100, 100, 2), (470, -280, ZV[0] + 6.5), "caoutchouc", 0)                      # trappe
fut(470, -280, ZV[0] + 7)
for x in (405, 535):
    cyl(6, 60, (x, -280, ZV[0] + 30), "acier", 0.5, verts=10)                      # balises
    cyl(8, 12, (x, -280, ZV[0] + 66), "lumiere_vive", 0.3, verts=10)

# ---- poste F (face +X, Unreal y -315, au-dessus de la sortie tuyau) : stockage du tritium. 3 lits de getter couchés
# dans un râtelier, collecteur qui descend vers la sortie tuyau, ventilateur de détritiation sur le noyau.
for z in (325, 375, 425):
    cyl(22, 280, (430, 320, z), "primaire", 2, rot=(math.pi / 2, 0, 0), verts=20)
    cyl(24, 6, (430, 181, z), "acier", 0.5, rot=(math.pi / 2, 0, 0), verts=20)
    cyl(10, 4, (430, 178, z), "lumiere", 0.3, rot=(math.pi / 2, 0, 0), verts=12)   # manomètre lumineux
    tube((430, 460, z), (430, 484, z), 6, "chrome")
    cyl(9, 6, (430, 472, z + 12), "caoutchouc", 0.3, verts=10)                     # vanne
    tube((430, 472, z + 6), (430, 472, z + 12), 2, "chrome")
for y in (200, 440):
    box((70, 8, 155), (430, y, ZV[0] + 77.5), "acier", 1)                          # râtelier
tube((430, 492, ZV[0] + 2), (430, 492, 440), 8, "chrome")                         # collecteur vers la sortie
sphere(8, (430, 492, 440), "chrome", segs=(12, 6))
box((50, 100, 90), (RN + 25, 285, 515), "gris", 2)                                 # caisson du ventilateur
box((30, 40, 10), (RN + 15, 285, 563), "acier", 0.5)
tore(38, 3, (RN + 51, 285, 515), "acier", rot=(0, math.pi / 2, 0), segs=(24, 8))
helice((RN + 54, 285, 515), 34, pales=7, cell="gris", axe="X", vitesse=1.5)

# ---- poste G (face Unreal -Y, à côté de la prise) : préparation des cibles. Établi avec un plateau tournant ; les
# deux télémanipulateurs traversent le mur au-dessus de la vitrine : poignées dehors, pinces dedans.
YG = 470.0
box((250, 100, 8), (-315, YG, 381), "acier", 1)                                    # établi
for x in (-430, -200):
    for y in (YG - 40, YG + 40):
        box((8, 8, 77), (x, y, ZV[0] + 40.5), "acier", 0.5)
cyl(46, 6, (-315, YG, 388), "gris", 0.5, verts=24)
g = []
cyl(40, 5, (0, 0, 2.5), "chrome", 0.5, verts=28, group=g)                          # plateau tournant
for k in range(3):
    a = 2 * math.pi * k / 3
    box((10, 10, 14), (24 * math.cos(a), 24 * math.sin(a), 12), "acier", 0.5, group=g)   # griffes
cyl(12, 40, (0, 0, 25), "gris", 0.8, verts=14, group=g)                            # cible
cyl(13, 5, (0, 0, 46), "lumiere", 0.3, verts=14, group=g)
rotor(g, (-315, YG, 391), "Z", vitesse=0.15)
ZT = 560.0
for x in (-415, -215):
    tube((x, 600, ZT), (x, D + 22, ZT), 14, "chrome")                              # traversée du mur
    sphere(20, (x, D + 22, ZT), "gris", segs=(16, 8))                                            # rotule dehors
    tube((x, D + 22, ZT), (x, D + 28, 420), 11, "chrome")                           # bras maître devant la vitre
    box((36, 24, 28), (x, D + 28, 408), "primaire", 2)                             # poignée
    sphere(14, (x, 600, ZT), "gris", segs=(16, 8))                                               # rotule dedans
    tube((x, 600, ZT), (x, 600, 470), 9, "chrome")                                  # bras esclave
    sphere(11, (x, 600, 470), "gris", segs=(16, 8))
    tube((x, 600, 470), (x, 505, 415), 8, "chrome")
    for s in (-1, 1):
        box((5, 22, 6), (x + s * 6, 497, 408), "acier", 0.3)                       # pince
box((300, 30, 110), (-330, D + 15, Z0 + 55), "primaire", 2)                       # pupitre contre la paroi
box((300, 40, 10), (-330, D + 15, Z0 + 115), "acier", 1)

# ---- poste H (face Unreal -Y, x +315) : piscine d'entreposage des sources. Bassin à l'eau lumineuse ; deux barres de
# manutention montent et descendent dans l'eau pendant la production.
box((230, 160, 8), (265, 490, ZV[0] + 4), "gris", 1)
for y in (414, 566):
    box((230, 8, 85), (265, y, ZV[0] + 42.5), "gris", 1)
for x in (154, 376):
    box((8, 160, 85), (x, 490, ZV[0] + 42.5), "gris", 1)
box((214, 144, 2), (265, 490, 375), "lumiere", 0)                                  # eau
for y in (414, 566):
    box((236, 12, 4), (265, y, ZV[0] + 87), "acier", 0.5)                          # margelles
for x in (154, 376):
    box((12, 164, 4), (x, 490, ZV[0] + 87), "acier", 0.5)
for k, x in enumerate((225, 305)):
    piston((x, 490, 330), course=40, freq=0.35, phase=0.5 * k, r=8)
cyl, tube = _cyl0, _tube0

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
      OUT, [("vue_avant", (2300, -2100, 1900)), ("vue_arriere", (-2100, 2300, 1800)), ("vue_vitrines", (-1700, 250, 520)), ("vue_vitrines2", (900, 1900, 520)), ("vue_vitrines3", (1900, -900, 520))],
      cible=(0, 0, 500), port=PORT)
print("FINI")
