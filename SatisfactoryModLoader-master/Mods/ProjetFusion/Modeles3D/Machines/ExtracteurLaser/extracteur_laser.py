"""Extracteur laser du Projet Fusion — v2 (2026-12-21 16:12, tktoma : « un nouveau modèle qui change au moins un peu »).
Base : maillage de l'extracteur de pétrole du jeu (OilPump_static, extrait), pour garder le raccord de tuyau, l'échelle et
la face où se colle le module (-Y Unreal, y -607) ; couleurs inversées (primaire <-> secondaire) ; ajouts :
  - les 2 réservoirs deviennent des cellules d'énergie : 3 bobines orange à liseré lumineux chacun ;
  - une tête émettrice sur le haut de la tour ;
  - 2 émetteurs sur mât sur le caillebotis devant la tête de puits, visés sur elle ;
  - lentilles tournantes (anim/SM_ExtracteurLaser_Helice1) et 2 faisceaux (effet « arc ») quand il produit.
REPÈRE : celui du maillage du jeu (son composant est décalé de (0, 110, 0) dans le Blueprint du jeu, décalage gardé
par Build_ExtracteurLaser) ; la fiche donne les pièces animées dans le repère du Blueprint (décalage ajouté).
SM_ExtracteurLaser remplace le maillage du jeu dans le composant FGColoredInstanceMeshProxy de Build_ExtracteurLaser.
"""
import sys, os, math, json
ICI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(ICI, "..", "..", "commun"))
import bpy
from pf_commun import *
import pf_commun as C
from pf_machines import *
import pf_machines as PM
from pf_jeu import maillage_jeu, echange_cases, lentille_tournante
from mathutils import Vector

NOM = "ExtracteurLaser"
OUT = debut(sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/home/claude/m3d/machines/" + NOM)
PROXY = (0, 110, 0)                    # décalage du composant du maillage dans le Blueprint (Unreal)
P = C.body_parts
jeu = maillage_jeu("OilPump_static", groupe=P)
print("CASES", echange_cases(jeu, [("primaire", "secondaire")]))

# --- réservoirs -> cellules d'énergie : centres (±208, -433), rayon 136 (mesuré au lancer de rayons), corps z 450..880
for sx in (-1, 1):
    for z in (560, 680, 800):
        anneau_z(sx * 208, -433, z, 26, 134, 148, 40, "primaire")
        anneau_z(sx * 208, -433, z, 8, 147, 150, 40, "lumiere_vive")

# --- tête émettrice sur le haut de la tour (plateforme à z 1671, zone libre x ±175, y -300..-50)
ZT, HX, HY = 1671.0, 0.0, -175.0
box((150, 150, 20), (HX, HY, ZT + 8), "acier", 2)
cyl(55, 90, (HX, HY, ZT + 63), "secondaire", 2, verts=32)
for z in (ZT + 40, ZT + 85):
    cyl(58, 8, (HX, HY, z), "lumiere_vive", 0.5, verts=32)
lathe([(ZT + 108, 55), (ZT + 138, 38), (ZT + 154, 0.1)], 32, "chrome", axe="Z").location = (HX, HY, 0)
for k in range(4):
    a = math.pi / 4 + math.pi / 2 * k
    box((34, 6, 70), (HX + 70 * math.cos(a), HY + 70 * math.sin(a), ZT + 53), "acier", 1, rot=(0, 0, a))

# --- émetteurs sur le caillebotis (z 208, Blender y 450..500) visés sur la tête de puits
ZG = 208.0
CIBLE = Vector((0, 325, 330))
lentilles = []
for sx in (-1, 1):
    B = Vector((sx * 105, 480, ZG))
    box((70, 60, 14), (B.x, B.y, ZG + 7), "acier", 2)
    cyl(12, 120, (B.x, B.y, ZG + 70), "chrome", 1, verts=12)
    box((40, 40, 26), (B.x, B.y, ZG + 128), "primaire", 2)
    S = Vector((B.x, B.y, ZG + 140))
    d = (CIBLE - S).normalized()
    rot = Vector((0, 0, 1)).rotation_difference(d).to_euler()
    cyl(24, 74, S + d * 22, "secondaire", 2.5, rot=rot, verts=24)
    for k in range(3):
        cyl(28, 4, S + d * (4 + 13 * k), "acier", 0.5, rot=rot, verts=24)
    cyl(19, 14, S + d * 64, "primaire", 1.5, rot=rot, verts=24)
    cyl(9, 26, S - d * 20, "chrome", 1, rot=rot, verts=12)
    tube((B.x + sx * 22, B.y, ZG + 14), (B.x + sx * 22, B.y, ZG + 120), 5, "caoutchouc")
    tip = S + d * 77
    lentilles.append((tip, d))
    arc(tuple(tip + d * 8), tuple(CIBLE))

g = []
cyl(15, 6, (0, 0, 0), "chrome", 0.5, verts=24, group=g)
cyl(10, 7, (0, 0, 1), "lumiere_vive", 0.3, verts=24, group=g)
for k in range(3):
    a = 2 * math.pi * k / 3
    box((14, 4, 5), (12 * math.cos(a), 12 * math.sin(a), 1), "acier", 0.3, rot=(0, 0, a), group=g)
lentille_tournante("Helice1", g, lentilles, vitesse=1.2)

# pièces animées et effets : repère du Blueprint (décalage du composant ajouté)
for h in PM.HELICES:
    h["pos"] = [h["pos"][0] + PROXY[0], h["pos"][1] + PROXY[1], h["pos"][2] + PROXY[2]]
for e in PM.EFFETS:
    e["pos"] = [e["pos"][0] + PROXY[0], e["pos"][1] + PROXY[1], e["pos"][2] + PROXY[2]]
fiche_bp(OUT, NOM, "FGColoredInstanceMeshProxy (Static Mesh = SM_ExtracteurLaser, Location (0, 110, 0) gardée)", [], {}, None)
f = os.path.join(OUT, NOM + "_bp.json"); d_ = json.load(open(f, encoding="utf-8")); d_["proxy"] = list(PROXY)
json.dump(d_, open(f, "w", encoding="utf-8"), ensure_ascii=False, indent=1)

UCX = [((762, 1305, 54), (0, -50, 27)),                                         # socle
       ((742, 106, 273), (0, -656, 137)),                                        # groupe de sortie (raccord)
       ((290, 393, 343), (0, -512, 215)),                                        # pompe entre les réservoirs
       ((290, 290, 470), (-208, -433, 680)), ((290, 290, 470), (208, -433, 680)),   # cellules d'énergie
       ((394, 503, 1200), (4, 275, 900)),                                        # tour
       ((512, 967, 220), (0, 65, 1610)),                                         # haut de la tour
       ((150, 150, 160), (HX, HY, ZT + 80)),                                     # tête émettrice
       ((300, 125, 210), (0, 447, 105))]                                         # caillebotis de la tête de puits
finir("SM_" + NOM, P, UCX, OUT, [("vue_avant", (1600, -1900, 1500)), ("vue_puits", (-900, 1800, 1200))], cible=(0, 0, 700))
print("FINI")
