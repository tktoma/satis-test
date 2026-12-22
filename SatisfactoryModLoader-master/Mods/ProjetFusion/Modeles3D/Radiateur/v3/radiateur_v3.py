"""Radiateur du Projet Fusion, version 3 (2026-12-14) : méthode du jeu (voir pf_commun.py).
Nouveau : boîtier de raccordement thermique en façade (+X), sous la prise électrique ; le port thermique
(composant PFThermalConnection du Blueprint) se pose dessus, le modèle SM_PortThermique est ajouté par le code.
Décalques « attention » en triangle exact (plus de bout de triangle voisin).
"""
import sys, os, math
os.environ.setdefault("PF_SEUIL", "0")          # 22/12 : pièce vue de près, chanfreins gardés ; ensuite : python3 ../commun/allege_fbx.py <fichier.fbx>
ICI = os.path.dirname(os.path.abspath(__file__))
for d in ("..", os.path.join("..", "..")):          # Modeles3D/commun, depuis Modeles3D/X ou Modeles3D/X/vN
    sys.path.insert(0, os.path.join(ICI, d, "commun"))
from pf_commun import *
import pf_commun as C
from mathutils import Vector, Euler, Matrix

OUT = debut(sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/home/claude/m3d/radiateur_v3/out")
body_parts, fan_parts = C.body_parts, C.fan_parts
# ------------------------------------------------------------------ pieds FICSIT (pièces du kit) + châssis
FOOT_H = 25.0
for sx in (-1, 1):
    for sy in (-1, 1):
        # Foot_Bar_Corner : branches vers +X et -Y ; on tourne pour viser l'intérieur
        for ang in (0, 90, 180, 270):
            r = Matrix.Rotation(math.radians(ang), 3, "Z")
            if (r @ Vector((1, 0, 0))).x * sx < -0.5 or (r @ Vector((1, 0, 0))).y * sy < -0.5:
                a, b = r @ Vector((1, 0, 0)), r @ Vector((0, -1, 0))
                want = {(-sx, 0), (0, -sy)}
                got = {(round(a.x), round(a.y)), (round(b.x), round(b.y))}
                if got == want: kit("Foot_Bar_Corner", (sx * 175, sy * 175, 0), ang); break
for s in (-1, 1):
    for t in (-75, 0, 75):
        kit("Foot_Bar_CrossSection", (t, s * 175, 0), 0)
        kit("Foot_Bar_CrossSection", (s * 175, t, 0), 90)

box((340, 340, 20), (0, 0, FOOT_H + 10), "acier", 3)            # dalle
Z0 = FOOT_H + 20
TOP = 330.0
for sx in (-1, 1):
    for sy in (-1, 1):
        box((28, 28, TOP - Z0), (sx * 156, sy * 156, (TOP + Z0) / 2), "primaire", 3)
for z in (Z0 + 12, TOP - 10):
    for s in (-1, 1):
        box((340, 22, 22), (0, s * 156, z), "primaire", 2.5)
        box((22, 340, 22), (s * 156, 0, z), "primaire", 2.5)

# ------------------------------------------------------------------ cœur (peinture secondaire, cerclages acier)
cyl(72, TOP - Z0 - 20, (0, 0, (TOP + Z0) / 2), "secondaire", 2)
for z in (90, 170, 250):
    cyl(77, 12, (0, 0, z), "acier", 1)
cyl(55, 25, (0, 0, TOP - 5), "gris", 2)

# ------------------------------------------------------------------ ailettes (chrome) + collecteurs (métal gris) sur -X, +Y, -Y
FZ0, FZ1 = Z0 + 40, TOP - 35
def fin_bank(ang):
    R = Euler((0, 0, ang)).to_matrix()
    for i in range(27):
        t = -130 + i * 10
        c = R @ Vector((140, t, (FZ0 + FZ1) / 2))
        box((26, 2.5, FZ1 - FZ0), tuple(c), "chrome", 0, rot=(0, 0, ang))
    for z in (FZ0 - 6, FZ1 + 6):
        c = R @ Vector((140, 0, z))
        cyl(6.5, 280, tuple(c), "gris", 0, rot=(math.pi / 2, 0, ang), verts=16)
        for t in (-140, 140):
            c2 = R @ Vector((140, t, z))
            cyl(9.5, 5, tuple(c2), "acier", 0, rot=(math.pi / 2, 0, ang), verts=16)
    c = R @ Vector((105, 0, FZ1 + 6))
    cyl(7, 70, tuple(c), "gris", 0, rot=(0, math.pi / 2, ang), verts=16)
for ang in (math.pi, math.pi / 2, -math.pi / 2):
    fin_bank(ang)

# ------------------------------------------------------------------ face avant : armoire (primaire), écran (lumière), prise du kit
box((30, 120, 150), (140, -40, Z0 + 95), "primaire", 2.5)
box((4, 80, 50), (156, -40, Z0 + 130), "acier", 1)
box((2, 70, 40), (158.2, -40, Z0 + 130), "lumiere", 0)
decal_tri(40, (155.6, -40, Z0 + 75), "attention", "+X")                     # panneau « attention »
decal((90, 22), (155.6, -40, Z0 + 32), (0, 1805, 520, 2040), "+X")          # bande de danger sous l'armoire
power = kit("PowerConnector_Compact", (160, 85, 175), -90)                  # prise : composant électrique en (160, 85, 175)
lamp = kit("LightCage_Simple", (171, -40, Z0 + 180), 0)

# boîtier de raccordement thermique (façade, sous la prise) : le port se pose en (194, 85, 105), tourné vers +X
PORT = (194.0, 85.0, 105.0)
box((26, 70, 96), (157, 85, PORT[2]), "primaire", 2.5)                      # boîtier, face avant à x = 170
box((4, 84, 84), (171.5, 85, PORT[2]), "acier", 1)                          # embase du port
cyl(9, 60, (128, 85, PORT[2]), "gris", 0, rot=(0, math.pi / 2, 0), verts=16)   # conduite vers le cœur
for dz in (-38, 38):
    cyl(4, 2, (173.6, 85 - 30, PORT[2] + dz), "chrome", 0, rot=(0, math.pi / 2, 0), verts=10)
    cyl(4, 2, (173.6, 85 + 30, PORT[2] + dz), "chrome", 0, rot=(0, math.pi / 2, 0), verts=10)

# bandes de danger sur la poutre basse avant et logo sur le cœur
decal((300, 18), (167.6, 0, Z0 + 12), (0, 1805, 1500, 2040), "+X")
LOGO = (1664, 917, 2041, 1012)
decal((110, 18), (167.6, 70, TOP - 10), LOGO, "+X")                          # logo FICSIT sur les poutres hautes
decal((110, 18), (0, 167.6, TOP - 10), LOGO, "+Y")
decal((110, 18), (0, -167.6, TOP - 10), LOGO, "-Y")
for ny in ("+Y", "-Y"):                                                       # bandes de danger sur les poutres basses
    decal((300, 18), (0, 167.6 if ny == "+Y" else -167.6, Z0 + 12), (0, 1805, 1500, 2040), ny)

# ------------------------------------------------------------------ capot du ventilateur (secondaire) + grille (acier)
cyl(150, 35, (0, 0, TOP + 17), "secondaire", 0, verts=48, tube=8)
cyl(150, 4, (0, 0, TOP + 2), "acier", 0, verts=48)
cyl(157, 10, (0, 0, TOP + 38), "primaire", 0, verts=48, tube=14)
GZ = TOP + 45
for k in range(-4, 5):
    L = 2 * math.sqrt(max(142 ** 2 - (k * 31) ** 2, 1))
    box((L, 3.5, 3.5), (0, k * 31, GZ), "acier", 0)
    box((3.5, L, 3.5), (k * 31, 0, GZ), "acier", 0)
cyl(28, 6, (0, 0, GZ), "acier", 0)

# ------------------------------------------------------------------ hélice (mesh séparé, pivot sur l'axe)
FAN_Z = TOP + 26
cyl(24, 16, (0, 0, 0), "acier", 1, group=fan_parts)
for b in range(6):
    a = b * math.pi / 3
    c = Euler((0, 0, a)).to_matrix() @ Vector((72, 0, 0))
    box((100, 26, 2.5), tuple(c), "gris", 0, rot=(math.radians(20), 0, a), group=fan_parts)

# ------------------------------------------------------------------ assemblage, export
noms_du_jeu()
for o in body_parts:
    zs = [(o.matrix_world @ v.co).z for v in o.data.vertices]
    if zs and min(zs) < -1: print("SOUS LE SOL", o.name, round(min(zs)))
body = join(body_parts, "SM_Radiateur")
fan = join(fan_parts, "SM_Radiateur_Ventilateur")
col = collision_boite("SM_Radiateur", (360, 360, TOP + 50), (0, 0, (TOP + 50) / 2))
bilan(body); bilan(fan)
export([body, col], os.path.join(OUT, "SM_Radiateur.fbx"))
export([fan], os.path.join(OUT, "SM_Radiateur_Ventilateur.fbx"))
fan.location = (0, 0, FAN_Z)
# aperçu du port (rendu seulement, le jeu l'ajoute lui-même)
import bpy
try:
    bpy.ops.import_scene.fbx(filepath=next((q for q in (os.path.join(ICI, "..", "port", "out", "SM_PortThermique.fbx"), os.path.join(ICI, "..", "..", "PortThermique", "SM_PortThermique.fbx")) if os.path.exists(q)), ""))
    for o in bpy.context.selected_objects: o.location = PORT
except Exception as e: print("pas d'aperçu du port", e)
rendus(OUT, [("v3_avant", (950, -550, 500)), ("v3_port", (520, 160, 230)), ("v3_arriere", (-800, 700, 650))])
print("FINI")
