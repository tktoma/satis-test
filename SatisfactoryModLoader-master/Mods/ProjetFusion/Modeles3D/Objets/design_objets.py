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
def matiere(nom, rgb, met=0.0, rug=0.5, lum=0.0, usure=0.35, salete=0.35, bruit=0.08, lum_rgb=None, sombre=None, relief=0.0, grain=1.0, reflets=0.0):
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
    if relief > 0:
        # texture de surface : grain fin + éclats (Voronoi) en relief ; cuite en carte normale pour le jeu
        g1 = N.new("ShaderNodeTexNoise"); g1.inputs["Scale"].default_value = 0.9 * grain; g1.inputs["Detail"].default_value = 8
        g1.inputs["Roughness"].default_value = 0.65; L.new(tc.outputs["Object"], g1.inputs["Vector"])
        vo = N.new("ShaderNodeTexVoronoi"); vo.feature = "DISTANCE_TO_EDGE"; vo.inputs["Scale"].default_value = 0.22 * grain
        vo.inputs["Randomness"].default_value = 1.0
        L.new(tc.outputs["Object"], vo.inputs["Vector"])
        vr = N.new("ShaderNodeMapRange"); vr.inputs["From Max"].default_value = 0.08; L.new(vo.outputs["Distance"], vr.inputs["Value"])
        h = N.new("ShaderNodeMath"); h.operation = "MULTIPLY_ADD"; L.new(vr.outputs["Result"], h.inputs[0]); h.inputs[1].default_value = 0.18
        L.new(g1.outputs["Fac"], h.inputs[2])
        bu = N.new("ShaderNodeBump"); bu.inputs["Strength"].default_value = relief; bu.inputs["Distance"].default_value = 0.4
        L.new(h.outputs[0], bu.inputs["Height"]); L.new(bu.outputs["Normal"], p.inputs["Normal"])
    if reflets > 0:
        p.inputs["Coat Weight"].default_value = reflets; p.inputs["Coat Roughness"].default_value = 0.08
    MATS[nom] = dict(met=met, rug=rug, lum=lum, couleur=mixed.outputs["Result"], p=p, relief=relief)
    return m

# ------------------------------------------------------------------ outils de forme
OBJS = []
VERRES = []        # vitres : seulement dans l'icône (le matériau du mod en jeu est opaque : en jeu, ouverture nue)
CENTRES = []       # (entrée de nœud, point) : points du monde à décaler avec l'origine de l'objet
def verre(o, teinte=(0.92, 0.96, 1.0), rug=0.02):
    m = bpy.data.materials.new("verre"); m.use_nodes = True; p = m.node_tree.nodes["Principled BSDF"]
    p.inputs["Base Color"].default_value = (*teinte, 1); p.inputs["Roughness"].default_value = rug
    p.inputs["Transmission Weight"].default_value = 1.0; p.inputs["IOR"].default_value = 1.45
    bpy.context.view_layer.update(); o.data.transform(o.matrix_basis); o.matrix_basis = Matrix.Identity(4)
    o.data.materials.clear(); o.data.materials.append(m)
    for pl in o.data.polygons: pl.use_smooth = True
    VERRES.append(o); return o

def fumee(loc, taille, densite=0.08):
    """Fumée légère (volume), seulement dans l'icône."""
    bpy.ops.mesh.primitive_cube_add(size=1, location=loc); o = bpy.context.object; o.scale = taille
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    m = bpy.data.materials.new("fumee"); m.use_nodes = True; nt = m.node_tree
    for n in list(nt.nodes): nt.nodes.remove(n)
    out = nt.nodes.new("ShaderNodeOutputMaterial"); vol = nt.nodes.new("ShaderNodeVolumePrincipled")
    vol.inputs["Color"].default_value = (0.95, 0.97, 1.0, 1)
    tc = nt.nodes.new("ShaderNodeTexCoord"); nz = nt.nodes.new("ShaderNodeTexNoise"); nz.inputs["Scale"].default_value = 3.0; nz.inputs["Detail"].default_value = 4
    nt.links.new(tc.outputs["Generated"], nz.inputs["Vector"])
    sep = nt.nodes.new("ShaderNodeSeparateXYZ"); nt.links.new(tc.outputs["Generated"], sep.inputs[0])
    gr = nt.nodes.new("ShaderNodeMapRange"); gr.inputs["From Min"].default_value = 1.0; gr.inputs["From Max"].default_value = 0.0
    nt.links.new(sep.outputs["Z"], gr.inputs["Value"])
    ct = nt.nodes.new("ShaderNodeMapRange"); ct.inputs["From Min"].default_value = 0.5; ct.inputs["From Max"].default_value = 0.75
    nt.links.new(nz.outputs["Fac"], ct.inputs["Value"])
    m1 = nt.nodes.new("ShaderNodeMath"); m1.operation = "MULTIPLY"; nt.links.new(ct.outputs["Result"], m1.inputs[0]); nt.links.new(gr.outputs["Result"], m1.inputs[1])
    m2 = nt.nodes.new("ShaderNodeMath"); m2.operation = "MULTIPLY"; m2.inputs[1].default_value = densite; nt.links.new(m1.outputs[0], m2.inputs[0])
    nt.links.new(m2.outputs[0], vol.inputs["Density"]); nt.links.new(vol.outputs[0], out.inputs["Volume"])
    o.data.materials.append(m); VERRES.append(o); return o

def creuse(o, outils):
    """Booléen « différence » (exact) de o par chaque outil, outils supprimés."""
    bpy.context.view_layer.objects.active = o
    for t in outils:
        m = o.modifiers.new("b", "BOOLEAN"); m.operation = "DIFFERENCE"; m.object = t; m.solver = "EXACT"
        bpy.ops.object.modifier_apply(modifier="b")
        bpy.data.objects.remove(t, do_unlink=True)
    return o

def brut_boite(dx, dy, dz, loc=(0, 0, 0), rot=(0, 0, 0)):
    bpy.ops.mesh.primitive_cube_add(size=1, location=loc, rotation=rot); o = bpy.context.object; o.scale = (dx, dy, dz)
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True); return o

def brut_cyl(r, h, loc=(0, 0, 0), rot=(0, 0, 0), n=32):
    bpy.ops.mesh.primitive_cylinder_add(radius=r, depth=h, vertices=n, location=loc, rotation=rot); return bpy.context.object
def fin(o, mat, lisse=True, bevel=0.0, seg=2):
    if bevel > 0:
        b = o.modifiers.new("b", "BEVEL"); b.width = bevel; b.segments = seg; b.limit_method = "ANGLE"
        bpy.context.view_layer.objects.active = o; bpy.ops.object.modifier_apply(modifier="b")
    bpy.context.view_layer.update()
    o.data.transform(o.matrix_basis); o.matrix_basis = Matrix.Identity(4)   # tout en coordonnées du monde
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


# ------------------------------------------------------------------ outils (suite)
def tore(R, r, loc=(0, 0, 0), rot=(0, 0, 0), mat=None, n=48, m=16):
    bpy.ops.mesh.primitive_torus_add(major_radius=R, minor_radius=r, major_segments=n, minor_segments=m, location=loc, rotation=rot)
    return fin(bpy.context.object, mat)

def sphere(r, loc=(0, 0, 0), mat=None, n=32):
    bpy.ops.mesh.primitive_uv_sphere_add(radius=r, segments=n, ring_count=n // 2, location=loc)
    return fin(bpy.context.object, mat)

def secteur(r0, r1, a0, a1, n=12):
    """Profil d'un secteur d'anneau (angles en radians)."""
    ext = [(r1 * math.cos(a0 + (a1 - a0) * i / n), r1 * math.sin(a0 + (a1 - a0) * i / n)) for i in range(n + 1)]
    inn = [(r0 * math.cos(a1 - (a1 - a0) * i / n), r0 * math.sin(a1 - (a1 - a0) * i / n)) for i in range(n + 1)] if r0 > 0 else [(0, 0)]
    return ext + inn

def place(objs, M):
    for o in objs: o.data.transform(M)

def trefle(r, ep, loc, rot, mat_fond=None, mat_pales=None):
    """Symbole de radioactivité (disque jaune, 3 pales et centre noirs) dans le plan XY local."""
    g = [cyl(r, ep, mat=mat_fond or JAUNE, n=40)]
    for k in range(3):
        a = math.pi / 2 + k * 2 * math.pi / 3
        g.append(prisme(secteur(r * 0.22, r * 0.85, a - math.pi / 6, a + math.pi / 6), ep * 1.2, loc=(0, 0, 0.1), mat=mat_pales or NOIR))
    g.append(cyl(r * 0.15, ep * 1.3, loc=(0, 0, 0.12), mat=mat_pales or NOIR, n=20))
    place(g, Matrix.Translation(loc) @ Euler(rot).to_matrix().to_4x4())
    return g

def ailettes(n, dx, dy, dz, pas, loc, axe="x", mat=None):
    g = []
    for i in range(n):
        o = (i - (n - 1) / 2) * pas
        p = Vector(loc) + (Vector((o, 0, 0)) if axe == "x" else Vector((0, o, 0)) if axe == "y" else Vector((0, 0, o)))
        g.append(boite(dx, dy, dz, loc=p, mat=mat or ACIER, bevel=0.2))
    return g

# ================================================================== page 7 : composants
@design
def AimantPermanent():
    """Aimant au néodyme (terres rares du mod), imagerie du ferrofluide : un aimant puissant hérisse le liquide
    magnétique en pics. → pile de disques nickelés et cuivrés dans une cassette FICSIT orange, coupelle en
    cuivre où le ferrofluide noir brillant se dresse en pics, repères N (rouge) / S (bleu), étiquette jaune."""
    nickel = matiere("nickel", (214, 208, 196), met=1.0, rug=0.2, usure=0.15)
    cuivre = matiere("cuivre_ap", (205, 120, 62), met=1.0, rug=0.28, usure=0.35)
    ferro = matiere("ferrofluide", (12, 10, 10), met=0.6, rug=0.06, usure=0.0, salete=0.0)
    rouge = matiere("pole_n", (215, 45, 35), met=0.2, rug=0.4)
    bleu = matiere("pole_s", (45, 95, 215), met=0.2, rug=0.4)
    # cassette orange : socle arrondi + 4 montants
    cyl(30, 6, loc=(0, 0, 3), mat=ORANGE, n=48, bevel=1.2)
    cyl(31, 1.6, loc=(0, 0, 0.8), mat=SOMBRE, n=48)
    for k in range(4):
        a_ = k * math.pi / 2 + math.pi / 4
        boite(6, 6, 24, loc=(27 * math.cos(a_), 27 * math.sin(a_), 16), rot=(0, 0, a_), mat=ORANGE, bevel=1.0)
        cyl(1.4, 1.2, loc=(29.5 * math.cos(a_), 29.5 * math.sin(a_), 22), rot=(math.pi / 2, 0, a_ + math.pi / 2), mat=ACIER, n=6)
    # pile de disques : nickel / cuivre / nickel, avec repères de pôles
    for z, h, m in ((9, 6, nickel), (13.6, 2.2, cuivre), (18.2, 6, nickel), (22.8, 2.2, cuivre)):
        cyl(22, h, loc=(0, 0, z), mat=m, n=48, bevel=0.5)
    boite(8, 1.0, 3.5, loc=(0, -22.1, 9), mat=bleu); boite(8, 1.0, 3.5, loc=(0, -22.1, 18.2), mat=rouge)
    # coupelle de cuivre
    cyl(24, 3, loc=(0, 0, 25.5), mat=cuivre, n=48, bevel=0.8)
    tore(23.5, 1.4, loc=(0, 0, 27.2), mat=cuivre, n=48, m=10)
    cyl(21.5, 1.2, loc=(0, 0, 27.4), mat=ferro, n=48)
    # pics de ferrofluide (plus hauts au centre)
    rnd = random.Random(4)
    r_ = 3.2; h3 = r_ * math.sqrt(3)
    for j in range(-6, 7):
        for i in range(-6, 7):
            x = i * h3 + (h3 / 2 if j % 2 else 0); y = j * r_ * 1.5
            d = math.hypot(x, y)
            if d > 19: continue
            hpic = 3 + 11 * (1 - (d / 19) ** 1.6) + rnd.uniform(-0.6, 0.6)
            cyl(r_ * 0.62, hpic, loc=(x, y, 28 + hpic / 2), mat=ferro, n=10, r2=0.15)
    # étiquette jaune « champ magnétique »
    boite(16, 0.8, 7, loc=(0, -30.4, 3.2), mat=JAUNE)

def rouge_or_bleu(s, r, b): return r if s < 0 else b

@design
def AimantSupra():
    """Aimant supraconducteur réel : bobine de niobium-titane dans un cryostat à hélium liquide (forme d'IRM),
    givre sur l'enveloppe. → tore cryostat blanc givré, fenêtre bleue lumineuse sur la bobine, tuyaux et vanne
    d'hélium, pieds orange."""
    blanc = matiere("cryostat", (222, 228, 236), met=0.2, rug=0.4, usure=0.2)
    givre = matiere("givre", (225, 240, 255), met=0.0, rug=0.9, bruit=0.2, salete=0.1)
    lueur = matiere("bobine", (90, 190, 255), lum=3.0, lum_rgb=(90, 190, 255))
    cuivre = matiere("cuivre", (190, 110, 60), met=1.0, rug=0.3)
    z = 30
    g = [tore(21, 9, mat=blanc), tore(21, 9.4, mat=givre, n=48, m=16)]
    # le givre ne couvre que le bas : on coupe la moitié haute de la copie givrée
    gv = g[1]; bm = bmesh.new(); bm.from_mesh(gv.data)
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if v.co.z > -2 + 3 * math.sin(math.atan2(v.co.y, v.co.x) * 3)], context="VERTS")
    bm.to_mesh(gv.data); bm.free()
    g.append(tore(21, 9.6, mat=lueur, n=48, m=4))
    lu = g[-1]; bm = bmesh.new(); bm.from_mesh(lu.data)
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if abs(v.co.z) > 1.6], context="VERTS"); bm.to_mesh(lu.data); bm.free()
    for k in range(8):        # colliers autour du tube du cryostat
        a = k * math.pi / 4 + math.pi / 8
        c = tore(10.2, 1.4, mat=ORANGE if k % 2 else GRIS, n=32, m=10)
        c.data.transform(Matrix.Translation((21 * math.cos(a), 21 * math.sin(a), 0)) @ Matrix.Rotation(a, 4, "Z") @ Matrix.Rotation(math.pi / 2, 4, "X"))
        g.append(c)
    g.append(cyl(11.5, 20, mat=SOMBRE, n=40))
    g.append(cyl(9.5, 20.4, mat=cuivre, n=40))
    place(g, Matrix.Translation((0, 0, z)) @ Matrix.Rotation(math.pi / 2, 4, "X"))
    for s in (-1, 1):
        boite(10, 30, 6, loc=(s * 18, 0, 3), mat=ORANGE, bevel=1.0)
        boite(6, 8, 10, loc=(s * 18, 0, 9), mat=SOMBRE, bevel=0.6)
    # tour d'hélium
    cyl(4, 14, loc=(0, 0, 63), mat=ACIER); cyl(5, 3, loc=(0, 0, 71), mat=bleu_vanne())
    cyl(1.2, 20, loc=(8, 0, 58), rot=(0, math.radians(30), 0), mat=ACIER, n=12)

def bleu_vanne(): return bpy.data.materials["vanne"] if "vanne" in MATS else matiere("vanne", (40, 110, 210), met=0.3, rug=0.4)

@design
def StabilisateurPlasma():
    """Imagerie du tokamak : enceinte torique cerclée de bobines de cuivre, plasma rose-violet vu par les hublots.
    → cuve cylindrique couchée, 6 bobines cuivre, hublots où brille le plasma, flasques orange, connecteurs."""
    cuivre = matiere("cuivre", (196, 108, 58), met=1.0, rug=0.3, usure=0.3)
    plasma = matiere("plasma", (255, 90, 230), lum=4.0, lum_rgb=(255, 90, 230))
    g = [cyl(15, 56, mat=GRIS, n=40, bevel=0.6)]
    for k in range(6):
        g.append(cyl(17.5, 4, loc=(0, 0, -20 + k * 8), mat=cuivre, n=40))
    for s in (-1, 1):
        g.append(cyl(18.5, 4, loc=(0, 0, s * 29), mat=ORANGE, n=40, bevel=0.8))
        g.append(cyl(8, 3, loc=(0, 0, s * 32), mat=SOMBRE, n=24))
        for k in range(4):
            a = k * math.pi / 2 + math.pi / 4
            g.append(cyl(1.5, 2, loc=(16 * math.cos(a), 16 * math.sin(a), s * 31.4), mat=ACIER, n=6))
    for k in range(3):            # hublots
        a = -math.pi / 2 + (k - 1) * 0.5
        o = cyl(3.2, 4, loc=(15.5 * math.cos(a), 15.5 * math.sin(a), -16 + k * 16), rot=(math.pi / 2, 0, a + math.pi / 2), mat=SOMBRE, n=20)
        g.append(o)
        g.append(cyl(2.4, 4.6, loc=(16 * math.cos(a), 16 * math.sin(a), -16 + k * 16), rot=(math.pi / 2, 0, a + math.pi / 2), mat=plasma, n=20))
    place(g, Matrix.Translation((0, 0, 21)) @ Matrix.Rotation(math.pi / 2, 4, "Y"))
    for s in (-1, 1):
        boite(8, 34, 6, loc=(s * 20, 0, 3), mat=SOMBRE, bevel=0.8)
    cyl(2, 14, loc=(-36, 0, 21), rot=(0, math.pi / 2, 0), mat=NOIR, n=16)

@design
def StabilisateurChamp():
    """Imagerie du générateur de champ de force : trois émetteurs qui tiennent une sphère d'énergie en lévitation.
    → socle triangulaire, 3 bras coudés à pointes bleues, sphère cyan lumineuse suspendue au centre, anneau
    de confinement orange."""
    lueur = matiere("champ", (30, 170, 255), lum=1.2, lum_rgb=(30, 170, 255))
    prisme([(30 * math.cos(a), 30 * math.sin(a)) for a in (math.pi / 2, math.pi / 2 + 2 * math.pi / 3, math.pi / 2 + 4 * math.pi / 3)], 7, loc=(0, 0, 3.5), mat=GRIS, bevel=2.0)
    cyl(12, 4, loc=(0, 0, 9), mat=SOMBRE, n=32)
    for k in range(3):
        a = math.pi / 2 + k * 2 * math.pi / 3
        x, y = 22 * math.cos(a), 22 * math.sin(a)
        boite(6, 6, 34, loc=(x, y, 24), rot=(0, 0, a), mat=ORANGE, bevel=1.0)          # montant
        bras = boite(5, 5, 16, mat=ORANGE, bevel=0.8)                                   # bras incliné vers le centre
        bras.data.transform(Matrix.Translation((x, y, 41)) @ Matrix.Rotation(a + math.pi, 4, "Z") @ Matrix.Rotation(math.radians(50), 4, "Y") @ Matrix.Translation((0, 0, 8)))
        tete = Vector((x, y, 41)) + Matrix.Rotation(a + math.pi, 3, "Z") @ (Matrix.Rotation(math.radians(50), 3, "Y") @ Vector((0, 0, 17.5)))
        e = cyl(2.6, 5, mat=lueur, n=16)
        e.data.transform(Matrix.Translation(tete) @ Matrix.Rotation(a + math.pi, 4, "Z") @ Matrix.Rotation(math.radians(50), 4, "Y"))
    sphere(8, loc=(0, 0, 52), mat=lueur)
    tore(12, 1.0, loc=(0, 0, 52), rot=(math.radians(20), 0, 0), mat=ACIER)
    tore(12, 1.0, loc=(0, 0, 52), rot=(math.radians(-20), math.radians(60), 0), mat=ACIER)

def helice(R, pas, tours, r_tube, loc, mat, n=24):
    """Tube en hélice autour de l'axe X (lampe flash du laser à rubis)."""
    cu = bpy.data.curves.new("h", "CURVE"); cu.dimensions = "3D"; cu.bevel_depth = r_tube; cu.bevel_resolution = 3
    sp = cu.splines.new("POLY"); N = int(tours * n); sp.points.add(N)
    for k in range(N + 1):
        t = k / n * 2 * math.pi
        sp.points[k].co = (loc[0] - tours * pas / 2 + pas * t / (2 * math.pi), loc[1] + R * math.cos(t), loc[2] + R * math.sin(t), 1)
    o = bpy.data.objects.new("h", cu); SC.collection.objects.link(o)
    bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o
    bpy.ops.object.convert(target="MESH")
    return fin(bpy.context.object, mat)

@design
def EmetteurLaser():
    """Le premier laser (Maiman, 1960) : un barreau de rubis entouré d'une lampe flash en hélice, dans un
    réflecteur poli. → réflecteur ouvert en laiton, barreau de rubis rose-rouge lumineux, lampe flash en
    hélice blanc chaud, miroirs aux deux bouts, sortie à lentille, condensateur jaune et noir, socle orange."""
    laiton = matiere("laiton", (214, 168, 84), met=1.0, rug=0.25, usure=0.3)
    rubis = matiere("rubis", (255, 50, 70), met=0.0, rug=0.1, lum=3.0, lum_rgb=(255, 60, 80))
    flash = matiere("flash", (255, 228, 190), met=0.0, rug=0.2, lum=2.0, lum_rgb=(255, 220, 170))
    z = 24
    # socle et berceaux
    boite(74, 30, 6, loc=(0, 0, 3), mat=ORANGE, bevel=1.2)
    for x in (-26, 26):
        boite(7, 22, 12, loc=(x, 0, 11), mat=SOMBRE, bevel=1.0)
    # réflecteur : demi-cylindre en laiton (moitié basse + dos), ouvert vers la caméra
    g = [prisme(secteur(13, 15, math.radians(285), math.radians(525), 28), 50, mat=laiton, bevel=0.5)]   # ouvert face à l'avant et au-dessus
    place(g, Matrix.Translation((0, 0, z)) @ Matrix.Rotation(math.pi / 2, 4, "Y"))
    for x in (-25, 25): tore(14.5, 2.2, loc=(x, 0, z), rot=(0, math.pi / 2, 0), mat=laiton, n=40, m=12)
    # barreau de rubis + lampe flash en hélice
    cyl(3.2, 56, loc=(0, 0, z), rot=(0, math.pi / 2, 0), mat=rubis, n=24)
    helice(7.5, 6.5, 6.5, 1.3, (0, 0, z), flash)
    # miroirs et sortie
    cyl(5, 2, loc=(-29, 0, z), rot=(0, math.pi / 2, 0), mat=ACIER, n=24)
    cyl(7, 8, loc=(31, 0, z), rot=(0, math.pi / 2, 0), mat=SOMBRE, n=32, bevel=0.6)
    cyl(5, 2, loc=(35.5, 0, z), rot=(0, math.pi / 2, 0), mat=laiton, n=32)
    cyl(2.6, 2.4, loc=(36.2, 0, z), rot=(0, math.pi / 2, 0), mat=rubis, n=20)
    # condensateur (jaune et noir) relié par deux câbles
    cyl(7, 16, loc=(-22, 11, 14), mat=JAUNE, n=24, bevel=0.6)
    cyl(7.3, 3, loc=(-22, 11, 9), mat=NOIR, n=24); cyl(7.3, 3, loc=(-22, 11, 19), mat=NOIR, n=24)
    cyl(1.2, 14, loc=(-15, 8, 22), rot=(0, math.radians(70), math.radians(-20)), mat=NOIR, n=10)
    # plaque de danger laser
    prisme([(-4.5, -3.6), (4.5, -3.6), (0, 4.2)], 0.6, loc=(10, -15.3, 4.5), rot=(math.pi / 2, 0, 0), mat=JAUNE)

@design
def BatteriePhotonique():
    """Batterie photonique : de la lumière stockée. → cellule hexagonale trapue, fentes où brille une lumière
    blanc-or, bornes + (rouge) et − (noire), cerclages orange, poignée de transport."""
    lueur = matiere("photons", (255, 236, 170), lum=4.5, lum_rgb=(255, 230, 160))
    prisme(hexa(24), 40, loc=(0, 0, 20), mat=GRIS, bevel=1.5)
    for z in (6, 34): prisme(hexa(25.2), 5, loc=(0, 0, z), mat=ORANGE, bevel=0.8)
    for k in range(6):
        a = k * math.pi / 3
        r = 20.9
        boite(3, 10, 18, loc=(r * math.cos(a), r * math.sin(a), 20), rot=(0, 0, a), mat=lueur)
    prisme(hexa(20), 3, loc=(0, 0, 41.5), mat=SOMBRE, bevel=0.6)
    rouge = matiere("borne_plus", (210, 40, 30), met=0.3, rug=0.4)
    cyl(3.5, 5, loc=(-9, 0, 44), mat=rouge, n=20); cyl(3.5, 5, loc=(9, 0, 44), mat=NOIR, n=20)
    boite(26, 3, 3, loc=(0, 0, 51), mat=SOMBRE, bevel=0.8)
    for x in (-12, 12): boite(3, 3, 9, loc=(x, 0, 47), mat=SOMBRE, bevel=0.6)

@design
def ProcesseurQuarks():
    """Les quarks portent une « charge de couleur » rouge / verte / bleue. → gros processeur : capot doré,
    trois triangles lumineux R / V / B autour d'un cœur blanc, cadre orange, ailettes, connecteurs dorés."""
    dore = matiere("dore", (220, 170, 60), met=1.0, rug=0.25)
    capot = matiere("capot", (60, 64, 72), met=0.8, rug=0.3)
    boite(56, 56, 8, loc=(0, 0, 8), mat=GRIS, bevel=1.2)
    boite(60, 60, 4, loc=(0, 0, 2), mat=ORANGE, bevel=1.0)
    for s in (-1, 1):
        for i in range(10):
            boite(2.4, 4, 2, loc=(-22.5 + i * 5, s * 31.5, 2.2), mat=dore)
            boite(4, 2.4, 2, loc=(s * 31.5, -22.5 + i * 5, 2.2), mat=dore)
    boite(42, 42, 5, loc=(0, 0, 14.5), mat=capot, bevel=1.0)
    for k, c in enumerate(((255, 60, 50), (60, 255, 90), (70, 120, 255))):
        a = math.pi / 2 + k * 2 * math.pi / 3
        m = matiere("quark%d" % k, c, lum=4.0, lum_rgb=c)
        x, y = 9 * math.cos(a), 9 * math.sin(a)
        prisme([(x + 6 * math.cos(a + t), y + 6 * math.sin(a + t)) for t in (0, 2 * math.pi / 3, 4 * math.pi / 3)], 1.2, loc=(0, 0, 17.4), mat=m)
    blanc = matiere("coeur_q", (250, 250, 255), lum=3.0)
    cyl(3, 1.4, loc=(0, 0, 17.5), mat=blanc, n=24)


@design
def ChargeNeutrons():
    """Source de neutrons : conteneur blindé au plomb, symbole de radioactivité, lueur bleue type Tcherenkov.
    → bidon cylindrique cerclé de plomb, fentes bleues lumineuses, trèfle jaune et noir, poignée orange,
    couvercle verrouillé."""
    plomb = matiere("plomb", (88, 92, 100), met=0.7, rug=0.55, usure=0.35)
    bleu = matiere("tcherenkov", (60, 150, 255), lum=4.0, lum_rgb=(60, 150, 255))
    cyl(17, 44, loc=(0, 0, 22), mat=plomb, n=40, bevel=0.8)
    for z in (5, 17, 29, 41): cyl(18.3, 3, loc=(0, 0, z), mat=SOMBRE, n=40)
    for k in range(6):
        a = k * math.pi / 3 + math.pi / 6
        boite(1.2, 3.4, 8, loc=(17.2 * math.cos(a), 17.2 * math.sin(a), 23), rot=(0, 0, a), mat=bleu)
    cyl(14, 4, loc=(0, 0, 46), mat=JAUNE, n=40)
    cyl(8, 3, loc=(0, 0, 49), mat=SOMBRE, n=24)
    trefle(6.5, 0.6, (0, 0, 48.1), (0, 0, 0))
    trefle(4.5, 0.5, (0, -17.5, 35), (math.pi / 2, 0, 0))
    for x in (-9, 9): boite(3, 4, 10, loc=(x, 0, 53), mat=ORANGE, bevel=0.8)
    boite(22, 4, 3, loc=(0, 0, 58), mat=ORANGE, bevel=1.0)


# ================================================================== page 8 : matière exotique
def anneau_plat(r0, r1, h, loc, mat, n=64, rot=(0, 0, 0)):
    o = prisme(secteur(r0, r1, 0, 2 * math.pi, n), h, mat=mat)
    o.data.transform(Matrix.Translation(loc) @ Euler(rot).to_matrix().to_4x4())
    return o

@design
def Monopole():
    """Monopôle magnétique (particule hypothétique à un seul pôle) : imagerie du « hérisson », les lignes de
    champ partent toutes du même point. → perle rouge-orange lumineuse au centre, épines de champ dorées
    rayonnant dans toutes les directions, cage de 3 bobines de cuivre en cardan, socle orange."""
    cuivre = matiere("cuivre_m", (205, 118, 60), met=1.0, rug=0.28, usure=0.35)
    perle = matiere("monopole", (255, 110, 40), lum=3.0, lum_rgb=(255, 120, 50))
    epine = matiere("lignes", (255, 190, 90), met=0.6, rug=0.3, lum=1.2, lum_rgb=(255, 170, 80))
    z = 32
    cyl(22, 5, loc=(0, 0, 2.5), mat=ORANGE, n=40, bevel=1.0)
    cyl(5, 8, loc=(0, 0, 9), mat=SOMBRE, n=20)
    sphere(5, loc=(0, 0, z), mat=perle)
    rnd = random.Random(7)
    N = 42
    for k in range(N):           # épines sur une sphère de Fibonacci
        yv = 1 - 2 * (k + 0.5) / N; rr = math.sqrt(1 - yv * yv); th = k * 2.39996
        d = Vector((rr * math.cos(th), rr * math.sin(th), yv))
        L = 9 + rnd.uniform(-1, 2)
        o = cyl(0.9, L, mat=epine, n=8, r2=0.15)
        o.data.transform(Matrix.Translation(Vector((0, 0, z)) + d * (5 + L / 2)) @ d.to_track_quat("Z", "Y").to_matrix().to_4x4())
    for k, rot in enumerate(((0, 0, 0), (math.pi / 2, 0, 0), (math.pi / 2, 0, math.pi / 2))):
        tore(21 - k * 1.5, 1.6, loc=(0, 0, z), rot=rot, mat=cuivre, n=48, m=12)
    for s_ in (-1, 1):
        boite(3, 3, 22, loc=(s_ * 20, 0, 18), mat=ORANGE, bevel=0.6)

@design
def Neutronium():
    """Matière d'étoile à neutrons : une cuillère pèse un milliard de tonnes. Représentation reprise : un trait
    de lumière pris dans un bloc de glace. → caisson d'acier creux et massif, gros hublots transparents ;
    dedans, un bloc de glace où brille un trait blanc-bleu de neutronium. En jeu (matériau opaque) les hublots
    sont des ouvertures nues : on voit directement le trait."""
    trait = matiere("neutronium", (210, 235, 255), lum=8.0, lum_rgb=(190, 225, 255))
    interieur = matiere("interieur_n", (60, 90, 140), met=0.3, rug=0.5, lum=1.0, lum_rgb=(70, 120, 200), salete=0.6)
    z = 27; c = 23
    caisse = brut_boite(46, 46, 46, loc=(0, 0, z))
    outils = [brut_boite(38, 38, 38, loc=(0, 0, z))]
    faces = (((c, 0, z), (0, math.pi / 2, 0)), ((0, -c, z), (math.pi / 2, 0, 0)), ((0, 0, z + c), (0, 0, 0)),
             ((-c, 0, z), (0, math.pi / 2, 0)), ((0, c, z), (math.pi / 2, 0, 0)))
    for p, rot in faces: outils.append(brut_cyl(12, 12, loc=p, rot=rot, n=40))
    fin(creuse(caisse, outils), SOMBRE, bevel=0.0)
    boite(38.4, 38.4, 0.6, loc=(0, 0, z - 18.9), mat=interieur)      # fond intérieur éclairé
    for p, rot in faces:
        tore(12.6, 1.6, loc=p, rot=rot, mat=ACIER, n=40, m=10)
        for k in range(8):
            a_ = k * math.pi / 4
            q = Euler(rot).to_matrix() @ Vector((14.5 * math.cos(a_), 14.5 * math.sin(a_), 0)) + Vector(p)
            cyl(1.0, 1.4, loc=q, rot=rot, mat=ACIER, n=6)
        verre(brut_cyl(12.2, 1.0, loc=p, rot=rot, n=40))
    # bloc de glace (icône) et trait de neutronium
    # le trait est en diagonale, bas dans la caisse : c'est là que regardent les hublots depuis la vue des icônes
    zt = z - 9
    verre(brut_boite(44, 12, 12, loc=(0, 0, zt), rot=(0, 0, math.pi / 4)), teinte=(0.85, 0.94, 1.0), rug=0.03)
    o = cyl(1.2, 42, mat=trait, n=12)
    o.data.transform(Matrix.Translation((0, 0, zt)) @ Matrix.Rotation(math.pi / 4, 4, "Z") @ Matrix.Rotation(math.radians(88), 4, "Y"))
    for x in (-1, 1):            # arêtes renforcées orange
        for y in (-1, 1):
            boite(7, 7, 50, loc=(x * 22, y * 22, z), mat=ORANGE, bevel=1.0)
    for zz in (z - 22, z + 22):
        for k in range(4):
            a_ = k * math.pi / 2
            boite(50, 7, 7, loc=(22 * math.cos(a_ + math.pi / 2) if k % 2 else 0, 22 * math.sin(a_ + math.pi / 2) if k % 2 == 0 else 0, zz), rot=(0, 0, a_), mat=ORANGE, bevel=1.0)
    boite(56, 56, 3, loc=(0, 0, 1.5), mat=GRIS, bevel=1.0)

@design
def MatiereEtrange():
    """Matière étrange (strangelets) : hypothétique, elle convertirait la matière ordinaire qu'elle touche.
    → amas de cristaux vert-cyan irisés en quarantaine dans une cage hexagonale ; le socle commence à être
    « contaminé » : des cristaux verts poussent sur le métal."""
    cristal = matiere("etrange_c", (60, 255, 170), met=0.3, rug=0.12, lum=1.6, lum_rgb=(60, 255, 190))
    cristal2 = matiere("etrange_v", (140, 90, 255), met=0.3, rug=0.12, lum=1.2, lum_rgb=(150, 100, 255))
    prisme(hexa(26), 5, loc=(0, 0, 2.5), mat=SOMBRE, bevel=1.0)
    prisme(hexa(24), 2, loc=(0, 0, 6), mat=GRIS, bevel=0.6)
    rnd = random.Random(3)
    def cristal_(p, h, r, inc, m):
        o = cyl(r, h, mat=m, n=6, r2=0.2)
        d = Vector((math.sin(inc[0]) * math.cos(inc[1]), math.sin(inc[0]) * math.sin(inc[1]), math.cos(inc[0])))
        o.data.transform(Matrix.Translation(Vector(p) + d * h / 2) @ d.to_track_quat("Z", "Y").to_matrix().to_4x4())
    for k in range(11):           # amas central en suspension
        cristal_((0, 0, 14), rnd.uniform(14, 26), rnd.uniform(3.2, 4.8), (rnd.uniform(0, 1.2), rnd.uniform(0, 6.28)), cristal if k % 3 else cristal2)
    for k in range(5):            # contamination du socle
        a = rnd.uniform(0, 6.28); r = rnd.uniform(8, 18)
        cristal_((r * math.cos(a), r * math.sin(a), 7), rnd.uniform(3, 6), rnd.uniform(1, 1.6), (rnd.uniform(0, 0.6), rnd.uniform(0, 6.28)), cristal)

@design
def MatiereExotique():
    """Matière exotique : masse négative, elle « tombe » vers le haut. → cuve cylindrique creuse à grands hublots
    transparents ; dedans, la matière violette lumineuse colle au plafond et des gouttes montent depuis le fond.
    En jeu (matériau opaque) les hublots sont des ouvertures nues."""
    violet = matiere("exotique", (190, 80, 255), met=0.1, rug=0.1, lum=2.5, lum_rgb=(190, 90, 255))
    interieur = matiere("interieur_e", (40, 25, 60), met=0.3, rug=0.5, lum=0.5, lum_rgb=(120, 60, 200), salete=0.6)
    z0, H, Rr = 6, 44, 19
    cuve = brut_cyl(Rr, H, loc=(0, 0, z0 + H / 2), n=48)
    outils = [brut_cyl(Rr - 3, H - 6, loc=(0, 0, z0 + H / 2), n=48)]
    fen = []
    for k in range(3):
        a_ = -math.pi / 2 + (k - 1) * 2 * math.pi / 3 + math.pi / 6 * 0
        a_ = -math.pi / 3 + k * 2 * math.pi / 3
        p = (Rr * math.cos(a_), Rr * math.sin(a_), z0 + H / 2); rot = (math.pi / 2, 0, a_ + math.pi / 2)
        outils.append(brut_cyl(10, 10, loc=p, rot=rot, n=40)); fen.append((p, rot))
    fin(creuse(cuve, outils), GRIS)
    cyl(Rr - 2.9, 0.6, loc=(0, 0, z0 + 3.4), mat=interieur, n=48)
    for p, rot in fen:
        tore(10.4, 1.4, loc=p, rot=rot, mat=ORANGE, n=40, m=10)
        verre(brut_cyl(10.2, 1.0, loc=(p[0] * 0.95, p[1] * 0.95, p[2]), rot=rot, n=40), teinte=(0.95, 0.9, 1.0))
    for zz in (z0 + 1.5, z0 + H - 1.5): cyl(Rr + 1.2, 3, loc=(0, 0, zz), mat=ORANGE, n=48, bevel=0.6)
    cyl(Rr + 0.3, 1.6, loc=(0, 0, z0 + H + 0.2), mat=GRIS, n=48, bevel=0.4)
    cyl(7, 4, loc=(0, 0, z0 + H + 2), mat=SOMBRE, n=24); cyl(3, 3, loc=(0, 0, z0 + H + 5), mat=ACIER, n=16)
    # la matière colle au plafond (lentille aplatie) + gouttes qui montent
    o = sphere(14, loc=(0, 0, 0), mat=violet, n=40)
    o.data.transform(Matrix.Translation((0, 0, z0 + H - 5)) @ Matrix.Diagonal((1, 1, 0.28, 1)))
    rnd = random.Random(11)
    for k in range(6):
        a_ = rnd.uniform(0, 6.28); r = rnd.uniform(2, 10); zz = z0 + 8 + k * 4.5
        g = sphere(1.2 + k * 0.25, loc=(0, 0, 0), mat=violet, n=16)
        g.data.transform(Matrix.Translation((r * math.cos(a_), r * math.sin(a_), zz)) @ Matrix.Diagonal((1, 1, 1.5, 1)))
    boite(14, 0.6, 5, loc=(0, -Rr - 1.4, z0 + 6), mat=JAUNE)
    for x in (-14, 14): boite(8, 34, 5, loc=(x, 0, 2.5), mat=SOMBRE, bevel=0.8)

@design
def Antimatiere():
    """Antimatière réelle : conservée dans un piège de Penning (cuve à vide, électrodes en anneaux, aimant
    supra) ; le CERN en a fait une version transportable. → cuve à vide horizontale blanche à anneaux
    d'électrodes cuivrés, cryoréfrigérateur sur le dessus, hublot où brille un nuage rose-blanc, poignées orange."""
    blanc = matiere("cuve_am", (225, 228, 232), met=0.3, rug=0.35, usure=0.25)
    cuivre = matiere("cuivre_am", (205, 120, 62), met=1.0, rug=0.3)
    nuage = matiere("antiproton", (255, 140, 210), lum=3.5, lum_rgb=(255, 150, 220))
    vitre = matiere("vitre_am", (20, 25, 35), met=0.1, rug=0.05)
    z = 20
    g = [cyl(15, 56, mat=blanc, n=40, bevel=1.0)]
    for x in (-18, -10, -2, 6, 14, 22):
        g.append(cyl(16, 2.2, loc=(0, 0, x), mat=cuivre, n=40))
    for s_ in (-1, 1): g.append(cyl(16.5, 3, loc=(0, 0, s_ * 28), mat=ORANGE, n=40, bevel=0.6))
    place(g, Matrix.Translation((0, 0, z)) @ Matrix.Rotation(math.pi / 2, 4, "Y"))
    cyl(6, 5, loc=(2, -14.5, z), rot=(math.pi / 2, 0, 0), mat=ACIER, n=32, bevel=0.4)
    cyl(4.4, 5.4, loc=(2, -14.6, z), rot=(math.pi / 2, 0, 0), mat=vitre, n=32)
    for k in range(7):
        sphere(0.9, loc=(2 + math.cos(k * 2.4) * 2, -17.4, z + math.sin(k * 2.4) * 2), mat=nuage, n=12)
    cyl(5, 12, loc=(-8, 0, 40), mat=GRIS, n=24, bevel=0.6); cyl(6.5, 3, loc=(-8, 0, 47), mat=ACIER, n=24)
    for x in (-20, 20):
        boite(3, 3, 12, loc=(x, 0, 39), mat=ORANGE, bevel=0.6)
    boite(43, 3, 3, loc=(0, 0, 45), mat=ORANGE, bevel=0.8)
    for x in (-18, 18): boite(8, 26, 5, loc=(x, 0, 2.5), mat=SOMBRE, bevel=0.8)
    trefle(3.5, 0.4, (16, -15.4, z + 4), (math.pi / 2, 0, 0))

def disque_accretion(z, r_int, r_ext, n=6, inc=math.radians(12)):
    cols = [(255, 250, 220), (255, 220, 140), (255, 170, 70), (250, 120, 40), (220, 80, 30), (160, 50, 30)]
    for k in range(n):
        r0 = r_int + (r_ext - r_int) * k / n; r1 = r_int + (r_ext - r_int) * (k + 1) / n
        m = matiere("disque%d" % k, cols[k], lum=4.0 - k * 0.5, lum_rgb=cols[k])
        anneau_plat(r0, r1 - 0.2, 0.5, (0, 0, z), m, rot=(inc, 0, 0))

def mat_disque(nom, centre):
    """Émission du disque : couleur selon la distance au centre (blanc → or → orange → brun), stries en
    anneaux tordues par du bruit (bandes de gaz qui tournent)."""
    m = bpy.data.materials.new(nom); m.use_nodes = True; nt = m.node_tree; N = nt.nodes; L = nt.links
    p = N["Principled BSDF"]; p.inputs["Base Color"].default_value = (0, 0, 0, 1); p.inputs["Roughness"].default_value = 1
    tc = N.new("ShaderNodeTexCoord")
    sub = N.new("ShaderNodeVectorMath"); sub.operation = "SUBTRACT"; L.new(tc.outputs["Object"], sub.inputs[0])
    sub.inputs[1].default_value = centre; CENTRES.append((sub.inputs[1], centre))
    ln = N.new("ShaderNodeVectorMath"); ln.operation = "LENGTH"; L.new(sub.outputs[0], ln.inputs[0])
    mr = N.new("ShaderNodeMapRange"); mr.inputs["From Min"].default_value = 9.0; mr.inputs["From Max"].default_value = 34
    L.new(ln.outputs["Value"], mr.inputs["Value"])
    ramp = N.new("ShaderNodeValToRGB"); L.new(mr.outputs["Result"], ramp.inputs["Fac"])
    el = ramp.color_ramp.elements
    el[0].position = 0.0; el[0].color = (1.0, 0.85, 0.55, 1); el[1].position = 1.0; el[1].color = (0.06, 0.015, 0.01, 1)
    for pos, col in ((0.1, (1.0, 0.6, 0.2, 1)), (0.3, (0.85, 0.3, 0.06, 1)), (0.6, (0.35, 0.08, 0.03, 1))):
        e = el.new(pos); e.color = col
    wv = N.new("ShaderNodeTexWave"); wv.wave_type = "RINGS"; wv.inputs["Scale"].default_value = 0.35
    wv.inputs["Distortion"].default_value = 6; wv.inputs["Detail"].default_value = 4
    L.new(sub.outputs[0], wv.inputs["Vector"])
    mw = N.new("ShaderNodeMapRange"); mw.inputs["To Min"].default_value = 0.45; L.new(wv.outputs["Fac"], mw.inputs["Value"])
    mul = N.new("ShaderNodeMix"); mul.data_type = "RGBA"; mul.blend_type = "MULTIPLY"; mul.inputs["Factor"].default_value = 1
    L.new(ramp.outputs["Color"], mul.inputs["A"]); L.new(mw.outputs["Result"], mul.inputs["B"])
    L.new(mul.outputs["Result"], p.inputs["Emission Color"]); p.inputs["Emission Strength"].default_value = 2.0
    MATS[nom] = dict(met=0.0, rug=1.0, lum=4.0, couleur=mul.outputs["Result"], p=p)
    return m

@design
def TrouNoir():
    """Trou noir nu, vu comme dans « Interstellar » : horizon noir, disque d'accrétion strié blanc → orange,
    et la partie arrière du disque, déviée par la gravité, qui passe en arc au-dessus (et un arc fin
    dessous), anneau de photons. Pas de support : l'objet, c'est le trou noir."""
    noir = matiere("horizon", (0, 0, 0), met=0.0, rug=1.0, usure=0.0, salete=0.0, bruit=0.0)
    C = Vector((0, 0, 30))
    md = mat_disque("disque", C)
    sphere(8.5, loc=C, mat=noir, n=48)
    # disque presque vu par la tranche depuis la caméra des icônes (incliné de 9° pour voir le dessus)
    vue = Vector((1.0, -1.15, 0.85)).normalized()
    haut_ecran = (Vector((0, 0, 1)) - vue * vue.z).normalized()
    n = (haut_ecran * math.cos(math.radians(9)) + vue * math.sin(math.radians(9))).normalized()
    disque = prisme(secteur(10.5, 34, 0, 2 * math.pi, 96), 0.6, mat=md)
    disque.data.transform(Matrix.Translation(C) @ Vector((0, 0, 1)).rotation_difference(n).to_matrix().to_4x4())
    # arcs lentillés (l'arrière du disque dévié par la gravité) : dans le plan face à la caméra
    q = vue.to_track_quat("Z", "Y").to_matrix().to_4x4()
    haut = prisme(secteur(9.0, 13.5, math.radians(-4), math.radians(184), 64), 0.5, mat=md)
    haut.data.transform(Matrix.Translation(C - vue * 2.0) @ q)
    bas = prisme(secteur(8.9, 10.2, math.radians(194), math.radians(346), 48), 0.5, mat=md)
    bas.data.transform(Matrix.Translation(C - vue * 2.0) @ q)
    photon = matiere("photons_tn", (255, 235, 200), lum=6.0, lum_rgb=(255, 230, 190))
    anneau = prisme(secteur(8.6, 9.1, 0, 2 * math.pi, 64), 0.4, mat=photon)
    anneau.data.transform(Matrix.Translation(C - vue * 0.5) @ q)

def capsule_tn(ouverte):
    coque = matiere("coque_tn", (88, 92, 104), met=0.85, rug=0.35, usure=0.4)
    lueur = matiere("lueur_tn", (255, 140, 50), lum=3.0, lum_rgb=(255, 130, 40))
    eteint = matiere("eteint_tn", (60, 62, 70), met=0.5, rug=0.4)
    vitre = matiere("vitre_tn", (25, 18, 14), met=0.1, rug=0.05)
    # corps : cylindre « pincé » à la taille par la gravité (anneaux de plus en plus serrés vers le milieu)
    for k in range(9):
        zc = 8 + k * 5
        pince = 1 - 0.16 * math.exp(-((zc - 28) / 8) ** 2)
        cyl(18 * pince, 5.2, loc=(0, 0, zc), mat=coque if k % 2 else GRIS, n=40, bevel=0.4)
    cyl(20, 4, loc=(0, 0, 4), mat=ORANGE, n=40, bevel=0.8)
    cyl(20, 4, loc=(0, 0, 51), mat=ORANGE, n=40, bevel=0.8)
    for k in range(6):            # hublots tout autour, à la taille
        a = k * math.pi / 3 - math.pi / 2
        r = 18 * 0.86
        cyl(3.6, 3, loc=(r * math.cos(a), r * math.sin(a), 28), rot=(math.pi / 2, 0, a + math.pi / 2), mat=ACIER, n=20)
        cyl(2.7, 3.4, loc=(r * math.cos(a), r * math.sin(a), 28), rot=(math.pi / 2, 0, a + math.pi / 2), mat=eteint if ouverte else lueur, n=20)
    if ouverte:
        # couvercle relevé sur charnière, intérieur vide visible
        anneau_plat(13, 19, 1.2, (0, 0, 53.4), SOMBRE)
        cyl(13, 1, loc=(0, 0, 36), mat=NOIR, n=40)        # fond, loin : l'intérieur paraît vide
        cyl(13.2, 17, loc=(0, 0, 45), mat=NOIR, n=40)
        c = cyl(19, 4, mat=ORANGE, n=40, bevel=0.8)
        c.data.transform(Matrix.Translation((0, 19, 54)) @ Matrix.Rotation(math.radians(-75), 4, "X") @ Matrix.Translation((0, -19, 2)))
        boite(8, 3, 4, loc=(0, 19.5, 53), mat=ACIER, bevel=0.5)
        for k in range(3):
            a = k * 2 * math.pi / 3
            cyl(1.5, 6, loc=(9 * math.cos(a), 9 * math.sin(a), 51), mat=eteint, n=10)
        boite(14, 0.6, 5, loc=(0, -19.6, 12), mat=BLANC)          # étiquette « VIDE »
    else:
        cyl(10, 8, loc=(0, 0, 57), mat=coque, n=32, r2=6, bevel=0.5)
        cyl(1.2, 10, loc=(0, 0, 66), mat=ACIER, n=10)
        sphere(2, loc=(0, 0, 71.5), mat=lueur, n=16)
        bandes_danger(30, 3, 1.0, (0, -20.2, 12), (math.pi / 2, 0, 0), n=8)
    for k in range(4):
        a = k * math.pi / 2 + math.pi / 4
        boite(4, 4, 48, loc=(19.5 * math.cos(a), 19.5 * math.sin(a), 27.5), rot=(0, 0, a), mat=ORANGE, bevel=0.6)

@design
def TrouNoirEncapsule():
    """Trou noir encapsulé : sa gravité pince la coque à la taille ; hublots orange brûlants, antenne de champ,
    bandes de danger. Même famille que la capsule vide."""
    capsule_tn(False)

@design
def CapsuleTrouNoir():
    """Capsule de trou noir, vide : même coque pincée, couvercle relevé, intérieur vide, hublots éteints,
    émetteurs gris, étiquette blanche."""
    capsule_tn(True)


# ================================================================== page 10 : Arche et spatial
def profil_revolution(points, n=48):
    """Solide de révolution autour de Z : points (r, z) du bas vers le haut."""
    bm = bmesh.new(); anneaux = []
    for r, zz in points:
        if r <= 0.001: anneaux.append([bm.verts.new((0, 0, zz))])
        else: anneaux.append([bm.verts.new((r * math.cos(2 * math.pi * j / n), r * math.sin(2 * math.pi * j / n), zz)) for j in range(n)])
    for A, B in zip(anneaux, anneaux[1:]):
        if len(A) == 1 and len(B) == 1: continue
        for j in range(n):
            if len(A) == 1: bm.faces.new((A[0], B[j], B[(j + 1) % n]))
            elif len(B) == 1: bm.faces.new((A[j], A[(j + 1) % n], B[0]))
            else: bm.faces.new((A[j], A[(j + 1) % n], B[(j + 1) % n], B[j]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new("rev"); bm.to_mesh(me); bm.free()
    o = bpy.data.objects.new("rev", me); SC.collection.objects.link(o)
    return o

@design
def CapsuleOrbitale():
    """Capsule de rentrée réelle (Soyouz, Apollo) : cloche, bouclier thermique ablatif noirci, parachute en haut.
    → capsule peinte blanc et orange FICSIT, bouclier brûlé brun-noir, traces de rentrée, hublot, poignées,
    boîtier du parachute sur le dessus, pieds d'atterrissage."""
    blanc = matiere("peinture_cap", (232, 228, 220), met=0.1, rug=0.45, usure=0.55, salete=0.55, bruit=0.12, sombre=(90, 70, 55))
    bouclier = matiere("bouclier", (52, 34, 24), met=0.0, rug=0.9, bruit=0.3, usure=0.3, sombre=(15, 10, 8))
    vitre = matiere("hublot_cap", (30, 60, 80), met=0.3, rug=0.05, lum=0.4, lum_rgb=(80, 160, 200))
    fin(profil_revolution([(0, 8), (20, 8.5), (24, 11), (24.5, 13), (21, 22), (15, 34), (10, 40), (9, 42), (0, 42)], 48), blanc)
    fin(profil_revolution([(0, 5), (17, 5.5), (23.5, 8.5), (24.6, 11.5), (24, 12), (0, 12)], 48), bouclier)
    for zz, r in ((15, 23.4), (28, 18.6)): tore(r, 0.9, loc=(0, 0, zz), mat=ORANGE, n=48, m=8)
    cyl(9.5, 6, loc=(0, 0, 44.5), mat=ORANGE, n=32, bevel=0.8)        # boîtier du parachute
    cyl(6, 1.4, loc=(0, 0, 48), mat=SOMBRE, n=24)
    a_ = math.radians(-50)
    n_ = Vector((math.cos(a_), math.sin(a_), 0.45)).normalized()
    for r_, m_, ep in ((5.2, ACIER, 1.6), (4.0, vitre, 2.0)):
        o = cyl(r_, ep, mat=m_, n=24)
        o.data.transform(Matrix.Translation(Vector((19.2 * math.cos(a_), 19.2 * math.sin(a_), 24))) @ n_.to_track_quat("Z", "Y").to_matrix().to_4x4())
    for k in range(4):
        a = k * math.pi / 2 + math.pi / 4
        boite(3, 3, 7, loc=(21 * math.cos(a), 21 * math.sin(a), 3.5), rot=(0, 0, a), mat=SOMBRE, bevel=0.5)
        cyl(3, 1.2, loc=(22 * math.cos(a), 22 * math.sin(a), 0.6), mat=SOMBRE, n=12)
    boite(12, 0.8, 4, loc=(0, -16.6, 31), rot=(math.radians(-24), 0, 0), mat=JAUNE)

@design
def SondeExtraction():
    """Sondes réelles de retour d'échantillons (OSIRIS-REx, Hayabusa) : corps emballé de feuille d'or isolante,
    panneaux solaires, bras de prélèvement, capsule de retour. → sonde compacte à feuille d'or, 2 panneaux
    solaires repliés bleus, bras articulé à tête de forage, capsule d'échantillons orange, antenne parabolique."""
    or_ = matiere("mli", (226, 168, 60), met=1.0, rug=0.38, bruit=0.28, usure=0.1, salete=0.2)
    cellule = matiere("solaire", (30, 50, 120), met=0.5, rug=0.2, bruit=0.05)
    blanc = matiere("antenne", (225, 225, 220), met=0.1, rug=0.4)
    boite(30, 30, 26, loc=(0, 0, 17), mat=or_, bevel=1.5)
    boite(32, 32, 3, loc=(0, 0, 3), mat=SOMBRE, bevel=0.6)
    for s_ in (-1, 1):            # panneaux solaires repliés (3 volets)
        for k in range(3):
            x = s_ * (17 + k * 1.6)
            boite(1.2, 26, 22, loc=(x, 0, 18), mat=cellule, bevel=0.3)
            boite(1.4, 26.4, 0.8, loc=(x, 0, 29.2), mat=ACIER)
        boite(3, 4, 4, loc=(s_ * 16, 0, 18), mat=ACIER, bevel=0.4)
    # antenne parabolique
    fin(profil_revolution([(0, 0), (4, 0.4), (8, 1.6), (11, 3.2), (11.2, 3.6), (0, 3.6)], 40), blanc).data.transform(Matrix.Translation((0, 0, 32)))
    cyl(1.2, 8, loc=(0, 0, 34.5), mat=ACIER, n=10)
    # bras de prélèvement (2 segments) + tête de forage
    boite(8, 4, 8, loc=(8, -16.5, 12), mat=SOMBRE, bevel=0.8)                    # rotule fixée sur la face avant
    p0 = Vector((8, -18, 12)); p1 = Vector((12, -21, 22)); p2 = Vector((14, -22, 6))
    for a, b in ((p0, p1), (p1, p2)):
        o = cyl(1.4, (b - a).length, mat=ORANGE, n=12); o.data.transform(Matrix.Translation((a + b) / 2) @ (b - a).to_track_quat("Z", "Y").to_matrix().to_4x4())
        sphere(2.2, loc=b, mat=SOMBRE, n=16)
    o = cyl(3.2, 5, mat=ACIER, n=16, r2=0.8); o.data.transform(Matrix.Translation(p2 + Vector((0, 0, -2))) @ Matrix.Rotation(math.pi, 4, "X"))
    # capsule de retour d'échantillons
    fin(profil_revolution([(0, 0), (6, 0.5), (7, 2), (5, 6), (0, 7)], 32), ORANGE).data.transform(Matrix.Translation((-7, -15, 9)) @ Matrix.Rotation(math.pi / 2, 4, "X"))
    boite(10, 0.6, 5, loc=(4, -15.3, 22), mat=BLANC)

@design
def ArcheCoque():
    """Section de coque de l'Arche en alliage iridium-neutronium (même matière que la page 5 : iridium poli,
    joints où brille le cœur bleu). → panneau courbe épais, couples orange à l'intérieur, brides boulonnées
    sur les bords, coutures lumineuses bleues, marquage FICSIT."""
    ir = matiere("iridium_c", (214, 212, 204), met=1.0, rug=0.2, usure=0.2, salete=0.4, bruit=0.05)
    bleu = matiere("joint_nt", (60, 130, 255), lum=2.5, lum_rgb=(70, 140, 255))
    R0, ep, L = 48, 4, 52
    a0, a1 = math.radians(60), math.radians(120)
    g = [prisme(secteur(R0, R0 + ep, a0, a1, 24), L, mat=ir, bevel=0.6)]
    for k in range(1, 4):           # coutures lumineuses
        a = a0 + (a1 - a0) * k / 4
        g.append(prisme(secteur(R0 + ep - 0.2, R0 + ep + 0.3, a - 0.006, a + 0.006, 2), L - 4, mat=bleu))
    for zz in (-L / 2 + 2, 0, L / 2 - 2):   # couples intérieurs
        g.append(prisme(secteur(R0 - 5, R0 + 0.2, a0 + 0.02, a1 - 0.02, 24), 4, loc=(0, 0, zz), mat=ORANGE, bevel=0.6))
    for a in (a0, a1):              # brides
        g.append(prisme(secteur(R0 - 3, R0 + ep + 1, a - 0.035, a + 0.002 if a == a0 else a + 0.035, 2) if a == a0 else secteur(R0 - 3, R0 + ep + 1, a - 0.002, a + 0.035, 2), L, mat=SOMBRE, bevel=0.4))
        for zz in range(-22, 23, 8):
            p = Vector(((R0 + ep + 1.2) * math.cos(a), (R0 + ep + 1.2) * math.sin(a), zz))
            o = cyl(1.0, 1.0, mat=ACIER, n=6); o.data.transform(Matrix.Translation(p) @ Vector((math.cos(a), math.sin(a), 0)).to_track_quat("Z", "Y").to_matrix().to_4x4())
                                                                            # couché : l'axe Z du profil devient horizontal
    place(list(OBJS), Matrix.Rotation(math.radians(-95), 4, "Z") @ Matrix.Translation((0, -R0 + 8, 0)) @ Matrix.Rotation(math.pi / 2, 4, "Y"))   # face bombée vers la caméra

def tube_courbe(points, r, mat, r_fin=None, res=12, bev=3):
    """Tube lisse le long d'une courbe de Bézier passant par les points (rayon dégressif possible)."""
    cu = bpy.data.curves.new("t", "CURVE"); cu.dimensions = "3D"; cu.bevel_depth = r; cu.bevel_resolution = bev
    cu.resolution_u = res; cu.use_fill_caps = True
    sp = cu.splines.new("BEZIER"); sp.bezier_points.add(len(points) - 1)
    for k, p in enumerate(points):
        bp = sp.bezier_points[k]; bp.co = p; bp.handle_left_type = bp.handle_right_type = "AUTO"
        if r_fin is not None: bp.radius = 1 + (r_fin / r - 1) * k / (len(points) - 1)
    o = bpy.data.objects.new("t", cu); SC.collection.objects.link(o)
    bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o
    bpy.ops.object.convert(target="MESH")
    return fin(bpy.context.object, mat)

@design
def ArchePropulseur():
    """Propulseur à antimatière conçu par ordinateur, à la manière des moteurs « générés » de LEAP 71 :
    une seule pièce de cuivre imprimée, canaux de refroidissement en spirale qui suivent la tuyère,
    collecteurs organiques qui se ramifient comme des racines, treillis porteur, métal bleui par la chaleur
    au col, lueur rose d'annihilation au fond."""
    cuivre = matiere("cuivre_g", (214, 122, 64), met=1.0, rug=0.26, usure=0.25, bruit=0.06)
    chaud = matiere("col_bleui", (90, 70, 140), met=1.0, rug=0.25, bruit=0.2, sombre=(40, 30, 70))
    rose = matiere("annihilation", (255, 120, 220), lum=3.5, lum_rgb=(255, 130, 230))
    or_ = matiere("or_g", (230, 180, 80), met=1.0, rug=0.3)
    def rayon(z):                   # profil de la tuyère (bas = sortie) : z de 0 à 40
        if z < 26: return 7 + 14 * ((26 - z) / 26) ** 1.6
        return 7 + 4.5 * math.sin((z - 26) / 14 * math.pi) ** 1.2
    prof = [(rayon(z), z) for z in [k * 1.0 for k in range(0, 41)]]
    prof = [(rayon(z), z) for z in [k * 2.0 for k in range(0, 21)]]
    fin(profil_revolution(prof + [(0, 40.5)], 40), cuivre)
    fin(profil_revolution([(r - 0.8, z) for r, z in prof if z < 25] + [(0, 25)], 40), rose)
    fin(profil_revolution([(rayon(z) + 0.2, z) for z in [22 + k * 1.0 for k in range(7)]], 40), chaud)
    # canaux de refroidissement en spirale, collés à la paroi
    for k in range(12):
        ph = k * 2 * math.pi / 12
        pts = []
        for j in range(16):
            z = 1 + j * 2.4
            a = ph + z * 0.11
            r = rayon(z) + 0.7
            pts.append(Vector((r * math.cos(a), r * math.sin(a), z)))
        tube_courbe(pts, 0.75, cuivre, res=3, bev=1)
    # collecteurs organiques : de la tête vers le haut de la tuyère, en se ramifiant
    rnd = random.Random(5)
    for k in range(5):
        a = k * 2 * math.pi / 5 + 0.3
        tete = Vector((4 * math.cos(a), 4 * math.sin(a), 46))
        milieu = Vector((14 * math.cos(a + 0.25), 14 * math.sin(a + 0.25), 40))
        bas = Vector((rayon(30) * math.cos(a + 0.5), rayon(30) * math.sin(a + 0.5), 30))
        tube_courbe([tete, milieu, bas], 2.2, cuivre, r_fin=1.3, res=8, bev=2)
        for d in (-0.35, 0.35):       # branches
            fin_ = Vector((rayon(24) * math.cos(a + 0.5 + d), rayon(24) * math.sin(a + 0.5 + d), 24))
            tube_courbe([milieu, (milieu + fin_) / 2 + Vector((0, 0, 1.5)), fin_], 1.2, cuivre, r_fin=0.6, res=6, bev=1)
    # tête d'injection : dôme lisse + anneau d'or
    fin(profil_revolution([(9, 40), (8.5, 44), (6, 48), (2.5, 50), (0, 50.4)], 48), cuivre)
    tore(8.8, 0.9, loc=(0, 0, 41.5), mat=or_, n=48, m=10)
    # treillis porteur : bras ramifiés vers un anneau de fixation
    tore(24, 1.4, loc=(0, 0, 38), mat=or_, n=64, m=10)
    for k in range(6):
        a = k * math.pi / 3
        p_anneau = Vector((24 * math.cos(a), 24 * math.sin(a), 38))
        p_tuyere = Vector((rayon(34) * math.cos(a + 0.2), rayon(34) * math.sin(a + 0.2), 34))
        tube_courbe([p_anneau, (p_anneau + p_tuyere) / 2 + Vector((0, 0, 3)), p_tuyere], 1.1, cuivre, r_fin=0.7, res=6, bev=1)
    # couché, tuyère vers la caméra des icônes, sur un berceau
    place(list(OBJS), Matrix.Rotation(math.radians(-40), 4, "Z") @ Matrix.Translation((0, 0, 23)) @ Matrix.Rotation(math.radians(-90), 4, "X") @ Matrix.Translation((0, 0, -25)))
    for s_ in (-1, 1):
        b = boite(8, 44, 5, mat=SOMBRE, bevel=0.8)
        b.data.transform(Matrix.Rotation(math.radians(-40), 4, "Z") @ Matrix.Translation((s_ * 15, 2, 2.5)))

@design
def ArcheMoteur():
    """Moteur à distorsion à singularité : « un trou noir encapsulé tenu par des stabilisateurs de champ ».
    → au centre, un trou noir avec son disque (comme p8i7), tenu par 4 émetteurs à pointes bleues ; anneau
    de distorsion à bandeau bleu autour ; socle lourd orange."""
    noir = matiere("horizon_m", (0, 0, 0), met=0.0, rug=1.0, usure=0.0, salete=0.0, bruit=0.0)
    lueur = matiere("champ_m", (40, 180, 255), lum=1.6, lum_rgb=(40, 180, 255))
    C = Vector((0, 0, 34))
    md = mat_disque("disque_m", C)
    sphere(5.5, loc=C, mat=noir, n=40)
    vue = Vector((1.0, -1.15, 0.85)).normalized()
    disque = prisme(secteur(7, 17, 0, 2 * math.pi, 64), 0.5, mat=md)
    disque.data.transform(Matrix.Translation(C) @ Matrix.Rotation(math.radians(12), 4, "X"))
    q = vue.to_track_quat("Z", "Y").to_matrix().to_4x4()
    o = prisme(secteur(5.9, 8.5, math.radians(-4), math.radians(184), 48), 0.4, mat=md); o.data.transform(Matrix.Translation(C - vue * 1.2) @ q)
    tore(27, 2.2, loc=C, rot=(math.pi / 2, 0, math.radians(40)), mat=GRIS, n=64, m=12)
    tore(27, 0.9, loc=C + Vector((0, 0, 0)), rot=(math.pi / 2, 0, math.radians(40)), mat=lueur, n=64, m=6)
    cyl(26, 6, loc=(0, 0, 3), mat=ORANGE, n=48, bevel=1.2)
    cyl(18, 4, loc=(0, 0, 8), mat=SOMBRE, n=40)
    for k in range(4):
        a = k * math.pi / 2 + math.pi / 4
        x, y = 20 * math.cos(a), 20 * math.sin(a)
        boite(5, 5, 30, loc=(x, y, 23), rot=(0, 0, a), mat=ORANGE, bevel=0.8)
        tip = C + Vector((math.cos(a), math.sin(a), 0)) * 10
        o = cyl(1.4, (Vector((x, y, 38)) - tip).length, mat=ACIER, n=10)
        o.data.transform(Matrix.Translation((Vector((x, y, 38)) + tip) / 2) @ (tip - Vector((x, y, 38))).to_track_quat("Z", "Y").to_matrix().to_4x4())
        sphere(2.2, loc=tip, mat=lueur, n=16)

@design
def ArcheCoeur():
    """Cœur d'IA « chronique » : une intelligence qui pilote un voyage à travers le temps. Imagerie : noyau
    lumineux d'IA + mécanique d'horlogerie. → orbe ambrée lumineuse au centre d'anneaux de laiton gradués
    comme des cadrans, posée sur une baie de calcul à voyants et câbles."""
    laiton = matiere("laiton_c", (214, 168, 84), met=1.0, rug=0.25, usure=0.35)
    ambre = matiere("ambre", (255, 170, 60), lum=3.0, lum_rgb=(255, 165, 60))
    vert = matiere("voyant", (90, 255, 120), lum=3.0, lum_rgb=(90, 255, 120))
    C = Vector((0, 0, 40))
    # socle (plus de baie de calcul)
    cyl(16, 5, loc=(0, 0, 2.5), mat=ORANGE, n=48, bevel=1.0)
    cyl(10, 4, loc=(0, 0, 7), mat=SOMBRE, n=32, bevel=0.6)
    cyl(3, 26, loc=(0, 0, 20), mat=SOMBRE, n=16)
    sphere(8, loc=C, mat=ambre, n=40)
    # puces d'IA posées sur l'orbe, avec des jours entre elles pour voir la lumière dessous
    puce = matiere("puce", (34, 38, 44), met=0.6, rug=0.35)
    N = 110
    for k in range(N):
        yv = 1 - 2 * (k + 0.5) / N; rr = math.sqrt(1 - yv * yv); th = k * 2.39996
        d = Vector((rr * math.cos(th), rr * math.sin(th), yv))
        M = Matrix.Translation(C + d * 8.5) @ d.to_track_quat("Z", "Y").to_matrix().to_4x4() @ Matrix.Rotation(th, 4, "Z")
        o = boite(2.5, 2.5, 0.8, mat=puce, bevel=0.15); o.data.transform(M)
        o = boite(1.2, 1.2, 0.3, mat=laiton); o.data.transform(M @ Matrix.Translation((0, 0, 0.5)))
    for k, (R, rot) in enumerate(((13, (math.radians(70), 0, math.radians(20))), (16, (math.radians(-30), math.radians(50), 0)), (19, (0, 0, 0)))):
        tore(R, 1.0, loc=C, rot=rot, mat=laiton, n=64, m=10)
        for j in range(12):          # graduations de cadran
            a = j * math.pi / 6
            p = Euler(rot).to_matrix() @ Vector((R * math.cos(a), R * math.sin(a), 0)) + C
            sphere(0.9 if j % 3 else 1.4, loc=p, mat=laiton if j % 3 else ambre, n=10)


# ================================================================== page 3 : minerais et roches
from mathutils import noise as _noise
def roche(r, loc, mat, graine=0, aplati=1.0, irreg=0.35, subdiv=3, allonge=(1, 1, 1), lisse=False, tourne=True):
    """Bloc de roche à facettes : icosphère déformée par du bruit, ombrage plat comme les minerais du jeu."""
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=subdiv, radius=r, location=(0, 0, 0))
    o = bpy.context.object
    off = Vector((graine * 3.1, graine * 7.7, graine * 1.3))
    for v in o.data.vertices:
        n = _noise.noise(v.co * (1.4 / r) + off) + 0.35 * _noise.noise(v.co * (4.5 / r) + off * 2)
        v.co *= 1 + irreg * n
        v.co.x *= allonge[0]; v.co.y *= allonge[1]; v.co.z *= allonge[2] * aplati
    o.rotation_euler = (graine * 0.7, graine * 1.3, graine * 2.1) if tourne else (0, 0, graine * 2.1)
    o.location = loc
    return aretes_vives(fin(o, mat, lisse=True)) if not lisse else fin(o, mat, lisse=True)

def aretes_vives(o, angle=32):
    """Surfaces lisses, arêtes marquées au-delà de « angle » degrés (facettes nettes comme les minerais du jeu)."""
    bm = bmesh.new(); bm.from_mesh(o.data)
    for e in bm.edges:
        if len(e.link_faces) == 2 and e.calc_face_angle(0) > math.radians(angle): e.smooth = False
    bm.to_mesh(o.data); bm.free()
    return o

def tas(n, R, graine, poser):
    """Positions en monticule : plus haut au centre."""
    rnd = random.Random(graine); pts = []
    for k in range(n):
        a = rnd.uniform(0, 2 * math.pi); d = R * math.sqrt(rnd.uniform(0, 1))
        h = (1 - d / R) * R * 0.45
        pts.append((Vector((d * math.cos(a), d * math.sin(a), h)), rnd))
    pts.sort(key=lambda p: p[0].z)
    for k, (p, rnd) in enumerate(pts): poser(k, p, rnd)

def cristal_pointe(base, direction, long_, r, mat, n=6):
    o = cyl(r, long_ * 0.75, mat=mat, n=n)
    pointe = cyl(r, long_ * 0.25, mat=mat, n=n, r2=0.05)
    d = Vector(direction).normalized(); q = d.to_track_quat("Z", "Y").to_matrix().to_4x4()
    o.data.transform(Matrix.Translation(Vector(base) + d * long_ * 0.375) @ q)
    pointe.data.transform(Matrix.Translation(Vector(base) + d * long_ * 0.875) @ q)

@design
def Lithium():
    """Minerai de lithium réel : la lépidolite, un mica rose-lilas en feuillets brillants, avec de la
    spodumène vert pâle. Style des minerais du jeu : tas de blocs à facettes nettes, grain, reflets."""
    lepi = matiere("lepidolite", (176, 118, 172), met=0.35, rug=0.32, bruit=0.28, usure=0.55, salete=0.45, sombre=(70, 38, 75), relief=0.6, grain=1.2, reflets=0.25)
    mica = matiere("mica", (232, 196, 232), met=0.75, rug=0.12, bruit=0.12, usure=0.2, relief=0.3, grain=2.0)
    spod = matiere("spodumene", (192, 224, 196), met=0.0, rug=0.12, bruit=0.1, relief=0.2, reflets=0.5)
    def poser(k, p, rnd):
        r = rnd.uniform(5, 8.5)
        roche(r, p + Vector((0, 0, r * 0.55)), lepi, graine=k + 1, aplati=0.7, irreg=0.42)
        for j in range(3):
            b = boite(r * 0.9, r * 0.75, 0.5, mat=mica, bevel=0.12)
            b.data.transform(Matrix.Translation(p + Vector((rnd.uniform(-1, 1), rnd.uniform(-1, 1), r * (0.85 + 0.1 * j)))) @ Matrix.Rotation(rnd.uniform(0, 3), 4, "Z") @ Matrix.Rotation(rnd.uniform(-0.3, 0.3), 4, "X"))
    tas(15, 24, 1, poser)
    for k, (x, y) in enumerate(((-14, -10), (12, -14), (4, 16), (-6, 4))):
        cristal_pointe((x, y, 6), (0.3 * (k - 1), -0.2, 1), 13, 2.0, spod, n=6)

@design
def TerresRares():
    """Terres rares réelles : bastnäsite et monazite, roches brun-rouge à cristaux couleur miel.
    Style des minerais du jeu : facettes nettes, grain, cristaux brillants."""
    roc = matiere("bastnasite", (128, 64, 40), met=0.15, rug=0.45, bruit=0.3, usure=0.5, salete=0.55, sombre=(50, 22, 15), relief=0.7, grain=1.0, reflets=0.15)
    miel = matiere("monazite", (236, 156, 60), met=0.2, rug=0.12, bruit=0.1, lum=0.3, lum_rgb=(255, 150, 60), reflets=0.6)
    def poser(k, p, rnd):
        r = rnd.uniform(5, 9)
        roche(r, p + Vector((0, 0, r * 0.6)), roc, graine=k + 11, aplati=0.8, irreg=0.45)
        if k % 2 == 0:
            d = Vector((rnd.uniform(-1, 1), rnd.uniform(-1, 1), rnd.uniform(0.6, 1.4)))
            cristal_pointe(p + Vector((0, 0, r * 0.9)), d, rnd.uniform(7, 11), rnd.uniform(1.6, 2.4), miel, n=6)
    tas(15, 24, 2, poser)

@design
def Thorium():
    """Thorium réel : la thorianite, cristaux cubiques noirs et brillants dans une roche gris-vert ; radioactif.
    Style des minerais du jeu : facettes nettes, grain, cubes noirs bien visibles, lueur verte."""
    roc = matiere("roche_th", (100, 114, 94), met=0.15, rug=0.45, bruit=0.25, usure=0.45, salete=0.55, relief=0.7, grain=1.1, reflets=0.15)
    cube = matiere("thorianite", (26, 28, 28), met=0.8, rug=0.12, usure=0.35, reflets=0.6)
    vert = matiere("lueur_th", (140, 255, 120), lum=1.8, lum_rgb=(120, 255, 100))
    def poser(k, p, rnd):
        r = rnd.uniform(5, 8.5)
        roche(r, p + Vector((0, 0, r * 0.6)), roc, graine=k + 21, aplati=0.8, irreg=0.42)
        for j in range(2):
            c = rnd.uniform(3.5, 5.5)
            b = boite(c, c, c, mat=cube, bevel=0.25)
            b.data.transform(Matrix.Translation(p + Vector((rnd.uniform(-2.5, 2.5), rnd.uniform(-2.5, 2.5), r * 1.2))) @ Euler((rnd.uniform(0, 1), rnd.uniform(0, 1), rnd.uniform(0, 3))).to_matrix().to_4x4())
        if k % 3 == 0: sphere(1.3, loc=p + Vector((rnd.uniform(-3, 3), -r * 0.6, r * 0.5)), mat=vert, n=10)
    tas(15, 24, 3, poser)

@design
def Iridium():
    """L'iridium vient des astéroïdes (sondes) : fragments de météorite ferreuse, croûte de fusion noire
    et faces sciées polies où brille le métal gravé (figures de Widmanstätten)."""
    croute = matiere("croute", (40, 34, 30), met=0.3, rug=0.75, bruit=0.2, usure=0.3, salete=0.4)
    metal = matiere("meteorite", (200, 202, 205), met=1.0, rug=0.22, bruit=0.25, usure=0.0, salete=0.2, sombre=(110, 110, 115))
    def poser(k, p, rnd):
        r = rnd.uniform(5.5, 9)
        o = roche(r, p + Vector((0, 0, r * 0.6)), croute, graine=k + 31, aplati=0.85, irreg=0.3)
        # face sciée polie : on coupe la roche par un plan et on bouche avec le métal
        bm = bmesh.new(); bm.from_mesh(o.data)
        n_ = Vector((rnd.uniform(-1, 1), rnd.uniform(-1, 0.2), rnd.uniform(0.3, 1))).normalized()
        c_ = p + Vector((0, 0, r * 0.6)) + n_ * r * 0.35
        res = bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=c_, plane_no=n_, clear_outer=True)
        bord = [e for e in res["geom_cut"] if isinstance(e, bmesh.types.BMEdge)]
        if bord:
            f = bmesh.ops.edgeloop_fill(bm, edges=bord)
            for face in f["faces"]: face.material_index = 1
        bm.to_mesh(o.data); bm.free()
        o.data.materials.append(metal)
    tas(13, 24, 4, poser)

@design
def Bore():
    """Bore réel : extrait du borax et de l'ulexite (la « pierre télé »), cristaux blancs translucides et
    fibreux. → tas de cristaux de borax blanc-bleuté en prismes, sur des blocs d'ulexite fibreux crème."""
    borax = matiere("borax", (228, 236, 244), met=0.0, rug=0.15, bruit=0.08, usure=0.1, salete=0.3, sombre=(150, 165, 185))
    ulex = matiere("ulexite", (225, 212, 180), met=0.1, rug=0.4, bruit=0.2, usure=0.3)
    def poser(k, p, rnd):
        if k % 3 == 0:
            r = rnd.uniform(7, 10)
            roche(r, p + Vector((0, 0, r * 0.5)), ulex, graine=k + 41, aplati=0.6, allonge=(1.3, 0.8, 1))
        else:
            d = Vector((rnd.uniform(-0.6, 0.6), rnd.uniform(-0.6, 0.6), 1))
            b = boite(rnd.uniform(5, 8), rnd.uniform(4, 6), rnd.uniform(12, 18), mat=borax, bevel=0.8)
            b.data.transform(Matrix.Translation(p + Vector((0, 0, 6))) @ d.to_track_quat("Z", "Y").to_matrix().to_4x4() @ Matrix.Rotation(rnd.uniform(0, 3), 4, "Z"))
    tas(16, 24, 5, poser)

@design
def Laitier():
    """Laitier de fonderie réel : roche vitreuse sombre, bulleuse, coulures figées, reflets, rouille.
    Style des minerais du jeu : facettes nettes, grain, surfaces vitreuses brillantes."""
    lait = matiere("laitier", (64, 66, 72), met=0.35, rug=0.3, bruit=0.28, usure=0.5, salete=0.6, sombre=(18, 18, 22), relief=0.8, grain=1.3, reflets=0.3)
    verre_ = matiere("laitier_vitreux", (40, 46, 64), met=0.45, rug=0.06, bruit=0.25, relief=0.2, reflets=0.8)
    rouille = matiere("rouille", (155, 72, 30), met=0.2, rug=0.75, bruit=0.3, relief=0.5)
    def poser(k, p, rnd):
        r = rnd.uniform(5, 8.5)
        roche(r, p + Vector((0, 0, r * 0.55)), lait if k % 4 else verre_, graine=k + 51, aplati=0.75, irreg=0.5)
        for j in range(4):
            d = Vector((rnd.uniform(-1, 1), rnd.uniform(-1, 1), rnd.uniform(0, 1))).normalized()
            sphere(rnd.uniform(0.8, 1.5), loc=p + Vector((0, 0, r * 0.55)) + d * r * 0.95, mat=NOIR, n=10)
        if k % 3 == 0: sphere(1.6, loc=p + Vector((rnd.uniform(-3, 3), rnd.uniform(-3, 3), r * 1.05)), mat=rouille, n=10)
    tas(15, 24, 6, poser)

@design
def BoueRouge():
    """Boue rouge réelle (résidu de la bauxite) : vase rouge vif qui sèche en galettes craquelées.
    → galettes de boue rouge séchée empilées, surface craquelée (fissures sombres), bords effrités."""
    boue = matiere("boue", (165, 58, 32), met=0.0, rug=0.85, bruit=0.2, usure=0.35, salete=0.55, sombre=(70, 20, 10))
    fente = matiere("fente", (45, 14, 8), met=0.0, rug=1.0)
    rnd = random.Random(7)
    for k, (x, y, z, a) in enumerate(((0, 0, 0, 0), (-4, 3, 7, 0.4), (3, -2, 14, -0.3))):
        r = 22 - k * 3
        o = roche(r, (x, y, z + 3.5), boue, graine=k + 61, aplati=0.22, irreg=0.18, subdiv=3, tourne=False)
        # réseau de fissures de retrait : courts segments brisés, orientations au hasard
        for j in range(14):
            px, py = rnd.uniform(-0.65, 0.65) * r, rnd.uniform(-0.65, 0.65) * r
            if math.hypot(px, py) > r * 0.7: continue
            a = rnd.uniform(0, math.pi)
            for t in range(3):
                L = rnd.uniform(2.5, 5)
                b = boite(L, 0.6, 1.2, mat=fente)
                b.data.transform(Matrix.Translation((x + px, y + py, z + 3.5 + r * 0.22 * 0.92 - 0.75)) @ Matrix.Rotation(a, 4, "Z"))
                px += L * 0.9 * math.cos(a); py += L * 0.9 * math.sin(a); a += rnd.uniform(-0.9, 0.9)

@design
def Gypse():
    """Gypse réel : la « rose des sables », lames de gypse beige en rosace. → trois roses des sables (lames
    courbes en couronnes), sable collé, sur un tas de blocs crème."""
    beige = matiere("gypse", (220, 196, 160), met=0.0, rug=0.6, bruit=0.2, usure=0.4, salete=0.5, sombre=(130, 105, 75))
    blanc = matiere("selenite", (240, 236, 228), met=0.0, rug=0.35, bruit=0.1)
    def rose(c, taille, rnd):
        for couronne, (n, incl, rr) in enumerate(((8, 62, 0.5), (6, 38, 0.3), (4, 12, 0.1))):
            for j in range(n):
                a = j / n * 2 * math.pi + couronne * 0.45 + rnd.uniform(-0.1, 0.1)
                t = taille * (1 - couronne * 0.15)
                o = sphere(1, mat=beige, n=16)
                o.data.transform(Matrix.Translation(c + Vector((taille * rr * math.cos(a), taille * rr * math.sin(a), taille * 0.15 * couronne)))
                                 @ Matrix.Rotation(a, 4, "Z") @ Matrix.Rotation(math.radians(-incl), 4, "Y") @ Matrix.Diagonal((t * 0.55, t * 0.5, 0.45, 1)))
    rnd = random.Random(8)
    for k, (x, y) in enumerate(((0, 0), (-16, 8), (15, 9))):
        roche(9, (x, y, 3), beige, graine=k + 71, aplati=0.45)
    for k, (x, y, z, t) in enumerate(((0, -2, 8, 11), (-15, 9, 6, 8), (15, 10, 6, 8))):
        rose(Vector((x, y, z)), t, rnd)

def bloc_taille(dx, dy, dz, M, mats, graine):
    """Bloc taillé à facettes planes (comme un cristal) : boîte coupée par des plans, sur les coins, les arêtes et
    légèrement inclinés sur chaque face. mats = matières tirées au sort par facette (tons clairs / profonds)."""
    rnd = random.Random(graine * 17)
    bm = bmesh.new(); bmesh.ops.create_cube(bm, size=1.0)
    dim = Vector((dx, dy, dz)); h = dim / 2
    for v in bm.verts: v.co = Vector(v.co[i] * dim[i] for i in range(3))
    plans = []
    def plan(n, recul):              # plan tangent à la boîte le long de n, reculé de « recul » cm
        n = Vector(n).normalized(); plans.append((n, sum(abs(n[i]) * h[i] for i in range(3)) - recul * min(dim) / 16))
    for sx in (-1, 1):
        for sy in (-1, 1):
            for sz in (-1, 1):       # coins : 2 coupes chacun
                for k in range(3):
                    plan((sx * rnd.uniform(0.5, 1.2), sy * rnd.uniform(0.5, 1.2), sz * rnd.uniform(0.5, 1.2)), rnd.uniform(1.8, 4.2))
    for ax in range(3):              # 12 arêtes
        i, j = [q for q in range(3) if q != ax]
        for si in (-1, 1):
            for sj in (-1, 1):
                n = Vector((0, 0, 0)); n[i] = si * rnd.uniform(0.6, 1.2); n[j] = sj * rnd.uniform(0.6, 1.2); n[ax] = rnd.uniform(-0.12, 0.12)
                plan(n, rnd.uniform(0.9, 2.0))
    for ax in range(3):              # faces : 6 pans peu inclinés qui se rejoignent près du milieu
        i, j = [q for q in range(3) if q != ax]
        for sg in (-1, 1):
            if ax == 2 and sg < 0: continue      # dessous plat
            t0 = rnd.uniform(0, math.pi / 2)
            for k in range(6):
                t = t0 + k * math.pi / 3 + rnd.uniform(-0.3, 0.3); inc = rnd.uniform(0.12, 0.3)
                n = Vector((0, 0, 0)); n[ax] = sg; n[i] = inc * math.cos(t); n[j] = inc * math.sin(t); n.normalize()
                plans.append((n, h[ax] * rnd.uniform(0.96, 1.0)))
    for n, d in plans:
        r = bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=n * d, plane_no=n, clear_outer=True)
        bord = [e for e in r["geom_cut"] if isinstance(e, bmesh.types.BMEdge)]
        if len(bord) >= 3: bmesh.ops.contextual_create(bm, geom=bord)
    bmesh.ops.remove_doubles(bm, verts=bm.verts[:], dist=0.05)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new("bloc"); bm.to_mesh(me); bm.free()
    o = bpy.data.objects.new("bloc", me); SC.collection.objects.link(o); o.data.transform(M)
    fin(o, mats[0], lisse=False)
    for m in mats[1:]: o.data.materials.append(m)
    for p in o.data.polygons: p.material_index = rnd.choices(range(len(mats)), weights=(5, 3, 2, 1.5)[:len(mats)])[0]
    return o

EMPILEMENT = ((-12, -6, 0, 0.1), (12, -6, 0, -0.05), (-12, 12, 0, 0.0), (12, 12, 0, 0.08), (0, 3, 15.4, 0.6))
def pile_blocs(mats, graine):
    rnd = random.Random(graine)
    for k, (x, y, z, a) in enumerate(EMPILEMENT):
        bloc_taille(22, 16, 16, Matrix.Translation((x, y, z + 8)) @ Matrix.Rotation(a, 4, "Z"), mats, graine + k)
    for k in range(7):               # éclats taillés au pied
        t = rnd.uniform(4, 6.5)
        bloc_taille(t * 1.3, t, t * 0.8, Matrix.Translation((-24 + k * 8 + rnd.uniform(-2, 2), rnd.uniform(-21, -18), t * 0.4)) @ Matrix.Rotation(rnd.uniform(0, 3), 4, "Z"), mats, graine + 20 + k)

@design
def Glace():
    """Glace : blocs bleu glacier empilés, taillés à facettes planes comme un cristal ; facettes claires et
    profondes alternées, surface presque miroir, éclats au pied."""
    k = dict(met=0.35, usure=0.9, salete=0.12, reflets=1.0, relief=0.03, grain=0.5)
    mats = [matiere("glace", (142, 202, 240), rug=0.05, bruit=0.12, sombre=(60, 115, 170), **k),
            matiere("glace_claire", (180, 222, 248), rug=0.03, bruit=0.06, sombre=(90, 150, 200), **k),
            matiere("glace_profonde", (88, 160, 216), rug=0.04, bruit=0.15, sombre=(35, 85, 145), **k),
            matiere("glace_eclat", (244, 251, 255), rug=0.02, bruit=0.02, sombre=(140, 190, 225), **k)]
    pile_blocs(mats, 1)

@design
def GlaceCarbonique():
    """Glace carbonique : mêmes blocs taillés que la glace, en blanc, facettes gris-bleu très pâle pour lire la
    taille, reflets satinés, légère fumée (−78 °C ; seulement dans l'icône)."""
    k = dict(met=0.12, usure=0.6, salete=0.15, reflets=1.0, relief=0.04, grain=0.7)
    mats = [matiere("carbo", (238, 242, 247), rug=0.07, bruit=0.05, sombre=(165, 178, 198), **k),
            matiere("carbo_clair", (252, 253, 255), rug=0.05, bruit=0.02, sombre=(190, 202, 218), **k),
            matiere("carbo_ombre", (204, 215, 229), rug=0.06, bruit=0.06, sombre=(130, 146, 172), **k),
            matiere("carbo_eclat", (255, 255, 255), rug=0.03, bruit=0.0, sombre=(200, 210, 225), **k)]
    pile_blocs(mats, 40)
    fumee((0, 2, 30), (58, 46, 22), densite=0.06)
    fumee((-6, -16, 6), (40, 14, 10), densite=0.05)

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
    for v in VERRES: v.data.transform(Matrix.Translation(-c))
    for entree, p in CENTRES: entree.default_value = Vector(p) - c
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
    if any(MATS.get(m.name, {}).get("relief", 0) > 0 for m in o.data.materials):
        im = bpy.data.images.new("%s_N" % nom, TEX, TEX); im.colorspace_settings.name = "Non-Color"; imgs["N"] = im
        pose_image(im); bpy.ops.object.bake(type="NORMAL", normal_space="TANGENT", use_clear=True)
    for k, im in imgs.items():
        im.filepath_raw = os.path.join(ICI, "T_%s_%s.png" % (nom, k)); im.file_format = "PNG"; im.save()
    if "N" in imgs:   # Blender = normales OpenGL (Y+), Unreal = DirectX (Y−) : on inverse le vert
        p_ = os.path.join(ICI, "T_%s_N.png" % nom)
        a_ = Image.open(p_).convert("RGB"); r_, g_, b_ = a_.split()
        Image.merge("RGB", (r_, g_.point(lambda v: 255 - v), b_)).save(p_)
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

def studio():
    """Panneaux lumineux et fond dégradé : les facettes brillantes ont quelque chose à refléter."""
    nt = SC.world.node_tree; N = nt.nodes; bg = N["Background"]
    tc = N.new("ShaderNodeTexCoord"); sp = N.new("ShaderNodeSeparateXYZ"); nt.links.new(tc.outputs["Generated"], sp.inputs[0])
    mr = N.new("ShaderNodeMapRange"); mr.inputs["From Min"].default_value = -1; nt.links.new(sp.outputs["Z"], mr.inputs["Value"])
    ra = N.new("ShaderNodeValToRGB"); nt.links.new(mr.outputs["Result"], ra.inputs["Fac"]); nt.links.new(ra.outputs["Color"], bg.inputs[0])
    e = ra.color_ramp.elements; e[0].color = (0.05, 0.06, 0.08, 1); e[1].color = (0.35, 0.38, 0.42, 1)
    for pos, c in ((0.48, (0.1, 0.12, 0.15, 1)), (0.56, (0.16, 0.18, 0.22, 1)), (0.6, (1.1, 1.1, 1.1, 1)), (0.68, (1.1, 1.1, 1.1, 1)), (0.72, (0.25, 0.28, 0.32, 1))):
        q = e.new(pos); q.color = c
    for l in [x for x in SC.objects if x.type == "LIGHT"]: l.data.energy *= 0.5
    for loc, en, t in (((140, 40, 70), 4e4, 28), ((20, -150, 60), 3e4, 24), ((-60, -60, 190), 5e4, 30), ((150, -40, 150), 3e4, 20)):
        bpy.ops.object.light_add(type="AREA", location=loc); a = bpy.context.object; a.data.energy = en; a.data.size = t
        a.rotation_euler = (Vector((0, 0, 15)) - a.location).to_track_quat("-Z", "Y").to_euler()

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

ZOOM = {"TrouNoir": 1.45, "Lithium": 1.15, "TerresRares": 1.15, "Thorium": 1.15, "Iridium": 1.15, "Bore": 1.15, "Laitier": 1.15, "Gypse": 1.1}
def icone(o, nom, cam, fichier, taille=512, echantillons=48):
    pts = [o.matrix_world @ Vector(c) for c in o.bound_box]
    mn = Vector([min(p[i] for p in pts) for i in range(3)]); mx = Vector([max(p[i] for p in pts) for i in range(3)])
    ctr = (mn + mx) / 2; r = (mx - mn).length / 2
    d = Vector((1.0, -1.15, 0.85)).normalized()
    cam.location = ctr + d * r * 4; cam.rotation_euler = (-d).to_track_quat("-Z", "Y").to_euler(); cam.data.ortho_scale = r * 1.95 / ZOOM.get(nom, 1.0)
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
    if "N" in imgs:
        c = nt.nodes.new("ShaderNodeTexImage"); c.image = imgs["N"]
        nm = nt.nodes.new("ShaderNodeNormalMap"); nt.links.new(c.outputs[0], nm.inputs["Color"]); nt.links.new(nm.outputs[0], p.inputs["Normal"])
    return m

# ================================================================== boucle
jpath = os.path.join(ICI, "objets_jeu.json")
DONNEES = json.load(open(jpath, encoding="utf-8"))
for nom, f in DESIGNS.items():
    if SEULS and nom not in SEULS: continue
    SC = scene_vide(); MATS.clear(); OBJS.clear(); VERRES.clear(); CENTRES.clear()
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
    if nom in ("Glace", "GlaceCarbonique"): studio()
    icone(o, nom, cam, os.path.join(TMP, "ico_%s.png" % nom))
    Image.open(os.path.join(TMP, "ico_%s.png" % nom)).resize((256, 256), Image.LANCZOS).save(os.path.join(OUT_ICO, "T_%s.png" % nom))
    for v in VERRES: bpy.data.objects.remove(v, do_unlink=True)
    deplie(o); imgs = cuisson(o, nom)
    export(o, nom)
    # aperçu du modèle avec les textures cuites (ce qu'Unreal affichera)
    mc = mat_cuit(nom, imgs)
    for i in range(len(o.data.materials)): o.data.materials[i] = mc
    icone(o, nom, cam, os.path.join(TMP, "cuit_%s.png" % nom), taille=256, echantillons=24)
    tris = sum(len(p.vertices) - 2 for p in o.data.polygons)
    DONNEES[nom] = {"base": "design", "emplacements": [{"nom": "PF_%s_0" % nom, "texture": "T_%s_BC" % nom, "refl_mod": "T_%s_MRE" % nom,
                    "lumiere": 4.0, "mode": "design", **({"normal_mod": "T_%s_N" % nom} if "N" in imgs else {})}],
                    "taille_cm": [round(x, 1) for x in o.dimensions], "triangles": tris}
    print("DESIGN", nom, tris, [round(x) for x in o.dimensions])
json.dump(DONNEES, open(jpath, "w", encoding="utf-8"), indent=1, ensure_ascii=False)
