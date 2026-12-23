"""Quai de fret Mk2 du Projet Fusion (2026-12-23) : quai du jeu (SM_DockingPlatform_01) couleurs inversées, 2 entrées et 2 sorties de
tapis en plus (tours de raccordement au bord), bobines supraconductrices sur le portique, volants d'inertie à cardan au bout de la
poutre, éclairs entre les bobines. Remplace le maillage du composant FGColoredInstanceMeshProxy ; la grue reste celle du jeu."""
import sys, os
ICI = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(ICI, "..", "..", "commun"))
from pf_commun import *
import pf_commun as C
from pf_machines import *
from pf_trains3d import *
FLUIDE = os.environ.get("PF_QUAI") == "fluide"          # lancé par ../QuaiFluideMk2/quai_fluide_mk2.py
NOM = "QuaiFluideMk2" if FLUIDE else "QuaiFretMk2"
OUT = debut(sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/home/claude/m3d/machines/" + NOM)
P = C.body_parts
base_jeu("SM_DockingPlatform_02" if FLUIDE else "SM_DockingPlatform_01", P)
for sx in (-1, 1): tour_port(sx, "tuyau" if FLUIDE else "tapis")
bandes_quai()
D = -12 if FLUIDE else 0                                                # dessus de la poutre : 2014 (fret), 2004 (fluide)
# poutre du portique : x -240..248, z 1680..2014, y Blender -1605..1480 (dessus 2014)
for y in (-1080, -570, 570, 1040):
    collier(-262, 270, y, 1716, 2016 + D)
cable([(150, -1080, 2050 + D), (150, -800, 2090 + D), (150, -520, 2050 + D)], 9); cable([(150, 520, 2050 + D), (150, 800, 2090 + D), (150, 1080, 2050 + D)], 9)
box((150, 860, 22), (4, 0, 2024 + D), "acier", 4); box((60, 820, 6), (4, 0, 2037 + D), "lumiere_vive", 0.5)            # barre omnibus
for y in (-430, 430): box((190, 60, 44), (4, y, 2030 + D), "primaire", 4)
for i, y in enumerate((-1330, 1290)):
    box((440, 330, 30), (4, y, 2026 + D), "acier", 5)
    box((446, 60, 12), (4, y, 2036 + D), "primaire", 3)
    volant("Volant%d" % (i + 1), (4, y, 2234 + D), 152, 0.45 if i else -0.45, 2040 + D)
for a, b in ((-1080, -570), (570, 1040)): arc((-60, a + 34, 2052 + D), (-60, b - 34, 2052 + D), 1.0)
if FLUIDE:
    # pompes à turbine : sphères de détente sur les tours, reliées au bâtiment
    for sx in (-1, 1):
        X = sx * 672.0
        cyl(60, 40, (X, -1479, 780), "acier", 4, verts=28)
        sphere(92, (X, -1479, 872), "secondaire", segs=(32, 16)); tore(94, 9, (X, -1479, 872), "primaire", segs=(36, 8)); tore(93.5, 4, (X, -1479, 890), "lumiere_vive", segs=(36, 6))
        cyl(26, 40, (X, -1479, 972), "chrome", 2, verts=20)
        tuyauterie([(X - sx * 60, -1479, 872), (sx * 470, -1479, 872), (sx * 470, -1479, 790)], 24, "primaire", verts=16)
        cyl(58, 12, (X, -1588, 700), "acier", 2, rot=(math.pi / 2, 0, 0), verts=28)
        g = []
        cyl(46, 8, (0, 0, 0), "chrome", 1, verts=28, group=g)
        for k in range(8):
            a = 2 * math.pi * k / 8; box((34, 7, 12), (26 * math.cos(a), 26 * math.sin(a), 6), "primaire", 0.5, rot=(0, 0, a), group=g)
        cyl(12, 20, (0, 0, 6), "lumiere_vive", 0.5, verts=14, group=g)
        rotor(g, (X, -1600, 700), axe="Y", vitesse=1.6 * sx)
        PM.col_tronc(X, -1479, 760, 90, 990, 60, 10)
fiche_bp(OUT, NOM, "FGColoredInstanceMeshProxy (Static Mesh = SM_%s)" % NOM, [], {}, None)
grue = squelette_jeu("sk_quai")
finir("SM_" + NOM, P, [], OUT, [("vue_avant", (2900, -4300, 2300)), ("vue_arriere", (-3000, 3900, 2600)), ("vue_ports", (500, -3700, 900)), ("vue_haut", (1500, -2300, 3300))], cible=(0, -200, 1000))
print("FINI")
