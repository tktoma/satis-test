"""Supports de câble thermique du Projet Fusion (2026-12-14, méthode du jeu).
Les câbles n'ont pas tous la même taille (Mk1 r 7, Mk2 r 9,5, Mk3 r 11,5) : le collier du support a une ouverture
de r 13,5 et le mod y glisse un manchon en caoutchouc à la taille du plus gros câble posé (SM_ManchonCableMk1/2/3,
posés par le C++ sur le point d'accroche, voir UpdateSupportSleeve dans PFThermalNetwork.cpp).
Fichiers :
- SM_SupportCable        : tête du support au sol. Même repère que PipelineSupport_static du jeu : centre du câble
                           en z = 100 (le Blueprint place ce mesh à Z -100 sous le point d'accroche), bas en z = -14.
- SM_SupportCablePoteau1-4 : poteaux fins, mêmes hauteurs que ceux du jeu (74, 172, 273, 370 cm), bas en z = 0.
- SM_SupportCableMural   : support mural ET de plafond. Mur en x = 0, centre du câble en (60, 0, 0), câble le long de Y.
- SM_ManchonCableMk1/2/3 : manchons, axe X, centrés sur l'origine.
"""
import sys, os, math
os.environ.setdefault("PF_SEUIL", "0")          # 22/12 : pièce vue de près, chanfreins gardés ; ensuite : python3 ../commun/allege_fbx.py <fichier.fbx>
ICI = os.path.dirname(os.path.abspath(__file__))
for d in ("..", os.path.join("..", "..")):
    sys.path.insert(0, os.path.join(ICI, d, "commun"))
from pf_commun import *
import pf_commun as C

OUT = debut(sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/home/claude/m3d/support/out")
R_OUV, R_EXT, L_COL = 13.5, 18.5, 16.0
RX = (0, math.pi / 2, 0)
RY = (math.pi / 2, 0, 0)

def collier(cx, cy, cz, axe, group):
    """Collier : anneau peint + 2 bords chromés + 2 pattes boulonnées de chaque côté."""
    base = cx if axe == "X" else cy
    parts = []
    anneau(0, L_COL, R_OUV, R_EXT, 24, "primaire", parts, axe=axe)
    for s in (-1, 1):
        anneau(s * (L_COL / 2 + 0.8), 1.6, R_OUV + 0.4, R_EXT + 0.6, 24, "chrome", parts, axe=axe)
    for o in parts:
        o.location = (cx, cy, cz) if axe == "X" else (cx, cy, cz)
    # pattes de serrage de part et d'autre (perpendiculaires à l'axe, à l'horizontale)
    for s in (-1, 1):
        if axe == "X":
            box((10, 9, 4), (cx, cy + s * (R_EXT + 3), cz), "acier", 0.8, group=parts)
            cyl(1.8, 7, (cx - 2.5, cy + s * (R_EXT + 3), cz), "chrome", 0.3, verts=8, group=parts)
            cyl(1.8, 7, (cx + 2.5, cy + s * (R_EXT + 3), cz), "chrome", 0.3, verts=8, group=parts)
        else:
            box((9, 10, 4), (cx + s * (R_EXT + 3), cy, cz), "acier", 0.8, group=parts)
            cyl(1.8, 7, (cx + s * (R_EXT + 3), cy - 2.5, cz), "chrome", 0.3, verts=8, group=parts)
            cyl(1.8, 7, (cx + s * (R_EXT + 3), cy + 2.5, cz), "chrome", 0.3, verts=8, group=parts)
    group.extend(parts)

objets = {}

# ---- tête du support au sol
P = []
box((40, 40, 6), (0, 0, -11), "acier", 1.5, group=P)                 # semelle posée sur le poteau
for sx in (-1, 1):
    for sy in (-1, 1):
        cyl(2.2, 3, (sx * 15, sy * 15, -6.5), "chrome", 0.4, verts=8, group=P)
box((14, 14, 72), (0, 0, 28), "acier", 1.5, group=P)                 # fût
box((18, 18, 6), (0, 0, 66), "gris", 1.0, group=P)                    # bague
box((12, 30, 16.5), (0, 0, 74.25), "primaire", 1.0, group=P)          # berceau : enfoncé dans la bague (z 66) jusqu'au collier (z 82,5), sans jour
collier(0, 0, 100, "X", P)
decal((12, 3), (7.1, 0, 30), HAZARD, "+X", group=P)
decal((12, 3), (-7.1, 0, 30), HAZARD, "-X", group=P)
objets["SM_SupportCable"] = P

# ---- poteaux (hauteurs du jeu)
for i, H in enumerate((74, 172, 273, 370), start=1):
    P = []
    box((56, 56, 6), (0, 0, 3), "acier", 1.5, group=P)                 # platine au sol
    for sx in (-1, 1):
        for sy in (-1, 1):
            cyl(2.5, 4, (sx * 22, sy * 22, 7), "chrome", 0.4, verts=8, group=P)
    box((20, 20, H - 6), (0, 0, 6 + (H - 6) / 2), "primaire", 1.5, group=P)
    box((24, 24, 8), (0, 0, 10), "gris", 1.0, group=P)
    decal((16, 3.5), (10.1, 0, 22), HAZARD, "+X", group=P)
    decal((16, 3.5), (-10.1, 0, 22), HAZARD, "-X", group=P)
    objets[f"SM_SupportCablePoteau{i}"] = P

# ---- support mural / de plafond : mur en x = 0, câble en (60, 0, 0) le long de Y
P = []
box((4, 30, 46), (2, 0, 0), "acier", 1.0, group=P)
for sy in (-1, 1):
    for sz in (-1, 1):
        cyl(2.2, 3, (5.2, sy * 10, sz * 17), "chrome", 0.4, rot=RX, verts=8, group=P)
box((36, 10, 12), (22, 0, 0), "primaire", 1.5, group=P)                # bras
box((22, 6, 18), (14, 0, -9), "acier", 1.0, group=P)                   # équerre
box((8, 26, 10), (40.5, 0, 0), "primaire", 1.5, group=P)               # berceau (touche le bras et le collier)
collier(60, 0, 0, "Y", P)
decal((14, 3), (22, 5.1, 0), HAZARD, "+Y", group=P)
decal((14, 3), (22, -5.1, 0), HAZARD, "-Y", group=P)
objets["SM_SupportCableMural"] = P

# ---- manchons
for mk, r in ((1, 7.0), (2, 9.5), (3, 11.5)):
    P = []
    r_in = r + (1.0 if mk == 3 else 0.3)          # le blindage du Mk3 a des bosses (r 12,4)
    anneau(0, 20, r_in, R_OUV - 0.1, 20, "caoutchouc", P)
    for s in (-1, 1):
        anneau(s * 9.5, 1.6, r_in, R_OUV + 1.2, 20, "caoutchouc", P)
    objets[f"SM_ManchonCableMk{mk}"] = P

noms_du_jeu()
final = {}
for name, parts in objets.items():
    o = join(parts, name); bilan(o); export([o], os.path.join(OUT, name + ".fbx")); final[name] = o

# Rendu : support au sol (poteau 1 + tête) avec un câble Mk2 et son manchon, support mural avec un Mk3
for o in final.values(): o.hide_render = True
def montre(name, loc, rot=(0, 0, 0)):
    o = final[name]; d = o.copy(); d.data = o.data; C.sc.collection.objects.link(d)
    d.location = loc; d.rotation_euler = rot; d.hide_render = False; return d
montre("SM_SupportCablePoteau1", (0, 0, 0))
montre("SM_SupportCable", (0, 0, 75))           # tête : z = 175 - 100
montre("SM_ManchonCableMk2", (0, 0, 175))
bpy.ops.mesh.primitive_cylinder_add(radius=9.5, depth=260, location=(0, 0, 175), rotation=RX, vertices=24)
cab = bpy.context.object; cab.data.materials.append(C.MAT); uv_into_cell(cab, "caoutchouc")
# mur + support mural à côté
bpy.ops.mesh.primitive_cube_add(size=1, location=(-2, 180, 150)); w = bpy.context.object; w.scale = (4, 160, 300)
montre("SM_SupportCableMural", (0, 180, 175))
montre("SM_ManchonCableMk3", (60, 180, 175), (0, 0, math.pi / 2))
bpy.ops.mesh.primitive_cylinder_add(radius=11.5, depth=200, location=(60, 180, 175), rotation=RY, vertices=24)
cab3 = bpy.context.object; cab3.data.materials.append(C.MAT); uv_into_cell(cab3, "gris")
rendus(OUT, [("supports_vue", (260, -230, 260)), ("support_pres", (70, -70, 190))], target=(20, 60, 150), res=(1000, 700))
print("FINI")
