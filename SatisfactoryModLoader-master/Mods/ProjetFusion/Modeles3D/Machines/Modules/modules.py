"""Modules de foreuse et d'extracteur du Projet Fusion — v2 (2026-12-15), 6 × 6 m (Mk3 de foreuse 9 × 6 m) :
caisson de traitement, tourelles laser (une par Mk) avec lentille lumineuse et radiateurs, goulotte de tri vers les
tapis, compresseur de gaz, têtes de pompe à pistons pour les extracteurs. Lancement : python3 modules.py -- <sortie> <Nom>
"""
import sys, os, math
ICI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(ICI, "..", "..", "commun"))
from pf_commun import *
import pf_commun as C
from pf_machines import *

NOM = sys.argv[sys.argv.index("--") + 2]
OUT = debut(sys.argv[sys.argv.index("--") + 1])
P = C.body_parts
SPEC = {
    "ModuleForeuse": dict(dx=250, dy=250, mk=1, foreuse=True, corr={
        "FGFactoryConnection": {"pos": [300, 0, 100], "yaw": 0}, "FGPipeConnectionFactory": {"pos": [0, -300, 175], "yaw": -90}}),
    "ModuleForeuseMk2": dict(dx=250, dy=250, mk=2, foreuse=True, corr={
        "FGFactoryConnection1": {"pos": [150, -300, 100], "yaw": -90}, "FGFactoryConnection": {"pos": [-150, -300, 100], "yaw": -90},
        "FGPipeConnectionFactory": {"pos": [300, 0, 175], "yaw": 0}}),
    "ModuleForeuseMk3": dict(dx=400, dy=250, mk=3, foreuse=True, corr={
        "FGFactoryConnection1": {"pos": [-250, -300, 100], "yaw": -90}, "FGFactoryConnection": {"pos": [0, -300, 100], "yaw": -90},
        "FGFactoryConnection2": {"pos": [250, -300, 100], "yaw": -90}, "FGPipeConnectionFactory": {"pos": [450, 0, 175], "yaw": 0}}),
    "ModuleExtracteurMk1": dict(dx=250, dy=250, mk=1, foreuse=False, corr={
        "FGPipeConnectionFactory": {"pos": [0, -300, 175], "yaw": -90}}),
    "ModuleExtracteurMk2": dict(dx=250, dy=250, mk=2, foreuse=False, corr={
        "FGPipeConnectionFactory1": {"pos": [150, -300, 175], "yaw": -90}, "FGPipeConnectionFactory": {"pos": [-150, -300, 175], "yaw": -90}}),
}[NOM]
DX, DY, MK = SPEC["dx"], SPEC["dy"], SPEC["mk"]

pieds(DX + 25, DY + 25, pas=130)
Z0 = dalle(DX + 35, DY + 35)
raccords(NOM, SPEC["corr"])
H1 = 300.0
box((2 * DX, 2 * DY, H1 - Z0), (0, 0, (H1 + Z0) / 2), "primaire", 4)
for sx in (-1, 1):
    for sy in (-1, 1):
        box((30, 30, H1 - Z0 + 8), (sx * (DX - 2), sy * (DY - 2), (H1 + Z0) / 2), "acier", 2)
box((2 * DX + 10, 2 * DY + 10, 12), (0, 0, H1 + 6), "acier", 3)
grille((-DX - 1, 0, 190), 2 * DY - 140, 140, "-X")
# tourelles laser (une par Mk) : socle tournant, corps, lentille, radiateurs
for i in range(MK):
    x = -DX + (i + 0.5) * 2 * DX / MK
    cyl(80, 40, (x, -60, H1 + 32), "acier", 2, verts=24)
    box((140, 120, 110), (x, -60, H1 + 106), "secondaire", 4)                   # posé sur le socle (avant : 3 cm de vide)
    cyl(40, 120, (x, -60 + 110, H1 + 110), "gris", 2, rot=(math.pi / 2, 0, 0), verts=20)   # canon vers -Y Unreal (+Y Blender)
    cyl(30, 10, (x, -60 + 172, H1 + 110), "lumiere", 1, rot=(math.pi / 2, 0, 0), verts=20)
    for k in range(5):
        box((150, 6, 60), (x, -60 - 70 - k * 14, H1 + 120), "chrome", 0.3)
    for dz in (-18, 18):                                                            # barres qui tiennent les ailettes au corps
        box((16, 76, 10), (x, -157, H1 + 120 + dz), "acier", 1)
    tube((x, -60, H1 + 158), (x, -60, H1 + 230), 8, "chrome")                   # antenne qui part du corps
    sphere(14, (x, -60, H1 + 236), "lumiere", segs=(12, 6))
if SPEC["foreuse"]:
    # goulotte de tri vers les sorties de tapis + compresseur de gaz
    # goulotte posée sur le toit (col vertical depuis le toit ; avant : 48 cm de vide dessous), bride à la base
    entonnoir((DX - 90, 150), [(H1 + 12, 40), (H1 + 60, 40), (H1 + 160, 110), (H1 + 170, 110)], 20, "acier")
    cyl(52, 8, (DX - 90, 150, H1 + 16), "acier", 1, verts=20)
    cyl(50, 120, (DX - 90, -150, H1 + 72), "gris", 2, verts=20)                    # compresseur (le bloc posé dessus est retiré, 18:12)
    cyl(54, 8, (DX - 90, -150, H1 + 132), "acier", 1, verts=20)                    # couvercle
else:
    # têtes de pompe à pistons (une par sortie) et vase anti-bélier
    for i in range(MK):
        x = -DX + (i + 0.5) * 2 * DX / MK
        box((120, 120, 90), (x, 150, H1 + 50), "gris", 3)
        for dx in (-30, 30):
            cyl(22, 100, (x + dx, 150, H1 + 145), "chrome", 1, verts=14)
        box((140, 40, 20), (x, 150, H1 + 200), "acier", 1)
    sphere(60, (DX - 70, -170, H1 + 70), "secondaire", segs=(20, 10))
tube((-DX + 20, DY - 30, H1 - 30), (-DX + 20, -DY + 30, H1 - 30), 12, "caoutchouc")
lumiere((DX + 2, -DY + 60, H1 - 30), 0)
decal((min(200, 2 * DX - 80), 16), (0, -DY - 0.6, Z0 + 30), LOGO, "-Y") if False else None

H = H1 + 260
CLEAR = [[-DX - 50, -DY - 50, 0], [DX + 50, DY + 50, H]]
fiche_bp(OUT, NOM, "Cube", [], SPEC["corr"], CLEAR)
finir("SM_" + NOM, P, [((2 * DX, 2 * DY, H1 - Z0 + 12), (0, 0, (H1 + Z0 + 12) / 2)), ((2 * DX + 60, 2 * DY + 60, Z0), (0, 0, Z0 / 2)),
                       ((2 * DX - 40, 2 * DY - 40, 240), (0, 0, H1 + 120))],
      OUT, [("vue_avant", (1300, 1200, 950))], cible=(0, 0, 260))
print("FINI")
