"""Machine de tri du Projet Fusion — v2 (2026-12-15), 16 × 16 m : cascade de 12 centrifugeuses sous un portique
(enrichissement), trois colonnes de distillation à plateaux (une par sortie), rebouilleurs, condenseur, rack de tuyaux,
salle de contrôle vitrée. Raccords déplacés ; port thermique face +Y Unreal.
2026-12-21 : les 12 centrifugeuses tournent quand la machine produit (un seul maillage animé, SM_MachineTri_Helice1, posé
12 fois) ; la zone vide entre la cascade et les colonnes est remplie par la suite logique du procédé : ballon tampon
(reçoit les 3 collecteurs de la cascade) → 2 compresseurs sur châssis (moteur + corps) → échangeur de pré-refroidissement
→ alimentation de la colonne du milieu, + console de graissage.
"""
import sys, os, math
ICI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(ICI, "..", "..", "commun"))
from pf_commun import *
import pf_commun as C
from pf_machines import *

NOM = "MachineTri"
OUT = debut(sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/home/claude/m3d/machines/" + NOM)
P = C.body_parts
D = 750
RAC = {"FGPipeConnectionFactory": {"pos": [-800, 0, 175], "yaw": 180},
       "FGFactoryConnection": {"pos": [-800, -400, 100], "yaw": 180},
       "FGPowerConnection": {"pos": [0, -800, 300], "yaw": -90},
       "FGPipeConnectionFactory1": {"pos": [800, -400, 175], "yaw": 0},
       "FGPipeConnectionFactory2": {"pos": [800, 0, 175], "yaw": 0},
       "FGPipeConnectionFactory3": {"pos": [800, 400, 175], "yaw": 0}}
PORT = ((0, D + 24, 150), 90)

pieds(D + 25, D + 25, pas=150)
Z0 = dalle(D + 35, D + 35)
raccords(NOM, RAC)
H1 = 360.0
# 22/12 : étage technique ouvert à la place du bloc uni
socle_ouvert(D, D, Z0, H1, RAC, PORT, retrait=110, pas=280, graine=7)
box((2 * D + 10, 2 * D + 10, 14), (0, 0, H1 + 7), "acier", 3)
# ---- cascade de centrifugeuses (moitié -X) sous portique
# bol tournant (21/12 : « anim qui fait tourner les tubes ») : virole chrome + 2 bandes sombres verticales et une frette
# orange pour qu'on voie la rotation ; socle et chapeau fixes. Un seul maillage, posé 12 fois (entrées de la fiche).
g = []
cyl(34, 382, (0, 0, 0), "chrome", 1.5, verts=20, group=g)
for k in range(2):
    a = math.pi * k
    box((5, 10, 340), (34 * math.cos(a), 34 * math.sin(a), 0), "secondaire", 0.5, rot=(0, 0, a), group=g)
cyl(36, 16, (0, 0, 60), "primaire", 1, verts=20, group=g)
BOL = None
for i in range(4):
    for j in range(3):
        x, y = -620 + i * 130, -260 + j * 260
        loc = (x, y, H1 + 46 + 191)                                                # entre le socle (H1+45) et le chapeau (H1+430)
        if BOL is None:
            BOL = rotor(g, loc, "Z", vitesse=1.5)
        else:
            c = BOL.copy(); bpy.context.scene.collection.objects.link(c)
            M = Matrix.Translation(loc)
            c.matrix_world = M
            HELICES.append(dict(obj=c, M=M, nom=HELICES[0]["nom"], pos=b2ue(loc), axe=[0.0, 0.0, 1.0], vitesse=1.5))
        cyl(40, 30, (x, y, H1 + 30), "gris", 1, verts=20)
        cyl(38, 20, (x, y, H1 + 440), "primaire", 1, verts=20)
        tube((x, y, H1 + 446), (x, y, H1 + 520), 6, "gris")                       # du chapeau au collecteur
for y in (-420, 420):
    for x in (-700, -200):
        box((30, 30, 560), (x, y, H1 + 280), "acier", 2)
    box((540, 30, 30), (-450, y, H1 + 560), "acier", 2)
# collecteurs de la cascade, prolongés jusqu'au ballon tampon (21/12)
XB, ZB, RB, LB = -90.0, H1 + 120, 70.0, 600.0
for y in (-260, 0, 260):
    tuyauterie([(-640, y, H1 + 520), (XB, y, H1 + 520), (XB, y, ZB + RB - 2)], 10, "gris")
# 22/12 : pont roulant qui se déplace au-dessus des centrifugeuses quand la machine tourne (33 s aller-retour)
for y in (-420, 420): box((560, 12, 12), (-450, y, H1 + 581), "chrome", 0.5)                      # rails
g = []
box((36, 830, 44), (0, 0, 0), "primaire", 2, group=g)
for y in (-420, 420): box((120, 46, 34), (0, y, 7), "acier", 2, group=g); [cyl(13, 14, (x_, y, -8), "chrome", 0, rot=(math.pi / 2, 0, 0), verts=12, group=g) for x_ in (-42, 42)]
box((92, 84, 56), (0, 128, -26), "secondaire", 3, group=g); cyl(24, 60, (0, 128, -20), "gris", 1, rot=(0, math.pi / 2, 0), verts=14, group=g); tube((0, 128, -50), (0, 128, -96), 3, "chrome", 6, group=g); cyl(11, 22, (0, 128, -104), "primaire", 1, verts=10, group=g)
va_et_vient("Pont", g, (-640, 0, H1 + 608), (1, 0, 0), 380.0, 0.03)
# ---- trois colonnes de distillation (+X), une par sortie (Blender y 400, 0, -400)
HC = 1260.0
for y in (400, 0, -400):
    x = 520
    cyl(85, HC - H1 - 40, (x, y, (HC + H1 - 40) / 2), "gris", 3, verts=28)
    lathe([(HC - 40, 85), (HC, 50), (HC + 10, 0.1)], 28, "gris", axe="Z", lisse=True).location = (x, y, 0)
    for z in range(int(H1 + 120), int(HC - 60), 110):
        cyl(89, 8, (x, y, z), "acier", 0.5, verts=28)
    for z in (H1 + 60, HC - 120):
        cyl(90, 22, (x, y, z), "primaire", 1, verts=28)
    box((10, 16, 600), (x + 86, y, H1 + 450), "lumiere", 0.5)
    cyl(55, 140, (x + 140, y, H1 + 80), "secondaire", 2, rot=(0, math.pi / 2, 0), verts=20)   # rebouilleur
    tuyauterie([(x, y, HC + 5), (x, y, HC + 40), (x - 220, y, HC + 40), (x - 220, y, HC - 200)], 14, "chrome", coudes="cintre")   # reflux : entre par le dessus du condenseur
    for zp in (H1 + 400, H1 + 800):
        anneau_z(x, y, zp, 6, 84, 140, 24, "acier")
        rambarde([(x + 136 * math.cos(2 * math.pi * k / 10), y + 136 * math.sin(2 * math.pi * k / 10), zp + 3) for k in range(11)], h=80, pas=120)
# échelle collée au bord des plateformes (avant : 12 cm de vide), tenue à la colonne par des pattes
YE = -542
echelle(520, YE, H1 + 14, H1 + 800, 90)
for z in (H1 + 180, H1 + 600):
    for xe in (492, 548):
        poutre((xe, YE + 2, z), (xe, -400 - math.sqrt(85 ** 2 - (xe - 520) ** 2) + 4, z), 6, "acier")
# condenseur commun et rack de tuyaux (cascade → colonnes)
# condenseur : couvre les 3 colonnes (y ±440) pour recevoir les 3 reflux, et passe à côté des plateformes (x 230..370)
cyl(70, 880, (300, 0, HC - 140), "secondaire", 2, rot=(math.pi / 2, 0, 0), verts=24)
for y in (-440, 440):
    cyl(76, 10, (300, y, HC - 140), "acier", 1, rot=(math.pi / 2, 0, 0), verts=24)      # fonds
for y in (-380, 0, 380):
    box((30, 30, HC - 140 - H1), (300, y, (HC - 140 + H1) / 2), "acier", 1.5)
# rack : cascade (collecteurs sur les poteaux du portique) → pied des colonnes y ±400, deux niveaux tenus par des traverses
for y in (-400, 400):
    box((40, 50, 160), (-200, y, H1 + 330), "gris", 2)                                  # collecteur sur le poteau du portique
    for z in (H1 + 300, H1 + 360):
        tube((-180, y, z), (450, y, z), 12, "gris")                                     # entre dans la colonne (x 435)
for x in (-40, 220):
    for y in (-400, 400):
        box((24, 24, 348), (x, y, H1 + 174), "acier", 1)                                # poteaux
    for zt in (H1 + 276, H1 + 336):
        for y in (-400, 400):
            box((24, 60, 24), (x, y, zt), "acier", 1)                                   # traverses sous chaque tuyau
# ---- zone entre la cascade et les colonnes (21/12 : « remplis la zone encadrée de manière logique »)
# ballon tampon couché (axe Y) : reçoit les 3 collecteurs par le dessus
cyl(RB, LB, (XB, 0, ZB), "gris", 3, rot=(math.pi / 2, 0, 0), verts=28)
for y in (-LB / 2, LB / 2):
    cyl(RB + 4, 14, (XB, y, ZB), "acier", 1, rot=(math.pi / 2, 0, 0), verts=28)                 # fonds
for y in (-150, 150):
    cyl(RB + 3, 18, (XB, y, ZB), "primaire", 1, rot=(math.pi / 2, 0, 0), verts=28)              # frettes
for y in (-200, 200):
    box((120, 40, ZB - RB + 16 - H1 - 14), (XB, y, (H1 + 14 + ZB - RB + 16) / 2), "acier", 1.5)   # berceaux
box((8, 70, 70), (XB - RB - 2, 0, ZB), "lumiere", 0.5)                                       # niveau
# deux compresseurs (Blender y ±160) : aspiration dans le ballon, corps (x 10..120), accouplement, moteur (x 130..260)
ZC = H1 + 100
for y in (-160, 160):
    box((270, 140, 20), (135, y, H1 + 24), "acier", 2)                                          # châssis
    tube((XB + RB - 6, y, ZC), (16, y, ZC), 16, "gris")                                          # aspiration
    cyl(60, 110, (65, y, ZC), "gris", 3, rot=(0, math.pi / 2, 0), verts=24)                     # corps
    cyl(66, 12, (65, y, ZC), "primaire", 1, rot=(0, math.pi / 2, 0), verts=24)
    box((70, 90, ZC - 60 - H1 - 34 + 4), (65, y, (H1 + 34 + ZC - 60 + 4) / 2), "acier", 1)        # pied du corps
    cyl(14, 14, (125, y, ZC), "chrome", 0.5, rot=(0, math.pi / 2, 0), verts=12)                 # accouplement
    cyl(45, 130, (195, y, ZC), "secondaire", 2, rot=(0, math.pi / 2, 0), verts=24)              # moteur
    for xa in (155, 180, 205, 230):
        cyl(48, 5, (xa, y, ZC), "acier", 0.5, rot=(0, math.pi / 2, 0), verts=24)                 # ailettes
    box((100, 70, ZC - 45 - H1 - 34 + 4), (195, y, (H1 + 34 + ZC - 45 + 4) / 2), "acier", 1)      # pied du moteur
    box((40, 30, 30), (190, y, ZC + 58), "secondaire", 1)                                        # boîte à bornes
    # refoulement : monte, passe au-dessus du moteur et redescend dans l'échangeur
    tuyauterie([(65, y, ZC + 58), (65, y, H1 + 330), (372, y, H1 + 330), (372, y, H1 + 278)], 12, "gris")
# échangeur de pré-refroidissement couché (axe Y), entre le condenseur et les colonnes, puis colonne du milieu
XE, ZE, RE = 372.0, H1 + 240, 40.0
cyl(RE, 560, (XE, 0, ZE), "secondaire", 2, rot=(math.pi / 2, 0, 0), verts=24)
for y in (-280, 280):
    cyl(RE + 4, 30, (XE, y, ZE), "primaire", 1, rot=(math.pi / 2, 0, 0), verts=24)                # boîtes de tête
for y in (-200, 200):
    box((24, 60, ZE - RE + 4 - H1 - 14), (XE, y, (H1 + 14 + ZE - RE + 4) / 2), "acier", 1)        # pieds
tube((XE + RE - 4, 0, ZE), (441, 0, ZE), 12, "gris")                                              # vers la colonne du milieu
cyl(20, 8, (437, 0, ZE), "acier", 0.5, rot=(0, math.pi / 2, 0), verts=16)                        # bride
# console de graissage des compresseurs, entre les deux châssis
box((120, 80, 120), (195, 0, H1 + 74), "secondaire", 2)
box((6, 60, 40), (134, 0, H1 + 100), "lumiere", 0.5)
# salle de contrôle vitrée (côté prise, Blender +Y, entre cascade et colonnes)
habille_boite((360, 200, 260), (60, 600, H1 + 130), "-Y", graine=12, clim=False)
box((300, 6, 90), (60, 499, H1 + 170), "lumiere", 1)
box((370, 210, 16), (60, 600, H1 + 268), "acier", 2)
# 22/12 : avant du pont (vide) : bac de produits lourds couché, armoires, fûts sur palette, chemin de câbles, garde-corps
cyl(62, 420, (150, -620, H1 + 92), "secondaire", 2, rot=(0, math.pi / 2, 0), verts=24)
for s_ in (-1, 1): lathe([(0, 62), (26, 44), (36, .1)] if s_ > 0 else [(-36, .1), (-26, 44), (0, 62)], 24, "gris", axe="X").location = (150 + s_ * 210, -620, H1 + 92)
for x in (20, 280): box((40, 110, 50), (x, -620, H1 + 36), "acier", 2); cyl(66, 12, (x, -620, H1 + 92), "primaire", 0, rot=(0, math.pi / 2, 0), verts=24)
tuyauterie([(150, -620, H1 + 150), (150, -620, H1 + 200), (150, -470, H1 + 200), (150, -400, H1 + 200)], 12, "chrome"); cyl(18, 8, (150, -620, H1 + 156), "acier", 0, verts=14)
habille_boite((170, 110, 200), (-180, -640, H1 + 114), "-Y", graine=21, clim=False)
box((150, 130, 12), (-560, -620, H1 + 22), "acier", 1)
for k, (x, y) in enumerate(((-595, -652), (-528, -652), (-595, -588), (-528, -588))): cyl(29, 86, (x, y, H1 + 71), "gris" if k % 3 else "secondaire", 1.5, verts=16); [cyl(30.5, 5, (x, y, H1 + 71 + q), "acier", 0, verts=16) for q in (-20, 20)]
box((600, 26, 10), (-330, -500, H1 + 20), "gris", 1); [tube((-625, -507 + 7 * j, H1 + 28), (-35, -507 + 7 * j, H1 + 28), 3, "caoutchouc", 6, 0) for j in range(3)]
rambarde([(-D + 8, -480, H1 + 14), (-D + 8, -D + 8, H1 + 14), (420, -D + 8, H1 + 14)], pas=190)
# 22/12 : volants de vanne qui tournent au pied des colonnes, câbles vers les compresseurs, coffrets
for y in (400, 0, -400):
    g = []; tore(26, 4, (0, 0, 0), "primaire", segs=(20, 6), group=g); [poutre((0, 0, 0), (25 * math.cos(a), 25 * math.sin(a), 0), 5, "primaire", 0, group=g) for a in (0, 2.09, 4.19)]; cyl(6, 14, (0, 0, 0), "chrome", 0, verts=8, group=g)
    cyl(8, 40, (690, y + 90, H1 + 34), "chrome", 0, verts=8); cyl(22, 26, (690, y + 90, H1 + 26), "gris", 1, verts=14); rotor(g, (690, y + 90, H1 + 60), "Z", vitesse=0.25)
for y in (-160, 160): cable([(190, y, ZC + 74), (190, y * .7, ZC + 60), (195, y * .4, H1 + 150), (195, y * .22, H1 + 128)], 5)
for x in (-D - 2, D + 2):
    lumiere((x, 0, H1 - 40), 0 if x > 0 else 180)
embase_port(*PORT)
decal((190, 28), (D + 0.8, -200, H1 - 17), LOGO, "+X")
voyant("+X", -(D - 50), H1 - 64, D)

CLEAR = [[-800, -800, 0], [800, 800, 1300]]
fiche_bp(OUT, NOM, "Cube", [], RAC, CLEAR, PORT)
finir("SM_" + NOM, P, [((2 * D, 2 * D, H1 - Z0 + 14), (0, 0, (H1 + Z0 + 14) / 2)), ((2 * D + 60, 2 * D + 60, Z0), (0, 0, Z0 / 2)),
                       ((560, 900, 580), (-450, 0, H1 + 290)), ((590, 660, 340), (125, 0, H1 + 184)), ((220, 1000, HC - H1), (520, 0, (HC + H1) / 2))],
      OUT, [("vue_avant", (2700, -2400, 2100)), ("vue_arriere", (-2500, 2600, 2000))], cible=(0, 0, 600), port=PORT)
print("FINI")
