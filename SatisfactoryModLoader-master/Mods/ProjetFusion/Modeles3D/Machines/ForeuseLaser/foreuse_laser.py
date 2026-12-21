"""Foreuse laser du Projet Fusion — v2 (2026-12-21 16:12, tktoma : « un nouveau modèle qui change au moins un peu »).
Le maillage de la foreuse Mk3 du jeu (Miner_Mk3_Static, extrait) sert de base, pour garder la sortie, les pieds, l'échelle
et la face où se colle le module (-Y Unreal, y -481) : couleurs inversées (le primaire devient secondaire et
inversement), et la foreuse devient un poste de forage au laser :
  - 4 émetteurs sur les coins intérieurs des pieds, visés sur le point de forage, gaines jusque sous la plateforme ;
  - 3 colliers de bobines lumineux autour de la tour (focalisation) ;
  - une tête émettrice sur le haut de la tour (corps, anneau lumineux, dôme, ailettes) ;
  - 2 condensateurs sur la plateforme, côté sortie ;
  - lentilles tournantes (anim/SM_ForeuseLaser_Helice1, une par émetteur) et 4 faisceaux (effet « arc ») quand elle produit.
Le maillage SM_ForeuseLaser remplace celui du jeu dans le composant FGColoredInstanceMeshProxy de Build_ForeuseLaser
(même repère : pivot de la foreuse). Collisions UCX simplifiées (socle, pieds, plateforme, tour, sortie).
"""
import sys, os, math
ICI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(ICI, "..", "..", "commun"))
import bpy
from pf_commun import *
import pf_commun as C
from pf_machines import *
from pf_jeu import maillage_jeu, echange_cases, lentille_tournante
from mathutils import Vector

NOM = "ForeuseLaser"
OUT = debut(sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/home/claude/m3d/machines/" + NOM)
P = C.body_parts
jeu = maillage_jeu("Miner_Mk3_Static", groupe=P)
print("CASES", echange_cases(jeu, [("primaire", "secondaire")]))

# --- émetteurs sur les pieds (coins intérieurs à (±172, ±172)), visés sur le point de forage
CIBLE = Vector((0, 0, 40))
lentilles = []
for sx in (-1, 1):
    for sy in (-1, 1):
        box((64, 64, 120), (sx * 158, sy * 158, 450), "acier", 3)
        box((70, 70, 10), (sx * 158, sy * 158, 514), "primaire", 2)
        S = Vector((sx * 132, sy * 132, 432))
        d = (CIBLE - S).normalized()
        rot = Vector((0, 0, 1)).rotation_difference(d).to_euler()
        cyl(27, 84, S + d * 30, "secondaire", 2.5, rot=rot, verts=24)
        for k in range(4):
            cyl(31, 4, S + d * (8 + 13 * k), "acier", 0.5, rot=rot, verts=24)
        cyl(21, 16, S + d * 78, "primaire", 1.5, rot=rot, verts=24)
        cyl(10, 30, S - d * 18, "chrome", 1, rot=rot, verts=12)
        tube((sx * 182, sy * 160, 519), (sx * 182, sy * 160, 806), 6, "caoutchouc")
        box((24, 24, 14), (sx * 182, sy * 160, 798), "acier", 1)
        tip = S + d * 92
        lentilles.append((tip, d))
        arc(tuple(tip + d * 10), tuple(CIBLE))

# --- colliers de bobines autour du treillis de la tour (x ±80, y -100..100), z 1050 / 1250 / 1450
for z in (1050, 1250, 1450):
    for s in (-1, 1):
        box((200, 22, 30), (0, s * 111, z), "primaire", 2)                  # côtés ±Y
        box((22, 200, 30), (s * 89, 0, z), "primaire", 2)                   # côtés ±X
        box((204, 4, 10), (0, s * 123, z), "lumiere_vive", 0.5)              # liserés lumineux
        box((4, 204, 10), (s * 101, 0, z), "lumiere_vive", 0.5)

# --- tête émettrice sur le haut de la tour (dessus à z 1751 au centre (0, 125))
ZT = 1751.0
HX, HY = 0.0, 125.0
cyl(78, 30, (HX, HY, ZT + 10), "acier", 2, verts=32)                       # embase (rentre de 5 cm)
cyl(62, 90, (HX, HY, ZT + 70), "secondaire", 2, verts=32)                  # corps
for z in (ZT + 45, ZT + 95):
    cyl(65, 8, (HX, HY, z), "lumiere_vive", 0.5, verts=32)                   # anneaux lumineux
lathe([(ZT + 115, 62), (ZT + 150, 44), (ZT + 168, 0.1)], 32, "chrome", axe="Z").location = (HX, HY, 0)
for k in range(6):
    a = 2 * math.pi * k / 6
    box((40, 6, 80), (HX + 80 * math.cos(a), HY + 80 * math.sin(a), ZT + 65), "acier", 1, rot=(0, 0, a))   # ailettes

# --- condensateurs sur la plateforme (dessus à z 804), côté sortie (Blender y -390)
for x in (90, 180):
    cyl(38, 150, (x, -390, 804 + 75), "gris", 2, verts=24)
    for z in (804 + 45, 804 + 105):
        cyl(40, 8, (x, -390, z), "lumiere_vive", 0.5, verts=24)
    cyl(41, 14, (x, -390, 804 + 152), "primaire", 1.5, verts=24)
    cyl(14, 20, (x, -390, 804 + 168), "chrome", 1, verts=12)
box((150, 40, 12), (135, -390, 804 + 168), "acier", 1)                     # barre de liaison

# --- lentilles tournantes
g = []
cyl(17, 6, (0, 0, 0), "chrome", 0.5, verts=24, group=g)
cyl(12, 7, (0, 0, 1), "lumiere_vive", 0.3, verts=24, group=g)
for k in range(3):
    a = 2 * math.pi * k / 3
    box((16, 4, 5), (14 * math.cos(a), 14 * math.sin(a), 1), "acier", 0.3, rot=(0, 0, a), group=g)
lentille_tournante("Helice1", g, lentilles, vitesse=1.2)

fiche_bp(OUT, NOM, "FGColoredInstanceMeshProxy (Static Mesh = SM_ForeuseLaser)", [], {}, None)
UCX = [((662, 860, 60), (0, -50, 30)),                                          # socle
       ((514, 467, 790), (0, -713, 395)),                                        # bloc de sortie (Unreal +Y)
       ((520, 720, 40), (-25, -100, 790)),                                       # plateforme
       ((234, 234, 210), (0, 0, 910)),                                           # bloc moteur sous la tour
       ((180, 220, 740), (0, 0, 1380)),                                          # tour
       ((310, 450, 260), (12, 135, 1620)),                                       # haut de la tour
       ((140, 140, 170), (HX, HY, ZT + 85)),                                     # tête émettrice
       ((190, 80, 180), (135, -390, 894))]                                       # condensateurs
for sx in (-1, 1):
    for sy in (-1, 1):
        UCX.append(((60, 60, 790), (sx * 200, sy * 200, 395)))                   # pieds
finir("SM_" + NOM, P, UCX, OUT, [("vue_avant", (1600, -1900, 1500)), ("vue_arriere", (-1500, 1700, 1300))], cible=(0, -150, 800))
print("FINI")
