"""Extracteur laser du Projet Fusion (2026-12-21) : enfant de l'extracteur de pétrole du jeu (Build_OilPump), dont il garde
le maillage (OilPump_static, décalé de (0, 110, 0) dans son Blueprint). Le mod y ajoute 2 émetteurs laser sur le caillebotis
devant la tête de puits, visés sur la tête de puits, gaines jusqu'au socle, lentilles qui tournent et 2 faisceaux (effet
« arc ») quand il produit. Pièces posées par le C++ (PFMachineFx), rien dans le Blueprint.
Repère : celui de Build_OilPump (Blender +Y = Unreal -Y). Caillebotis à z 208 (Blender y 275..400, |x| ≤ 150) ; tête de
puits vers (0, 150..250), haut à z 533 (mesurés sur OilPump_static).
"""
import sys, os, math
ICI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(ICI, "..", "..", "commun"))
import bpy
from pf_commun import *
import pf_commun as C
from pf_machines import *
from pf_jeu import finir_ajout, lentille_tournante
from mathutils import Vector

NOM = "ExtracteurLaser"
OUT = debut(sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/home/claude/m3d/machines/" + NOM)
ZG = 208.0
CIBLE = Vector((0, 215, 330))          # corps de la tête de puits
fixes = []
lentilles = []
for sx in (-1, 1):
    B = Vector((sx * 105, 370, ZG))
    box((70, 60, 14), (B.x, B.y, ZG + 7), "acier", 2, group=fixes)                         # platine sur le caillebotis
    cyl(12, 120, (B.x, B.y, ZG + 70), "chrome", 1, verts=12, group=fixes)                  # mât
    box((40, 40, 26), (B.x, B.y, ZG + 128), "primaire", 2, group=fixes)                    # rotule
    S = Vector((B.x, B.y, ZG + 140))
    d = (CIBLE - S).normalized()
    rot = Vector((0, 0, 1)).rotation_difference(d).to_euler()
    cyl(24, 74, S + d * 22, "secondaire", 2.5, rot=rot, verts=24, group=fixes)
    for k in range(3):
        cyl(28, 4, S + d * (4 + 13 * k), "acier", 0.5, rot=rot, verts=24, group=fixes)
    cyl(19, 14, S + d * 64, "primaire", 1.5, rot=rot, verts=24, group=fixes)
    cyl(9, 26, S - d * 20, "chrome", 1, rot=rot, verts=12, group=fixes)
    tube((B.x + sx * 22, B.y, ZG + 14), (B.x + sx * 22, B.y, ZG + 120), 5, "caoutchouc", group=fixes)   # gaine
    tip = S + d * 77
    lentilles.append((tip, d))
    arc(tuple(tip + d * 8), tuple(CIBLE))
rotor(fixes, (0, 0, 0), "Z", vitesse=0.0)
g = []
cyl(15, 6, (0, 0, 0), "chrome", 0.5, verts=24, group=g)
cyl(10, 7, (0, 0, 1), "lumiere_vive", 0.3, verts=24, group=g)
for k in range(3):
    a = 2 * math.pi * k / 3
    box((14, 4, 5), (12 * math.cos(a), 12 * math.sin(a), 1), "acier", 0.3, rot=(0, 0, a), group=g)
lentille_tournante("Helice2", g, lentilles, vitesse=1.2)
finir_ajout(NOM, OUT, "OilPump_static", (0, 110, 0), [("vue_avant", (-1400, 1600, 1200)), ("vue_puits", (-420, 900, 520))], (0, 260, 320), icone=(-0.5, 1.0, 0.5))
print("FINI")
