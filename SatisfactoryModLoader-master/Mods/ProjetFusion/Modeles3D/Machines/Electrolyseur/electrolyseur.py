"""Électrolyseur du Projet Fusion — v2 (2026-12-15), 14 × 12 m : deux empilements de cellules sur glissières serrés
par des tirants, barres de courant continu en hauteur, poste transformateur-redresseur (radiateurs, traversées
isolantes), séparateurs gaz-liquide à niveau lumineux (un par sortie), cuve d'eau déminéralisée, passerelle centrale.
"""
import sys, os, math
ICI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(ICI, "..", "..", "commun"))
from pf_commun import *
import pf_commun as C
from pf_machines import *

NOM = "Electrolyseur"
OUT = debut(sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/home/claude/m3d/machines/" + NOM)
P = C.body_parts
DX, DY = 650, 550
RAC = {"FGPipeConnectionFactory2": {"pos": [-700, 0, 175], "yaw": 180},
       "FGPipeConnectionFactory": {"pos": [700, 240, 175], "yaw": 0},
       "FGPipeConnectionFactory1": {"pos": [700, -240, 175], "yaw": 0},
       "FGPowerConnection": {"pos": [0, -600, 300], "yaw": -90}}
PORT = ((0, DY + 24, 150), 90)

pieds(DX + 25, DY + 25, pas=150)
Z0 = dalle(DX + 35, DY + 35)
raccords(NOM, RAC)
B = 160.0
box((2 * DX, 2 * DY, B - Z0), (0, 0, (B + Z0) / 2), "acier", 4)
for s in (-1, 1):
    box((2 * DX + 10, 20, 20), (0, s * DY, B - 10), "primaire", 2)
    box((20, 2 * DY + 10, 20), (s * DX, 0, B - 10), "primaire", 2)
# deux empilements de cellules (x -480..220), à Blender y ±240
for yc in (-240, 240):
    for y in (yc - 120, yc + 120):
        box((760, 20, 20), (-130, y, B + 10), "chrome", 1)                     # glissières
    n = 22
    for k in range(n):
        x = -470 + 20 + k * 660 / (n - 1)
        box((20, 260, 380), (x, yc, B + 210), "secondaire" if k % 2 else "gris", 1)
    for x in (-490, 210):
        box((40, 320, 440), (x, yc, B + 230), "primaire", 3)
    for dy in (-130, 130):
        for z in (B + 60, B + 410):
            cyl(9, 760, (-140, yc + dy, z), "chrome", 0.5, rot=(0, math.pi / 2, 0), verts=12)
    for x in (-500, 220):
        for dy in (-130, 130):
            for z in (B + 60, B + 410):
                cyl(16, 20, (x + (-10 if x < 0 else 10), yc + dy, z), "acier", 0, rot=(0, math.pi / 2, 0), verts=6)
    tube((-140, yc, B + 395), (-140, yc, B + 600), 18, "gris")                # collecteur des gaz (part du haut des cellules)
    # collecteur d'un seul tenant jusqu'au dôme du séparateur, coude cintré (16/12 : deux tubes aboutés en biais laissaient un jour)
    tuyauterie([(-470, yc, B + 600), (520, yc, B + 600), (520, yc, B + 555)], 18, "gris")
    cyl(26, 10, (520, yc, B + 588), "acier", 1, verts=16)                     # bride sur le dôme
# barres de courant continu en hauteur (composite) depuis le redresseur
for x in (-490, 210):
    for yc in (-240, 240):
        box((30, 30, 260), (x, yc - 170, B + 560), "composite", 1)
    box((30, 520, 30), (x, -240 - 170 + 240, B + 690), "composite", 1)
box((730, 30, 30), (-140, 430, B + 690), "composite", 1)
for x in (-490, 210):
    box((30, 360, 30), (x, 262, B + 690), "composite", 1)                      # relie le cadre de bout en bout (avant : 95 cm de vide)
box((30, 30, 430 - 15), (180, 430, B + 260 + (430 - 15) / 2), "composite", 1)   # descente vers le redresseur
for z in (B + 420, B + 560):
    isolateur((150, 430, z), 2, 14) if False else box((50, 50, 12), (180, 430, z), "caoutchouc", 1)
# poste transformateur-redresseur (côté Blender +Y = côté prise)
box((380, 160, 300), (-200, 430, B + 150), "secondaire", 5)
for k in range(8):
    box((14, 40, 240), (-370 + k * 48, 518, B + 150), "acier", 1)            # radiateurs
for x in (-280, -200, -120):
    isolateur((x, 430, B + 300), 6, 20)
for x in (-280, -200):
    arc((x, 430, B + 402), (x + 80, 430, B + 402))                                # arcs électriques entre les têtes quand il tourne
box((200, 130, 260), (180, 450, B + 130), "primaire", 4)                        # redresseur
box((150, 6, 70), (180, 384, B + 180), "lumiere", 1)
# séparateurs gaz-liquide (+X), un par sortie : Ø 2,5 m (avant 1,9 m), dans l'axe des collecteurs (Blender y ±240),
# piquage Ø 1,8 m bridé contre la face arrière du module de tuyau (16/12 : 35 cm de vide entre la cuve et le raccord)
RS = 125
for y in (-240, 240):
    cyl(RS, 520, (520, y, B + 260), "gris", 3, verts=32)
    lathe([(B + 520, RS), (B + 570, RS * 0.62), (B + 592, 0.1)], 32, "gris", axe="Z").location = (520, y, 0)
    for z in (B + 80, B + 440):
        cyl(RS + 4, 20, (520, y, z), "primaire", 1, verts=32)
    box((10, 16, 300), (520 - RS, y, B + 260), "lumiere", 0.5)
    yp = y                                                                     # raccord de tuyau dans l'axe du séparateur (16/12 13:21)
    cyl(90, 90, (605, yp, 175), "gris", 1, rot=(0, math.pi / 2, 0), verts=28)  # piquage (x 560..650)
    cyl(104, 10, (645, yp, 175), "acier", 1, rot=(0, math.pi / 2, 0), verts=28)
    for k in range(8):
        a = 2 * math.pi * (k + 0.5) / 8
        cyl(7, 6, (637, yp + 96 * math.cos(a), 175 + 96 * math.sin(a)), "chrome", 0, rot=(0, math.pi / 2, 0), verts=6) if 175 + 96 * math.sin(a) > B + 4 else None
# cuve d'eau déminéralisée (côté -X) couchée
cyl(110, 300, (-560, 0, B + 150), "secondaire", 3, rot=(math.pi / 2, 0, 0), verts=28)
for y in (-110, 110):
    box((240, 40, 60), (-560, y, B + 20), "acier", 1)
# passerelle centrale entre les empilements
# passerelle centrale : 1,56 m de large (passe entre les plaques d'extrémité des empilements), poteaux jusqu'au socle,
# échelle d'accès au bout +X (16/12 : avant 1,20 m, inaccessible, poteaux qui pendaient)
passerelle(-480, -78, 220, 78, B + 260, "NS")
for x in (-480, -130, 220):
    for y in (-60, 60):
        box((16, 16, 260), (x, y, B + 130), "acier", 1)
echelle(226, 0, B, B + 260, 0)
# lampes sur le socle (avant : à 3 m sur une paroi qui ne monte qu'à 1,6 m)
lumiere((DX + 2, 0, (Z0 + B) / 2 + 10), 0)
lumiere((-DX - 2, 300, (Z0 + B) / 2 + 10), 180)
box((130, 40, 130), (0, -530, B + 60), "secondaire", 2)                          # caisson du port thermique (la plaque reposait au-dessus du socle)
embase_port(*PORT)

CLEAR = [[-700, -600, 0], [700, 600, 960]]
fiche_bp(OUT, NOM, "Cube", [], RAC, CLEAR, PORT)
finir("SM_" + NOM, P, [((2 * DX, 2 * DY, B - Z0), (0, 0, (B + Z0) / 2)), ((2 * DX + 60, 2 * DY + 60, Z0), (0, 0, Z0 / 2)),
                       ((760, 900, 560), (-140, 0, B + 280)), ((260, 640, 600), (520, 0, B + 300))],
      OUT, [("vue_avant", (2200, -2000, 1700)), ("vue_arriere", (-2000, 2200, 1600))], cible=(0, 0, 380), port=PORT)
print("FINI")
