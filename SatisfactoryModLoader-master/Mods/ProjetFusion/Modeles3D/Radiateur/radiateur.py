"""Radiateur du Projet Fusion — modèle FICSIT (formes simples), 4 x 4 x 3,9 m.
Repère : origine au sol au centre, +X = face avant (panneau et prise), +Z = haut. Unités : mètres (export FBX en cm).
Sorties : SM_Radiateur.fbx (corps + collision UCX) et SM_Radiateur_Ventilateur.fbx (hélice, à faire tourner),
plus des rendus de contrôle.
"""
import bpy, math, sys, os
from mathutils import Vector

OUT = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/home/claude/modeles/out"
os.makedirs(OUT, exist_ok=True)

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene

# ------------------------------------------------------------------ matériaux (noms = slots à remplir dans UE)
MATS = {
    "M_PF_Orange":      ((0.90, 0.38, 0.06), 0.25, 0.45, None),
    "M_PF_AcierFonce":  ((0.06, 0.065, 0.07), 0.80, 0.45, None),
    "M_PF_AcierClair":  ((0.50, 0.52, 0.54), 0.70, 0.35, None),
    "M_PF_Cuivre":      ((0.80, 0.42, 0.24), 1.00, 0.30, None),
    "M_PF_Beton":       ((0.40, 0.40, 0.38), 0.00, 0.90, None),
    "M_PF_Jaune":       ((0.95, 0.70, 0.04), 0.10, 0.55, None),
    "M_PF_Ecran":       ((0.05, 0.60, 0.90), 0.00, 0.30, (0.1, 0.8, 1.0)),
}
mat = {}
for name, (col, metal, rough, emit) in MATS.items():
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    p = m.node_tree.nodes["Principled BSDF"]
    p.inputs["Base Color"].default_value = (*col, 1)
    p.inputs["Metallic"].default_value = metal
    p.inputs["Roughness"].default_value = rough
    if emit:
        p.inputs["Emission Color"].default_value = (*emit, 1)
        p.inputs["Emission Strength"].default_value = 4.0
    mat[name] = m

parts_body, parts_fan = [], []

def finish(obj, material, bevel, group):
    obj.data.materials.append(mat[material])
    if bevel > 0:
        mod = obj.modifiers.new("Bevel", "BEVEL")
        mod.width = bevel
        mod.segments = 2
        mod.limit_method = "ANGLE"
    group.append(obj)
    return obj

def box(size, loc, material, bevel=0.02, rot=(0, 0, 0), group=None):
    bpy.ops.mesh.primitive_cube_add(size=1, location=loc, rotation=rot)
    o = bpy.context.object
    o.scale = size
    bpy.ops.object.transform_apply(scale=True)
    return finish(o, material, bevel, parts_body if group is None else group)

def cyl(radius, depth, loc, material, bevel=0.015, rot=(0, 0, 0), verts=32, group=None, tube=0.0):
    bpy.ops.mesh.primitive_cylinder_add(radius=radius, depth=depth, location=loc, rotation=rot, vertices=verts,
                                        end_fill_type="NOTHING" if tube > 0 else "NGON")
    o = bpy.context.object
    if tube > 0:   # tube ouvert avec une épaisseur
        sol = o.modifiers.new("Epaisseur", "SOLIDIFY"); sol.thickness = tube; sol.offset = 1.0
    return finish(o, material, bevel, parts_body if group is None else group)

H_BASE = 0.30      # dalle
H_TOP = 3.40       # haut des colonnes
HALF = 2.0

# ------------------------------------------------------------------ socle
box((4.0, 4.0, H_BASE), (0, 0, H_BASE / 2), "M_PF_Beton", 0.04)
# bande de danger : blocs jaunes et noirs inclinés tout autour du socle
STRIPE_H, STRIPE_W = 0.10, 0.20
for side in range(4):
    ang = side * math.pi / 2
    n = int(4.0 / STRIPE_W)
    for i in range(n):
        t = -2.0 + STRIPE_W * (i + 0.5)
        local = Vector((HALF + 0.005, t, H_BASE - STRIPE_H / 2 - 0.03))
        local.rotate(__import__("mathutils").Euler((0, 0, ang)))
        box((0.02, STRIPE_W, STRIPE_H), tuple(local), "M_PF_Jaune" if i % 2 == 0 else "M_PF_AcierFonce", 0.0,
            rot=(0, 0, ang))

# ------------------------------------------------------------------ châssis : 4 colonnes, cadres haut et bas
for sx in (-1, 1):
    for sy in (-1, 1):
        box((0.30, 0.30, H_TOP - H_BASE), (sx * 1.82, sy * 1.82, (H_TOP + H_BASE) / 2), "M_PF_AcierFonce", 0.03)
        box((0.40, 0.40, 0.12), (sx * 1.82, sy * 1.82, H_BASE + 0.06), "M_PF_AcierClair", 0.02)   # pied
for z in (H_BASE + 0.25, H_TOP - 0.12):
    for s in (-1, 1):
        box((3.64, 0.22, 0.22), (0, s * 1.82, z), "M_PF_Orange", 0.025)
        box((0.22, 3.64, 0.22), (s * 1.82, 0, z), "M_PF_Orange", 0.025)

# ------------------------------------------------------------------ cœur : échangeur cylindrique
cyl(0.75, 2.7, (0, 0, H_BASE + 1.35), "M_PF_AcierClair", 0.02)
for z in (0.75, 1.65, 2.55):
    cyl(0.80, 0.12, (0, 0, z), "M_PF_Orange", 0.01)   # cerclages
cyl(0.55, 0.25, (0, 0, H_BASE + 2.8), "M_PF_AcierFonce", 0.02)

# ------------------------------------------------------------------ batteries d'ailettes (cuivre) sur 3 faces : -X, +Y, -Y
FIN_T, FIN_STEP, FIN_D = 0.03, 0.12, 0.30
Z0, Z1 = H_BASE + 0.45, H_TOP - 0.30
def fin_bank(face_ang):
    rot = __import__("mathutils").Euler((0, 0, face_ang))
    span = 3.20
    n = int(span / FIN_STEP)
    for i in range(n + 1):
        t = -span / 2 + i * FIN_STEP
        c = Vector((1.62, t, (Z0 + Z1) / 2)); c.rotate(rot)
        box((FIN_D, FIN_T, Z1 - Z0), tuple(c), "M_PF_Cuivre", 0.0, rot=(0, 0, face_ang))
    # collecteurs haut et bas + brides
    for z in (Z0 - 0.06, Z1 + 0.06):
        c = Vector((1.62, 0, z)); c.rotate(rot)
        cyl(0.07, 3.30, tuple(c), "M_PF_Cuivre", 0.0, rot=(math.pi / 2, 0, face_ang), verts=16)
        for t in (-1.6, 1.6):
            c2 = Vector((1.62, t, z)); c2.rotate(rot)
            cyl(0.10, 0.05, tuple(c2), "M_PF_AcierFonce", 0.0, rot=(math.pi / 2, 0, face_ang), verts=16)
    # tuyau de liaison vers le cœur
    c = Vector((1.18, 0, Z1 + 0.06)); c.rotate(rot)
    cyl(0.08, 0.85, tuple(c), "M_PF_Cuivre", 0.0, rot=(0, math.pi / 2, face_ang), verts=16)
for ang in (math.pi, math.pi / 2, -math.pi / 2):
    fin_bank(ang)

# ------------------------------------------------------------------ face avant (+X) : armoire de commande
box((0.35, 1.40, 1.70), (1.62, 0, H_BASE + 1.15), "M_PF_Orange", 0.03)
box((0.04, 0.90, 0.55), (1.81, 0, H_BASE + 1.55), "M_PF_AcierFonce", 0.01)
box((0.02, 0.78, 0.43), (1.835, 0, H_BASE + 1.55), "M_PF_Ecran", 0.0)
for i, y in enumerate((-0.35, -0.12, 0.12, 0.35)):
    box((0.04, 0.12, 0.08), (1.81, y, H_BASE + 1.05), "M_PF_Jaune" if i % 2 else "M_PF_AcierFonce", 0.0)
# plaque de la prise électrique (le composant FGPowerConnection va ici : 190, 0, 70 en cm)
box((0.06, 0.40, 0.40), (1.82, 0, H_BASE + 0.40), "M_PF_AcierFonce", 0.01)
cyl(0.10, 0.08, (1.86, 0, H_BASE + 0.40), "M_PF_Jaune", 0.0, rot=(0, math.pi / 2, 0), verts=16)

# ------------------------------------------------------------------ capot du ventilateur (haut)
cyl(1.55, 0.35, (0, 0, H_TOP + 0.175), "M_PF_AcierFonce", 0.0, verts=48, tube=0.08)
cyl(1.55, 0.04, (0, 0, H_TOP + 0.02), "M_PF_AcierFonce", 0.0, verts=48)   # fond du capot
cyl(1.62, 0.12, (0, 0, H_TOP + 0.35 + 0.06), "M_PF_Orange", 0.0, verts=48, tube=0.15)
# grille : barres croisées au-dessus de l'hélice
GZ = H_TOP + 0.47
for k in range(-4, 5):
    L = 2 * math.sqrt(max(1.45 ** 2 - (k * 0.32) ** 2, 0.01))
    box((L, 0.035, 0.035), (0, k * 0.32, GZ), "M_PF_AcierClair", 0.0)
    box((0.035, L, 0.035), (k * 0.32, 0, GZ), "M_PF_AcierClair", 0.0)
cyl(0.30, 0.06, (0, 0, GZ), "M_PF_AcierFonce", 0.0)

# ------------------------------------------------------------------ hélice (mesh séparé, pivot au centre de rotation)
FAN_Z = H_TOP + 0.28
cyl(0.25, 0.18, (0, 0, 0), "M_PF_AcierFonce", 0.01, group=parts_fan)
for b in range(6):
    a = b * math.pi / 3
    c = Vector((0.75, 0, 0)); c.rotate(__import__("mathutils").Euler((0, 0, a)))
    box((1.05, 0.28, 0.025), tuple(c), "M_PF_AcierClair", 0.0, rot=(math.radians(20), 0, a), group=parts_fan)

# ------------------------------------------------------------------ assemblage et export
def join(objs, name):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs:
        o.select_set(True)
        bpy.context.view_layer.objects.active = o
        for m in list(o.modifiers):
            bpy.ops.object.modifier_apply(modifier=m.name)
    bpy.context.view_layer.objects.active = objs[0]
    bpy.ops.object.join()
    o = bpy.context.object
    o.name = name; o.data.name = name
    bpy.ops.object.shade_auto_smooth(angle=math.radians(35))
    return o

body = join(parts_body, "SM_Radiateur")
fan = join(parts_fan, "SM_Radiateur_Ventilateur")

# collision simple (UE la reconnaît par le préfixe UCX_)
bpy.ops.mesh.primitive_cube_add(size=1, location=(0, 0, (H_TOP + 0.5) / 2))
col = bpy.context.object
col.scale = (4.0, 4.0, H_TOP + 0.5)
bpy.ops.object.transform_apply(scale=True)
col.name = "UCX_SM_Radiateur_00"; col.display_type = "WIRE"

def tris(o):
    return sum(len(p.vertices) - 2 for p in o.data.polygons)
print("TRIANGLES corps", tris(body), "hélice", tris(fan))
mn = [min(v.co[i] for v in body.data.vertices) for i in range(3)]
mx = [max(v.co[i] for v in body.data.vertices) for i in range(3)]
print("BOITE (cm) min", [round(v * 100) for v in mn], "max", [round(v * 100) for v in mx])

def export(objs, path):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs: o.select_set(True)
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, apply_unit_scale=True, apply_scale_options="FBX_SCALE_UNITS",
                             axis_forward="-Z", axis_up="Y", mesh_smooth_type="FACE", use_mesh_modifiers=True,
                             add_leaf_bones=False, bake_anim=False)
export([body, col], os.path.join(OUT, "SM_Radiateur.fbx"))
fan.location = (0, 0, 0)
export([fan], os.path.join(OUT, "SM_Radiateur_Ventilateur.fbx"))
fan.location = (0, 0, FAN_Z)   # remis en place pour les rendus
col.hide_render = True

# ------------------------------------------------------------------ rendus de contrôle
bpy.ops.mesh.primitive_plane_add(size=30, location=(0, 0, -0.001))
ground = bpy.context.object
gm = bpy.data.materials.new("Sol"); gm.use_nodes = True
gm.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.22, 0.24, 0.22, 1)
ground.data.materials.append(gm)
world = bpy.data.worlds.new("Ciel"); scene.world = world; world.use_nodes = True
world.node_tree.nodes["Background"].inputs["Color"].default_value = (0.55, 0.65, 0.8, 1)
world.node_tree.nodes["Background"].inputs["Strength"].default_value = 0.8
bpy.ops.object.light_add(type="SUN", rotation=(math.radians(50), math.radians(10), math.radians(35)))
bpy.context.object.data.energy = 3.5
scene.render.engine = "CYCLES"
scene.cycles.device = "CPU"
scene.cycles.samples = 24
scene.cycles.use_denoising = True
scene.render.resolution_x, scene.render.resolution_y = 900, 700
bpy.ops.object.camera_add()
cam = bpy.context.object; scene.camera = cam
cam.data.lens = 35
target = Vector((0, 0, 1.8))
for name, pos in (("vue_avant", (9.5, -5.5, 5.0)), ("vue_arriere", (-8.0, 7.0, 6.5))):
    cam.location = pos
    cam.rotation_euler = (target - Vector(pos)).to_track_quat("-Z", "Y").to_euler()
    scene.render.filepath = os.path.join(OUT, name + ".png")
    bpy.ops.render.render(write_still=True)
print("FINI")
