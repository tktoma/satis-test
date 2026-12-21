"""Objets du mod dessinés à la main (2026-12-21, 3e passe) : ceux qui n'ont pas d'équivalent dans le jeu.
Style du jeu (formes trapues, chanfreins, orange FICSIT, gris acier, bandes de danger, usure sur les arêtes),
idées tirées du réel ou de l'imagerie de l'objet. Chaque objet est modélisé ici, puis :
  - ses matières (procédurales) sont cuites dans T_<Nom>_BC.png (couleur, sRGB, avec occlusion et usure) et
    T_<Nom>_MRE.png (R = métal, G = rugosité, B = lumière, linéaire), 1024 px, sur un dépliage automatique ;
  - SM_<Nom>.fbx : un seul emplacement de matériau, origine au centre du dessous, cm ;
  - icône T_<Nom>.png (256 px) rendue avec les matières d'origine, éclairage proche des icônes du jeu ;
  - entrée « design » dans objets_jeu.json (texture + refl_mod + lumière) pour Outils/pf_objets.py.
python3 design_objets.py -- <dossier des icônes> [Nom ...]     (module bpy)
"""
import bpy, bmesh, math, os, sys, json, random
from PIL import Image
from mathutils import Vector, Matrix, Euler

ICI = os.path.dirname(os.path.abspath(__file__))
ARGS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
OUT_ICO = ARGS[0] if ARGS else os.path.join(os.path.dirname(ICI), "Icones")
SEULS = set(ARGS[1:])
TMP = "/tmp/pf_design"; os.makedirs(TMP, exist_ok=True)
TEX = 1024

def scene_vide():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc = bpy.context.scene
    sc.unit_settings.system = "METRIC"; sc.unit_settings.scale_length = 0.01
    sc.render.engine = "CYCLES"; sc.cycles.device = "CPU"
    return sc
SC = scene_vide()

# ------------------------------------------------------------------ matières procédurales
def s2l(c): return tuple(((x / 255.0) ** 2.2) for x in c)
MATS = {}
def matiere(nom, rgb, met=0.0, rug=0.5, lum=0.0, usure=0.35, salete=0.35, bruit=0.08, lum_rgb=None, sombre=None):
    """Principled : couleur avec variations (bruit), crasse dans les creux (AO), arêtes usées plus claires
    (Bevel/normale), lumière éventuelle. Garde les valeurs pour la cuisson MRE."""
    m = bpy.data.materials.new(nom); m.use_nodes = True; nt = m.node_tree; N = nt.nodes; L = nt.links
    p = N["Principled BSDF"]
    base = s2l(rgb); fonce = s2l(sombre) if sombre else tuple(x * 0.35 for x in base)
    tc = N.new("ShaderNodeTexCoord")
    nz = N.new("ShaderNodeTexNoise"); nz.inputs["Scale"].default_value = 0.08; nz.inputs["Detail"].default_value = 6
    L.new(tc.outputs["Object"], nz.inputs["Vector"])
    ramp = N.new("ShaderNodeValToRGB"); L.new(nz.outputs["Fac"], ramp.inputs["Fac"])
    ramp.color_ramp.elements[0].position = 0.3; ramp.color_ramp.elements[0].color = (*[x * (1 - bruit * 2) for x in base], 1)
    ramp.color_ramp.elements[1].position = 0.7; ramp.color_ramp.elements[1].color = (*[min(1, x * (1 + bruit * 2)) for x in base], 1)
    ao = N.new("ShaderNodeAmbientOcclusion"); ao.inputs["Distance"].default_value = 6.0
    mixao = N.new("ShaderNodeMix"); mixao.data_type = "RGBA"; mixao.blend_type = "MIX"
    inv = N.new("ShaderNodeMath"); inv.operation = "SUBTRACT"; inv.inputs[0].default_value = 1.0
    L.new(ao.outputs["AO"], inv.inputs[1])
    fac = N.new("ShaderNodeMath"); fac.operation = "MULTIPLY"; fac.inputs[1].default_value = salete
    L.new(inv.outputs[0], fac.inputs[0])
    L.new(fac.outputs[0], mixao.inputs["Factor"]); L.new(ramp.outputs["Color"], mixao.inputs["A"])
    mixao.inputs["B"].default_value = (*fonce, 1)
    # usure des arêtes : écart entre la normale arrondie (Bevel) et la vraie normale
    bev = N.new("ShaderNodeBevel"); bev.inputs["Radius"].default_value = 0.8
    geo = N.new("ShaderNodeNewGeometry")
    dot = N.new("ShaderNodeVectorMath"); dot.operation = "DOT_PRODUCT"
    L.new(bev.outputs["Normal"], dot.inputs[0]); L.new(geo.outputs["Normal"], dot.inputs[1])
    edge = N.new("ShaderNodeMapRange"); edge.inputs["From Min"].default_value = 0.995; edge.inputs["From Max"].default_value = 0.93
    L.new(dot.outputs["Value"], edge.inputs["Value"])
    nz2 = N.new("ShaderNodeTexNoise"); nz2.inputs["Scale"].default_value = 0.5; L.new(tc.outputs["Object"], nz2.inputs["Vector"])
    em = N.new("ShaderNodeMath"); em.operation = "MULTIPLY"; L.new(edge.outputs["Result"], em.inputs[0]); L.new(nz2.outputs["Fac"], em.inputs[1])
    em2 = N.new("ShaderNodeMath"); em2.operation = "MULTIPLY"; em2.inputs[1].default_value = usure * 2.2; L.new(em.outputs[0], em2.inputs[0])
    mixed = N.new("ShaderNodeMix"); mixed.data_type = "RGBA"; mixed.clamp_factor = True
    L.new(em2.outputs[0], mixed.inputs["Factor"]); L.new(mixao.outputs["Result"], mixed.inputs["A"])
    mixed.inputs["B"].default_value = (*[min(1, x * 1.6 + 0.12) for x in base], 1)
    L.new(mixed.outputs["Result"], p.inputs["Base Color"])
    p.inputs["Metallic"].default_value = met; p.inputs["Roughness"].default_value = rug
    if lum > 0:
        p.inputs["Emission Color"].default_value = (*s2l(lum_rgb or rgb), 1); p.inputs["Emission Strength"].default_value = lum
    MATS[nom] = dict(met=met, rug=rug, lum=lum, couleur=mixed.outputs["Result"], p=p)
    return m

# ------------------------------------------------------------------ outils de forme
OBJS = []
def fin(o, mat, lisse=True, bevel=0.0, seg=2):
    if bevel > 0:
        b = o.modifiers.new("b", "BEVEL"); b.width = bevel; b.segments = seg; b.limit_method = "ANGLE"
        bpy.context.view_layer.objects.active = o; bpy.ops.object.modifier_apply(modifier="b")
    o.data.materials.clear(); o.data.materials.append(mat)
    for p in o.data.polygons: p.use_smooth = lisse
    OBJS.append(o); return o

def boite(dx, dy, dz, loc=(0, 0, 0), rot=(0, 0, 0), mat=None, bevel=0.0, seg=2):
    bpy.ops.mesh.primitive_cube_add(size=1, location=loc, rotation=rot)
    o = bpy.context.object; o.scale = (dx, dy, dz)
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    return fin(o, mat, bevel=bevel, seg=seg)

def cyl(r, h, loc=(0, 0, 0), rot=(0, 0, 0), mat=None, n=32, bevel=0.0, r2=None):
    if r2 is None: bpy.ops.mesh.primitive_cylinder_add(radius=r, depth=h, vertices=n, location=loc, rotation=rot)
    else: bpy.ops.mesh.primitive_cone_add(radius1=r, radius2=r2, depth=h, vertices=n, location=loc, rotation=rot)
    return fin(bpy.context.object, mat, bevel=bevel)

def prisme(points, h, loc=(0, 0, 0), rot=(0, 0, 0), mat=None, bevel=0.0, seg=2):
    """Profil 2D (x, y) extrudé sur h le long de Z, centré."""
    bm = bmesh.new(); vs = [bm.verts.new((x, y, -h / 2)) for x, y in points]
    f = bm.faces.new(vs); r = bmesh.ops.extrude_face_region(bm, geom=[f])
    for v in [e for e in r["geom"] if isinstance(e, bmesh.types.BMVert)]: v.co.z += h
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new("p"); bm.to_mesh(me); bm.free()
    o = bpy.data.objects.new("p", me); SC.collection.objects.link(o); o.location = loc; o.rotation_euler = rot
    bpy.context.view_layer.update()
    o.data.transform(o.matrix_basis); o.matrix_basis = Matrix.Identity(4)
    return fin(o, mat, bevel=bevel, seg=seg)

def trapeze(lb, lh, larg, h):
    return [(-lb / 2, -larg / 2), (lb / 2, -larg / 2), (lh / 2, larg / 2), (-lh / 2, larg / 2)]

def hexa(r):
    return [(r * math.cos(math.pi / 3 * i + math.pi / 6), r * math.sin(math.pi / 3 * i + math.pi / 6)) for i in range(6)]

def bandes_danger(o_long, larg, h, loc, rot, n=8):
    """Bande jaune et noire (pièces alternées)."""
    for i in range(n):
        x = -o_long / 2 + o_long * (i + 0.5) / n
        boite(o_long / n * 0.98, larg, h, loc=(Matrix.Translation(loc) @ Euler(rot).to_matrix().to_4x4() @ Vector((x, 0, 0))), rot=rot,
              mat=JAUNE if i % 2 == 0 else NOIR)

# matières communes (couleurs du jeu)
ORANGE = matiere("orange", (250, 149, 73), met=0.2, rug=0.5, usure=0.45)
GRIS = matiere("gris", (95, 102, 140), met=0.4, rug=0.5)
ACIER = matiere("acier", (150, 154, 160), met=1.0, rug=0.38, salete=0.5)
SOMBRE = matiere("sombre", (42, 44, 50), met=0.7, rug=0.45)
NOIR = matiere("noir", (22, 22, 24), met=0.0, rug=0.7, usure=0.2)
JAUNE = matiere("jaune", (240, 190, 30), met=0.0, rug=0.55, usure=0.5)
BLANC = matiere("blanc", (226, 228, 230), met=0.0, rug=0.5)
CAOUTCHOUC = matiere("caoutchouc", (30, 30, 32), met=0.0, rug=0.85, usure=0.1)

# ================================================================== DESSINS
DESIGNS = {}
def design(f): DESIGNS[f.__name__] = f; return f

@design
def LingotLithium():
    """Le lithium réel est un métal mou, gris argent mat, qui se ternit en noir à l'air : on le stocke sous argon.
    → 4 lingots arrondis (métal tendre), taches de ternissure, sur un plateau FICSIT orange sanglé, avec la
    cartouche d'argon bleue clipsée sur le côté."""
    li = matiere("lithium", (196, 200, 206), met=0.85, rug=0.55, usure=0.25, salete=0.55, bruit=0.18, sombre=(55, 58, 62))
    plateau = boite(78, 52, 5, loc=(0, 0, 2.5), mat=ORANGE, bevel=1.2)
    for x in (-36, 36):
        boite(4, 52, 7, loc=(x, 0, 6), mat=ORANGE, bevel=0.8)
    for i, (x, y, z) in enumerate(((-17, -12, 0), (17, -12, 0), (-17, 12, 0), (17, 12, 0))):
        prisme(trapeze(32, 26, 21, 11), 11, loc=(x, y, 5 + 5.5 + z), rot=(0, 0, 0), mat=li, bevel=2.8, seg=4)
    for i, (x, y) in enumerate(((0, -12), (0, 12))):
        pass
    # 2e rang : 1 lingot sur le dessus, posé en travers
    prisme(trapeze(34, 28, 22, 11), 11, loc=(0, 0, 27), rot=(0, 0, math.pi / 2), mat=li, bevel=2.8, seg=4)
    # sangles en caoutchouc
    for x in (-24, 24):
        boite(5, 54, 1.2, loc=(x, 0, 33.2), mat=CAOUTCHOUC, bevel=0.3)
        for s in (-1, 1):
            boite(5, 1.2, 28, loc=(x, s * 26.6, 19), mat=CAOUTCHOUC, bevel=0.3)
        boite(6, 4, 3, loc=(x, -26.8, 25), mat=ACIER, bevel=0.5)
    # cartouche d'argon (bleu « gaz inerte ») clipsée sur le côté
    bleu = matiere("argon", (60, 110, 200), met=0.3, rug=0.35)
    cyl(5, 34, loc=(0, -31, 9), rot=(0, math.pi / 2, 0), mat=bleu, bevel=0.6)
    cyl(2.2, 5, loc=(19.5, -31, 9), rot=(0, math.pi / 2, 0), mat=ACIER)
    cyl(1.4, 2, loc=(23, -31, 9), rot=(0, math.pi / 2, 0), mat=NOIR)
    for x in (-9, 9): boite(3, 3, 12, loc=(x, -28, 9), mat=GRIS, bevel=0.4)
    boite(14, 0.6, 6, loc=(-2, -36.2, 9), mat=BLANC)       # étiquette

@design
def AlliageIrNeutronium():
    """Iridium : le métal le plus dense, blanc argenté poli ; neutronium : matière dégénérée (imagerie : noyau
    sombre, lueur bleue). → 3 billettes hexagonales en iridium poli, fenêtres sur le cœur sombre à lueur bleue,
    colliers orange massifs (charge très lourde, bandes de danger), berceau d'acier."""
    ir = matiere("iridium", (214, 212, 204), met=1.0, rug=0.16, usure=0.15, salete=0.4, bruit=0.04)
    coeur = matiere("coeur_nt", (60, 120, 240), met=0.3, rug=0.2, lum=2.5, lum_rgb=(70, 140, 255), sombre=(10, 16, 40))
    L = 72
    for (y, z) in ((-13, 13), (13, 13), (0, 35.5)):
        prisme(hexa(13), L, loc=(0, y, z), rot=(0, math.pi / 2, 0), mat=ir, bevel=1.0, seg=3)
        for xw in (-14, 14):    # fenêtres sur le cœur (anneaux creusés)
            prisme(hexa(13.4), 8, loc=(xw, y, z), rot=(0, math.pi / 2, 0), mat=coeur, bevel=0.3)
        for xc in (-30, 30):    # colliers
            prisme(hexa(15.2), 6, loc=(xc, y, z), rot=(0, math.pi / 2, 0), mat=ORANGE, bevel=0.8)
        for s in (-1, 1):       # embouts
            cyl(6, 2, loc=(s * (L / 2 + 0.6), y, z), rot=(0, math.pi / 2, 0), mat=coeur, n=6)
    # berceau : 2 cadres d'acier avec bandes de danger
    for x in (-30, 30):
        boite(8, 56, 6, loc=(x, 0, 3), mat=SOMBRE, bevel=1.0)
        for s in (-1, 1):
            boite(8, 5, 34, loc=(x, s * 26, 18), mat=SOMBRE, bevel=1.0)
        bandes_danger(50, 8.4, 1.2, (x, 0, 6.4), (0, 0, math.pi / 2), n=6)

@design
def BlindageEtrange():
    """Matière étrange (strangelets, imagerie : vert-violet irisé, contamine ce qu'elle touche).
    → plaques de blindage épaisses à carreaux hexagonaux gris acier, joints où brille un treillis vert-cyan de
    matière étrange, cadre orange boulonné, tranche composite en couches ; 2 plaques décalées."""
    tuile = matiere("tuile", (70, 74, 82), met=0.85, rug=0.35, usure=0.4, salete=0.5)
    joint = matiere("etrange", (40, 255, 170), met=0.0, rug=0.3, lum=3.0, lum_rgb=(60, 255, 180))
    couche = matiere("couche", (30, 46, 40), met=0.3, rug=0.5)
    for k, (dx, dy, z0, a) in enumerate(((0, 0, 0, 0), (6, -5, 13, math.radians(-8)))):
        g = []
        base = boite(76, 56, 9, loc=(dx, dy, z0 + 4.5), mat=couche, bevel=1.0)
        for zz, m in ((z0 + 2, SOMBRE), (z0 + 7, SOMBRE)):
            g.append(boite(77, 57, 1.6, loc=(dx, dy, zz), mat=m, bevel=0.3))
        lit = boite(70, 50, 1.0, loc=(dx, dy, z0 + 9.5), mat=joint)
        g += [base, lit]
        r = 6.2; hx = r * math.sqrt(3)
        for j in range(-4, 5):
            for i in range(-6, 7):
                x = i * hx + (hx / 2 if j % 2 else 0); y = j * r * 1.5
                if abs(x) > 31 or abs(y) > 21: continue
                g.append(prisme(hexa(r - 0.9), 2.4, loc=(dx + x, dy + y, z0 + 11), mat=tuile, bevel=0.5))
        # cadre orange + boulons
        for s in (-1, 1):
            g.append(boite(78, 4, 4, loc=(dx, dy + s * 26.5, z0 + 11), mat=ORANGE, bevel=0.6))
            g.append(boite(4, 57, 4, loc=(dx + s * 37, dy, z0 + 11), mat=ORANGE, bevel=0.6))
            for t in (-1, 1):
                g.append(cyl(1.6, 1.2, loc=(dx + s * 37, dy + t * 26.5, z0 + 13.4), mat=ACIER, n=6))
        if a:
            M = Matrix.Translation((dx, dy, z0)) @ Matrix.Rotation(a, 4, "Z") @ Matrix.Translation((-dx, -dy, -z0))
            for o in g: o.data.transform(M)

# ================================================================== cuisson, export, icône
def joint_objets(nom):
    for o in bpy.context.view_layer.objects: o.select_set(False)
    for o in OBJS: o.select_set(True)
    bpy.context.view_layer.objects.active = OBJS[0]
    bpy.ops.object.join(); o = bpy.context.object; o.name = nom
    # origine : centre du dessous
    xs = [v.co for v in o.data.vertices]
    c = Vector(((min(v.x for v in xs) + max(v.x for v in xs)) / 2, (min(v.y for v in xs) + max(v.y for v in xs)) / 2, min(v.z for v in xs)))
    o.data.transform(Matrix.Translation(-c))
    return o

def deplie(o):
    bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o
    bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(60), island_margin=0.006, scale_to_bounds=True)
    bpy.ops.object.mode_set(mode="OBJECT")

def cuisson(o, nom):
    SC.cycles.samples = 24; SC.render.bake.margin = 8
    imgs = {}
    for k, cs in (("BC", "sRGB"), ("MRE", "Non-Color")):
        im = bpy.data.images.new("%s_%s" % (nom, k), TEX, TEX); im.colorspace_settings.name = cs; imgs[k] = im
    def pose_image(im):
        for m in o.data.materials:
            nt = m.node_tree; n = nt.nodes.get("cuisson") or nt.nodes.new("ShaderNodeTexImage"); n.name = "cuisson"
            n.image = im; nt.nodes.active = n
    # couleur (avec occlusion / usure) puis métal / rugosité / lumière : chaque fois relié à un émetteur, cuisson de
    # l'émission (la passe « diffuse » donnerait du noir sur les métaux)
    def emet(fonction):
        sauv = []
        for m in o.data.materials:
            d = MATS[m.name]; nt = m.node_tree
            e = nt.nodes.new("ShaderNodeEmission"); fonction(d, nt, e)
            out = nt.nodes["Material Output"]; old = out.inputs["Surface"].links[0].from_socket
            nt.links.new(e.outputs[0], out.inputs["Surface"]); sauv.append((nt, old, out, e))
        return sauv
    def remet(sauv):
        for nt, old, out, e in sauv: nt.links.new(old, out.inputs["Surface"]); nt.nodes.remove(e)
    sv = emet(lambda d, nt, e: nt.links.new(d["couleur"], e.inputs[0]))
    pose_image(imgs["BC"]); bpy.ops.object.bake(type="EMIT", use_clear=True); remet(sv)
    def mre(d, nt, e):
        cc = nt.nodes.new("ShaderNodeCombineColor")
        cc.inputs[0].default_value = d["met"]; cc.inputs[1].default_value = d["rug"]; cc.inputs[2].default_value = min(1.0, d["lum"] / 4.0)
        nt.links.new(cc.outputs[0], e.inputs[0])
    sv = emet(mre)
    pose_image(imgs["MRE"]); bpy.ops.object.bake(type="EMIT", use_clear=True); remet(sv)
    for k, im in imgs.items():
        im.filepath_raw = os.path.join(ICI, "T_%s_%s.png" % (nom, k)); im.file_format = "PNG"; im.save()
    return imgs

def export(o, nom):
    """Copie à un seul emplacement de matériau (les UV portent les textures cuites)."""
    c = o.copy(); c.data = o.data.copy(); SC.collection.objects.link(c)
    me = c.data
    for p in me.polygons: p.material_index = 0
    me.materials.clear(); me.materials.append(bpy.data.materials.get("PF_%s_0" % nom) or bpy.data.materials.new("PF_%s_0" % nom))
    bpy.ops.object.select_all(action="DESELECT"); c.select_set(True); bpy.context.view_layer.objects.active = c
    bpy.ops.export_scene.fbx(filepath=os.path.join(ICI, "SM_%s.fbx" % nom), use_selection=True, apply_unit_scale=True,
                             apply_scale_options="FBX_SCALE_UNITS", axis_forward="-Z", axis_up="Y", mesh_smooth_type="FACE",
                             add_leaf_bones=False, bake_anim=False)
    bpy.data.objects.remove(c, do_unlink=True)

def eclairage():
    w = bpy.data.worlds.new("w"); SC.world = w; w.use_nodes = True
    w.node_tree.nodes["Background"].inputs[0].default_value = (0.5, 0.49, 0.47, 1); w.node_tree.nodes["Background"].inputs[1].default_value = 0.7
    bpy.ops.object.light_add(type="SUN", rotation=(math.radians(48), math.radians(12), math.radians(-35)))
    bpy.context.object.data.energy = 3.6; bpy.context.object.data.angle = math.radians(6); bpy.context.object.data.color = (1.0, 0.95, 0.88)
    bpy.ops.object.light_add(type="AREA", location=(-150, 120, 120)); a = bpy.context.object
    a.data.energy = 2.5e5; a.data.size = 150; a.rotation_euler = (Vector((0, 0, 20)) - a.location).to_track_quat("-Z", "Y").to_euler()
    bpy.ops.object.camera_add(); cam = bpy.context.object; SC.camera = cam; cam.data.type = "ORTHO"
    SC.render.film_transparent = True; SC.view_settings.view_transform = "AgX"; SC.view_settings.look = "AgX - Medium High Contrast"
    return cam

def icone(o, nom, cam, fichier, taille=512, echantillons=48):
    pts = [o.matrix_world @ Vector(c) for c in o.bound_box]
    mn = Vector([min(p[i] for p in pts) for i in range(3)]); mx = Vector([max(p[i] for p in pts) for i in range(3)])
    ctr = (mn + mx) / 2; r = (mx - mn).length / 2
    d = Vector((1.0, -1.15, 0.85)).normalized()
    cam.location = ctr + d * r * 4; cam.rotation_euler = (-d).to_track_quat("-Z", "Y").to_euler(); cam.data.ortho_scale = r * 1.95
    SC.cycles.samples = echantillons; SC.cycles.use_denoising = True
    SC.render.resolution_x = SC.render.resolution_y = taille
    SC.render.filepath = fichier; bpy.ops.render.render(write_still=True)

def mat_cuit(nom, imgs):
    m = bpy.data.materials.new("cuit_" + nom); m.use_nodes = True; nt = m.node_tree; p = nt.nodes["Principled BSDF"]
    a = nt.nodes.new("ShaderNodeTexImage"); a.image = imgs["BC"]; nt.links.new(a.outputs[0], p.inputs["Base Color"])
    b = nt.nodes.new("ShaderNodeTexImage"); b.image = imgs["MRE"]
    s = nt.nodes.new("ShaderNodeSeparateColor"); nt.links.new(b.outputs[0], s.inputs[0])
    nt.links.new(s.outputs[0], p.inputs["Metallic"]); nt.links.new(s.outputs[1], p.inputs["Roughness"])
    mu = nt.nodes.new("ShaderNodeMath"); mu.operation = "MULTIPLY"; mu.inputs[1].default_value = 4.0
    nt.links.new(s.outputs[2], mu.inputs[0]); nt.links.new(a.outputs[0], p.inputs["Emission Color"]); nt.links.new(mu.outputs[0], p.inputs["Emission Strength"])
    return m

# ================================================================== boucle
jpath = os.path.join(ICI, "objets_jeu.json")
DONNEES = json.load(open(jpath, encoding="utf-8"))
for nom, f in DESIGNS.items():
    if SEULS and nom not in SEULS: continue
    SC = scene_vide(); MATS.clear(); OBJS.clear()
    ORANGE = matiere("orange", (250, 149, 73), met=0.2, rug=0.5, usure=0.45)
    GRIS = matiere("gris", (95, 102, 140), met=0.4, rug=0.5)
    ACIER = matiere("acier", (150, 154, 160), met=1.0, rug=0.38, salete=0.5)
    SOMBRE = matiere("sombre", (42, 44, 50), met=0.7, rug=0.45)
    NOIR = matiere("noir", (22, 22, 24), met=0.0, rug=0.7, usure=0.2)
    JAUNE = matiere("jaune", (240, 190, 30), met=0.0, rug=0.55, usure=0.5)
    BLANC = matiere("blanc", (226, 228, 230), met=0.0, rug=0.5)
    CAOUTCHOUC = matiere("caoutchouc", (30, 30, 32), met=0.0, rug=0.85, usure=0.1)
    f()
    o = joint_objets(nom)
    cam = eclairage()
    icone(o, nom, cam, os.path.join(TMP, "ico_%s.png" % nom))
    Image.open(os.path.join(TMP, "ico_%s.png" % nom)).resize((256, 256), Image.LANCZOS).save(os.path.join(OUT_ICO, "T_%s.png" % nom))
    deplie(o); imgs = cuisson(o, nom)
    export(o, nom)
    # aperçu du modèle avec les textures cuites (ce qu'Unreal affichera)
    mc = mat_cuit(nom, imgs)
    for i in range(len(o.data.materials)): o.data.materials[i] = mc
    icone(o, nom, cam, os.path.join(TMP, "cuit_%s.png" % nom), taille=256, echantillons=24)
    tris = sum(len(p.vertices) - 2 for p in o.data.polygons)
    DONNEES[nom] = {"base": "design", "emplacements": [{"nom": "PF_%s_0" % nom, "texture": "T_%s_BC" % nom, "refl_mod": "T_%s_MRE" % nom,
                    "lumiere": 4.0, "mode": "design"}],
                    "taille_cm": [round(x, 1) for x in o.dimensions], "triangles": tris}
    print("DESIGN", nom, tris, [round(x) for x in o.dimensions])
json.dump(DONNEES, open(jpath, "w", encoding="utf-8"), indent=1, ensure_ascii=False)
