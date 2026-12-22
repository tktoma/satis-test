"""Cheminée de dégazage du Projet Fusion — v2 (2026-12-15) : torchère de 24 m sur 8 × 8 m : ballon séparateur,
bâtiment de vannes, fût effilé avec ligne d'injection de vapeur, deux plateformes, échelle, tête de torchère
avec brûleurs pilotes et anneau incandescent, feux de balisage.
"""
import sys, os, math
ICI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(ICI, "..", "..", "commun"))
from pf_commun import *
import pf_commun as C
from pf_machines import *

NOM = "Cheminee"
OUT = debut(sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/home/claude/m3d/machines/" + NOM)
P = C.body_parts
D = 350
RAC = {"FGPipeConnectionFactory": {"pos": [-400, 0, 175], "yaw": 180},
       "FGPipeConnectionFactory1": {"pos": [400, 0, 175], "yaw": 0},
       "FGPowerConnection": {"pos": [0, -400, 300], "yaw": -90}}

PLEINS = []

pieds(D + 25, D + 25, pas=130)
Z0 = dalle(D + 35, D + 35)
raccords(NOM, RAC)
H1 = 300.0
# 22/12 : étage technique ouvert à la place du bloc uni
socle_ouvert(D, D, Z0, H1, RAC, None, retrait=70, pas=230, graine=6, pleins=PLEINS)
box((2 * D + 10, 2 * D + 10, 12), (0, 0, H1 + 6), "acier", 3)
# ballon séparateur (côté +Y Blender... = -Y Unreal, avec la prise) et vannes
cyl(150, 420, (-160, 180, H1 + 210), "secondaire", 3, verts=32)
lathe([(H1 + 420, 150), (H1 + 470, 100), (H1 + 490, 0.1)], 32, "secondaire", axe="Z").location = (-160, 180, 0)
for z in (H1 + 80, H1 + 340):
    cyl(156, 14, (-160, 180, z), "primaire", 1, verts=32)
box((10, 14, 300), (-160 + 150, 180, H1 + 210), "lumiere", 0.5)
tuyauterie([(-12, 200, H1 + 34), (275, 200, H1 + 34), (275, 50, H1 + 34), (125, 50, H1 + 34)], 14, "gris")   # conduite des vannes (ballon -> fût)
for x in (120, 230):
    cyl(30, 70, (x, 200, H1 + 40), "gris", 1, verts=16)                      # corps de vanne sur la conduite
    cyl(16, 30, (x, 200, H1 + 88), "acier", 1, verts=12)                     # chapeau
    cyl(6, 40, (x, 200, H1 + 118), "chrome", 0.3, verts=8)                   # tige jusqu'au volant
    cyl(46, 8, (x, 200, H1 + 108), "primaire", 1, verts=16)                  # volant posé sur la tige
    for k in range(3):
        a = 2 * math.pi * k / 3
        poutre((x, 200, H1 + 108), (x + 42 * math.cos(a), 200 + 42 * math.sin(a), H1 + 108), 4, "primaire", 0.3)
tuyauterie([(-160, 180, H1 + 470), (-160, 180, H1 + 560), (60, 60, H1 + 560)], 40, "gris")
cyl(52, 12, (-160, 180, H1 + 486), "acier", 1, verts=24)                    # bride sur le dôme
# fût effilé
HT = 2300.0
lathe([(H1, 170), (H1 + 80, 140), (HT - 100, 95), (HT, 95)], 32, "gris", axe="Z")
Rz = lambda z: 140 + (95 - 140) * (z - H1 - 80) / (HT - 100 - H1 - 80)
for z in range(int(H1 + 300), int(HT - 300), 250):
    cyl(Rz(z) + 4, 12, (0, 0, z), "acier", 1, verts=32)
for z in (HT - 260, HT - 160):
    cyl(Rz(z) + 3, 50, (0, 0, z), "primaire", 1, verts=32)
# injection de vapeur : sort du toit du socle (bride), longe le fût et rentre dans la tête par un coude
tube((Rz(500) + 20, -40, H1 + 12), (Rz(HT - 200) + 20, -40, HT - 120), 12, "chrome")
cyl(20, 10, (Rz(500) + 20, -40, H1 + 17), "acier", 1, verts=16)
tuyauterie([(Rz(HT - 200) + 20, -40, HT - 120), (Rz(HT - 200) + 20, -40, HT - 60), (Rz(HT - 60) - 20, -40, HT - 60)], 12, "chrome")
for z in range(int(H1 + 300), int(HT - 200), 400):
    poutre((Rz(z) + 20, -40, z), (Rz(z) - 4, -40, z), 8, "acier")
# tête de torchère : brûleurs pilotes, pare-vent, anneau incandescent
lathe([(HT, 95), (HT + 30, 120), (HT + 90, 120), (HT + 100, 105)], 32, "chrome", axe="Z", lisse=False)
lathe([(HT + 100, 105), (HT + 20, 105)], 32, "caoutchouc", axe="Z", interieur=True)
cyl(105, 3, (0, 0, HT + 30), "caoutchouc", 0, verts=32)
anneau_z(0, 0, HT + 95, 10, 90, 104, 32, "lumiere")
effet("flamme", (0, 0, HT + 100), echelle=1.5)         # flamme de torchère quand du gaz est relâché
effet("fumee_torchere", (0, 0, HT + 250), echelle=1.0)
for k in range(3):                                                           # brûleurs pilotes : partent de la plateforme
    a = 2 * math.pi * k / 3 + math.pi / 3
    tube((140 * math.cos(a), 140 * math.sin(a), HT - 220), (112 * math.cos(a), 112 * math.sin(a), HT + 110), 7, "acier")
    cyl(10, 14, (112 * math.cos(a), 112 * math.sin(a), HT + 115), "lumiere", 0.5, verts=8)
# plateformes à 12 m et 21 m : 1,6 m de large (passage d'un joueur), trappe pour l'échelle côté -X, garde-corps ouvert
XL = -Rz(800) - 40                                                           # échelle contre le fût, côté -X
for zp in (1200, HT - 220):
    r0 = Rz(zp)
    plateforme_ronde(0, 0, zp, r0 - 2, r0 + 160, 8, "acier", trappes=[((XL - 95, XL + 8), (-48, 48))], cotes=36, secteurs=14)
    rr = r0 + 156
    g = math.radians(13)                                                     # ouverture de 2 × 13° au-dessus de l'échelle
    rambarde([(rr * math.cos(math.pi + g + (2 * math.pi - 2 * g) * k / 12), rr * math.sin(math.pi + g + (2 * math.pi - 2 * g) * k / 12), zp)
              for k in range(13)], pas=200)
    for k in range(6):                                                       # consoles sous la plateforme
        a = 2 * math.pi * k / 6 + math.pi / 6
        poutre((Rz(zp - 160) * math.cos(a), Rz(zp - 160) * math.sin(a), zp - 160), ((r0 + 150) * math.cos(a), (r0 + 150) * math.sin(a), zp - 8), 10, "acier")
    for k in (5, 19):                                                        # feux de balisage sur deux poteaux du garde-corps
        a = math.pi + g + (2 * math.pi - 2 * g) * k / 24
        cyl(9, 14, (rr * math.cos(a), rr * math.sin(a), zp + 107), "lumiere", 0.5, verts=10)
echelle(XL, 0, H1 + 12, HT - 220, 0)
for z in range(int(H1 + 250), int(HT - 300), 300):                           # pattes de fixation de l'échelle au fût
    for s in (-1, 1):
        poutre((XL, s * 28, z), (-Rz(z) + 6, s * 28, z), 5, "acier", 0.5)
# 22/12 : suie en haut du conduit (manchons sombres de plus en plus serrés vers la tête), coulures
for k, z in enumerate((HT - 330, HT - 300, HT - 215, HT - 110, HT - 70, HT - 35)): cyl(Rz(z) + 1.5, 10 + k * 5, (0, 0, z), "caoutchouc", 0, verts=32)
import random
random.seed(3)
for k in range(22):
    a = random.uniform(0, 2 * math.pi); L_ = random.uniform(60, 260); z = HT - 120 - L_ / 2 - random.uniform(0, 40); box((3, random.uniform(6, 16), L_), ((Rz(z) + 1) * math.cos(a), (Rz(z) + 1) * math.sin(a), z), "caoutchouc", 0, rot=(0, 0, a))
# feux rouges d'obstacle qui clignotent en alternance quand elle relâche du gaz (chenillard à deux lampes)
g = []; sphere(15, (0, 0, 0), "lumiere_vive", segs=(12, 6), group=g); maillage_anime("Feu", g)
CHENILLARD.update(lumieres=[dict(mesh="SM_%s_Feu" % NOM, pos=b2ue((0, s_ * 114, HT + 122)), yaw=0, angle=90.0 * (1 + s_) , couleur=[1.0, 0.03, 0.01], base=0.05) for s_ in (-1, 1)], vitesse=0.6, queue=150.0)
for k in (1, -1):                                                            # feux de la tête, posés sur le rebord
    cyl(9, 14, (0, k * 114, HT + 107), "lumiere", 0.5, verts=10)
lumiere((D + 2, 250, H1 - 40), 0)
# 22/12 (deuxième revue) : le dessus du socle était une plaque noire vide : armoire de contrôle d'allumage, bouteilles de propane des
# pilotes et leur ligne jusqu'au fût, chemin de câbles, puis dalles, caillebotis, trappes et bande de danger
habille_boite((110, 80, 150), (255, -255, H1 + 87), "-X", graine=4, clim=False)
box((130, 60, 10), (-250, -270, H1 + 17), "acier", 0)
for k in range(3):
    cyl(17, 96, (-290 + k * 40, -270, H1 + 70), "primaire" if k != 1 else "gris", 0, verts=14); lathe([(H1 + 118, 17), (H1 + 126, 8), (H1 + 136, .1)], 14, "acier", axe="Z").location = (-290 + k * 40, -270, 0)
box((130, 5, 8), (-250, -252, H1 + 88), "acier", 0)
tuyauterie([(-250, -270, H1 + 134), (-250, -270, H1 + 150), (-120, -270, H1 + 150), (-120, -270, H1 + 22), (-120, -130, H1 + 22)], 5, "chrome", verts=8)
for y in (-215, -200, -185): tube((60, y, H1 + 17), (200, y, H1 + 17), 4, "caoutchouc", 6)
for x in (80, 130, 180): box((6, 52, 9), (x, -200, H1 + 16.5), "gris", 0)
habille_dessus(D, D, H1 + 12, graine=11, pas=80, dens=.9)
decal((150, 24), (D + 0.8, -150, H1 - 17), LOGO, "+X")
voyant("+X", -(D - 45), H1 - 64, D)

# collision du fût au plus près (les coins d'une boîte mangeaient le passage des plateformes)
col_tronc(0, 0, H1, 170, H1 + 80, 140)
col_tronc(0, 0, H1 + 80, 140, HT - 100, 95)
col_tronc(0, 0, HT - 100, 95, HT + 100, 120)
CLEAR = [[-400, -400, 0], [400, 400, 2420]]
fiche_bp(OUT, NOM, "Cylinder", [], RAC, CLEAR)
finir("SM_" + NOM, P, [((2 * D, 2 * D, H1 - Z0 + 12), (0, 0, (H1 + Z0 + 12) / 2)), ((2 * D + 60, 2 * D + 60, Z0), (0, 0, Z0 / 2)),
                       ((320, 320, 500), (-160, -180 * -1, H1 + 250))],
      OUT, [("vue_avant", (2600, -2400, 2000)), ("vue_haut", (700, -650, 2500))], cible=(0, 0, 1100))
print("FINI")
