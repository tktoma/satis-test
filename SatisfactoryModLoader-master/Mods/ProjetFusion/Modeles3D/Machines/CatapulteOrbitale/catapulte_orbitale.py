"""Catapulte orbitale du Projet Fusion — v2 (2026-12-15), 24 × 24 m, 45 m : lanceur électromagnétique vertical dans une
tour en treillis (croisillons), anneaux d'accélération et blocs de bobines, bouche à anneau lumineux, ascenseur de
chargement des capsules, deux bancs de condensateurs à isolateurs, salle de contrôle avec antenne parabolique.
"""
import sys, os, math
ICI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(ICI, "..", "..", "commun"))
from pf_commun import *
import pf_commun as C
from pf_machines import *

NOM = "CatapulteOrbitale"
OUT = debut(sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/home/claude/m3d/machines/" + NOM)
P = C.body_parts
D = 1150
RAC = {"FGFactoryConnection": {"pos": [-1200, -300, 100], "yaw": 180}, "FGFactoryConnection1": {"pos": [-1200, 300, 100], "yaw": 180},
       "FGFactoryConnection2": {"pos": [1200, -300, 100], "yaw": 0}, "FGFactoryConnection3": {"pos": [1200, 300, 100], "yaw": 0},
       "FGPipeConnectionFactory": {"pos": [1200, 0, 175], "yaw": 0}, "FGPipeConnectionFactory1": {"pos": [1200, -700, 175], "yaw": 0},
       "FGPowerConnection": {"pos": [0, -1200, 300], "yaw": -90}}
PORT = ((0, D + 24, 150), 90)

pieds(D + 25, D + 25, pas=200)
Z0 = dalle(D + 35, D + 35)
raccords(NOM, RAC)
B = 480.0
# 22/12 (tktoma : détails sur le bloc uni) : étage technique ouvert
socle_ouvert(D, D, Z0, B, RAC, PORT, retrait=150, pas=330, graine=5)
box((2 * D + 10, 2 * D + 10, 16), (0, 0, B + 8), "acier", 4)
# culasse et tube de lancement
HT = 4400.0
VOYANTS = []
lathe([(B, 520), (B + 200, 420), (B + 300, 260)], 48, "gris", axe="Z", lisse=False)
# 17/12 (capture de tktoma : jour entre le haut de la culasse et le tube, on voyait dedans) : collerette qui ferme le haut
# de la culasse. Le tube est creux (Ø intérieur 3,6 m) : la capsule y monte et sort par la bouche.
anneau_z(0, 0, B + 300, 36, 210, 282, 48, "acier")
for k in range(16):
    a = 2 * math.pi * k / 16
    cyl(6, 6, (276 * math.cos(a), 276 * math.sin(a), B + 321), "chrome", 0, verts=8)
anneau_z(0, 0, (HT + B + 300) / 2, HT - B - 300, 180, 220, 40, "gris")
cyl(181, 6, (0, 0, B + 303), "acier", 0, verts=40)                                 # fond du tube (culasse)
for z in range(int(B + 500), int(HT - 150), 260):
    tore(250, 34, (0, 0, z), "primaire", segs=(40, 8))
    for k in range(4):
        a = math.pi / 2 * k + math.pi / 4
        box((80, 80, 120), (300 * math.cos(a), 300 * math.sin(a), z + 40), "secondaire", 3, rot=(0, 0, a))
        # voyant (17/12) : verre éteint dans le modèle ; le C++ allume au même endroit SM_<Nom>_Voyant quand la capsule passe
        cyl(17, 3, (341.5 * math.cos(a), 341.5 * math.sin(a), z + 40), "acier", 0, rot=(0, math.pi / 2, a), verts=16)
        cyl(12, 2, (343.5 * math.cos(a), 343.5 * math.sin(a), z + 40), "caoutchouc", 0, rot=(0, math.pi / 2, a), verts=16)
        VOYANTS.append(dict(pos=b2ue((343 * math.cos(a), 343 * math.sin(a), z + 40)), yaw=round(-math.degrees(a), 2)))
anneau_z(0, 0, HT - 40, 100, 190, 300, 40, "chrome")
# bouche (17/12) : iris de 12 lames qui la ferme (dessin de tktoma) ; les lames tournent sur leur axe et rentrent dans le
# boîtier (couronne + couvercle) pour laisser sortir la capsule. Anneau lumineux posé sur le couvercle.
anneau_z(0, 0, HT + 5, 50, 296, 335, 48, "acier")                                  # boîtier de l'iris
anneau_z(0, 0, HT + 35, 10, 196, 335, 48, "chrome")                                # couvercle
tore(201, 6, (0, 0, HT + 46), "lumiere", segs=(48, 6))
for k in range(24):
    a = 2 * math.pi * (k + 0.5) / 24
    cyl(5, 4, (318 * math.cos(a), 318 * math.sin(a), HT + 42), "acier", 0, verts=8)
# tour en treillis : 4 montants + croisillons
L4 = [(-480, -480), (480, -480), (480, 480), (-480, 480)]
TOPT = HT - 300
for x, y in L4:
    poutre((x, y, B + 16), (x * 0.55, y * 0.55, TOPT), 60, "acier", 2)
niv = [B + 16 + i * (TOPT - B - 16) / 6 for i in range(7)]
for i in range(6):
    za, zb = niv[i], niv[i + 1]
    fa = 1 - 0.45 * (za - B) / (TOPT - B); fb = 1 - 0.45 * (zb - B) / (TOPT - B)
    for (xa, ya), (xb, yb) in zip(L4, L4[1:] + L4[:1]):
        poutre((xa * fa, ya * fa, za), (xb * fb, yb * fb, zb), 26, "acier", 1)
        poutre((xb * fa, yb * fa, za), (xa * fb, ya * fb, zb), 26, "acier", 1)
        poutre((xa * fb, ya * fb, zb), (xb * fb, yb * fb, zb), 30, "primaire", 1)
    for x, y in L4:
        poutre((x * fb, y * fb, zb), (x * fb * 0.62, y * fb * 0.62, zb), 20, "acier", 1)
# ascenseur de chargement des capsules (côté -X)
for y in (-120, 120):
    box((30, 30, 2400), (-700, y, B + 1200), "acier", 2)
box((200, 300, 220), (-700, 0, B + 1300), "secondaire", 4)
box((150, 6, 80), (-599, 0, B + 1340), "lumiere", 1)
habille_boite((260, 360, 300), (-700, 0, B + 150), "-X", graine=5, clim=False)
box((60, 300, 40), (-700, 0, B + 2400), "acier", 2)                              # traverse en haut des rails (le tuyau partait du vide)
tuyauterie([(-672, 0, B + 2400), (-300, 0, B + 2400), (-240, 0, B + 2300)], 30, "gris")
# bancs de condensateurs (2)
for y in (-650, 650):
    box((900, 300, 300), (450, y, B + 150), "gris", 5)
    for k in range(5):
        isolateur((130 + k * 160, y, B + 300), 6, 26)
    for k in range(4):                                                             # arcs pendant la charge (17/12)
        arc((130 + k * 160 + 8, y, B + 404), (130 + (k + 1) * 160 - 8, y, B + 404), genre="arc_charge")
    for k in range(9):
        box((8, 306, 240), (50 + k * 100, y, B + 150), "acier", 0.5)
    # 22/12 : jeux de barres, câbles vers la culasse, coffret de raccordement
    tube((60, y, B + 406), (840, y, B + 406), 7, "chrome", 8, 0); s_ = 1 if y > 0 else -1
    for k in range(4): cable([(200 + k * 60, y - s_ * 150, B + 250), (200 + k * 55, y - s_ * 190, B + 150), (180 + k * 40, y - s_ * 250, B + 40), (170 + k * 30, y - s_ * 330 + 0, B + 60)], 9)
    box((900, 26, 14), (450, y - s_ * 176, B + 23), "gris", 1); habille_boite((150, 180, 190), (985, y, B + 111), "+X", graine=8 + s_, clim=False)
# salle de contrôle + antenne parabolique (côté prise, Blender +Y)
habille_boite((500, 300, 400), (-650, 850, B + 200), "+X", graine=6)
box((420, 8, 100), (-650, 699, B + 280), "lumiere", 1)
box((40, 40, 300), (-650, 900, B + 550), "acier", 2)
# antenne parabolique (17/12 : elle n'avait qu'une face, vers le bas ; vue d'en haut il ne restait que le rebord)
# 22/12 : la parabole suit le ciel (tourne lentement quand la machine travaille), inclinée sur sa monture
g = []
for prof_, cell_, inter_ in (([(0, 0.1), (40, 120), (70, 180), (75, 180)], "gris", False), ([(75, 176), (44, 116), (5, 0.1)], "gris", True), ([(75, 180), (75, 176)], "acier", False)):
    lathe(prof_, 28, cell_, axe="Z", lisse=cell_ == "gris", interieur=inter_, group=g)
tube((0, 0, 0), (0, 0, 200), 6, "chrome", group=g); cyl(16, 30, (0, 0, 205), "acier", 1, verts=14, group=g)
for k in range(3):
    a = 2 * math.pi * k / 3 + math.pi / 6; tube((172 * math.cos(a), 172 * math.sin(a), 72), (12 * math.cos(a), 12 * math.sin(a), 196), 3, "acier", verts=6, group=g)
for k in range(8): a = math.pi / 4 * k; tube((20 * math.cos(a), 20 * math.sin(a), 0), (176 * math.cos(a), 176 * math.sin(a), 66), 4, "acier", verts=6, group=g)
bpy.context.view_layer.update()
for o in g: o.matrix_world = Matrix.Translation((0, 0, 46)) @ Matrix.Rotation(math.radians(38), 4, "Y") @ o.matrix_world
box((60, 70, 60), (0, 0, 20), "secondaire", 3, group=g); [box((30, 12, 80), (0, s_ * 40, 40), "primaire", 2, group=g) for s_ in (-1, 1)]
rotor(g, (-650, 900, B + 700), "Z", vitesse=0.03); cyl(40, 16, (-650, 900, B + 692), "acier", 1, verts=20)
# 22/12 : plateforme de tir : garde-corps, caniveaux de flammes autour de la culasse, réservoirs d'eau de déluge, buses, vapeur au tir
rambarde([(-D + 8, -D + 8, B + 16), (D - 8, -D + 8, B + 16), (D - 8, D - 8, B + 16)], pas=230); rambarde([(-D + 8, -D + 8, B + 16), (-D + 8, 640, B + 16)], pas=230)
for k in range(12):
    a = math.pi / 6 * k + .26; box((150, 60, 8), (610 * math.cos(a), 610 * math.sin(a), B + 20), "caoutchouc", 0, rot=(0, 0, a))
    for j in range(5): box((8, 60, 6), ((550 + j * 30) * math.cos(a), (550 + j * 30) * math.sin(a), B + 25), "acier", 0, rot=(0, 0, a))
for y in (-960, -760):
    cyl(82, 330, (-900 + (y + 960) * .0, y, B + 200), "secondaire", 3, verts=24); lathe([(B + 365, 82), (B + 395, 60), (B + 410, .1)], 24, "secondaire", axe="Z").location = (-900, y, 0); cyl(90, 34, (-900, y, B + 33), "acier", 1, verts=24)
    for z in (B + 110, B + 290): cyl(86, 12, (-900, y, z), "primaire", 0, verts=24)
tuyauterie([(-900, -860, B + 60), (-700, -860, B + 60), (-700, -600, B + 60), (-430, -430, B + 60)], 20, "gris")
for k in range(4):
    a = math.pi / 2 * k + math.pi / 4; x, y = 500 * math.cos(a) * 1.05, 500 * math.sin(a) * 1.05
    effet("vapeur_tir", (x * 1.1, y * 1.1, B + 30), axe=(math.cos(a) * .5, math.sin(a) * .5, 1), echelle=2.6)
for sx in (-1, 1):
    lumiere((sx * (D + 2), 700, B - 60), 0 if sx > 0 else 180)
# 22/12 (deuxième revue) : dessus du socle : chariot de capsules sur rails, coffrets, dévidoirs, puis dalles, caillebotis, trappes, bande de danger
for y in (-70, 70): box((330, 10, 12), (-985, y, B + 22), "chrome", 0)
for k in range(6): box((16, 200, 6), (-1125 + k * 56, 0, B + 19), "acier", 0)
box((150, 170, 16), (-1010, 0, B + 42), "primaire", 0); [cyl(14, 12, (-1010 + a * 55, b * 70, B + 34), "acier", 0, rot=(math.pi / 2, 0, 0), verts=12) for a in (-1, 1) for b in (-1, 1)]
box((120, 24, 40), (-1010, 60, B + 70), "acier", 0); box((120, 24, 40), (-1010, -60, B + 70), "acier", 0)
for x, y, g_ in ((985, -150, 3), (985, 150, 4), (150, -985, 5), (420, -985, 6)): habille_boite((130, 90, 170), (x, y, B + 101), "-X" if x > 900 else "+Y", graine=g_, clim=False)
for x in (-420, -250):
    for s_ in (-1, 1): cyl(58, 8, (x, -985 + s_ * 34, B + 76), "primaire", 0, rot=(math.pi / 2, 0, 0), verts=20)
    cyl(38, 60, (x, -985, B + 76), "caoutchouc", 0, rot=(math.pi / 2, 0, 0), verts=18); box((100, 90, 10), (x, -985, B + 21), "acier", 0)
habille_dessus(D, D, B + 16, graine=21, pas=140, dens=.88)
embase_port(*PORT)
decal((190, 28), (D + 0.8, 150, B - 17), LOGO, "+X")
voyant("+X", -(D - 60), B - 64, D)

# ---- pièces animées du lancement (17/12) : capsule, parachute, voyant allumé, lame d'iris
g = []                                                                           # capsule (origine au centre)
sphere(100, (0, 0, 0), "gris", segs=(24, 12), group=g)
tore(101, 6, (0, 0, 0), "primaire", segs=(32, 6), group=g)
for k in range(6):
    a = 2 * math.pi * k / 6
    cyl(9, 6, (104 * math.cos(a), 104 * math.sin(a), 0), "lumiere", 0, rot=(0, math.pi / 2, a), verts=10, group=g)
cyl(70, 14, (0, 0, -94), "acier", 0, verts=24, group=g)                            # bouclier thermique
tore(14, 4, (0, 0, 106), "chrome", rot=(math.pi / 2, 0, 0), segs=(12, 4), group=g)  # anneau d'attache du parachute
RB = 100.0
ZCUL = B + 306 + 106                                                               # capsule au repos au fond du tube
maillage_anime("Capsule", g, copies=[Matrix.Translation((0, 0, ZCUL))])
g = []                                                                           # parachute (origine au centre de la capsule)
prof = [(950, 0.1), (942, 150), (910, 280), (848, 380), (770, 425)]
lathe(prof, 32, "primaire", axe="Z", lisse=True, group=g)
lathe([(z - 6, r - 6) for z, r in prof], 32, "primaire", axe="Z", lisse=True, interieur=True, group=g)
tore(424, 5, (0, 0, 767), "gris", segs=(32, 4), group=g)
tore(40, 5, (0, 0, 944), "gris", segs=(16, 4), group=g)
for k in range(16):
    a = 2 * math.pi * k / 16
    tube((418 * math.cos(a), 418 * math.sin(a), 764), (0, 0, 270), 1.5, "gris", verts=4, group=g)
tube((0, 0, 270), (0, 0, 110), 3, "gris", verts=6, group=g)
maillage_anime("Parachute", g)
g = []                                                                           # voyant allumé (disque le long de +X)
cyl(13, 4, (2, 0, 0), "lumiere", 0, rot=(0, math.pi / 2, 0), verts=16, group=g)
maillage_anime("Voyant", g)
# lame d'iris : 12 lames, pivot à r 223 ; fermées elles couvrent la bouche (Ø 3,9 m), ouvertes (+69,9°) elles sont toutes
# entre r 205 et 319, dans le boîtier (calcul du 17/12 : marge 11 cm, pas de recouvrement entre lames de même niveau).
PIV = (223.456 * math.cos(math.radians(29.760)), 223.456 * math.sin(math.radians(29.760)))
LAME = [(0.0, 0.0), (205.8, -5.7), (205.1, 18.1), PIV, (175.4, 107.9)]
OUVRE = 69.884
g = []
plaque([(x - PIV[0], y - PIV[1]) for x, y in LAME], 0, 1.5, "acier", group=g)
cyl(9, 4, (0, 0, 0.75), "chrome", 0, verts=10, group=g)                             # axe de la lame
copies, VOLETS = [], []
for k in range(12):
    th = 30.0 * k
    c, s_ = math.cos(math.radians(th)), math.sin(math.radians(th))
    p = (PIV[0] * c - PIV[1] * s_, PIV[0] * s_ + PIV[1] * c, HT + 12 + (3.0 if k % 2 else 0.0))
    copies.append(Matrix.Translation(p) @ Matrix.Rotation(math.radians(th), 4, "Z"))
    VOLETS.append(dict(pos=b2ue(p), yaw=round(-th, 2), ouvert=-OUVRE))
maillage_anime("Volet", g, copies=copies)
LANCEUR.update(capsule="SM_%s_Capsule" % NOM, parachute="SM_%s_Parachute" % NOM, voyant="SM_%s_Voyant" % NOM,
               volet="SM_%s_Volet" % NOM, culasse=b2ue((0, 0, ZCUL)), bouche_z=HT, vol_z=HT + 80000, para_z=HT + 30000,
               voyants=VOYANTS, par_niveau=4, volets=VOLETS)

CLEAR = [[-1200, -1200, 0], [1200, 1200, 4450]]
fiche_bp(OUT, NOM, "Cube", ["Cube1", "Sphere"], RAC, CLEAR, PORT)
finir("SM_" + NOM, P, [((2 * D, 2 * D, B - Z0 + 16), (0, 0, (B + Z0 + 16) / 2)), ((2 * D + 60, 2 * D + 60, Z0), (0, 0, Z0 / 2)),
                       ((1000, 1000, TOPT - B), (0, 0, (TOPT + B) / 2)), ((600, 600, HT - TOPT), (0, 0, (HT + TOPT) / 2))],
      OUT, [("vue_avant", (6500, -6000, 4500)), ("vue_bas", (2600, -2400, 1500))], cible=(0, 0, 1800), port=PORT)
print("FINI")
