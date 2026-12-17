"""Centrale à fusion du Projet Fusion — v3 (2026-12-17), 32 × 32 m, posée sur la dalle FICSIT (plus de socle plein de 3 m) :
tokamak (chambre torique sur un socle de cryostat, 16 bobines en D, anneaux poloïdaux, solénoïde central), trois injecteurs
de neutres entre les bobines, poste combustible (raccords d'entrée + extrudeuse de pastilles), échangeur thermique (port
thermique), poste électrique (prise), usine cryogénique d'hélium, anneau de passerelle, bâtiment de commande, mâts d'éclairage.

17/12 (tktoma : « le socle du bas fait moche, incohérences, jours, chevauchements ») :
- socle plein de 3 m supprimé : la machine est au niveau de la dalle ; les raccords s'appuient sur des bâtiments bas
  (poste combustible côté -X, poste électrique côté prise, échangeur côté port thermique) ;
- le tokamak garde sa place (hauteurs absolues), posé sur un socle de cryostat ;
- bobines posées sur le tore (il y avait 13 cm de jour) ;
- injecteurs à mi-chemin entre deux bobines (22,5°, 157,5°, 270°) et enfoncés dans le tore (plus de jour) ;
- hublots entre les bobines (ils traversaient les bobines) ; poteaux du tore hors de l'anneau poloïdal ;
- poteaux des injecteurs hors de la passerelle ; passerelle praticable (collisions) et cône de collision du tore
  qui ne bloque plus la passerelle ; échelle côté +X, depuis la dalle, contre le bord ;
- usine d'hélium : réservoirs écartés de la boîte froide (piquages), tuyau qui part du dessus de la boîte ;
- bâtiment de commande hors de la passerelle.
"""
import sys, os, math
ICI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(ICI, "..", "..", "commun"))
from pf_commun import *
import pf_commun as C
from pf_machines import *

NOM = "CentraleFusion"
OUT = debut(sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/home/claude/m3d/machines/" + NOM)
P = C.body_parts
D = 1550
RAC = {"FGFactoryConnection1": {"pos": [-1600, 600, 100], "yaw": 180},
       "FGFactoryConnection": {"pos": [-1600, 0, 100], "yaw": 180},
       "FGPipeConnectionFactory": {"pos": [-1600, -600, 175], "yaw": 180},
       "FGPowerConnection": {"pos": [0, -1600, 300], "yaw": -90}}
PORT = ((0, D + 24, 150), 90)

pieds(D + 25, D + 25, pas=200)
Z0 = dalle(D + 35, D + 35)
F = Z0                                    # sol = dessus de la dalle
raccords(NOM, RAC)
B0 = 300.0                                # ancien dessus du socle : repère des hauteurs du tokamak (inchangées)
ZT, RT, rt = 1000.0, 650.0, 290.0

BLOCS = []                                # (x0, x1, y0, y1, dessus) : bâtiments bas, pour poser les poteaux dessus


def batiment(x0, x1, y0, y1, h, cell="primaire", nervures=(), sans=()):
    """Bâtiment bas : caisse biseautée, plinthe d'acier en saillie, couvertine, nervures verticales en saillie.
    nervures = {face: [positions]} (face '+X', '-X', '+Y', '-Y'). Renvoie le dessus (z)."""
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
    box((x1 - x0, y1 - y0, h), (cx, cy, F + h / 2), cell, 5)
    box((x1 - x0 + 8, y1 - y0 + 8, 24), (cx, cy, F + 12), "acier", 2)                       # plinthe
    box((x1 - x0 + 14, y1 - y0 + 14, 14), (cx, cy, F + h + 7), "acier", 3)                  # couvertine
    for face, pos in dict(nervures).items():
        for t in pos:
            if face[1] == "X":
                x = x1 + 8 if face[0] == "+" else x0 - 8
                box((16, 24, h - 24), (x, t, F + 24 + (h - 24) / 2), "acier", 2)
            else:
                y = y1 + 8 if face[0] == "+" else y0 - 8
                box((24, 16, h - 24), (t, y, F + 24 + (h - 24) / 2), "acier", 2)
    BLOCS.append((x0, x1, y0, y1, F + h + 14))
    return F + h + 14


def appui(x, y, demi=20):
    """Hauteur sur laquelle pose un poteau en (x, y) : dessus du bâtiment qui le porte entièrement, sinon le sol.
    Un poteau à cheval sur un bord de bâtiment est une erreur de placement."""
    for x0, x1, y0, y1, z in BLOCS:
        dedans = x0 <= x - demi and x + demi <= x1 and y0 <= y - demi and y + demi <= y1
        touche = x0 - 6 < x + demi and x - demi < x1 + 6 and y0 - 6 < y + demi and y - demi < y1 + 6
        if dedans:
            return z
        if touche:
            print("POTEAU A CHEVAL", round(x), round(y))
    return F


# ---- bâtiments bas (avant les poteaux qui s'y posent)
# poste combustible (-X) : les 3 raccords d'entrée s'appuient sur sa face -X (x = -1550)
ZC = batiment(-1550, -1220, -800, 800, 420, nervures={"-X": [-780, -300, 300, 780], "+X": [-600, -200, 200, 600],
                                                      "+Y": [-1375], "-Y": [-1375]})
grille((-1219, -400, F + 230), 260, 200, "+X")
grille((-1219, 400, F + 230), 260, 200, "+X")
box((8, 300, 30), (-1216, 0, F + 360), "lumiere", 1)                                         # bandeau de service
# extrudeuse de pastilles sur le toit : fourreau, moteur, trémie, sortie vers le tore
XE, ZE = -1290.0, ZC + 70
for y in (-380, -80, 220):
    box((90, 30, 46), (XE, y, ZC + 23), "acier", 2)                                          # berceaux
cyl(46, 620, (XE, -70, ZE), "gris", 2, rot=(math.pi / 2, 0, 0), verts=24)                     # fourreau
for y in (-300, -60, 180):
    cyl(52, 14, (XE, y, ZE), "acier", 1, rot=(math.pi / 2, 0, 0), verts=24)                   # brides
box((120, 140, 130), (XE, 330, ZC + 65), "secondaire", 4)                                    # moteur
cyl(40, 20, (XE, 250, ZE), "acier", 1, rot=(math.pi / 2, 0, 0), verts=20)                     # accouplement
lathe([(ZE + 40, 22), (ZE + 120, 70), (ZE + 180, 80)], 20, "primaire", axe="Z").location = (XE, 60, 0)
lathe([(ZE + 180, 76), (ZE + 120, 66), (ZE + 44, 18)], 20, "caoutchouc", axe="Z", interieur=True).location = (XE, 60, 0)
lathe([(ZE + 180, 80), (ZE + 180, 76)], 20, "primaire", axe="Z", lisse=False).location = (XE, 60, 0)      # rebord
A_PAST = math.radians(204.9)                                                                 # entre les bobines (191,25° / 213,75°)
xp, yp = 925 * math.cos(A_PAST), 925 * math.sin(A_PAST)
tuyauterie([(XE, -380, ZE), (XE, -600, ZE), (XE, -600, ZT - 60), (xp, yp, ZT - 60)], 30, "gris")

# échangeur thermique (-Y) : le port thermique s'appuie sur sa face -Y (y = -1550)
ZX = batiment(-350, 350, -1550, -1270, 300, cell="secondaire", nervures={"-Y": [-300, -170, 170, 300], "+Y": [-150, 150],
                                                                        "+X": [-1410], "-X": [-1410]})
for sx in (-1, 1):                                                                           # deux colonnes d'échange
    x = sx * 230
    cyl(70, 380, (x, -1420, ZX + 190), "gris", 0, verts=28)
    lathe([(ZX + 380, 70), (ZX + 420, 52), (ZX + 440, 0.1)], 28, "gris", axe="Z").location = (x, -1420, 0)
    for z in (ZX + 60, ZX + 320):
        cyl(74, 16, (x, -1420, z), "acier", 1, verts=28)
tuyauterie([(-230, -1360, ZX + 280), (-230, -1300, ZX + 280), (-230, -1300, ZX + 380), (230, -1300, ZX + 380),
            (230, -1300, ZX + 280), (230, -1360, ZX + 280)], 12, "chrome")                   # liaison entre les colonnes
for sx in (-1, 1):                                                                           # boucle de refroidissement vers le cryostat
    x = sx * 300
    ybord = -math.sqrt(900 ** 2 - x ** 2)
    tube((x, -1270, F + 160), (x, ybord + 10, F + 160), 16, "chrome", verts=16)
    for y in (-1266, ybord - 8):
        cyl(22, 10, (x, y, F + 160), "acier", 0.5, rot=(math.pi / 2, 0, 0), verts=16)
    box((50, 40, F + 160 - 16 - F), (x, (ybord - 1270) / 2, F + (160 - 16) / 2), "acier", 1)  # selle sous le tuyau

# poste électrique (+Y, prise) : transformateur, ailettes, traversées
ZE2 = batiment(-400, 150, 1250, 1550, 400, cell="gris", nervures={"-Y": [-300, 50]})
for sx, x in ((-1, -400), (1, 150)):
    for k in range(7):
        box((60, 10, 300), (x + sx * 30, 1290 + k * 36, F + 200), "acier", 0.5)               # ailettes de radiateur
    box((60, 260, 16), (x + sx * 30, 1400, F + 358), "acier", 1)
for x in (-280, -125, 30):
    cyl(30, 20, (x, 1430, ZE2 + 10), "acier", 1, verts=16)
    isolateur((x, 1430, ZE2 + 20), 6, 24)
box((380, 50, 30), (-125, 1430, ZE2 + 136), "chrome", 1)                                     # barre de liaison
box((60, 350, 30), (-50, 1075, F + 15), "acier", 2)                                         # caniveau de câbles vers le cryostat

# usine cryogénique d'hélium (+X, -Y) : boîte froide, 3 réservoirs piqués dessus, tuyau vers le tore
ZH = batiment(780, 1380, -1280, -1000, 500, cell="gris", nervures={"+Y": [900, 1080, 1260]})
for k, x in enumerate((1300, 1060, 820)):
    y = -1430
    cyl(110, 600, (x, y, F + 300), "secondaire", 0, verts=28)
    lathe([(F + 600, 110), (F + 660, 60), (F + 680, 0.1)], 28, "secondaire", axe="Z").location = (x, y, 0)
    cyl(114, 20, (x, y, F + 520), "primaire", 1, verts=28)
    cyl(114, 20, (x, y, F + 80), "primaire", 1, verts=28)
    tube((x, y + 100, F + 420), (x, -1272, F + 420), 14, "chrome", verts=12)                 # piquage vers la boîte
    cyl(22, 8, (x, -1284, F + 420), "acier", 0.5, rot=(math.pi / 2, 0, 0), verts=12)
A_HE = math.atan2(-1140, 1080)
xh, yh = 925 * math.cos(A_HE), 925 * math.sin(A_HE)
cyl(40, 20, (1080, -1140, ZH + 10), "acier", 1, verts=16)
tuyauterie([(1080, -1140, ZH), (1080, -1140, ZT - 60), (xh, yh, ZT - 60)], 22, "chrome")

# bâtiment de commande (+Y, +X) : hors de la passerelle
ZB = batiment(250, 1150, 1150, 1550, 600, nervures={"-Y": [250 + 15, 1150 - 15], "+X": [1350]})
box((800, 8, 140), (700, 1147, F + 420), "lumiere", 1)
box((220, 10, 260), (1000, 1146, F + 130), "gris", 2)                                       # porte
for x in (450, 900):
    cyl(30, 200, (x, 1400, ZB + 100), "gris", 1, verts=16)

# ---- tokamak : socle de cryostat, chambre torique, bobines
lathe([(F, 940), (F + 40, 900), (F + 380, 900), (F + 420, 860), (F + 420, 190)], 56, "gris", axe="Z", lisse=False)
for k in range(16):                                                                          # nervures du cryostat (entre les bobines)
    a = 2 * math.pi * k / 16 + math.pi / 16
    box((24, 30, 340), (910 * math.cos(a), 910 * math.sin(a), F + 40 + 170), "acier", 2, rot=(0, 0, a))
tore(905, 10, (0, 0, F + 380), "primaire", segs=(56, 6))
ZP = ZT - math.sqrt(rt ** 2 - (560 - RT) ** 2)                                               # dessous du tore à r = 560
for k in range(8):                                                                           # poteaux du tore, à l'intérieur de l'anneau poloïdal
    a = 2 * math.pi * k / 8
    box((80, 80, ZP + 20 - (F + 420)), (560 * math.cos(a), 560 * math.sin(a), (ZP + 20 + F + 420) / 2), "acier", 3, rot=(0, 0, a))
tore(RT, rt, (0, 0, ZT), "secondaire", segs=(64, 24))
for k in range(16):
    a = 2 * math.pi * k / 16 + math.pi / 16
    tore(rt + 36, 42, (RT * math.cos(a), RT * math.sin(a), ZT), "primaire", rot=(math.pi / 2, 0, a), segs=(28, 8))   # posée sur le tore (17/12 : jour de 13 cm)
    box((60, 60, 120), ((RT + rt + 55) * math.cos(a), (RT + rt + 55) * math.sin(a), ZT), "acier", 2, rot=(0, 0, a))
for z, r in ((ZT + rt + 90, RT + 40), (ZT - rt - 90, RT + 40)):                              # anneaux poloïdaux
    tore(r, 34, (0, 0, z), "primaire", segs=(64, 8))
HUBLOTS = (0, 67.5, 112.5, 180, 225, 292.5)
for deg in HUBLOTS:                                                                          # hublots, entre les bobines
    a = math.radians(deg)
    cyl(50, 30, ((RT + rt - 10) * math.cos(a), (RT + rt - 10) * math.sin(a), ZT + 40), "lumiere", 1, rot=(0, math.pi / 2, a), verts=16)
# solénoïde central (hauteurs d'origine)
cyl(200, 1500, (0, 0, B0 + 750), "gris", 0, verts=40)
for z in range(int(B0 + 250), int(B0 + 1450), 140):
    cyl(208, 26, (0, 0, z), "acier", 1, verts=40)
lathe([(B0 + 1500, 200), (B0 + 1560, 140), (B0 + 1600, 40), (B0 + 1604, 0.1)], 40, "chrome", axe="Z")
cyl(50, 80, (0, 0, B0 + 1640), "lumiere", 1, verts=16)

# ---- trois injecteurs de neutres, à mi-chemin entre deux bobines, conduit enfoncé dans le tore
R0, R1 = 880.0, 1310.0                    # conduit (dans le tore → source d'ions)
RS = 1400.0                               # centre de la source d'ions
INJ = []
for deg in (22.5, 157.5, 270.0):
    a = math.radians(deg); c, s = math.cos(a), math.sin(a)
    box((R1 - R0, 260, 260), ((R0 + R1) / 2 * c, (R0 + R1) / 2 * s, ZT), "secondaire", 6, rot=(0, 0, a))
    box((180, 320, 320), (RS * c, RS * s, ZT), "primaire", 6, rot=(0, 0, a))
    box((40, 200, 20), (1115 * c, 1115 * s, ZT + 140), "lumiere", 1, rot=(0, 0, a))
    for rr, ztop in ((1230, ZT - 130), (RS, ZT - 160)):                                     # poteaux hors de la passerelle (r > 1170)
        for sgn in (-1, 1):
            x, y = rr * c + sgn * 100 * -s, rr * s + sgn * 100 * c
            poutre((x, y, appui(x, y)), (x, y, ztop), 40, "acier")
    INJ.append(a)

# ---- anneau de passerelle autour du tore (6 m), praticable
ZW, RW0, RW1 = ZT - 400, 1000.0, 1150.0
anneau_z(0, 0, ZW, 10, RW0, RW1, 56, "acier")
rambarde([((RW1 - 5) * math.cos(2 * math.pi * k / 32), (RW1 - 5) * math.sin(2 * math.pi * k / 32), ZW + 5) for k in range(33)], pas=250)
rambarde([((RW0 + 5) * math.cos(2 * math.pi * k / 32), (RW0 + 5) * math.sin(2 * math.pi * k / 32), ZW + 5) for k in range(33)], pas=250)
for k in range(8):
    a = 2 * math.pi * k / 8 + 0.2
    x, y = (RW0 + RW1) / 2 * math.cos(a), (RW0 + RW1) / 2 * math.sin(a)
    box((40, 40, ZW - 5 - F), (x, y, (ZW - 5 + F) / 2), "acier", 2)
for k in range(32):
    a0, a1 = 2 * math.pi * k / 32, 2 * math.pi * (k + 1) / 32
    col_convexe([(r * math.cos(a), r * math.sin(a), z) for r in (RW0, RW1) for a in (a0, a1) for z in (ZW - 5, ZW + 5)])
echelle(RW1 + 2, 0, F, ZW, 0)                                                              # contre le bord (sommet du polygone)

# ---- mâts d'éclairage aux coins
for sx in (-1, 1):
    for sy in (-1, 1):
        x, y = sx * (D - 80), sy * (D - 80)
        box((30, 30, 900), (x, y, F + 450), "acier", 2)
        box((60, 60, 12), (x, y, F + 6), "acier", 1)
        lumiere((x, y, F + 900), math.degrees(math.atan2(-y, -x)))
embase_port(*PORT)

# ---- collisions (en plus des garde-corps et de la passerelle)
for x0, x1, y0, y1, z in BLOCS:
    col_boite((x1 - x0 + 14, y1 - y0 + 14, z - F), ((x0 + x1) / 2, (y0 + y1) / 2, (z + F) / 2))
col_tronc(0, 0, F, 940, F + 420, 900, 24)                                                    # cryostat
col_convexe([(r * math.cos(2 * math.pi * k / 24), r * math.sin(2 * math.pi * k / 24), z)      # tore + bobines (cône qui
             for z, r in ((ZT - 360, 800), (ZT, 1040), (ZT + 360, 800)) for k in range(24)])  # laisse passer sur la passerelle)
for a in INJ:
    col_boite((RS + 90 - R0, 320, 320), ((R0 + RS + 90) / 2 * math.cos(a), (R0 + RS + 90) / 2 * math.sin(a), ZT), a)
for x in (1300, 1060, 820):
    col_tronc(x, -1430, F, 112, F + 680, 112, 12)
for sx in (-1, 1):
    col_tronc(sx * 230, -1420, ZX, 72, ZX + 440, 72, 12)

# ---- chenillard (17/12, tktoma : « animation qui fait le tour quand la machine produit de l'électricité ») : une vague de
# lumière tourne autour du tore ; plaques blanches sur la face extérieure des 16 sabots de bobine, hublots rouges.
g = []
box((2, 44, 100), (1.2, 0, 0), "lumiere_vive", 0, group=g)                                   # plaque le long de +X
maillage_anime("Plaque", g)
g = []
cyl(49, 1.5, (1.05, 0, 0), "lumiere", 0, rot=(0, math.pi / 2, 0), verts=24, group=g)         # disque le long de +X
maillage_anime("Hublot", g)
LUM = []
for k in range(16):
    deg = 22.5 * k + 11.25
    a = math.radians(deg); r = RT + rt + 55 + 30                                             # face extérieure du sabot
    LUM.append(dict(mesh="SM_%s_Plaque" % NOM, pos=b2ue((r * math.cos(a), r * math.sin(a), ZT)), yaw=round(-deg, 2),
                    angle=round(-deg, 2), couleur=[1.0, 1.0, 1.0], base=0.1))
for deg in HUBLOTS:
    a = math.radians(deg); r = RT + rt - 10 + 15                                             # face extérieure du hublot
    LUM.append(dict(mesh="SM_%s_Hublot" % NOM, pos=b2ue((r * math.cos(a), r * math.sin(a), ZT + 40)), yaw=round(-deg, 2),
                    angle=round(-deg, 2), couleur=[1.0, 0.04, 0.02], base=0.3))
CHENILLARD.update(lumieres=LUM, vitesse=0.35, queue=140.0)

CLEAR = [[-1600, -1600, 0], [1600, 1600, 2000]]
fiche_bp(OUT, NOM, "Cylinder", [], RAC, CLEAR, PORT)
finir("SM_" + NOM, P, [((2 * D + 60, 2 * D + 60, Z0), (0, 0, Z0 / 2)), ((420, 420, 1600), (0, 0, B0 + 800))],
      OUT, [("vue_avant", (4600, -4200, 3400)), ("vue_arriere", (-4300, 4500, 3200)), ("vue_entree", (-4600, -2600, 1500))], cible=(0, 0, 700), port=PORT)
print("FINI")
