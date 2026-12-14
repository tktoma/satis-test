"""Réservoir de froid du Projet Fusion : méthode du jeu (comme le radiateur v2).
- Matériau unique MI_Factory_Base_01 (grille 3 x 3 d'UV), décalques DecalColor_Masked, pièces FICSIT du kit communautaire.
- Cuve isolée verticale sur dalle et pieds FICSIT, dôme avec soupape, échelle à l'arrière.
- Jauge lumineuse derrière une fenêtre en façade (+X) : mesh séparé SM_ReservoirFroid_Jauge, pivot en bas,
  étiré en hauteur par le C++ selon le froid stocké.
- Raccord thermique sur le côté +Y à 1,5 m : le port thermique automatique se place sur sa bride (y = 200).
Unités : cm. Origine au sol, +X = face avant. Sorties : FBX + rendus.
"""
import bpy, bmesh, math, os, sys
from mathutils import Vector, Euler, Matrix

KIT = "/home/claude/ModelingTools/SF_CommonParts.blend"
OUT = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/home/claude/m3d/reservoir/out"
os.makedirs(OUT, exist_ok=True)
bpy.ops.wm.open_mainfile(filepath=KIT)
sc = bpy.context.scene
KIT_OBJS = set(bpy.data.objects)

MAT = bpy.data.materials["MI_MyNewMachine"]
DECAL = bpy.data.materials["Decal_Color_Masked"]
DECAL_N = bpy.data.materials["Decal_Normal"]

# Cases de la grille (colonne, ligne depuis le haut de l'image)
CELL = {"primaire": (0, 0), "composite": (1, 0), "caoutchouc": (2, 0),
        "secondaire": (0, 1), "gris": (1, 1), "plastique": (2, 1),
        "chrome": (0, 2), "acier": (1, 2), "lumiere": (2, 2)}

body_parts, fan_parts = [], []   # fan_parts = jauge (mesh séparé)

def uv_into_cell(obj, cell, margin=0.012):
    """Projection cubique (cm), puis mise à l'échelle uniforme dans la case : la pièce prend la matière de la case."""
    col, row = CELL[cell]
    u0, u1 = col / 3 + margin, (col + 1) / 3 - margin
    v0, v1 = 1 - (row + 1) / 3 + margin, 1 - row / 3 - margin
    if cell == "lumiere":   # sous-case « lumière standard » (en bas à gauche de la case)
        u0, u1, v0, v1 = 2 / 3 + 0.01, 2 / 3 + 0.16, 0.01, 0.16
    me = obj.data
    bm = bmesh.new(); bm.from_mesh(me)
    uv = bm.loops.layers.uv.verify()
    coords = []
    for f in bm.faces:
        n = f.normal; ax = max(range(3), key=lambda i: abs(n[i]))
        for l in f.loops:
            p = l.vert.co
            a, b = [(p.y, p.z), (p.x, p.z), (p.x, p.y)][ax]
            l[uv].uv = (a, b); coords.append((a, b))
    mnu = min(c[0] for c in coords); mxu = max(c[0] for c in coords)
    mnv = min(c[1] for c in coords); mxv = max(c[1] for c in coords)
    s = min((u1 - u0) / max(mxu - mnu, 1e-3), (v1 - v0) / max(mxv - mnv, 1e-3))
    for f in bm.faces:
        for l in f.loops:
            a, b = l[uv].uv
            l[uv].uv = (u0 + (a - mnu) * s, v0 + (b - mnv) * s)
    bm.to_mesh(me); bm.free()

def new_obj(name, group):
    o = bpy.context.object
    o.name = name
    group.append(o)
    return o

def finish(o, cell, bevel, group):
    if bevel > 0:
        m = o.modifiers.new("Bevel", "BEVEL"); m.width = bevel; m.segments = 2; m.limit_method = "ANGLE"
        bpy.context.view_layer.objects.active = o
        bpy.ops.object.modifier_apply(modifier="Bevel")
    o.data.materials.clear(); o.data.materials.append(MAT)
    uv_into_cell(o, cell)
    group.append(o)
    return o

def box(size, loc, cell, bevel=2.0, rot=(0, 0, 0), group=None):
    bpy.ops.mesh.primitive_cube_add(size=1, location=loc, rotation=rot)
    o = bpy.context.object; o.scale = size
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    return finish(o, cell, bevel, body_parts if group is None else group)

def cyl(r, depth, loc, cell, bevel=1.5, rot=(0, 0, 0), verts=32, tube=0.0, group=None):
    bpy.ops.mesh.primitive_cylinder_add(radius=r, depth=depth, location=loc, rotation=rot, vertices=verts,
                                        end_fill_type="NOTHING" if tube else "NGON")
    o = bpy.context.object
    if tube:
        m = o.modifiers.new("S", "SOLIDIFY"); m.thickness = tube; m.offset = 1
        bpy.context.view_layer.objects.active = o; bpy.ops.object.modifier_apply(modifier="S")
    return finish(o, cell, bevel, body_parts if group is None else group)

def decal(size, center, rect, normal="+X"):
    """Plan de décalque (DecalColor_Masked) : size = (largeur, hauteur) en cm, haut de l'image vers +Z
    (ou vers +X pour un décalque posé à plat). rect = pixels (x0, y0, x1, y1) dans ColorAtlas 2048."""
    n = {"+X": Vector((1, 0, 0)), "-X": Vector((-1, 0, 0)), "+Y": Vector((0, 1, 0)), "-Y": Vector((0, -1, 0)), "+Z": Vector((0, 0, 1))}[normal]
    up = Vector((1, 0, 0)) if normal == "+Z" else Vector((0, 0, 1))
    right = up.cross(n).normalized()           # vu de face : droite de l'observateur
    w, h = size; c = Vector(center)
    pts = [c - right * w / 2 - up * h / 2, c + right * w / 2 - up * h / 2, c + right * w / 2 + up * h / 2, c - right * w / 2 + up * h / 2]
    x0, y0, x1, y1 = rect
    uvs = [(x0, y1), (x1, y1), (x1, y0), (x0, y0)]
    me = bpy.data.meshes.new("decal"); me.from_pydata([tuple(p) for p in pts], [], [(0, 1, 2, 3)]); me.update()
    if me.polygons[0].normal.dot(n) < 0:
        me.from_pydata([], [], []) if False else None
        me.polygons[0].flip()
    uvl = me.uv_layers.new().data
    poly = me.polygons[0]
    for li, vi in zip(poly.loop_indices, poly.vertices):
        px, py = uvs[vi]; uvl[li].uv = (px / 2048, 1 - py / 2048)
    o = bpy.data.objects.new("decal", me); sc.collection.objects.link(o)
    me.materials.append(DECAL)
    body_parts.append(o)
    return o

def kit(name, loc, rot_z_deg):
    src = bpy.data.objects[name]
    o = src.copy(); o.data = src.data.copy(); sc.collection.objects.link(o)
    for m in list(o.modifiers):
        bpy.context.view_layer.objects.active = o
        try: bpy.ops.object.modifier_apply(modifier=m.name)
        except Exception: o.modifiers.remove(m)
    o.location = loc; o.rotation_euler = (0, 0, math.radians(rot_z_deg))
    body_parts.append(o)
    return o


def kit(name, loc, rot_z_deg):
    src = bpy.data.objects[name]
    o = src.copy(); o.data = src.data.copy(); sc.collection.objects.link(o)
    for m in list(o.modifiers):
        bpy.context.view_layer.objects.active = o
        try: bpy.ops.object.modifier_apply(modifier=m.name)
        except Exception: o.modifiers.remove(m)
    o.location = loc; o.rotation_euler = (0, 0, math.radians(rot_z_deg))
    body_parts.append(o)
    return o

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
    if min(abs(deg - 0), abs(deg - 360)) < 25 or abs(deg - 90) < 25 or abs(deg - 180) < 25: continue
    c = Vector((math.cos(a) * (R + 2), math.sin(a) * (R + 2), (Z0 + 22 + TANK_TOP) / 2))
    box((6, 9, TANK_TOP - Z0 - 40), tuple(c), "gris", 1, rot=(0, 0, a))

# ------------------------------------------------------------------ fenêtre de la jauge (face avant, +X)
WIN_Z0, WIN_Z1 = 110.0, 350.0
box((16, 50, WIN_Z1 - WIN_Z0 + 24), (R + 3, 0, (WIN_Z0 + WIN_Z1) / 2), "acier", 2)        # cadre
box((2, 34, WIN_Z1 - WIN_Z0 + 4), (R + 11.5, 0, (WIN_Z0 + WIN_Z1) / 2), "caoutchouc", 0)   # fond sombre
for k in range(5):                                                                        # graduations
    z = WIN_Z0 + k * (WIN_Z1 - WIN_Z0) / 4
    box((3, 9, 3), (R + 12, -21, z), "chrome", 0)
decal((40, 40), (R + 11.6, 0, WIN_Z1 + 40), (1304, 1579, 1511, 1762), "+X")              # « attention »
lamp = kit("LightCage_Simple", (R + 22, 0, WIN_Z0 - 30), 0)

# jauge (mesh séparé, pivot en bas) : remplie selon le froid stocké
bpy.ops.mesh.primitive_cube_add(size=1, location=(0, 0, 0.5))
g = bpy.context.object; g.scale = (3, 26, WIN_Z1 - WIN_Z0); bpy.ops.object.transform_apply(location=True, scale=True)
g.data.materials.clear(); g.data.materials.append(MAT); uv_into_cell(g, "lumiere"); fan_parts.append(g)
GAUGE_POS = (R + 13, 0, WIN_Z0)

# ------------------------------------------------------------------ échelle à l'arrière (-X)
LX = -(R + 20)
for s in (-1, 1):
    box((5, 5, DOME_TOP - 20 - Z0), (LX, s * 22, (DOME_TOP - 20 + Z0) / 2), "primaire", 1)
    for z in (140, 300, DOME_TOP - 30):
        box((20, 4, 4), (LX + 10, s * 22, z), "primaire", 0.5)               # attaches sur la cuve
for z in range(int(Z0 + 30), int(DOME_TOP - 25), 30):
    cyl(2.2, 44, (LX, 0, z), "acier", 0, rot=(math.pi / 2, 0, 0), verts=10)

# ------------------------------------------------------------------ raccord thermique (+Y, 1,5 m) : le port automatique s'y place
PORT_Z = 150.0
cyl(22, 80, (0, R + 35, PORT_Z), "gris", 1.5, rot=(math.pi / 2, 0, 0), verts=24)
cyl(30, 10, (0, R + 10, PORT_Z), "acier", 1, rot=(math.pi / 2, 0, 0), verts=24)
cyl(34, 8, (0, 196, PORT_Z), "acier", 1, rot=(math.pi / 2, 0, 0), verts=32)            # bride, face extérieure à y = 200
for k in range(8):
    a = k * math.pi / 4
    cyl(3.5, 4, (math.cos(a) * 27, 201, PORT_Z + math.sin(a) * 27), "chrome", 0, rot=(math.pi / 2, 0, 0), verts=8)
box((40, 4, 40), (0, R + 1, PORT_Z + 75), "primaire", 1.5)                              # plaque « attention »
decal((30, 30), (0, R + 3.2, PORT_Z + 75), (1304, 1579, 1511, 1762), "+Y")

# ------------------------------------------------------------------ décalques de la dalle
HAZ = (0, 1805, 1500, 2040); LOGO = (1664, 917, 2041, 1012)
decal((300, 16), (170.6, 0, FOOT_H + 10), HAZ, "+X")
decal((110, 16), (0, -170.6, FOOT_H + 10), LOGO, "-Y")
decal((110, 16), (0, 170.6, FOOT_H + 10), LOGO, "+Y")
decal((110, 16), (-170.6, 0, FOOT_H + 10), LOGO, "-X") if False else None

# ------------------------------------------------------------------ assemblage, export
for m, n in ((MAT, "MI_Factory_Base_01"), (DECAL, "DecalColor_Masked"), (DECAL_N, "Decal_Normal")):
    m.name = n

def join(objs, name):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs: o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    bpy.ops.object.join()
    o = bpy.context.object; o.name = name; o.data.name = name
    return o

for o in body_parts:
    zs = [(o.matrix_world @ v.co).z for v in o.data.vertices]
    if zs and min(zs) < -1: print("SOUS LE SOL", o.name, round(min(zs)))
body = join(body_parts, "SM_ReservoirFroid")
gauge = join(fan_parts, "SM_ReservoirFroid_Jauge")
TOP = DOME_TOP + 45
bpy.ops.mesh.primitive_cube_add(size=1, location=(0, 0, TOP / 2))
col = bpy.context.object; col.scale = (360, 360, TOP); bpy.ops.object.transform_apply(scale=True)
col.name = "UCX_SM_ReservoirFroid_00"; col.display_type = "WIRE"; col.hide_render = True

tris = lambda o: sum(len(p.vertices) - 2 for p in o.data.polygons)
mn = [min((body.matrix_world @ v.co)[i] for v in body.data.vertices) for i in range(3)]
mx = [max((body.matrix_world @ v.co)[i] for v in body.data.vertices) for i in range(3)]
print("TRIANGLES", tris(body), tris(gauge), "BOITE cm", [round(v) for v in mn], [round(v) for v in mx], "JAUGE", GAUGE_POS)
print("SLOTS", [m.name for m in body.data.materials])

def export(objs, path):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs: o.select_set(True)
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, apply_unit_scale=True, apply_scale_options="FBX_SCALE_UNITS",
                             axis_forward="-Z", axis_up="Y", mesh_smooth_type="FACE", add_leaf_bones=False, bake_anim=False)
export([body, col], os.path.join(OUT, "SM_ReservoirFroid.fbx"))
export([gauge], os.path.join(OUT, "SM_ReservoirFroid_Jauge.fbx"))
gauge.location = GAUGE_POS; gauge.scale = (1, 1, 0.65)          # aperçu : réservoir rempli aux 2/3

# ------------------------------------------------------------------ rendus
for o in KIT_OBJS:
    try: o.hide_render = True
    except Exception: pass
for o in list(sc.objects):
    if o.type == "LIGHT" or o.type == "CAMERA": o.hide_render = True
bpy.ops.mesh.primitive_plane_add(size=5000, location=(0, 0, -0.1))
gp = bpy.context.object; gm = bpy.data.materials.new("Sol"); gm.use_nodes = True
gm.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.22, 0.24, 0.22, 1); gp.data.materials.append(gm)
w = bpy.data.worlds.new("Ciel"); sc.world = w; w.use_nodes = True
w.node_tree.nodes["Background"].inputs["Color"].default_value = (0.55, 0.65, 0.8, 1); w.node_tree.nodes["Background"].inputs["Strength"].default_value = 0.8
bpy.ops.object.light_add(type="SUN", rotation=(math.radians(50), math.radians(10), math.radians(35))); bpy.context.object.data.energy = 3.5
sc.render.engine = "CYCLES"; sc.cycles.device = "CPU"; sc.cycles.samples = 24; sc.cycles.use_denoising = True
sc.render.resolution_x, sc.render.resolution_y = 900, 700
bpy.ops.object.camera_add(); cam = bpy.context.object; sc.camera = cam; cam.data.lens = 35; cam.data.clip_end = 100000
target = Vector((0, 0, 230))
for name, pos in (("vue_avant", (900, -600, 520)), ("vue_arriere", (-700, 800, 650))):
    cam.location = pos; cam.rotation_euler = (target - Vector(pos)).to_track_quat("-Z", "Y").to_euler()
    sc.render.filepath = os.path.join(OUT, name + ".png"); bpy.ops.render.render(write_still=True)
print("FINI")
