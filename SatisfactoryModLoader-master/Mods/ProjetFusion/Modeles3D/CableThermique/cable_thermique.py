"""Câble thermique du Projet Fusion, refait de zéro (2026-12-14, méthode du jeu).
Un tronçon de 200 cm le long de +X (x = 0 à 200), centré sur l'axe : le câble le répète et le courbe le long
de son tracé (USplineMeshComponent). Matériau MI_Factory_Base_01 du jeu : son matériau maître accepte les
spline meshes (l'ancien mesh avait BasicShapeMaterial, refusé par les spline meshes -> damier en jeu).
3 variantes : Mk1, Mk2, Mk3 = 1, 2 ou 3 bagues lumineuses sur le collier du milieu.
"""
import sys, os, math
ICI = os.path.dirname(os.path.abspath(__file__))
for d in ("..", os.path.join("..", "..")):
    sys.path.insert(0, os.path.join(ICI, d, "commun"))
from pf_commun import *
import pf_commun as C
import bmesh

OUT = debut(sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/home/claude/m3d/cable/out")
RX = (0, math.pi / 2, 0)
LONG = 200.0
R_GAINE = 11.0       # la face de contact du port fait 16 cm de rayon

def gaine(group):
    """Tuyau souple : 16 côtés, un anneau tous les 12,5 cm (pour bien se courber), sans fond, lissé."""
    me = bpy.data.meshes.new("gaine"); bm = bmesh.new()
    cotes, anneaux = 16, 17
    rings = []
    for i in range(anneaux):
        x = LONG * i / (anneaux - 1)
        rings.append([bm.verts.new((x, R_GAINE * math.cos(2 * math.pi * k / cotes), R_GAINE * math.sin(2 * math.pi * k / cotes))) for k in range(cotes)])
    for i in range(anneaux - 1):
        for k in range(cotes):
            a, b = rings[i][k], rings[i][(k + 1) % cotes]
            c, d = rings[i + 1][(k + 1) % cotes], rings[i + 1][k]
            bm.faces.new((a, d, c, b))      # normales vers l'extérieur
    bm.normal_update()
    bm.to_mesh(me); bm.free()
    for p in me.polygons: p.use_smooth = True
    me.uv_layers.new(name="UVMap")     # même nom que les cylindres, sinon la jonction perd leurs UV
    o = bpy.data.objects.new("gaine", me); C.sc.collection.objects.link(o)
    o.data.materials.append(C.MAT)
    uv_into_cell(o, "caoutchouc")
    group.append(o)

def anneau(x, r, largeur, cell, group, verts=16):
    # cylindre plein (le cœur est caché dans la gaine), sans biseau : peu de triangles, le câble est répété sur des km
    o = cyl(r, largeur, (x, 0, 0), cell, 0, rot=RX, verts=verts, group=group)
    for p in o.data.polygons: p.use_smooth = len(p.vertices) == 4
    return o

for mk in (1, 2, 3):
    parts = []
    gaine(parts)
    # nervures d'acier tous les 40 cm, collier peint au milieu
    for x in (20, 60, 140, 180):
        anneau(x, R_GAINE + 1.2, 3, "acier", parts)
    anneau(100, R_GAINE + 2.8, 16, "primaire", parts)
    for x in (92, 108):
        anneau(x, R_GAINE + 3.4, 2, "chrome", parts)
    # bagues lumineuses : une par niveau de câble
    for i in range(mk):
        anneau(100 + (i - (mk - 1) / 2) * 4.5, R_GAINE + 3.1, 2, "lumiere_vive", parts)
    o = join(parts, f"SM_CableThermiqueMk{mk}")
    bilan(o)
    globals()[f"cable{mk}"] = o

noms_du_jeu()
for mk in (1, 2, 3):
    export([globals()[f"cable{mk}"]], os.path.join(OUT, f"SM_CableThermiqueMk{mk}.fbx"))

# Rendu : un câble Mk2 de 3 tronçons qui sort d'un port thermique
for mk in (1, 3): globals()[f"cable{mk}"].hide_render = True
c2 = cable2
c2.location = (0, 0, 60)
for k in (1, 2):
    d = c2.copy(); d.data = c2.data; C.sc.collection.objects.link(d); d.location = (k * LONG, 0, 60)
rendus(OUT, [("cable_vue", (250, -380, 230)), ("cable_pres", (110, -70, 90))], target=(130, 0, 60), res=(900, 600))
print("FINI")
