"""Outils communs aux modèles 3D du Projet Fusion (méthode du jeu).
À importer depuis un script lancé avec le module bpy :  from pf_commun import *  puis  debut(sortie).
- Matériau unique MI_Factory_Base_01 : chaque pièce a ses UV dans une case de la grille 3 x 3.
- Décalques DecalColor_Masked : rectangles (decal) ou triangles exacts (decal_tri) de la planche ColorAtlas_Alb 2048.
- Pièces FICSIT du kit communautaire SF_CommonParts.blend (David Gillen).
Unités : cm. Origine au sol, +X = face avant.
"""
import bpy, bmesh, math, os, sys
from mathutils import Vector, Euler, Matrix

body_parts, fan_parts = [], []
MAT = DECAL = DECAL_N = sc = None
CHANFREIN = 1      # segments des chanfreins (22/12 : 2 → 1, moitié moins de triangles, différence invisible en jeu)
KIT_OBJS = set()
# 22/12 (tktoma : « réduire au maximum les polygones en gardant l'aspect intact ») : un chanfrein de 2 cm ou moins (SEUIL) fait
# 2 pixels à 5 m et triple le nombre de triangles d'une boîte ; un cylindre n'a pas besoin de plus de côtés que son écart au cercle.
SEUIL = float(os.environ.get("PF_SEUIL", 2.01))

def cotes_utiles(r, verts, tol=None):
    """Nombre de côtés suffisant pour un cercle de rayon r : écart au cercle parfait de 2 mm + 0,6 % du rayon, 8 mm au plus."""
    if SEUIL <= 0 or verts <= 8 or r <= 0: return verts
    e = tol or min(0.8, 0.2 + 0.006 * r)
    n = math.pi / math.acos(max(-0.5, 1 - e / r)) if r > e else 6
    return min(verts, max(8, 2 * math.ceil(n / 2)))

def debut(out_dir):
    """Ouvre le kit et prépare les matériaux. Renvoie le dossier de sortie."""
    global MAT, DECAL, DECAL_N, sc, KIT_OBJS
    os.makedirs(out_dir, exist_ok=True)
    bpy.ops.wm.open_mainfile(filepath=KIT)
    sc = bpy.context.scene
    KIT_OBJS = set(bpy.data.objects)
    MAT = bpy.data.materials["MI_MyNewMachine"]
    DECAL = bpy.data.materials["Decal_Color_Masked"]
    DECAL_N = bpy.data.materials["Decal_Normal"]
    body_parts.clear(); fan_parts.clear(); _KITS.clear()
    return out_dir

KIT = "/home/claude/ModelingTools/SF_CommonParts.blend"

# Cases de la grille (colonne, ligne depuis le haut de l'image)
CELL = {"primaire": (0, 0), "composite": (1, 0), "caoutchouc": (2, 0),
        "secondaire": (0, 1), "gris": (1, 1), "plastique": (2, 1),
        "chrome": (0, 2), "acier": (1, 2), "lumiere": (2, 2), "lumiere_vive": (2, 2)}


def uv_into_cell(obj, cell, margin=0.012):
    """Projection cubique (cm), puis mise à l'échelle uniforme dans la case : la pièce prend la matière de la case."""
    col, row = CELL[cell]
    u0, u1 = col / 3 + margin, (col + 1) / 3 - margin
    v0, v1 = 1 - (row + 1) / 3 + margin, 1 - row / 3 - margin
    if cell == "lumiere":   # sous-case « lumière standard » (en bas à gauche de la case)
        u0, u1, v0, v1 = 2 / 3 + 0.01, 2 / 3 + 0.16, 0.01, 0.16
    elif cell == "lumiere_vive":   # sous-case « lumière brillante » (en haut à gauche de la case)
        u0, u1, v0, v1 = 2 / 3 + 0.01, 2 / 3 + 0.16, 1 / 6 + 0.01, 1 / 3 - 0.01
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
    if bevel > 0 and bevel >= SEUIL:
        m = o.modifiers.new("Bevel", "BEVEL"); m.width = bevel; m.segments = CHANFREIN; m.limit_method = "ANGLE"
        bpy.context.view_layer.objects.active = o
        bpy.ops.object.modifier_apply(modifier="Bevel")
    o.data.materials.clear(); o.data.materials.append(MAT)
    uv_into_cell(o, cell)
    group.append(o)
    return o

def _direct(nom, remplit, loc, rot):
    """Même pièce que l'opérateur de Blender, sans passer par lui (10 fois plus rapide quand la scène a 2 000 pièces)."""
    bm = bmesh.new(); remplit(bm); bm.normal_update(); me = bpy.data.meshes.new(nom); bm.to_mesh(me); bm.free(); me.uv_layers.new(name="UVMap")
    o = bpy.data.objects.new(nom, me); sc.collection.objects.link(o); o.matrix_world = Matrix.LocRotScale(Vector(loc), Euler(rot), None)
    return o

def box(size, loc, cell, bevel=2.0, rot=(0, 0, 0), group=None):
    if SEUIL > 0 and bevel < SEUIL:
        o = _direct("Cube", lambda bm: bmesh.ops.create_cube(bm, size=1.0, matrix=Matrix.Diagonal((*size, 1))), loc, rot)
        return finish(o, cell, 0, body_parts if group is None else group)
    bpy.ops.mesh.primitive_cube_add(size=1, location=loc, rotation=rot)
    o = bpy.context.object; o.scale = size
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    return finish(o, cell, bevel, body_parts if group is None else group)

def cyl(r, depth, loc, cell, bevel=1.5, rot=(0, 0, 0), verts=32, tube=0.0, group=None):
    if not tube: verts = cotes_utiles(r, verts)
    if SEUIL > 0 and bevel < SEUIL and not tube:
        o = _direct("Cylinder", lambda bm: bmesh.ops.create_cone(bm, cap_ends=True, segments=verts, radius1=r, radius2=r, depth=depth), loc, rot)
        return finish(o, cell, 0, body_parts if group is None else group)
    bpy.ops.mesh.primitive_cylinder_add(radius=r, depth=depth, location=loc, rotation=rot, vertices=verts,
                                        end_fill_type="NOTHING" if tube else "NGON")
    o = bpy.context.object
    if tube:
        m = o.modifiers.new("S", "SOLIDIFY"); m.thickness = tube; m.offset = 1
        bpy.context.view_layer.objects.active = o; bpy.ops.object.modifier_apply(modifier="S")
    return finish(o, cell, bevel, body_parts if group is None else group)

def decal(size, center, rect, normal="+X", group=None):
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
    (body_parts if group is None else group).append(o)
    return o

_KITS = {}

def kit(name, loc, rot_z_deg, group=None):
    src = bpy.data.objects[name]
    o = src.copy(); o.data = src.data.copy(); sc.collection.objects.link(o)
    for m in list(o.modifiers):
        bpy.context.view_layer.objects.active = o
        try: bpy.ops.object.modifier_apply(modifier=m.name)
        except Exception: o.modifiers.remove(m)
    if SEUIL > 0:                                           # pièce du kit simplifiée à 3 mm près (une fois par pièce)
        if name not in _KITS:
            import pf_allege
            o.location = (0, 0, 0); o.rotation_euler = (0, 0, 0); bpy.context.view_layer.update(); pf_allege.simplifie(o, 0.3, 1.0); _KITS[name] = o.data.copy(); _KITS[name].use_fake_user = True
        else: o.data = _KITS[name].copy()
    o.location = loc; o.rotation_euler = (0, 0, math.radians(rot_z_deg))
    (body_parts if group is None else group).append(o)
    return o


# Triangles de la planche ColorAtlas_Alb (sommets en pixels, mesurés sur la transparence) :
# un rectangle autour d'un triangle attrape le bord du triangle voisin, d'où un décalque en forme de triangle.
TRI = {
    "attention": [(1407.5, 1556), (1282, 1777), (1534, 1777)],   # pointe en haut, « ! »
    "froid":     [(1412, 1531), (1658, 1531), (1535, 1752)],     # pointe en bas, flocon
}
HAZARD = (0, 1805, 1500, 2040)
LOGO = (1664, 917, 2041, 1012)

def decal_tri(width, center, kind, normal="+X", group=None):
    """Décalque triangulaire exact. width = largeur du triangle (cm) ; la hauteur suit les proportions de la planche."""
    px = TRI[kind]
    xs = [p[0] for p in px]; ys = [p[1] for p in px]
    w_px, h_px = max(xs) - min(xs), max(ys) - min(ys)
    height = width * h_px / w_px
    n = {"+X": Vector((1, 0, 0)), "-X": Vector((-1, 0, 0)), "+Y": Vector((0, 1, 0)), "-Y": Vector((0, -1, 0)), "+Z": Vector((0, 0, 1))}[normal]
    up = Vector((1, 0, 0)) if normal == "+Z" else Vector((0, 0, 1))
    right = up.cross(n).normalized()
    c = Vector(center)
    cx, cy = (min(xs) + max(xs)) / 2, (min(ys) + max(ys)) / 2
    pts = [c + right * (x - cx) / w_px * width - up * (y - cy) / h_px * height for x, y in px]
    me = bpy.data.meshes.new("decal"); me.from_pydata([tuple(p) for p in pts], [], [(0, 1, 2)]); me.update()
    if me.polygons[0].normal.dot(n) < 0: me.polygons[0].flip()
    uvl = me.uv_layers.new().data
    poly = me.polygons[0]
    for li, vi in zip(poly.loop_indices, poly.vertices):
        x, y = px[vi]; uvl[li].uv = (x / 2048, 1 - y / 2048)
    o = bpy.data.objects.new("decal", me); sc.collection.objects.link(o)
    me.materials.append(DECAL)
    (body_parts if group is None else group).append(o)
    return o

def join(objs, name):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs: o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    bpy.ops.object.join()
    o = bpy.context.object; o.name = name; o.data.name = name
    return o

def noms_du_jeu():
    for m, n in ((MAT, "MI_Factory_Base_01"), (DECAL, "DecalColor_Masked"), (DECAL_N, "Decal_Normal")):
        m.name = n

def collision_boite(name, size, center):
    bpy.ops.mesh.primitive_cube_add(size=1, location=center)
    col = bpy.context.object; col.scale = size; bpy.ops.object.transform_apply(scale=True)
    col.name = "UCX_" + name + "_00"; col.display_type = "WIRE"; col.hide_render = True
    return col

def bilan(o):
    tris = sum(len(p.vertices) - 2 for p in o.data.polygons)
    mn = [round(min((o.matrix_world @ v.co)[i] for v in o.data.vertices)) for i in range(3)]
    mx = [round(max((o.matrix_world @ v.co)[i] for v in o.data.vertices)) for i in range(3)]
    print("BILAN", o.name, "triangles", tris, "boite", mn, mx, "emplacements", [m.name for m in o.data.materials])

def export(objs, path):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs: o.select_set(True)
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, apply_unit_scale=True, apply_scale_options="FBX_SCALE_UNITS",
                             axis_forward="-Z", axis_up="Y", mesh_smooth_type="FACE", add_leaf_bones=False, bake_anim=False)

def rendus(out_dir, vues, target=(0, 0, 180), res=(900, 700)):
    """vues = [(nom, position caméra)]. Cache le reste du kit, sol + ciel + soleil, Cycles CPU."""
    for o in KIT_OBJS:
        try: o.hide_render = True
        except Exception: pass
    for o in list(sc.objects):
        if o.type in ("LIGHT", "CAMERA"): o.hide_render = True
    bpy.ops.mesh.primitive_plane_add(size=5000, location=(0, 0, -0.1))
    g = bpy.context.object; gm = bpy.data.materials.new("Sol"); gm.use_nodes = True
    gm.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.22, 0.24, 0.22, 1); g.data.materials.append(gm)
    w = bpy.data.worlds.new("Ciel"); sc.world = w; w.use_nodes = True
    w.node_tree.nodes["Background"].inputs["Color"].default_value = (0.55, 0.65, 0.8, 1); w.node_tree.nodes["Background"].inputs["Strength"].default_value = 0.8
    bpy.ops.object.light_add(type="SUN", rotation=(math.radians(50), math.radians(10), math.radians(35))); bpy.context.object.data.energy = 3.5
    sc.render.engine = "CYCLES"; sc.cycles.device = "CPU"; sc.cycles.samples = 24; sc.cycles.use_denoising = True
    sc.render.resolution_x, sc.render.resolution_y = res
    if os.environ.get("PF_APERCU"): sc.cycles.samples = 8; sc.render.resolution_percentage = 70; vues = vues[:int(os.environ["PF_APERCU"])]
    bpy.ops.object.camera_add(); cam = bpy.context.object; sc.camera = cam; cam.data.lens = 35; cam.data.clip_end = 100000
    t = Vector(target)
    for name, pos in vues:
        cam.location = pos; cam.rotation_euler = (t - Vector(pos)).to_track_quat("-Z", "Y").to_euler()
        sc.render.filepath = os.path.join(out_dir, name + ".png"); bpy.ops.render.render(write_still=True)


def lathe(profil, cotes, cell, group=None, lisse=True, interieur=False, axe="X"):
    """Surface de révolution autour de l'axe X (ou Y, ou Z). profil = [(position sur l'axe, rayon), ...] dans l'ordre.
    Chaque face est orientée vers l'extérieur (ou vers l'axe si interieur=True : paroi intérieure d'un anneau).
    Faces radiales (même position, rayon qui change) : orientées vers -axe si le rayon monte, +axe s'il descend."""
    me = bpy.data.meshes.new("lathe"); bm = bmesh.new()
    def pt(a, r, k):
        c, s = r * math.cos(2 * math.pi * k / cotes), r * math.sin(2 * math.pi * k / cotes)
        return (a, c, s) if axe == "X" else ((c, a, s) if axe == "Y" else (c, s, a))
    rings = [[bm.verts.new(pt(a, r, k)) for k in range(cotes)] for a, r in profil]
    for i in range(len(profil) - 1):
        for k in range(cotes):
            q = (rings[i][k], rings[i][(k + 1) % cotes], rings[i + 1][(k + 1) % cotes], rings[i + 1][k])
            if (q[0].co - q[3].co).length < 1e-4 and (q[1].co - q[2].co).length < 1e-4:
                continue
            f = bm.faces.new(q); f.normal_update()
            c = f.calc_center_median()
            if abs(profil[i][0] - profil[i + 1][0]) < 1e-4:
                sgn = -1 if profil[i + 1][1] > profil[i][1] else 1
                dehors = Vector((sgn, 0, 0)) if axe == "X" else (Vector((0, sgn, 0)) if axe == "Y" else Vector((0, 0, sgn)))
            else:
                dehors = Vector((0, c.y, c.z)) if axe == "X" else (Vector((c.x, 0, c.z)) if axe == "Y" else Vector((c.x, c.y, 0)))
                if interieur: dehors = -dehors
            if f.normal.dot(dehors) < 0: f.normal_flip()
    bm.normal_update(); bm.to_mesh(me); bm.free()
    for p in me.polygons: p.use_smooth = lisse
    me.uv_layers.new(name="UVMap")
    o = bpy.data.objects.new("lathe", me); sc.collection.objects.link(o)
    o.data.materials.append(MAT)
    uv_into_cell(o, cell)
    (body_parts if group is None else group).append(o)
    return o

def anneau(centre, longueur, r_in, r_out, cotes, cell, group=None, axe="X", lisse_dessus=True):
    """Anneau creux (collier) : dessus + flancs orientés dehors, paroi intérieure orientée vers l'axe."""
    a, b = centre - longueur / 2, centre + longueur / 2
    lathe([(a, r_in), (a, r_out), (b, r_out), (b, r_in)], cotes, cell, group, lisse=False, axe=axe)
    lathe([(a, r_in), (b, r_in)], cotes, cell, group, lisse=True, interieur=True, axe=axe)
