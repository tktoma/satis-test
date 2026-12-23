"""Locomotive Mk2 du Projet Fusion (2026-12-23, « plus rapide, plus d'électricité ») : la locomotive du jeu garde ses bogies, sa cabine,
ses moteurs et ses animations ; le C++ échange ses deux couleurs et pose dessus ce carénage (repère du maillage SK_Locomotive, +X = avant) :
  - nez aérodynamique sous le pare-brise, regard lumineux, étrave autour de l'attelage ;
  - 2 nacelles de propulsion magnétique le long du toit (turbines d'entrée tournantes, tuyères lumineuses) ;
  - 3 colliers de bobines autour du bloc moteur, épine dorsale lumineuse, dérives ;
  - réacteur arrière tournant autour de l'attelage, patins de sustentation lumineux le long du châssis.
Gabarit : 640 cm de large et 760 de haut au plus (jeu : 676 et 721), ±800 en longueur comme la locomotive du jeu.
Rien devant la porte, les échelles, les volets de frein du toit (x -180 à 360) ni les moteurs roues (y 181 à 200, z 300 à 430)."""
import sys, os
ICI = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(ICI, "..", "..", "commun"))
from pf_commun import *
import pf_commun as C
from pf_machines import *
from pf_trains3d import *
NOM = "LocomotiveMk2"
OUT = debut(sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/home/claude/m3d/machines/" + NOM)
P = C.body_parts
RX = (0, math.pi / 2, 0)

# --- nez : capot plongeant du pied du pare-brise (z 490) à la pointe (x 796, z 330), joues de chaque côté de l'attelage
def sect(x, y, z0, z1): return [(x, s * y, z) for s in (-1, 1) for z in (z0, z1)]
prisme(sect(622, 219, 330, 490), sect(692, 211, 330, 486), "secondaire")                                         # raccord avec la caisse
prisme(sect(690, 208, 330, 486), sect(748, 188, 326, 440), "secondaire")
prisme(sect(748, 188, 326, 440), sect(806, 92, 330, 372), "secondaire")
prisme(sect(700, 96, 470, 500), sect(800, 40, 350, 384), "primaire")                                         # arête centrale
box((6, 30, 26), (806, 0, 351), "lumiere_vive", 0.5)
for s in (-1, 1):
    prisme([(690, s * 214, z) for z in (180, 336)] + [(690, s * 74, z) for z in (180, 336)], [(792, s * 104, z) for z in (205, 334)] + [(792, s * 74, z) for z in (205, 334)] + [(748, s * 192, z) for z in (192, 334)], "primaire")
    prisme([(700, s * 200, z) for z in (158, 182)] + [(700, s * 74, z) for z in (158, 182)], [(786, s * 100, z) for z in (172, 207)] + [(786, s * 74, z) for z in (172, 207)] + [(745, s * 184, z) for z in (166, 194)], "acier")
    a, b = Vector((798, s * 86, 292)), Vector((752, s * 190, 316)); poutre(a, b, 20, "lumiere_vive", 1)               # « yeux »
    a, b = Vector((799, s * 88, 250)), Vector((752, s * 192, 262)); poutre(a, b, 9, "lumiere_vive", 0.5)
    for k in range(4): poutre((800 - 2 * k, s * 80, 238 - 9 * k), (756 - 2 * k, s * 184, 242 - 9 * k), 5, "chrome", 0.5)      # calandre
    poutre((700, s * 206, 486), (752, s * 186, 440), 8, "lumiere_vive", 0.5)
    # patins de sustentation : bandes lumineuses au bord du marchepied (|y| 299)
    for x0, x1, y, z in ((-690, -230, 186, 284), (255, 420, 298, 268)):
        box((x1 - x0, 28, 26), ((x0 + x1) / 2, s * (y - 6), z), "acier", 1); box((x1 - x0 - 16, 5, 9), ((x0 + x1) / 2, s * (y + 9.5), z + 2), "lumiere_vive", 0.5)

# --- colliers de bobines autour du bloc moteur arrière (demi-largeur 200, dessus 714)
for x in (-655, -462, -250):
    for s in (-1, 1):
        box((46, 24, 250), (x, s * 211, 585), "primaire", 4); box((14, 4, 214), (x, s * 224.5, 588), "lumiere_vive", 0.5)
        box((56, 34, 30), (x, s * 211, 468), "acier", 3)
        prisme([(x + e, s * y, z) for e in (-23, 23) for y, z in ((199, 706), (223, 706))], [(x + e, s * y, z) for e in (-23, 23) for y, z in ((134, 716), (134, 742))], "primaire")
        poutre((x, s * 222, 712), (x, s * 136, 745), 7, "lumiere_vive", 0.5)
    box((46, 272, 26), (x, 0, 729), "primaire", 4); box((14, 250, 4), (x, 0, 743), "lumiere_vive", 0.5)
cyl(24, 440, (-455, 0, 734), "chrome", 1.5, rot=RX, verts=20)                                                   # épine dorsale
for k in range(6): cyl(29, 16, (-640 + 74 * k, 0, 734), "lumiere_vive" if k % 2 else "acier", 0.5, rot=RX, verts=20)
for s in (-1, 1):                                                                                                # dérives
    prisme([(-760, s * 172, 640), (-690, s * 172, 640), (-560, s * 172, 640), (-760, s * 184, 640), (-560, s * 184, 640)], [(-790, s * 196, 772), (-735, s * 196, 772), (-790, s * 204, 772), (-735, s * 204, 772)], "secondaire")
    poutre((-790, s * 202, 768), (-762, s * 180, 650), 6, "lumiere_vive", 0.5)

# --- nacelles de propulsion (axe X, contre le flanc |y| 207, sous les volets de frein)
YN, ZN, R = 262, 574, 54
for s in (-1, 1):
    y = s * YN
    lathe([(-196, 38), (-150, R - 4), (-60, R), (210, R), (282, R + 5), (300, R - 2)], 28, "secondaire", axe="X").location = (0, y, ZN)
    lathe([(300, R - 2), (296, R - 8), (250, R - 14)], 28, "caoutchouc", interieur=True, axe="X", lisse=False).location = (0, y, ZN)
    cyl(R - 13, 6, (248, y, ZN), "caoutchouc", 0, rot=RX, verts=24); sphere(12, (258, y, ZN), "chrome", segs=(14, 8))
    for x in (-30, 90, 210): cyl(R + 5, 20, (x, y, ZN), "primaire", 2, rot=RX, verts=28); cyl(R + 6.5, 6, (x, y, ZN), "lumiere_vive", 0.3, rot=RX, verts=28)
    cyl(33, 10, (-198, y, ZN), "lumiere_vive", 0.5, rot=RX, verts=22); lathe([(-222, 44), (-205, 41), (-190, 39)], 24, "acier", axe="X", lisse=False).location = (0, y, ZN)
    lathe([(-190, 34), (-222, 39)], 24, "lumiere_vive", interieur=True, axe="X", lisse=False).location = (0, y, ZN); lathe([(-222, 39), (-222, 44)], 24, "acier", axe="X", lisse=False).location = (0, y, ZN)
    for x in (-60, 180): box((70, 40, 46), (x, s * 214, ZN), "acier", 4)
    prisme([(-120, s * 204, ZN - 6), (200, s * 204, ZN - 6), (200, s * 204, ZN + 6), (-120, s * 204, ZN + 6)], [(-100, s * 318, ZN - 4), (-20, s * 318, ZN - 4), (-20, s * 318, ZN + 4), (-100, s * 318, ZN + 4)], "primaire")   # aileron
    box((84, 5, 14), (-60, s * 319, ZN), "lumiere_vive", 0.5)
    g = []; cyl(11, 16, (0, 0, 0), "chrome", 1, verts=14, group=g)
    for k in range(9):
        a = 2 * math.pi * k / 9; box((32, 11, 2.5), (24 * math.cos(a), 24 * math.sin(a), 0), "gris", 0.3, rot=(0.6, 0, a), group=g)
    rotor(g, (272, y, ZN), axe="X", vitesse=5.0 * s)

# --- réacteur arrière : anneau fixe + turbine tournante (au-dessus de l'attelage z 279)
XR, ZR, RR = -752, 470, 128
box((90, 250, 270), (-697, 0, 470), "acier", 6)
lathe([(-790, RR + 2), (-776, RR + 16), (-740, RR + 18), (-722, RR + 10)], 40, "primaire", axe="X").location = (0, 0, ZR)
lathe([(-742, RR - 14), (-790, RR + 2)], 40, "lumiere_vive", interieur=True, axe="X", lisse=False).location = (0, 0, ZR)
cyl(RR - 12, 8, (-744, 0, ZR), "caoutchouc", 0, rot=RX, verts=36)
for k in range(3): tore(RR * (0.34 + 0.22 * k), 4, (-749, 0, ZR), "lumiere_vive", rot=(0, math.pi / 2, 0), segs=(32, 6))
g = []; cyl(26, 30, (0, 0, -6), "chrome", 3, verts=22, group=g); sphere(20, (0, 0, -18), "lumiere_vive", segs=(16, 8), group=g)
for k in range(11):
    a = 2 * math.pi * k / 11; box((88, 24, 3.5), (68 * math.cos(a), 68 * math.sin(a), 0), "chrome", 0.3, rot=(0.55, 0, a), group=g)
rotor(g, (-766, 0, ZR), axe="X", vitesse=3.0)
for a, b in ((-655, -462), (-462, -250)):
    for s in (-1, 1): arc((a + 26, s * 100, 748), (b - 26, s * 100, 748), 0.8)
fiche_bp(OUT, NOM, "locomotive du jeu + carénage posé par le C++", [], {}, None)
# contrôle : chaque ajout doit toucher la locomotive du jeu ou un autre ajout qui la touche
jeu = loco_jeu()
ref = [o for o in jeu]
n = len(P)
from mathutils.bvhtree import BVHTree
bpy.context.view_layer.update()
def arbre(o): return BVHTree.FromPolygons([o.matrix_world @ v.co for v in o.data.vertices], [list(p.vertices) for p in o.data.polygons])
T = [arbre(o) for o in P]; J = [arbre(o) for o in ref]
ok = [any(t.overlap(j) for j in J) for t in T]
bouge = True
while bouge:
    bouge = False
    for i in range(n):
        if not ok[i] and any(ok[k] and T[i].overlap(T[k]) for k in range(n)): ok[i] = bouge = True
for i in range(n):
    if not ok[i]: print("NE TOUCHE RIEN", P[i].name, [round(v) for v in sum(((P[i].matrix_world @ v.co) for v in P[i].data.vertices), Vector()) / len(P[i].data.vertices)])
import builtins
_p = builtins.print
def _filtre(*a, **k):                     # les contrôles « relié au sol » n'ont pas de sens ici (le sol = la locomotive)
    if a and str(a[0]).startswith(("FLOTTANT", "GROUPE FLOTTANT")): return
    _p(*a, **k)
builtins.print = _filtre
finir("SM_" + NOM, P, [], OUT, [("vue_avant", (1750, -1500, 950)), ("vue_arriere", (-1750, -1450, 1000)), ("vue_face", (2300, 150, 520)), ("vue_haut", (900, -1500, 1700))], cible=(0, 0, 400))
print("FINI")
