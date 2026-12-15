"""Turbine à vapeur du Projet Fusion — v2 (2026-12-15) : groupe turbo-alternateur de 16 × 8 m : corps haute pression et
basse pression à demi-carters peints, conduite de liaison, boîte à soupapes et vérins d'admission, paliers,
alternateur à ailettes et excitatrice, centrale à huile, passerelle de service.
"""
import sys, os, math
ICI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(ICI, "..", "..", "commun"))
from pf_commun import *
import pf_commun as C
from pf_machines import *

NOM = "TurbineVapeur"
OUT = debut(sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/home/claude/m3d/machines/" + NOM)
P = C.body_parts
RAC = {"FGPipeConnectionFactory": {"pos": [-800, 0, 175], "yaw": 180},
       "FGPipeConnectionFactory1": {"pos": [800, 0, 175], "yaw": 0},
       "FGPowerConnection": {"pos": [0, -400, 300], "yaw": -90}}
AX = 330.0

pieds(775, 375, pas=150)
Z0 = dalle(785, 385)
raccords(NOM, RAC)
box((1500, 700, 100), (0, 0, Z0 + 50), "acier", 4)                                  # massif
for x in (-615, -170, 260, 700):                                                     # paliers (HP sous l'avant du corps : la colonne de vapeur passe devant)
    box((70, 260, AX - Z0 - 100), (x, 0, (AX + Z0 + 100) / 2), "gris", 3)
    cyl(60, 80, (x, 0, AX), "chrome", 1, rot=(0, math.pi / 2, 0), verts=24)
# corps HP (x -650..-200) et BP (x -150..230) : révolution + demi-carters supérieurs peints
def corps(x0, x1, r0, r1, rr):
    lathe([(x0, r0), (x0 + 30, r0 + 10), (x1 - 30, r1), (x1, r1 - 10)], 40, "gris", axe="X").location = (0, 0, AX)
    n = 4
    for i in range(n):
        xa = x0 + 30 + i * (x1 - x0 - 60) / n; xb = xa + (x1 - x0 - 60) / n
        r = r0 + 10 + (r1 - r0 - 10) * (i + 0.5) / n
        demi_cyl(r + 8, xb - xa - 6, ((xa + xb) / 2, 0, AX), "primaire", axe="X", verts=40)
    for x in (x0 + 30, x1 - 30):
        cyl((r0 + 22) if x < x0 + 40 else (r1 + 14), 14, (x, 0, AX), "acier", 1, rot=(0, math.pi / 2, 0), verts=40)
corps(-650, -200, 110, 170, 0)
corps(-150, 230, 190, 240, 0)
ZJ = AX - 120                                                                        # socle du corps BP : posé sur le massif (flottait 25 cm au-dessus)
box((420, 500, ZJ - (Z0 + 100)), (40, 0, (ZJ + Z0 + 100) / 2), "acier", 3)
# conduite de liaison HP → BP (en arc au-dessus) et boîte à soupapes avec vérins
# les pieds entrent dans les corps (avant : ils s'arrêtaient au-dessus), brides boulonnées à la surface
tuyauterie([(-300, 0, AX + 140), (-300, 0, AX + 330), (-60, 0, AX + 330), (-60, 0, AX + 185)], 55, "gris", coudes="cintre")
for x, z in ((-300, AX + 168), (-60, AX + 212)):
    cyl(70, 12, (x, 0, z), "acier", 1, verts=24)
box((200, 220, 200), (-520, 0, AX + 160), "secondaire", 4)                         # boîte à soupapes : ses bords bas entrent dans le corps HP (ne flotte plus sur l'arrondi)
for x in (-608, -432):                                                                # nervures de la boîte
    box((14, 230, 190), (x, 0, AX + 160), "acier", 1)
for y in (-60, 60):
    cyl(26, 110, (-520, y, AX + 315), "primaire", 1.5, verts=16)
    cyl(8, 60, (-520, y, AX + 395), "chrome", 0.5, verts=10)
# admission : sort du raccord (arrière du module à x -750) vers +X, monte devant le corps HP, entre dans la boîte à soupapes
tuyauterie([(-752, 0, 175), (-705, 0, 175), (-705, 0, AX + 200), (-618, 0, AX + 200)], 50, "gris", coudes="cintre", rb=45)
# alternateur (x 300..650) et excitatrice
box((340, 520, 380), (480, 0, Z0 + 100 + 190), "secondaire", 6)
for k in range(9):
    box((10, 540, 260), (330 + k * 38, 0, Z0 + 100 + 200), "acier", 1)
box((360, 300, 40), (480, 0, Z0 + 100 + 400), "gris", 3)
for x in (380, 580):
    isolateur((x, 0, Z0 + 520), 5, 20)
arc((380, 0, Z0 + 605), (580, 0, Z0 + 605))                                            # arc électrique entre les têtes des isolateurs quand la turbine tourne
# excitatrice : tout s'arrête avant x 750 (début du module du raccord de sortie, dont l'anneau monte à z 275)
cyl(110, 108, (690, 0, AX), "gris", 3, rot=(0, math.pi / 2, 0), verts=32)              # tambour x 636..744
# flasque boulonné côté raccord, ventilateur dans un capot sur le dessus (avant, ses pales passaient dans l'anneau du raccord de sortie)
cyl(96, 6, (746, 0, AX), "acier", 1, rot=(0, math.pi / 2, 0), verts=32)
for k in range(10):
    a = 2 * math.pi * k / 10
    cyl(5, 3, (750, 80 * math.cos(a), AX + 80 * math.sin(a)), "chrome", 0, rot=(0, math.pi / 2, 0), verts=6)
cyl(24, 8, (752, 0, AX), "chrome", 1, rot=(0, math.pi / 2, 0), verts=16)               # moyeu (au-dessus de l'anneau)
box((110, 150, 70), (705, 0, AX + 100), "gris", 3)                                    # capot du ventilateur, posé dans le tambour
anneau_z(705, 0, AX + 140, 14, 50, 60, 24, "acier")
helice((705, 0, AX + 140), 48, 6, "acier", vitesse=3)
# évent de vapeur (silencieux) sur la boîte à soupapes : panache de vapeur quand la turbine tourne
cyl(30, 260, (-570, 0, AX + 390), "gris", 2, verts=20)                               # posé sur la boîte (ne déborde plus)
cyl(44, 70, (-570, 0, AX + 470), "acier", 2, verts=20)
cyl(36, 4, (-570, 0, AX + 507), "caoutchouc", 0, verts=20)
effet("vapeur", (-570, 0, AX + 510), echelle=1.0)
# centrale à huile (côté -Y Blender) et passerelle de service (côté +Y Blender, côté prise)
box((240, 140, 160), (-300, -300, Z0 + 180), "primaire", 4)
cyl(50, 140, (-360, -300, Z0 + 330), "gris", 2, verts=20)                           # réservoir d'huile : sur le caisson, sans dépasser
lathe([(Z0 + 400, 50), (Z0 + 414, 34), (Z0 + 418, 0.1)], 20, "acier", axe="Z", lisse=False).location = (-360, -300, 0)
box((6, 8, 100), (-360, -351, Z0 + 330), "lumiere", 0.5)                               # niveau d'huile lumineux
# moteur contre le réservoir, pompe au bout (inversés, 17:52) ; les deux tiennent sur le caisson (x -310..-180)
cyl(30, 70, (-272, -300, Z0 + 290), "secondaire", 2, rot=(0, math.pi / 2, 0), verts=16)   # moteur de la pompe
for k in range(6):                                                                    # ailettes du moteur
    box((60, 64, 3), (-272, -300, Z0 + 268 + k * 9), "gris", 0)
box((56, 70, 50), (-209, -300, Z0 + 285), "acier", 2)                                 # pompe
for x in (-280, -220):                                                                # filtres sur la face avant
    cyl(14, 70, (x, -384, Z0 + 200), "secondaire", 1, verts=14)
    cyl(16, 8, (x, -384, Z0 + 238), "acier", 0.5, verts=14)
cyl(11, 4, (-380, -372, Z0 + 230), "chrome", 0.5, rot=(math.pi / 2, 0, 0), verts=14)   # manomètre
cyl(8, 2, (-380, -374.5, Z0 + 230), "lumiere", 0, rot=(math.pi / 2, 0, 0), verts=14)
decal_tri(34, (-330, -370.6, Z0 + 180), "attention", "-Y")
tuyauterie([(-300, -230, Z0 + 230), (-300, -120, AX - 60), (-170, -120, AX - 60)], 10, "chrome")
passerelle(-700, 230, 700, 360, Z0 + 100, "")
rambarde([(-700, 357, Z0 + 100), (-70, 357, Z0 + 100)])                              # garde-corps ouvert au droit de la prise
rambarde([(70, 357, Z0 + 100), (700, 357, Z0 + 100)])
# armoire électrique accrochée au flanc du corps BP, au-dessus de la passerelle (2 m de passage dessous) ;
# la prise reste un poteau du kit, son câble monte dans l'armoire par une gaine
ZA0, ZA1 = 350.0, 500.0
box((220, 120, ZA1 - ZA0), (0, 275, (ZA0 + ZA1) / 2), "primaire", 4)
for x in (-53, 53):                                                                   # portes, poignées
    box((100, 4, 130), (x, 336, (ZA0 + ZA1) / 2), "secondaire", 1)
    box((4, 6, 26), (x + (40 if x < 0 else -40), 339, (ZA0 + ZA1) / 2), "chrome", 0.5)
box((160, 4, 8), (0, 338, ZA1 - 12), "lumiere", 0.5)                                  # bandeau de voyants
grille((111, 275, (ZA0 + ZA1) / 2), 80, 100, "+X", n=6)
grille((-111, 275, (ZA0 + ZA1) / 2), 80, 100, "-X", n=6)
box((230, 130, 10), (0, 275, ZA1 + 5), "acier", 1)                                    # toit débordant
decal_tri(28, (-53, 338.6, ZA0 + 45), "attention", "+Y")
for x in (-90, 90):                                                                   # consoles tenues au corps BP
    poutre((x, 222, 290), (x, 300, ZA0 + 2), 10, "acier")
# gaine du câble : sort du poteau, tourne et monte dans le FOND de l'armoire (17:53 : ne passe plus dans le plancher) ;
# au bord de la passerelle, à 1,45 m du plancher, pour laisser le passage libre
tuyauterie([(0, 352, Z0 + 245), (0, 326, Z0 + 245), (0, 326, ZA0 + 2)], 8, "caoutchouc", coudes="cintre", rb=14)
box((36, 24, 14), (0, 326, ZA0 - 5), "acier", 1)                                      # presse-étoupe sous l'armoire
lumiere((656, -180, Z0 + 230), 0)                                                    # lampe sur la face +X de l'alternateur (flottait)
# sortie (condensat) : traversée du raccord +X jusqu'au palier de l'excitatrice
tube((733, 0, 175), (753, 0, 175), 42, "gris")
cyl(52, 8, (737, 0, 175), "acier", 1, rot=(0, math.pi / 2, 0), verts=20)
decal((260, 18), (0, -385.6, Z0 - 10), LOGO, "-Y") if False else None

CLEAR = [[-800, -400, 0], [800, 400, 860]]
fiche_bp(OUT, NOM, "Cylinder (Location et Rotation à 0)", [], RAC, CLEAR)
finir("SM_" + NOM, P, [((1560, 760, Z0 + 100), (0, 0, (Z0 + 100) / 2)), ((900, 500, 500), (-200, 0, AX)), ((360, 540, 460), (480, 0, Z0 + 330))],
      OUT, [("vue_avant", (1800, -1700, 1200)), ("vue_arriere", (-1700, 1800, 1200))], cible=(0, 0, 330))
print("FINI")
