"""Deuxième port thermique (2026-12-24, recherche « Double raccord thermique ») : collecteur qui relie le 1er port au 2e.
Pivot = point de branchement du 2e port (+X = sortie du câble), +Z = du 1er port vers le 2e, à 78 cm. Le port lui-même (SM_PortThermique) est
posé par le C++ au même endroit ; ici : la platine derrière lui, les deux tubes et la vanne à boisseau entre les deux ports.
Tout reste derrière x = -4, pour ne pas gêner les bagues des câbles."""
import sys, os, math
os.environ.setdefault("PF_SEUIL", "0")
ICI = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(ICI, "..", "commun"))
from pf_commun import *
import pf_commun as C
from pf_machines import *
OUT = debut(sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/home/claude/m3d/port/out")
P = C.body_parts; RX, RY = (0, math.pi / 2, 0), (math.pi / 2, 0, 0); E = 78
# équerre derrière le 2e port : elle le tient même si le mur est en retrait
box((10, 80, 80), (-30, 0, 0), "gris", 3); box((8, 58, 20), (-28, 0, -E / 2), "acier", 2)
for y in (-1, 1):
    box((16, 7, 66), (-31, y * 31, -E / 2), "secondaire", 2)                               # joues qui descendent au 1er port
    for z in (-14, -E + 14): cyl(3, 3, (-22, y * 31, z), "chrome", 0.4, rot=RX, verts=12)
# collecteur : 2 tubes de cuivre-chrome qui passent d'une bride à l'autre, bagues lumineuses, vanne orange au milieu
for y in (-14, 14):
    tube((-13, y, -22), (-13, y, -E + 22), 6.5, "chrome", verts=16)
    for z in (-26, -E + 26): cyl(9, 5, (-13, y, z), "acier", 0.8, verts=18)
cyl(19, 15, (-14, 0, -E / 2), "primaire", 2, rot=RX, verts=28); cyl(13.5, 3, (-5.8, 0, -E / 2), "acier", 0.6, rot=RX, verts=24)
cyl(9, 1.6, (-4.4, 0, -E / 2), "lumiere_vive", 0, rot=RX, verts=20); box((2, 26, 4.5), (-4.6, 0, -E / 2), "secondaire", 0.8, rot=(0.6, 0, 0))
noms_du_jeu()
o = join(P, "SM_PortThermiqueDouble"); bilan(o); export([o], os.path.join(OUT, "SM_PortThermiqueDouble.fbx"))
