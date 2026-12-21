"""Convoyeur magnétique du Projet Fusion (2026-12-21) : maillage de tapis (spline) pour Build_ConvoyeurMagnetique, enfant
du tapis Mk1 du jeu. Pas de bande : les objets lévitent au-dessus d'un lit magnétique (2 rails chromés, bande lumineuse
au centre, bobines orange tous les 50 cm, rebords). Le jeu déforme ce maillage le long du tapis par tronçons de
mMeshLength = 200 cm (valeur du tapis Mk1, héritée) : X de 0 à 200, coupé tous les 10 cm pour suivre les courbes.
Les objets passent à la hauteur du tracé (z 0) : le lit s'arrête 10 cm dessous (z -10), rebords jusqu'à z +6.
Dans Build_ConvoyeurMagnetique : Class Defaults > Conveyor Belt > Mesh = SM_ConvoyeurMagnetique (Mesh Length 200).
"""
import sys, os, math
ICI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(ICI, "..", "commun"))
import bpy, bmesh
from pf_commun import *
import pf_commun as C
from mathutils import Vector

OUT = debut(sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/home/claude/m3d/convoyeur")
L = 200.0
P = C.body_parts
def long(larg, z0, z1, y, cell, bev=1.0):
    """Pièce continue sur toute la longueur du tronçon (bouts à x 0 et 200, raccord avec le tronçon voisin)."""
    return box((L, larg, z1 - z0), (L / 2, y, (z0 + z1) / 2), cell, bev)
long(104, -40, -10, 0, "secondaire", 0)                  # lit (dessus à z -10)
long(64, -56, -40, 0, "acier", 0)                        # poutre sous le lit
for s in (-1, 1):
    long(12, -10, -6, s * 38, "chrome", 0)               # rails magnétiques
    long(8, -46, 6, s * 56, "acier", 0)                  # rebords
    long(4, -10, 2, s * 50, "lumiere_vive", 0)           # liseré lumineux le long des rebords
long(26, -10, -8, 0, "lumiere_vive", 0)                  # bande centrale
for x in (25, 75, 125, 175):                             # bobines sous le lit
    box((14, 124, 22), (x, 0, -51), "acier", 1)
    box((16, 40, 26), (x, 0, -51), "primaire", 1)
corps = C.join(P, "SM_ConvoyeurMagnetique")
# coupes tous les 10 cm le long de X (sinon le maillage ne se plie pas dans les courbes)
bm = bmesh.new(); bm.from_mesh(corps.data)
for k in range(1, int(L // 10)):
    geom = bm.verts[:] + bm.edges[:] + bm.faces[:]
    bmesh.ops.bisect_plane(bm, geom=geom, plane_co=(k * 10.0, 0, 0), plane_no=(1, 0, 0))
bm.to_mesh(corps.data); bm.free()
print("TRIANGLES", sum(len(p.vertices) - 2 for p in corps.data.polygons))
C.export([corps], os.path.join(OUT, "SM_ConvoyeurMagnetique.fbx"))
# aperçu : 3 tronçons bout à bout et des objets qui lévitent au-dessus du lit
for i in range(3):
    c = corps.copy(); c.data = corps.data; bpy.context.scene.collection.objects.link(c); c.location = (i * L - 300, 0, 100)
corps.hide_render = True
for x in (-220, -40, 140):
    box((44, 44, 34), (x, 0, 117), "gris", 3)
C.rendus(OUT, [("apercu", (420, -520, 380)), ("bout", (-520, -60, 160))], target=(-20, 0, 90))
print("FINI")
