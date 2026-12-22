"""Réservoir de froid du Projet Fusion, version 2 (2026-12-14) : méthode du jeu (voir pf_commun.py).
- Cuve isolée verticale sur dalle et pieds FICSIT, dôme avec soupape, échelle à l'arrière.
- Jauge lumineuse derrière une fenêtre en façade (+X) : mesh séparé SM_ReservoirFroid_Jauge, pivot en bas,
  étirée en hauteur par le C++ selon le froid stocké.
- Raccord thermique sur le côté +Y (Unreal) à 1,5 m : conduite + embase ; le port du Blueprint se pose dessus.
- Décalques en triangle exact : « attention » et « froid » (flocon).
Unités : cm. Origine au sol, +X = face avant. Attention : +Y de Blender = -Y d'Unreal.
"""
import sys, os, math
os.environ.setdefault("PF_SEUIL", "0")          # 22/12 : pièce vue de près, chanfreins gardés ; ensuite : python3 ../commun/allege_fbx.py <fichier.fbx>
ICI = os.path.dirname(os.path.abspath(__file__))
for d in ("..", os.path.join("..", "..")):          # Modeles3D/commun, depuis Modeles3D/X ou Modeles3D/X/vN
    sys.path.insert(0, os.path.join(ICI, d, "commun"))
from pf_commun import *
import pf_commun as C
import bpy, bmesh
from mathutils import Vector, Euler, Matrix

OUT = debut(sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/home/claude/m3d/reservoir_v2/out")
body_parts, fan_parts = C.body_parts, C.fan_parts
# ------------------------------------------------------------------ pieds FICSIT + dalle (comme le radiateur)
FOOT_H = 25.0
for sx in (-1, 1):
    for sy in (-1, 1):
        for ang in (0, 90, 180, 270):
            r = Matrix.Rotation(math.radians(ang), 3, "Z")
            a, b = r @ Vector((1, 0, 0)), r @ Vector((0, -1, 0))
            want = {(-sx, 0), (0, -sy)}
            got = {(round(a.x), round(a.y)), (round(b.x), round(b.y))}
            if got == want: kit("Foot_Bar_Corner", (sx * 175, sy * 175, 0), ang); break
for s in (-1, 1):
    for t in (-75, 0, 75):
        kit("Foot_Bar_CrossSection", (t, s * 175, 0), 0)
        kit("Foot_Bar_CrossSection", (s * 175, t, 0), 90)
box((340, 340, 20), (0, 0, FOOT_H + 10), "acier", 3)
Z0 = FOOT_H + 20          # dessus de la dalle (45)

# ------------------------------------------------------------------ cuve isolée (peinture secondaire), cerclages acier
R = 115.0
TANK_TOP = 395.0
cyl(R + 6, 22, (0, 0, Z0 + 11), "acier", 2, verts=48)                    # embase
cyl(R, TANK_TOP - Z0 - 22, (0, 0, (TANK_TOP + Z0 + 22) / 2), "secondaire", 2, verts=48)
for z in (125, 205, 285, 365):
    cyl(R + 5, 10, (0, 0, z), "acier", 1, verts=48)

# dôme : demi-sphère aplatie
bpy.ops.mesh.primitive_uv_sphere_add(radius=R, segments=48, ring_count=24, location=(0, 0, 0))
o = bpy.context.object; o.scale = (1, 1, 0.35); bpy.ops.object.transform_apply(scale=True)
bm = bmesh.new(); bm.from_mesh(o.data)
bmesh.ops.delete(bm, geom=[v for v in bm.verts if v.co.z < -0.5], context="VERTS")
bm.to_mesh(o.data); bm.free()
o.location = (0, 0, TANK_TOP); bpy.ops.object.transform_apply(location=True)
finish(o, "secondaire", 0, body_parts)
DOME_TOP = TANK_TOP + R * 0.35

# soupape et trou d'homme sur le dôme
cyl(42, 10, (0, 0, DOME_TOP - 2), "acier", 1.5, verts=32)
cyl(13, 36, (0, 0, DOME_TOP + 20), "chrome", 1, verts=20)
cyl(24, 5, (0, 0, DOME_TOP + 30), "gris", 0, verts=24, tube=5)
for a in (0, 90):
    box((44, 4, 4), (0, 0, DOME_TOP + 30), "gris", 0, rot=(0, 0, math.radians(a)))
cyl(17, 6, (0, 0, DOME_TOP + 40), "acier", 1, verts=20)

# nervures verticales (isolation), sauf devant (fenêtre), à droite (+Y, raccord) et derrière (échelle)
for i in range(18):
    a = i * 2 * math.pi / 18
    deg = math.degrees(a) % 360
    if min(abs(deg - 0), abs(deg - 360)) < 25 or abs(deg - 270) < 25 or abs(deg - 180) < 25: continue
    c = Vector((math.cos(a) * (R + 2), math.sin(a) * (R + 2), (Z0 + 22 + TANK_TOP) / 2))
    box((6, 9, TANK_TOP - Z0 - 40), tuple(c), "gris", 1, rot=(0, 0, a))

# ------------------------------------------------------------------ fenêtre de la jauge (face avant, +X)
WIN_Z0, WIN_Z1 = 110.0, 350.0
box((16, 50, WIN_Z1 - WIN_Z0 + 24), (R + 3, 0, (WIN_Z0 + WIN_Z1) / 2), "acier", 2)        # cadre
box((2, 34, WIN_Z1 - WIN_Z0 + 4), (R + 11.5, 0, (WIN_Z0 + WIN_Z1) / 2), "caoutchouc", 0)   # fond sombre
for k in range(5):                                                                        # graduations
    z = WIN_Z0 + k * (WIN_Z1 - WIN_Z0) / 4
    box((3, 9, 3), (R + 12, -21, z), "chrome", 0)
decal_tri(40, (R + 11.6, 0, WIN_Z1 + 38), "froid", "+X")                                 # « froid » (flocon)
lamp = kit("LightCage_Simple", (R + 22, 0, WIN_Z0 - 30), 0)

# jauge (mesh séparé, pivot en bas) : remplie selon le froid stocké
bpy.ops.mesh.primitive_cube_add(size=1, location=(0, 0, (WIN_Z1 - WIN_Z0) / 2))   # pivot en bas
g = bpy.context.object; g.scale = (3, 26, WIN_Z1 - WIN_Z0); bpy.ops.object.transform_apply(location=True, scale=True)
g.data.materials.clear(); g.data.materials.append(C.MAT); uv_into_cell(g, "lumiere"); fan_parts.append(g)
GAUGE_POS = (R + 13, 0, WIN_Z0)

# ------------------------------------------------------------------ échelle à l'arrière (-X)
LX = -(R + 20)
for s in (-1, 1):
    box((5, 5, DOME_TOP - 20 - Z0), (LX, s * 22, (DOME_TOP - 20 + Z0) / 2), "primaire", 1)
    for z in (140, 300, DOME_TOP - 30):
        box((20, 4, 4), (LX + 10, s * 22, z), "primaire", 0.5)               # attaches sur la cuve
for z in range(int(Z0 + 30), int(DOME_TOP - 25), 30):
    cyl(2.2, 44, (LX, 0, z), "acier", 0, rot=(math.pi / 2, 0, 0), verts=10)

# ------------------------------------------------------------------ raccord thermique, côté Blender -Y (= +Y dans Unreal), à 1,5 m
# Le port (composant PFThermalConnection du Blueprint) se pose en (0, 200, 150) Unreal, tourné vers +Y ;
# son modèle occupe les 24 cm derrière ce point (y Blender -176 à -200), juste devant l'embase.
PORT_Z = 150.0
PORT = (0.0, -200.0, PORT_Z)
cyl(22, 64, (0, -(R + 30), PORT_Z), "gris", 1.5, rot=(math.pi / 2, 0, 0), verts=24)        # conduite depuis la cuve
cyl(30, 10, (0, -(R + 4), PORT_Z), "acier", 1, rot=(math.pi / 2, 0, 0), verts=24)          # collet sur la cuve
box((84, 8, 84), (0, -172, PORT_Z), "acier", 1.5)                                         # embase du port (face à y = -176)
for dx in (-30, 30):                                                                      # jambes de force vers la dalle
    box((8, 8, PORT_Z - 42 - Z0), (dx, -172, (PORT_Z - 42 + Z0) / 2), "primaire", 1)
box((44, 4, 40), (0, -(R + 1), PORT_Z + 80), "primaire", 1.5)                              # plaque « attention »
decal_tri(34, (0, -(R + 3.2), PORT_Z + 80), "attention", "-Y")

# ------------------------------------------------------------------ décalques de la dalle
HAZ = (0, 1805, 1500, 2040); LOGO = (1664, 917, 2041, 1012)
decal((300, 16), (170.6, 0, FOOT_H + 10), HAZ, "+X")
decal((110, 16), (0, -170.6, FOOT_H + 10), LOGO, "-Y")
decal((110, 16), (0, 170.6, FOOT_H + 10), LOGO, "+Y")

# ------------------------------------------------------------------ assemblage, export
noms_du_jeu()
for o in body_parts:
    zs = [(o.matrix_world @ v.co).z for v in o.data.vertices]
    if zs and min(zs) < -1: print("SOUS LE SOL", o.name, round(min(zs)))
body = join(body_parts, "SM_ReservoirFroid")
gauge = join(fan_parts, "SM_ReservoirFroid_Jauge")
TOP = DOME_TOP + 45
col = collision_boite("SM_ReservoirFroid", (360, 360, TOP), (0, 0, TOP / 2))
bilan(body); bilan(gauge)
export([body, col], os.path.join(OUT, "SM_ReservoirFroid.fbx"))
export([gauge], os.path.join(OUT, "SM_ReservoirFroid_Jauge.fbx"))
gauge.location = GAUGE_POS; gauge.scale = (1, 1, 0.65)          # aperçu : rempli aux 2/3
try:
    bpy.ops.import_scene.fbx(filepath=next((q for q in (os.path.join(ICI, "..", "port", "out", "SM_PortThermique.fbx"), os.path.join(ICI, "..", "..", "PortThermique", "SM_PortThermique.fbx")) if os.path.exists(q)), ""))
    for o in bpy.context.selected_objects:
        o.location = PORT; o.rotation_euler = (o.rotation_euler.x, o.rotation_euler.y, -math.pi / 2)
        for i in range(len(o.data.materials)): o.data.materials[i] = C.MAT if i == 0 else C.DECAL
except Exception as e: print("pas d'aperçu du port", e)
rendus(OUT, [("v2_avant", (900, -600, 520)), ("v2_port", (450, -650, 300)), ("v2_arriere", (-700, 800, 650))], target=(0, 0, 230))
print("FINI")
