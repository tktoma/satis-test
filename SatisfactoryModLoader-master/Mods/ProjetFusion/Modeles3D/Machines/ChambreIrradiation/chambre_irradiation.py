"""Chambre d'irradiation du Projet Fusion (2026-12-15) : bloc de blindage (béton gris, cadre acier), voûte de la
chambre, hublot, pinces de manutention et cheminées de refroidissement. Raccords du BP : tapis d'entrée -X (y ±200),
tapis de sortie (400,200,100), tuyau de sortie (400,0,175), prise (0,-400,300). Port thermique face +Y Unreal (0,374,150).
"""
import sys, os, math
ICI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(ICI, "..", "..", "commun"))
from pf_commun import *
import pf_commun as C
from pf_machines import *

NOM = "ChambreIrradiation"
OUT = debut(sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/home/claude/m3d/machines/" + NOM)
P = C.body_parts
PORT = ((0, 374, 150), 90)

pieds(375, 375)
Z0 = dalle(385, 385)
raccords(NOM)
# bloc de blindage (x ±350, y ±350, z 45..420)
TOP = 420.0
box((700, 700, TOP - Z0), (0, 0, (TOP + Z0) / 2), "gris", 5)
for sx in (-1, 1):
    for sy in (-1, 1):
        box((36, 36, TOP - Z0 + 10), (sx * 348, sy * 348, (TOP + Z0) / 2), "primaire", 2)
for z in (Z0 + 12, TOP - 8, 250):
    for s in (-1, 1):
        box((714, 20, 22), (0, s * 352, z), "primaire", 2)
        box((20, 714, 22), (s * 352, 0, z), "primaire", 2)
# voûte de la chambre (secondaire) le long de X, embouts acier
demi_cyl(230, 520, (0, 0, TOP), "secondaire", axe="X", verts=40)
for x in (-260, 260):
    cyl(240, 20, (x, 0, TOP), "acier", 2, rot=(0, math.pi / 2, 0), verts=40)
for x in (-130, 0, 130):
    cyl(236, 12, (x, 0, TOP), "acier", 1, rot=(0, math.pi / 2, 0), verts=40)
# hublot (lumière verdâtre = case lumière) sur la face Blender +Y... côté -Y Blender (= +Y Unreal) occupé par le port :
# hublot sur la voûte, côté Blender +Y
box((120, 30, 70), (0, 205, TOP + 80), "acier", 3, rot=(-0.6, 0, 0))
box((90, 10, 45), (0, 215, TOP + 92), "lumiere", 1, rot=(-0.6, 0, 0))
# cheminées de refroidissement sur la voûte
for x in (-160, 160):
    cyl(40, 120, (x, 0, TOP + 260), "gris", 2, verts=20)
    cyl(46, 12, (x, 0, TOP + 322), "chrome", 1, verts=20)
    cyl(42, 10, (x, 0, TOP + 200), "primaire", 1, verts=20)
# bras de manutention au-dessus de l'entrée -X
box((40, 40, 160), (-300, -200, TOP + 80), "primaire", 2)
box((180, 30, 30), (-230, -200, TOP + 150), "primaire", 2)
cyl(18, 60, (-150, -200, TOP + 120), "chrome", 1, verts=12)
# panneau « attention » et décalques
box((8, 90, 80), (354, -150, 300), "primaire", 2)
decal_tri(70, (358.5, -150, 300), "attention", "+X")
decal((160, 18), (0, 351.6, 330), LOGO, "+Y")
lumiere((-352, 0, 330), 180)
embase_port(*PORT)

finir("SM_" + NOM, P, [((700, 700, TOP - Z0), (0, 0, (TOP + Z0) / 2)), ((760, 760, Z0), (0, 0, Z0 / 2)),
                       ((540, 470, 240), (0, 0, TOP + 115)), ((420, 100, 140), (0, 0, TOP + 270))],
      OUT, [("vue_avant", (1300, -1100, 1000)), ("vue_arriere", (-1200, 1200, 950))], cible=(0, 0, 330), port=PORT)
print("FINI")
