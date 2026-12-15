"""Modules de foreuse et d'extracteur du Projet Fusion (2026-12-15) : boîtier compact posé à côté de la machine,
bandeau d'émetteurs laser lumineux sur le dessus, ailettes, raccords du Blueprint (corrigés quand ils se chevauchaient).
Lancement : python3 modules.py -- <dossier de sortie> <AssetName>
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
# demi-tailles du boîtier (Blender), hauteur, corrections des raccords (Unreal), nombre de bandeaux laser
SPEC = {
    "ModuleForeuse":       dict(dx=150, dy=150, h=360, corr={"FGFactoryConnection": {}, "FGPipeConnectionFactory": {"yaw": -90}}, mk=1),
    "ModuleForeuseMk2":    dict(dx=150, dy=150, h=280, corr={"FGFactoryConnection1": {"pos": [110, -200, 100]}, "FGFactoryConnection": {"pos": [-110, -200, 100]},
                                                           "FGPipeConnectionFactory": {"pos": [200, 0, 175], "yaw": 0}}, mk=2),
    "ModuleForeuseMk3":    dict(dx=250, dy=150, h=280, corr={"FGFactoryConnection1": {"pos": [-220, -200, 100]}, "FGFactoryConnection2": {"pos": [220, -200, 100]},
                                                           "FGPipeConnectionFactory": {"pos": [300, 0, 175], "yaw": 0}}, mk=3),
    "ModuleExtracteurMk1": dict(dx=150, dy=150, h=280, corr={}, mk=1),
    "ModuleExtracteurMk2": dict(dx=150, dy=150, h=280, corr={}, mk=2),
}[NOM]
dx, dy, H = SPEC["dx"], SPEC["dy"], SPEC["h"]

pieds(dx + 25, dy + 25)
Z0 = dalle(dx + 35, dy + 35)
raccords(NOM, SPEC["corr"])
# boîtier
box((2 * dx, 2 * dy, H - Z0), (0, 0, (H + Z0) / 2), "primaire", 3)
for sx in (-1, 1):
    for sy in (-1, 1):
        box((20, 20, H - Z0 + 6), (sx * (dx - 1), sy * (dy - 1), (H + Z0) / 2), "acier", 1.5)
box((2 * dx + 10, 2 * dy + 10, 12), (0, 0, H + 6), "acier", 2)
# ailettes sur la face Blender -Y (côté machine / port libre) et la face -X
for k in range(int((2 * dx - 60) // 24)):
    box((6, 8, (H - Z0) * 0.55), (-dx + 40 + k * 24, -dy - 3, Z0 + (H - Z0) * 0.45), "gris", 0.5)
# bandeaux d'émetteurs laser (un par Mk) sur le dessus
for i in range(SPEC["mk"]):
    x = (i - (SPEC["mk"] - 1) / 2) * (2 * dx - 80) / max(1, SPEC["mk"])
    box((60, 2 * dy - 60, 40), (x, 0, H + 32), "secondaire", 3)
    box((40, 2 * dy - 80, 6), (x, 0, H + 54), "lumiere", 1)
    for s in (-1, 1):
        cyl(10, 50, (x, s * (dy - 40), H + 40), "chrome", 1, rot=(math.pi / 2, 0, 0), verts=12)
# câble d'alimentation vers la machine voisine (gaine)
cyl(12, 2 * dy, (-dx + 30, 0, H - 40), "caoutchouc", 1, rot=(math.pi / 2, 0, 0), verts=12)
lumiere((dx + 2, -dy + 50, H - 30), 0)
decal_tri(40, (0, -dy - 0.6, H - 50), "attention", "-Y") if False else None
decal((min(140, 2 * dx - 60), 14), (0, -dy - 6.6, Z0 + 30), LOGO, "-Y")

finir("SM_" + NOM, P, [((2 * dx, 2 * dy, H - Z0 + 12), (0, 0, (H + Z0 + 12) / 2)), ((2 * dx + 60, 2 * dy + 60, Z0), (0, 0, Z0 / 2))],
      OUT, [("vue_avant", (900, 800, 650))], cible=(0, 0, H / 2))
print("FINI")
