"""Port thermique du Projet Fusion (méthode du jeu).
Pièce posée sur les machines là où se branche un câble thermique, comme les raccords de tapis et de tuyaux du jeu.
Pivot = point de branchement du câble, sur la face avant (+X = sortie du câble). Tout le port est derrière le pivot,
de x = -24 à 0 : sur un Blueprint, placer le composant à 24 cm devant la surface de la machine.
"""
import sys, os, math
os.environ.setdefault("PF_SEUIL", "0")          # 22/12 : pièce vue de près, chanfreins gardés ; ensuite : python3 ../commun/allege_fbx.py <fichier.fbx>
ICI = os.path.dirname(os.path.abspath(__file__))
for d in ("..", os.path.join("..", "..")):          # Modeles3D/commun, depuis Modeles3D/X ou Modeles3D/X/vN
    sys.path.insert(0, os.path.join(ICI, d, "commun"))
from pf_commun import *
import pf_commun as C

OUT = debut(sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/home/claude/m3d/port/out")
P = C.body_parts
RX = (0, math.pi / 2, 0)        # cylindre couché le long de X

# platine carrée (acier foncé) avec 4 vis chromées
box((6, 72, 72), (-21, 0, 0), "acier", 1.5)
for sy in (-1, 1):
    for sz in (-1, 1):
        cyl(3.2, 3, (-16.5, sy * 28, sz * 28), "chrome", 0.5, rot=RX, verts=12)
# bandes de danger en haut et en bas de la platine
decal((60, 6), (-17.9, 0, 31.5), HAZARD, "+X")
decal((60, 6), (-17.9, 0, -31.5), HAZARD, "+X")
# bride ronde, anneau lumineux (repère « port thermique », couleur des lumières), collier chromé
cyl(30, 6, (-15, 0, 0), "gris", 1, rot=RX, verts=40)
cyl(26.5, 3, (-10.5, 0, 0), "lumiere_vive", 0, rot=RX, verts=40, tube=4)
cyl(21, 9, (-5.5, 0, 0), "chrome", 1.2, rot=RX, verts=32)
# face de contact (plastique, peinte avec la machine) et moyeu
cyl(16, 1.2, (-0.7, 0, 0), "plastique", 0, rot=RX, verts=32)
cyl(6, 1.6, (-0.8, 0, 0), "acier", 0, rot=RX, verts=16)

noms_du_jeu()
port = join(P, "SM_PortThermique")
bilan(port)
export([port], os.path.join(OUT, "SM_PortThermique.fbx"))
port.location = (0, 0, 60)          # rendu seulement : au-dessus du sol
rendus(OUT, [("port_face", (150, -90, 110)), ("port_profil", (40, -170, 80))], target=(-10, 0, 60), res=(700, 600))
print("FINI")
