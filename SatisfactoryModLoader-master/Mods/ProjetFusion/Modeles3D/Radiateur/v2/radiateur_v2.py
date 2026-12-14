"""Radiateur du Projet Fusion, version 2 : méthode du jeu.
- Un seul matériau principal, MI_Factory_Base_01 : chaque pièce a ses UV dans une case de la grille 3 x 3
  (peinture principale / secondaire, acier foncé, chrome, métal gris, caoutchouc, lumière).
- Décalques flottants DecalColor_Masked (planche ColorAtlas) : bandes de danger, panneau « chaleur », logo FICSIT.
- Pièces FICSIT du fichier communautaire SF_CommonParts.blend (David Gillen, libre pour les mods Satisfactory) :
  pieds, prise électrique compacte, lampe.
Unités : cm (échelle de scène 0,01). Origine au sol, +X = face avant. Sorties : FBX + rendus.
"""
import bpy, bmesh, math, os, sys
from mathutils import Vector, Euler, Matrix

KIT = "/home/claude/ModelingTools/SF_CommonParts.blend"
OUT = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/home/claude/modeles/out_v2"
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

body_parts, fan_parts = [], []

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
decal((40, 40), (155.6, -40, Z0 + 75), (1304, 1579, 1511, 1762), "+X")      # panneau « attention »
decal((90, 22), (155.6, -40, Z0 + 32), (0, 1805, 520, 2040), "+X")          # bande de danger sous l'armoire
power = kit("PowerConnector_Compact", (160, 85, 175), -90)                  # prise : composant électrique en (160, 85, 175)
lamp = kit("LightCage_Simple", (171, -40, Z0 + 180), 0)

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

# ------------------------------------------------------------------ assemblage, matériaux aux noms du jeu, export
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
body = join(body_parts, "SM_Radiateur")
fan = join(fan_parts, "SM_Radiateur_Ventilateur")
bpy.ops.mesh.primitive_cube_add(size=1, location=(0, 0, (TOP + 50) / 2))
col = bpy.context.object; col.scale = (360, 360, TOP + 50); bpy.ops.object.transform_apply(scale=True)
col.name = "UCX_SM_Radiateur_00"; col.display_type = "WIRE"; col.hide_render = True

tris = lambda o: sum(len(p.vertices) - 2 for p in o.data.polygons)
mn = [min((body.matrix_world @ v.co)[i] for v in body.data.vertices) for i in range(3)]
mx = [max((body.matrix_world @ v.co)[i] for v in body.data.vertices) for i in range(3)]
for o in []: pass
print("TRIANGLES", tris(body), tris(fan), "BOITE cm", [round(v) for v in mn], [round(v) for v in mx])
print("SLOTS", [m.name for m in body.data.materials])

def export(objs, path):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs: o.select_set(True)
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, apply_unit_scale=True, apply_scale_options="FBX_SCALE_UNITS",
                             axis_forward="-Z", axis_up="Y", mesh_smooth_type="FACE", add_leaf_bones=False, bake_anim=False)
export([body, col], os.path.join(OUT, "SM_Radiateur.fbx"))
export([fan], os.path.join(OUT, "SM_Radiateur_Ventilateur.fbx"))
fan.location = (0, 0, FAN_Z)

# ------------------------------------------------------------------ rendus : on cache le reste du kit
for o in KIT_OBJS:
    try: o.hide_render = True
    except Exception: pass
for o in list(sc.objects):
    if o.type == "LIGHT" or o.type == "CAMERA": o.hide_render = True
bpy.ops.mesh.primitive_plane_add(size=5000, location=(0, 0, -0.1))
g = bpy.context.object; gm = bpy.data.materials.new("Sol"); gm.use_nodes = True
gm.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.22, 0.24, 0.22, 1); g.data.materials.append(gm)
w = bpy.data.worlds.new("Ciel"); sc.world = w; w.use_nodes = True
w.node_tree.nodes["Background"].inputs["Color"].default_value = (0.55, 0.65, 0.8, 1); w.node_tree.nodes["Background"].inputs["Strength"].default_value = 0.8
bpy.ops.object.light_add(type="SUN", rotation=(math.radians(50), math.radians(10), math.radians(35))); bpy.context.object.data.energy = 3.5
sc.render.engine = "CYCLES"; sc.cycles.device = "CPU"; sc.cycles.samples = 24; sc.cycles.use_denoising = True
sc.render.resolution_x, sc.render.resolution_y = 900, 700
bpy.ops.object.camera_add(); cam = bpy.context.object; sc.camera = cam; cam.data.lens = 35; cam.data.clip_end = 100000
target = Vector((0, 0, 180))
for name, pos in (("v2_avant", (950, -550, 500)), ("v2_arriere", (-800, 700, 650))):
    cam.location = pos; cam.rotation_euler = (target - Vector(pos)).to_track_quat("-Z", "Y").to_euler()
    sc.render.filepath = os.path.join(OUT, name + ".png"); bpy.ops.render.render(write_still=True)
print("FINI")
