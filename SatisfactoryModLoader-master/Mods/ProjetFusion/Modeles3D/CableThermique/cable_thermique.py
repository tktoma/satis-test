"""Câbles thermiques du Projet Fusion, v2 (2026-12-14, méthode du jeu).
Un tronçon de 200 cm le long de +X (x = 0 à 200), centré sur l'axe : le câble le répète et le courbe le long
de son tracé (USplineMeshComponent). Matériau MI_Factory_Base_01 du jeu (son matériau maître accepte les spline meshes).
v1 : faces de la gaine tournées vers l'intérieur (on voyait l'intérieur et les disques des bagues) -> v2 : surfaces
de révolution (« lathe ») dont chaque face est orientée vers l'extérieur, et trois câbles vraiment différents :
  Mk1 (100 °C, tiges de cuivre)   : gaine fine (r 7), colliers d'acier.
  Mk2 (250 °C, graphite)          : gaine moyenne (r 9,5), manchons métal, collier peint avec un liseré lumineux.
  Mk3 (600 °C, nitrure de bore)   : gaine blindée annelée en métal (r 12), bandes peintes, collier à deux liserés.
La face de contact des ports fait 16 cm de rayon : tous les câbles y rentrent.
"""
import sys, os, math
os.environ.setdefault("PF_SEUIL", "0")          # 22/12 : pièce vue de près, chanfreins gardés ; maillage courbé par le jeu : ne pas passer dans allege_fbx.py
ICI = os.path.dirname(os.path.abspath(__file__))
for d in ("..", os.path.join("..", "..")):
    sys.path.insert(0, os.path.join(ICI, d, "commun"))
from pf_commun import *
import pf_commun as C
import bmesh
from mathutils import Vector

OUT = debut(sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/home/claude/m3d/cable/out")
LONG = 200.0

def lathe(profil, cotes, cell, group, lisse=True):
    """Surface de révolution autour de X. profil = [(x, r), ...] dans l'ordre. Faces orientées vers l'extérieur
    (vérifiées une par une), pas de fond. Un anneau de profil = une rangée de sommets."""
    me = bpy.data.meshes.new("lathe"); bm = bmesh.new()
    rings = [[bm.verts.new((x, r * math.cos(2 * math.pi * k / cotes), r * math.sin(2 * math.pi * k / cotes))) for k in range(cotes)]
             for x, r in profil]
    for i in range(len(profil) - 1):
        for k in range(cotes):
            q = (rings[i][k], rings[i][(k + 1) % cotes], rings[i + 1][(k + 1) % cotes], rings[i + 1][k])
            if (q[0].co - q[3].co).length < 1e-4 and (q[1].co - q[2].co).length < 1e-4:
                continue        # deux anneaux confondus : pas de face
            f = bm.faces.new(q)
            f.normal_update()
            c = f.calc_center_median()
            dehors = Vector((0, c.y, c.z))
            # faces radiales (marche d'un anneau) : dehors = vers les x décroissants/croissants selon le profil
            if abs(profil[i][0] - profil[i + 1][0]) < 1e-4:
                dehors = Vector((-1 if profil[i + 1][1] > profil[i][1] else 1, 0, 0))
            if f.normal.dot(dehors) < 0:
                f.normal_flip()
    bm.normal_update()
    bm.to_mesh(me); bm.free()
    for p in me.polygons: p.use_smooth = lisse
    me.uv_layers.new(name="UVMap")
    o = bpy.data.objects.new("lathe", me); C.sc.collection.objects.link(o)
    o.data.materials.append(C.MAT)
    uv_into_cell(o, cell)
    group.append(o)
    return o

def gaine(r, cotes, group, cell="caoutchouc"):
    lathe([(LONG * i / 16, r) for i in range(17)], cotes, cell, group)

def bague(x, largeur, r_in, r_out, cotes, cell, group):
    """Anneau posé sur la gaine : flanc gauche, dessus, flanc droit (pas de face cachée)."""
    a, b = x - largeur / 2, x + largeur / 2
    lathe([(a, r_in), (a, r_out), (b, r_out), (b, r_in)], cotes, cell, group, lisse=False)

def annele(x0, x1, pas, r_creux, r_bosse, cotes, cell, group):
    """Gaine annelée (blindage) : bosses et creux arrondis tous les « pas » cm, lisse."""
    pts = []
    n = int(round((x1 - x0) / pas))
    for i in range(n * 2 + 1):          # creux, bosse, creux… : le lissage arrondit (peu de triangles)
        x = x0 + (x1 - x0) * i / (n * 2)
        pts.append((x, r_bosse if i % 2 else r_creux))
    lathe(pts, cotes, cell, group)

cables = {}

# ---- Mk1 : gaine fine, 4 colliers d'acier
P = []
R1 = 7.0
gaine(R1, 12, P)
for x in (25, 75, 125, 175):
    bague(x, 4, R1 - 0.3, R1 + 1.2, 12, "acier", P)
    bague(x, 1.2, R1 + 1.1, R1 + 1.6, 12, "chrome", P)        # vis de serrage stylisée : un liseré chromé
cables[1] = join(P, "SM_CableThermiqueMk1")

# ---- Mk2 : gaine moyenne, 2 manchons métal, collier peint + liseré lumineux
P = []
R2 = 9.5
gaine(R2, 16, P)
for x in (45, 155):
    bague(x, 14, R2 - 0.3, R2 + 1.0, 16, "gris", P)
    for dx in (-7.5, 7.5):
        bague(x + dx, 1.5, R2 - 0.3, R2 + 1.4, 16, "chrome", P)
bague(100, 16, R2 - 0.3, R2 + 2.2, 16, "primaire", P)
bague(100, 2.0, R2 + 2.1, R2 + 2.5, 16, "lumiere_vive", P)
for dx in (-8.5, 8.5):
    bague(100 + dx, 1.5, R2 - 0.3, R2 + 2.8, 16, "chrome", P)
cables[2] = join(P, "SM_CableThermiqueMk2")

# ---- Mk3 : blindage annelé métal, 2 bandes peintes, collier à 2 liserés
P = []
R3 = 11.5
annele(0, 80, 10, R3, R3 + 0.9, 16, "gris", P)
annele(120, 200, 10, R3, R3 + 0.9, 16, "gris", P)
bague(100, 40, R3 - 0.3, R3 + 0.6, 16, "acier", P)            # tronçon lisse sous le collier
bague(100, 18, R3 + 0.5, R3 + 2.6, 16, "primaire", P)
for dx in (-3.5, 3.5):
    bague(100 + dx, 1.8, R3 + 2.5, R3 + 2.9, 16, "lumiere_vive", P)
for dx in (-10, 10):
    bague(100 + dx, 2.0, R3 + 0.5, R3 + 3.2, 16, "chrome", P)
for x in (40, 160):
    bague(x, 6, R3 + 0.8, R3 + 1.6, 16, "primaire", P)
cables[3] = join(P, "SM_CableThermiqueMk3")

noms_du_jeu()
for mk, o in cables.items():
    bilan(o)
    export([o], os.path.join(OUT, f"SM_CableThermiqueMk{mk}.fbx"))

# Rendu : les trois câbles côte à côte, 2 tronçons chacun
for mk, o in cables.items():
    y = (mk - 2) * 60
    o.location = (0, y, 40)
    d = o.copy(); d.data = o.data; C.sc.collection.objects.link(d); d.location = (LONG, y, 40)
rendus(OUT, [("cables_vue", (330, -300, 200)), ("cables_pres", (130, -150, 70))], target=(150, 0, 40), res=(1000, 650))
print("FINI")
