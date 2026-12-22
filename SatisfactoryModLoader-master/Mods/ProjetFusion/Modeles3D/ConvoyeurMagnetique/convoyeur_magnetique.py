"""Convoyeur magnétique du Projet Fusion (2026-12-21) : maillage de tapis (spline) pour Build_ConvoyeurMagnetique, enfant
du tapis Mk1 du jeu. Pas de bande : les objets lévitent au-dessus d'un lit magnétique (2 rails chromés, plaques de bobines
au centre, bobines orange tous les 50 cm, rebords). Le jeu déforme ce maillage le long du tapis par tronçons de
mMeshLength = 200 cm (valeur du tapis Mk1, héritée) : X de 0 à 200, coupé tous les 10 cm pour suivre les courbes.
Les objets passent à la hauteur du tracé (z 0) : le lit s'arrête 10 cm dessous (z -10), rebords jusqu'à z +6.
Dans Build_ConvoyeurMagnetique : Class Defaults > Conveyor Belt > Mesh = SM_ConvoyeurMagnetique (Mesh Length 200).
Emplacements de matériau : 0 MI_Factory_Base_01, 1 « ChampMagnetique » = MI_ChampMagnetique (instance de M_PFEffetCable).
"""
import sys, os, math
os.environ.setdefault("PF_SEUIL", "0")          # 22/12 : pièce vue de près, chanfreins gardés ; maillage courbé par le jeu : ne pas passer dans allege_fbx.py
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
    long(3, -10, -7, s * 48, "chrome", 0)
    # 22/12 (tktoma : « marquage de danger ») : hachures orange et noires sur le dessus et le flanc des rebords (pas de décalque :
    # le maillage se déforme le long du tapis)
    for k in range(8):
        x0 = k * 25.0
        for cell, d in (("primaire", 0.0), ("caoutchouc", 12.5)):
            for (ya, za), (yb, zb), pas_ in (((s * 52.2, 6.3), (s * 59.8, 6.3), 8.0), ((s * 60.3, 5.5), (s * 60.3, -20), 14.0)):
                me = bpy.data.meshes.new("hachure"); pts = [(x0 + d, ya, za), (x0 + d + 12.5, ya, za), (x0 + d + 12.5 + pas_, yb, zb), (x0 + d + pas_, yb, zb)]
                pts = [(min(L, x), y, z) for x, y, z in pts]; me.from_pydata(pts, [], [(0, 1, 2, 3)]); me.update()
                dehors = Vector((0, 0, 1)) if za == zb else Vector((0, s, 0))
                if me.polygons[0].normal.dot(dehors) < 0: me.polygons[0].flip()
                me.uv_layers.new(name="UVMap"); o = bpy.data.objects.new("hachure", me); bpy.context.scene.collection.objects.link(o); C.finish(o, cell, 0, P)
        # fin de motif : le bout du dernier tronçon continue sur le suivant
# 22/12 (tktoma : « enlever le lit blanc brûlé ») : plus de bande lumineuse ; plaques de bobines sombres boulonnées au centre
long(30, -10, -9, 0, "caoutchouc", 0)
for x in (25, 75, 125, 175):
    box((34, 26, 3), (x, 0, -8.5), "acier", 0.5); cyl(8, 2, (x, 0, -6.5), "primaire", 0, verts=14); cyl(4.5, 2.6, (x, 0, -6), "chrome", 0, verts=10)
for x in (25, 75, 125, 175):                             # bobines sous le lit
    box((14, 124, 22), (x, 0, -51), "acier", 1)
    box((16, 40, 26), (x, 0, -51), "primaire", 1)
# champ magnétique (21/12, tktoma : « créer un champ magnétique d'électricité ») : 4 arches de lignes de champ d'un rail à
# l'autre (au-dessus des objets, sommet à z 32) et une nappe au ras du lit, dans un emplacement de matériau à part
# « ChampMagnetique » (dans Unreal : instance de M_PFEffetCable, additif, bleu). Les arcs électriques sont faits par le C++.
champ_mat = bpy.data.materials.new("ChampMagnetique")
def tube_courbe(points, r, cotes=6):
    me = bpy.data.meshes.new("champ"); bm = bmesh.new()
    anneaux = []
    for i, p in enumerate(points):
        t = (points[min(i + 1, len(points) - 1)] - points[max(i - 1, 0)]).normalized()
        u = t.cross(Vector((1, 0, 0))).normalized(); w = t.cross(u)
        anneaux.append([bm.verts.new(p + (u * math.cos(2 * math.pi * k / cotes) + w * math.sin(2 * math.pi * k / cotes)) * r) for k in range(cotes)])
    for a_, b_ in zip(anneaux, anneaux[1:]):
        for k in range(cotes):
            bm.faces.new((a_[k], a_[(k + 1) % cotes], b_[(k + 1) % cotes], b_[k]))
    bm.normal_update(); bm.to_mesh(me); bm.free()
    o = bpy.data.objects.new("Champ", me); bpy.context.scene.collection.objects.link(o)
    return o
champs = []
for x in (12.5, 62.5, 112.5, 162.5):
    pts = [Vector((x, 38 * math.cos(math.pi * k / 16), -8 + 40 * math.sin(math.pi * k / 16))) for k in range(17)]
    champs.append(tube_courbe(pts, 1.2))
me = bpy.data.meshes.new("nappe"); bm = bmesh.new()
# 22/12 : la nappe couvrait tout le lit (« brûlé ») : deux filets fins le long des rails
for s in (-1, 1):
    v = [bm.verts.new(c) for c in ((0, s * 31 - 1.5, -8), (L, s * 31 - 1.5, -8), (L, s * 31 + 1.5, -8), (0, s * 31 + 1.5, -8))]
    bm.faces.new(v); bm.normal_update()
for f in bm.faces:
    if f.normal.z < 0: f.normal_flip()
bm.to_mesh(me); bm.free()
nappe = bpy.data.objects.new("Nappe", me); bpy.context.scene.collection.objects.link(nappe); champs.append(nappe)
for o in champs:
    o.data.materials.append(champ_mat)
    o.data.uv_layers.new(name="UVMap")
corps = C.join(P + champs, "SM_ConvoyeurMagnetique")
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
