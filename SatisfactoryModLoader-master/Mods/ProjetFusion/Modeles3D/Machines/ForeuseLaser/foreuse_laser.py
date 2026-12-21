"""Foreuse laser du Projet Fusion (2026-12-21) : enfant de la foreuse Mk3 du jeu (Build_MinerMk3), dont elle garde le
maillage. Le mod y ajoute une tête laser : 4 émetteurs fixés au coin intérieur des 4 pieds du bâti, visés sur le point
de forage (centre de l'anneau au sol), gaines jusque sous la plateforme, lentilles qui tournent et 4 faisceaux (effet
« arc ») qui convergent sur le gisement quand elle produit. Pièces posées par le C++ (PFMachineFx), rien dans le Blueprint.
Repère : celui de Build_MinerMk3 (Blender +Y = Unreal -Y). Pieds : coins intérieurs à (±172, ±172), dessous de la
plateforme à z 805 (mesurés sur Miner_Mk3_Static).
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

NOM = "ForeuseLaser"
OUT = debut(sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/home/claude/m3d/machines/" + NOM)
CIBLE = Vector((0, 0, 40))            # point de forage (dans l'anneau au sol, r 116)
fixes = []
lentilles = []
for sx in (-1, 1):
    for sy in (-1, 1):
        coin = Vector((sx * 172, sy * 172, 0))
        # patte boulonnée sur le coin du pied (rentre de 18 cm dans le pied), jusqu'à 5 m
        box((64, 64, 120), (sx * 158, sy * 158, 450), "acier", 3, group=fixes)
        box((70, 70, 10), (sx * 158, sy * 158, 514), "primaire", 2, group=fixes)
        S = Vector((sx * 132, sy * 132, 432))                       # arrière de l'émetteur, contre la patte
        d = (CIBLE - S).normalized()
        rot = Vector((0, 0, 1)).rotation_difference(d).to_euler()
        cyl(27, 84, S + d * 30, "secondaire", 2.5, rot=rot, verts=24, group=fixes)             # corps
        for k in range(4):
            cyl(31, 4, S + d * (8 + 13 * k), "acier", 0.5, rot=rot, verts=24, group=fixes)      # ailettes
        cyl(21, 16, S + d * 78, "primaire", 1.5, rot=rot, verts=24, group=fixes)                # collerette
        cyl(10, 30, S - d * 18, "chrome", 1, rot=rot, verts=12, group=fixes)                   # culot (rentre dans la patte)
        # gaine d'alimentation : du haut de la patte jusque sous la plateforme (z 805)
        tube((sx * 182, sy * 160, 519), (sx * 182, sy * 160, 806), 6, "caoutchouc", group=fixes)
        box((24, 24, 14), (sx * 182, sy * 160, 798), "acier", 1, group=fixes)
        tip = S + d * 92
        lentilles.append((tip, d))
        arc(tuple(tip + d * 10), tuple(CIBLE))                     # faisceau quand elle produit
rotor(fixes, (0, 0, 0), "Z", vitesse=0.0)                         # Helice1 = pièces fixes (vitesse 0)
g = []
cyl(17, 6, (0, 0, 0), "chrome", 0.5, verts=24, group=g)
cyl(12, 7, (0, 0, 1), "lumiere_vive", 0.3, verts=24, group=g)
for k in range(3):
    a = 2 * math.pi * k / 3
    box((16, 4, 5), (14 * math.cos(a), 14 * math.sin(a), 1), "acier", 0.3, rot=(0, 0, a), group=g)
lentille_tournante("Helice2", g, lentilles, vitesse=1.2)
finir_ajout(NOM, OUT, "Miner_Mk3_Static", (0, 0, 0), [("vue_avant", (1300, -1500, 1100)), ("vue_pieds", (700, -650, 330))], (0, 0, 450), icone=(0.55, 1.0, 0.42))
print("FINI")
