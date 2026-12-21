"""Démo de l'animation de la phase 6 (L'Arche) par-dessus la phase 5 (Project Assembly) — 2026-12-21.
Maillages du jeu (PFExtract) : ascenseur spatial + Project Assembly phase 5. L'Arche est modélisée ici (formes de travail).
python3 arche_demo.py -- <dossier des images> [image_debut image_fin]   (Cycles CPU, 640 x 360, 24 i/s)
Unités : mètres.
"""
import sys, os, math, bpy, bmesh
from mathutils import Vector, Matrix
sys.path.insert(0, "/home/claude/satis-test/SatisfactoryModLoader-master/Mods/ProjetFusion/Modeles3D/commun")
import pf_commun as C

ARGS = sys.argv[sys.argv.index("--") + 1:]
OUT = ARGS[0]; os.makedirs(OUT, exist_ok=True)
F0, F1 = (int(ARGS[1]), int(ARGS[2])) if len(ARGS) >= 3 else (1, 480)
RES = (int(os.environ.get("PF_LARG", "640")), int(os.environ.get("PF_HAUT", "360")))
C.debut("/tmp/demo_vide")
SC = C.sc
for o in list(SC.objects): o.hide_render = True; o.hide_viewport = True
SC.unit_settings.scale_length = 1.0

# couleurs du jeu sur la planche du kit (comme les icônes)
noeud = next(n for n in C.MAT.node_tree.nodes if n.type == "TEX_IMAGE")
im = noeud.image; px = list(im.pixels); w, h = im.size
remplace = {(255, 139, 0): (250, 149, 73), (137, 133, 255): (95, 102, 140)}
for k in range(0, len(px), 4):
    rgb = (round(px[k] * 255), round(px[k + 1] * 255), round(px[k + 2] * 255))
    for a, b in remplace.items():
        if max(abs(rgb[j] - a[j]) for j in range(3)) <= 12:
            px[k], px[k + 1], px[k + 2] = b[0] / 255, b[1] / 255, b[2] / 255; break
neuf = bpy.data.images.new("Factory_Base_Jeu", w, h); neuf.pixels = px; noeud.image = neuf

# ------------------------------------------------------------------ matériaux simples
def pbr(nom, rgb, met=0.0, rug=0.5, lum=0.0, lum_rgb=None):
    m = bpy.data.materials.new(nom); m.use_nodes = True
    p = m.node_tree.nodes["Principled BSDF"]
    p.inputs["Base Color"].default_value = (*rgb, 1); p.inputs["Metallic"].default_value = met; p.inputs["Roughness"].default_value = rug
    p.inputs["Emission Color"].default_value = (*(lum_rgb or rgb), 1); p.inputs["Emission Strength"].default_value = lum
    return m
ORANGE = pbr("orange", (0.95, 0.3, 0.07), rug=0.45)
GRIS = pbr("gris", (0.11, 0.13, 0.26), rug=0.5)
ACIER = pbr("acier", (0.35, 0.37, 0.4), met=1, rug=0.35)
SOMBRE = pbr("sombre", (0.05, 0.05, 0.07), met=1, rug=0.3)
ALLIAGE = pbr("alliage", (0.09, 0.06, 0.15), met=1, rug=0.25)
NOIR = pbr("noir", (0, 0, 0), rug=1)
def lum(nom, rgb, f=8.0): return pbr(nom, rgb, lum=f)
L_VIOLET = lum("l_violet", (0.6, 0.15, 1.0), 0.0)
L_BLEU = lum("l_bleu", (0.25, 0.55, 1.0), 6)
L_ORANGE = lum("l_orange", (1.0, 0.45, 0.1), 0.0)
L_BLANC = lum("l_blanc", (0.85, 0.95, 1.0), 0.0)
L_CAPS = lum("l_capsule", (1.0, 0.55, 0.15), 15)
FLASH = lum("flash", (1, 1, 1), 60)

def anim_lum(m, cles):
    """cles = [(image, force)]"""
    p = m.node_tree.nodes["Principled BSDF"].inputs["Emission Strength"]
    for f, v in cles:
        p.default_value = v; p.keyframe_insert("default_value", frame=f)

# ------------------------------------------------------------------ maillages du jeu
D = "/home/claude/jeu/arche/"
def charge(nom, echelle=0.01):
    avant = set(bpy.data.objects)
    bpy.ops.wm.obj_import(filepath=D + nom + ".obj", forward_axis="Y", up_axis="Z")
    o = [q for q in bpy.data.objects if q not in avant and q.type == "MESH"][0]
    bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o
    o.scale = (echelle, -echelle, echelle)
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    try: bpy.ops.mesh.customdata_custom_splitnormals_clear()
    except Exception: pass
    bm = bmesh.new(); bm.from_mesh(o.data); bmesh.ops.reverse_faces(bm, faces=bm.faces); bm.to_mesh(o.data); bm.free()
    lumi = lum("feux_" + nom, (1.0, 0.5, 0.2), 6)
    for i, m in enumerate(o.data.materials):
        n = (m.name if m else "").lower()
        o.data.materials[i] = lumi if "light" in n else (C.DECAL if "decal" in n else C.MAT)
    for p in o.data.polygons: p.use_smooth = True
    return o
base = charge("SpaceElevator_Elevator_LOD0_static")
tour = charge("SpaceElevator_Midpart_LOD0_static")
fil = charge("SpaceElevator_UpperLine_LOD0_static")
PA_H = 2000.0
PA_ECH = 60.0
pa = charge("SM_ProjectAssembly_Phase_05", echelle=0.01 * PA_ECH)
pa.location = (0, 0, PA_H - 0.8 * PA_ECH)

# sol, ciel, soleil
bpy.ops.mesh.primitive_plane_add(size=60000, location=(0, 0, -0.5))
sol = bpy.context.object; sol.data.materials.append(pbr("sol", (0.09, 0.12, 0.06), rug=0.95))
wd = bpy.data.worlds.new("Ciel"); SC.world = wd; wd.use_nodes = True
nt = wd.node_tree; bg = nt.nodes["Background"]
tc = nt.nodes.new("ShaderNodeTexCoord"); sep = nt.nodes.new("ShaderNodeSeparateXYZ"); ramp = nt.nodes.new("ShaderNodeValToRGB")
nt.links.new(tc.outputs["Generated"], sep.inputs[0]); nt.links.new(sep.outputs["Z"], ramp.inputs["Fac"])
ramp.color_ramp.elements[0].position = 0.5; ramp.color_ramp.elements[0].color = (0.75, 0.82, 0.92, 1)
ramp.color_ramp.elements[1].position = 1.0; ramp.color_ramp.elements[1].color = (0.12, 0.28, 0.65, 1)
nt.links.new(ramp.outputs["Color"], bg.inputs["Color"]); bg.inputs["Strength"].default_value = 1.0
bpy.ops.object.light_add(type="SUN", rotation=(math.radians(55), 0, math.radians(30))); bpy.context.object.data.energy = 4.0

# ------------------------------------------------------------------ outils
ARCHE = bpy.data.objects.new("Arche", None); SC.collection.objects.link(ARCHE); ARCHE.location = (0, 0, PA_H)
pa.parent = ARCHE; pa.location = (0, 0, -0.8 * PA_ECH)

def obj_mesh(nom, bm, m, parent=ARCHE):
    me = bpy.data.meshes.new(nom); bm.to_mesh(me); bm.free()
    o = bpy.data.objects.new(nom, me); SC.collection.objects.link(o); o.parent = parent
    if isinstance(m, list):
        for x in m: me.materials.append(x)
    else: me.materials.append(m)
    for p in me.polygons: p.use_smooth = True
    return o

def prim(kind, m, parent=ARCHE, **kw):
    getattr(bpy.ops.mesh, "primitive_%s_add" % kind)(**kw)
    o = bpy.context.object; o.data.materials.append(m); o.parent = parent
    for p in o.data.polygons: p.use_smooth = True
    return o

def apparait(o, f, duree=12, flash=True):
    """L'objet grandit de rien à sa taille entre f et f + duree, avec un éclair de soudure."""
    s = o.scale.copy()
    o.scale = (0.001, 0.001, 0.001); o.keyframe_insert("scale", frame=f)
    o.scale = s * 1.08; o.keyframe_insert("scale", frame=f + duree * 0.75)
    o.scale = s; o.keyframe_insert("scale", frame=f + duree)
    o.hide_render = True; o.keyframe_insert("hide_render", frame=f - 1)
    o.hide_render = False; o.keyframe_insert("hide_render", frame=f)
    if flash:
        e = prim("ico_sphere", FLASH, parent=o.parent, subdivisions=2, radius=1, location=o.location)
        e.matrix_world = Matrix.Translation(o.matrix_world.translation) if o.parent is None else e.matrix_world
        e.location = o.location + Vector((0, 0, 0))
        for fr, sc_, hid in ((f - 1, 0.01, True), (f, 4, False), (f + 4, 14, False), (f + 9, 0.01, False), (f + 10, 0.01, True)):
            e.scale = (sc_, sc_, sc_); e.keyframe_insert("scale", frame=fr)
            e.hide_render = hid; e.keyframe_insert("hide_render", frame=fr)

# ------------------------------------------------------------------ l'Arche
# Fût : traverse l'anneau de Project Assembly
fut = prim("cylinder", ACIER, radius=14, depth=560, vertices=32, location=(0, 0, 20))
for z in range(-240, 300, 60):
    b = prim("cylinder", ORANGE, radius=15.5, depth=6, vertices=32, location=(0, 0, z)); b.parent = fut; b.location = (0, 0, z - 20)
fut.scale = (1, 1, 1)
# le fût sort de Project Assembly : il s'allonge
fut.scale = (1, 1, 0.02); fut.keyframe_insert("scale", frame=118)
fut.scale = (1, 1, 1); fut.keyframe_insert("scale", frame=165)

# 16 sections de coque (2 couronnes de 8), chacune avec un bandeau lumineux (chenillard)
BANDEAUX = []
def section(a0, a1, z0, z1, r=62, ep=4):
    bm = bmesh.new(); n = 6
    vi, vo = [], []
    for i in range(n + 1):
        a = a0 + (a1 - a0) * i / n
        for (lst, rr) in ((vi, r), (vo, r + ep)):
            lst.append((bm.verts.new((rr * math.cos(a), rr * math.sin(a), z0)), bm.verts.new((rr * math.cos(a), rr * math.sin(a), z1))))
    for i in range(n):
        bm.faces.new((vo[i][0], vo[i + 1][0], vo[i + 1][1], vo[i][1])); bm.faces.new((vi[i][1], vi[i + 1][1], vi[i + 1][0], vi[i][0]))
        bm.faces.new((vi[i][0], vi[i + 1][0], vo[i + 1][0], vo[i][0])); bm.faces.new((vi[i][1], vo[i][1], vo[i + 1][1], vi[i + 1][1]))
    for j in (0, n): bm.faces.new((vi[j][0], vo[j][0], vo[j][1], vi[j][1]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return bm
k = 0
for couronne, (z0, z1) in enumerate(((40, 200), (-200, -40))):
    for i in range(8):
        a0 = i * math.pi / 4 + 0.012; a1 = (i + 1) * math.pi / 4 - 0.012
        o = obj_mesh("coque%d" % k, section(a0, a1, z0, z1), ALLIAGE)
        am = (a0 + a1) / 2
        nerv = prim("cube", ORANGE, size=1, location=(0, 0, 0)); nerv.parent = o
        nerv.scale = (6, 6, z1 - z0 + 4); nerv.location = (67 * math.cos(a0 + 0.02), 67 * math.sin(a0 + 0.02), (z0 + z1) / 2); nerv.rotation_euler = (0, 0, a0)
        mb = lum("bandeau%d" % k, (0.3, 0.7, 1.0), 0.0); BANDEAUX.append(mb)
        bd = prim("cube", mb, size=1); bd.parent = o
        bd.scale = (1.5, 30, 6); bd.location = (66.3 * math.cos(am), 66.3 * math.sin(am), (z0 + z1) / 2); bd.rotation_euler = (0, 0, am)
        # arrive par l'ascenseur : vient de dessous et se plaque
        f = 160 + k * 7
        o.location = (0, 0, -400); o.keyframe_insert("location", frame=f - 1)
        o.location = (0, 0, 0); o.keyframe_insert("location", frame=f + 10)
        apparait(o, f - 1, duree=11, flash=False)
        e = prim("ico_sphere", FLASH, subdivisions=2, radius=1, location=(64 * math.cos(am), 64 * math.sin(am), (z0 + z1) / 2))
        for fr, s, hid in ((f + 9, 0.01, True), (f + 10, 6, False), (f + 13, 20, False), (f + 17, 0.01, False), (f + 18, 0.01, True)):
            e.scale = (s, s, s); e.keyframe_insert("scale", frame=fr); e.hide_render = hid; e.keyframe_insert("hide_render", frame=fr)
        k += 1

# bouts de coque coniques (dessus et dessous), posés après les sections
for i, (z, sens) in enumerate(((200, 1), (-200, -1))):
    cone = prim("cone", ALLIAGE, radius1=66, radius2=22, depth=46, vertices=48, location=(0, 0, z + sens * 23))
    if sens < 0: cone.rotation_euler = (math.pi, 0, 0)
    bord = prim("torus", ORANGE, major_radius=66, minor_radius=3, major_segments=64, minor_segments=8, location=(0, 0, z + sens * 1.5))
    apparait(cone, 276 + i * 6, duree=12)
    apparait(bord, 276 + i * 6, duree=12, flash=False)

# 4 propulseurs à antimatière (dessous)
PANACHES = []
for i in range(4):
    a = i * math.pi / 2 + math.pi / 4
    x, y = 42 * math.cos(a), 42 * math.sin(a)
    prof = [(0, 26), (8, 24), (30, 11), (40, 10), (40, 0)]
    bm = bmesh.new(); ann = []
    for z, r in prof:
        ann.append([bm.verts.new((r * math.cos(2 * math.pi * j / 32), r * math.sin(2 * math.pi * j / 32), z)) if r > 0 else bm.verts.new((0, 0, z)) for j in range(32 if r > 0 else 1)])
    for A, B in zip(ann, ann[1:]):
        for j in range(32):
            if len(B) == 1: bm.faces.new((A[j], A[(j + 1) % 32], B[0]))
            else: bm.faces.new((A[j], A[(j + 1) % 32], B[(j + 1) % 32], B[j]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    t = obj_mesh("tuyere%d" % i, bm, SOMBRE); t.location = (x, y, -300)
    dedans = prim("cone", L_VIOLET, radius1=23, radius2=9, depth=30, vertices=32, location=(0, 0, 18)); dedans.parent = t
    corps = prim("cylinder", ALLIAGE, radius=14, depth=50, vertices=24, location=(0, 0, 62)); corps.parent = t
    for z in (48, 62, 76):
        c = prim("torus", ORANGE, major_radius=14.5, minor_radius=2, major_segments=32, minor_segments=8, location=(0, 0, z)); c.parent = t
    p = prim("cone", L_VIOLET, radius1=4, radius2=22, depth=220, vertices=24, location=(0, 0, -110)); p.parent = t
    p.scale = (1, 1, 0.001); p.keyframe_insert("scale", frame=1); p.keyframe_insert("scale", frame=372)
    p.scale = (1, 1, 0.5); p.keyframe_insert("scale", frame=392)
    p.scale = (1.3, 1.3, 1.6); p.keyframe_insert("scale", frame=440)
    PANACHES.append(p)
    apparait(t, 215 + i * 9, duree=12)

# moteur à distorsion (dessus) : anneau, bras, trou noir et disque d'accrétion
anneau = prim("torus", SOMBRE, major_radius=95, minor_radius=9, major_segments=96, minor_segments=16, location=(0, 0, 320))
anneau_lum = prim("torus", L_BLEU, major_radius=86, minor_radius=1.6, major_segments=96, minor_segments=8, location=(0, 0, 0)); anneau_lum.parent = anneau
for j in range(8):
    a = j * math.pi / 4
    g = prim("cube", ORANGE, size=1, location=(95 * math.cos(a), 95 * math.sin(a), 0)); g.parent = anneau; g.scale = (12, 26, 22); g.rotation_euler = (0, 0, a)
for j in range(4):
    a = j * math.pi / 2
    br = prim("cube", ACIER, size=1, location=(48 * math.cos(a), 48 * math.sin(a), 300)); br.scale = (95, 6, 6); br.rotation_euler = (0, 0, a)
    apparait(br, 255 + j * 3, duree=10, flash=False)
apparait(anneau, 262, duree=18)
anneau.rotation_euler = (0, 0, 0); anneau.keyframe_insert("rotation_euler", frame=280)
anneau.rotation_euler = (0, 0, math.radians(40)); anneau.keyframe_insert("rotation_euler", frame=340)
anneau.rotation_euler = (0, 0, math.radians(400)); anneau.keyframe_insert("rotation_euler", frame=410)
anneau.rotation_euler = (0, 0, math.radians(1500)); anneau.keyframe_insert("rotation_euler", frame=450)
tn = prim("uv_sphere", NOIR, segments=48, ring_count=24, radius=20, location=(0, 0, 320))
disque = prim("torus", L_ORANGE, major_radius=44, minor_radius=16, major_segments=96, minor_segments=16, location=(0, 0, 0)); disque.parent = tn; disque.scale = (1, 1, 0.08)
apparait(tn, 288, duree=16)
anim_lum(L_ORANGE, [(1, 0), (288, 0), (300, 10), (380, 14), (430, 40)])

# cœur d'IA chronique au centre de Project Assembly
coeur = prim("uv_sphere", L_BLANC, segments=32, ring_count=16, radius=20, location=(0, 0, 0))
anim_lum(L_BLANC, [(1, 0), (300, 0), (312, 30), (330, 12), (430, 30)])
apparait(coeur, 300, duree=12)

# chenillard sur les bandeaux de coque
for k, mb in enumerate(BANDEAUX):
    ordre = k % 8
    cles = [(1, 0), (318, 0)]
    for tour_ in range(4):
        f = 320 + tour_ * 24 + ordre * 3
        cles += [(f - 1, 0.5), (f, 18), (f + 6, 0.5)]
    cles += [(420, 8), (450, 25)]
    anim_lum(mb, cles)

# propulseurs : allumage
anim_lum(L_VIOLET, [(1, 0), (370, 0), (385, 10), (410, 18), (440, 45)])

# ------------------------------------------------------------------ capsules qui montent par l'ascenseur
for i in range(6):
    c = prim("uv_sphere", L_CAPS, parent=None, segments=16, ring_count=8, radius=7, location=(0, 0, 620))
    f0 = 62 + i * 14
    c.location = (0, 0, 560); c.keyframe_insert("location", frame=f0)
    c.location = (0, 0, PA_H - 350); c.keyframe_insert("location", frame=f0 + 45)
    c.hide_render = True; c.keyframe_insert("hide_render", frame=f0 - 1); c.keyframe_insert("hide_render", frame=f0 + 46)
    c.hide_render = False; c.keyframe_insert("hide_render", frame=f0)
# câble de l'ascenseur jusqu'à l'Arche
cab = prim("cylinder", lum("cable", (1, 0.6, 0.3), 3), parent=None, radius=1.2, depth=PA_H - 600, vertices=8, location=(0, 0, 600 + (PA_H - 600) / 2 - 300))

# ------------------------------------------------------------------ départ
ARCHE.keyframe_insert("location", frame=1)
ARCHE.location = (0, 0, PA_H); ARCHE.keyframe_insert("location", frame=408)
ARCHE.location = (0, 0, PA_H + 250); ARCHE.keyframe_insert("location", frame=432)
ARCHE.location = (0, 0, PA_H + 9000); ARCHE.keyframe_insert("location", frame=446)
ARCHE.hide_render = False
for o in [x for x in SC.objects if x.parent == ARCHE or (x.parent and x.parent.parent == ARCHE)]:
    pass
# éclair de distorsion et onde de choc
ec = prim("uv_sphere", FLASH, parent=None, segments=32, ring_count=16, radius=1, location=(0, 0, PA_H + 600))
for fr, s, hid in ((440, 0.01, True), (441, 60, False), (446, 900, False), (454, 300, False), (462, 0.01, False), (463, 0.01, True)):
    ec.scale = (s, s, s); ec.keyframe_insert("scale", frame=fr); ec.hide_render = hid; ec.keyframe_insert("hide_render", frame=fr)
onde = prim("torus", lum("onde", (0.6, 0.8, 1.0), 25), parent=None, major_radius=1, minor_radius=0.04, major_segments=96, minor_segments=8, location=(0, 0, PA_H + 400))
for fr, s, hid in ((443, 1, True), (444, 100, False), (470, 4500, False), (480, 6000, True)):
    onde.scale = (s, s, s); onde.keyframe_insert("scale", frame=fr); onde.hide_render = hid; onde.keyframe_insert("hide_render", frame=fr)
# le câble se détache au départ
cab.hide_render = False; cab.keyframe_insert("hide_render", frame=1); cab.keyframe_insert("hide_render", frame=405)
cab.hide_render = True; cab.keyframe_insert("hide_render", frame=406)

# ------------------------------------------------------------------ caméra
cible = bpy.data.objects.new("Cible", None); SC.collection.objects.link(cible)
bpy.ops.object.camera_add(); cam = bpy.context.object; SC.camera = cam
cam.data.lens = 24; cam.data.clip_start = 1; cam.data.clip_end = 80000
tr = cam.constraints.new("TRACK_TO"); tr.target = cible; tr.track_axis = "TRACK_NEGATIVE_Z"; tr.up_axis = "UP_Y"
def cle(f, pos, vise, lens=None):
    cam.location = pos; cam.keyframe_insert("location", frame=f)
    cible.location = vise; cible.keyframe_insert("location", frame=f)
    if lens: cam.data.lens = lens; cam.data.keyframe_insert("lens", frame=f)
cle(1, (420, -1250, 40), (0, 0, 500), 24)
cle(55, (420, -1250, 40), (0, 0, 1500), 24)
cle(110, (520, -1150, 1350), (0, 0, PA_H - 120), 28)
cle(200, (900, -650, 1850), (0, 0, PA_H), 26)
cle(270, (850, 600, 2150), (0, 0, PA_H + 60), 26)
cle(330, (-150, 1050, 2050), (0, 0, PA_H + 60), 24)
cle(395, (-800, -500, 1750), (0, 0, PA_H + 80), 22)
cle(432, (-800, -500, 1750), (0, 0, PA_H + 450), 22)
cle(480, (-800, -500, 1750), (0, 0, PA_H + 900), 22)

# ------------------------------------------------------------------ rendu
SC.render.engine = "CYCLES"; SC.cycles.device = "CPU"
SC.cycles.samples = int(os.environ.get("PF_ECH", "10")); SC.cycles.use_denoising = True
SC.cycles.max_bounces = 3; SC.cycles.diffuse_bounces = 2; SC.cycles.glossy_bounces = 2; SC.cycles.transmission_bounces = 2
SC.render.resolution_x, SC.render.resolution_y = RES; SC.render.fps = 24
SC.view_settings.view_transform = "AgX"; SC.view_settings.look = "AgX - Medium High Contrast"
SC.render.image_settings.file_format = "PNG"
SC.render.use_motion_blur = False
SC.render.use_persistent_data = True
if os.environ.get("PF_FILS"): SC.render.threads_mode = "FIXED"; SC.render.threads = int(os.environ["PF_FILS"])
for f in range(F0, F1 + 1):
    SC.frame_set(f)
    SC.render.filepath = os.path.join(OUT, "f%04d.png" % f)
    if os.path.exists(SC.render.filepath): continue
    bpy.ops.render.render(write_still=True)
    print("IMAGE", f, flush=True)
