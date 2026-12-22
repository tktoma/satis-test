"""Modèles de l'Arche pour le JEU (2026-12-22, tktoma : « ok niquel fait moi ça » après la démo v3).
python3 arche_jeu.py            écrit jeu/SM_Arche_*.fbx et jeu/apercu_arche_jeu.png
Même dessin que arche_demo3.py. Unité : celle du maillage de Project Assembly (anneau de 390 unités) ; en jeu le
composant MainMesh est à l'échelle 6350, l'Arche est posée dans le même repère (PFArcheRig.cpp).
1 m de la démo = 1 / 0,6 unité (K). Blender (x, y, z) -> Unreal (x, -y, z).
Emplacements de matériau : orange, gris, ivoire, ardoise, acier, sombre, cuivre, laiton, bleui, bandeau, fenetre, antenne, tuyere, feu,
balise, rayon, faille, panache, etoile, halo.
22/12 (revue de tktoma) : segments en 3 variantes et 5 teintes, plateformes sur la colonne, propulseurs = l'objet « Propulseur à antimatière »,
câbles et tuyaux sur les pylônes, panache évasé (vert, dessiné par le matériau), halo de faille dégradé, capsules de l'ascenseur.
"""
import bpy, bmesh, math, os, random, sys
from mathutils import Vector, Matrix
ICI = os.path.dirname(os.path.abspath(__file__)); OUT = os.path.join(ICI, "jeu"); os.makedirs(OUT, exist_ok=True)
K = 1 / 0.6
bpy.ops.wm.read_factory_settings(use_empty=True); SC = bpy.context.scene
SC.unit_settings.system = "METRIC"; SC.unit_settings.scale_length = 0.01
COUL = dict(orange=(0.96, 0.3, 0.07), gris=(0.12, 0.14, 0.27), acier=(0.4, 0.42, 0.45), sombre=(0.03, 0.03, 0.04), cuivre=(0.75, 0.32, 0.13),
            ivoire=(0.62, 0.6, 0.55), ardoise=(0.25, 0.29, 0.42), laiton=(0.8, 0.55, 0.2), bleui=(0.2, 0.16, 0.4), fenetre=(1, 0.8, 0.5), balise=(1, 0.05, 0.02),
            panache=(0.2, 1, 0.4), etoile=(0.6, 0.85, 1), halo=(0.4, 0.75, 1), bandeau=(1, 0.55, 0.2), antenne=(0.35, 0.75, 1), tuyere=(0.25, 1, 0.45), feu=(1, 0.45, 0.1), rayon=(0.4, 0.75, 1), faille=(0.4, 0.1, 0.9))
MAT = {}
for n, c in COUL.items():
    m = bpy.data.materials.new(n); m.use_nodes = True; p = m.node_tree.nodes["Principled BSDF"]
    p.inputs["Base Color"].default_value = (*c, 1); p.inputs["Metallic"].default_value = 0.9 if n in ("acier", "cuivre", "sombre") else 0.2
    p.inputs["Roughness"].default_value = 0.4
    if n in ("bandeau", "antenne", "tuyere", "feu", "rayon", "faille", "fenetre", "balise", "panache", "etoile", "halo"):
        p.inputs["Emission Color"].default_value = (*c, 1); p.inputs["Emission Strength"].default_value = 4
    MAT[n] = m
P = []                                       # pièces du maillage en cours
def ajoute(o, mat, lisse=True):
    bpy.context.view_layer.update(); o.data.transform(o.matrix_basis); o.matrix_basis = Matrix.Identity(4)
    if mat: o.data.materials.clear(); o.data.materials.append(MAT[mat])
    for f in o.data.polygons: f.use_smooth = lisse
    if lisse:
        bm = bmesh.new(); bm.from_mesh(o.data)
        for e in bm.edges:
            if len(e.link_faces) == 2 and e.calc_face_angle(0) > math.radians(35): e.smooth = False
        bm.to_mesh(o.data); bm.free()
    P.append(o); return o
def cyl(r, h, loc=(0, 0, 0), rot=(0, 0, 0), mat="gris", n=24, r2=None):
    bpy.ops.mesh.primitive_cone_add(radius1=r, radius2=r if r2 is None else r2, depth=h, vertices=n, location=loc, rotation=rot)
    return ajoute(bpy.context.object, mat)
def tore(R, r, loc=(0, 0, 0), mat="orange", n=32, m=8):
    bpy.ops.mesh.primitive_torus_add(major_radius=R, minor_radius=r, major_segments=n, minor_segments=m, location=loc); return ajoute(bpy.context.object, mat)
def boite(d, loc=(0, 0, 0), rot=(0, 0, 0), mat="orange"):
    bpy.ops.mesh.primitive_cube_add(size=1, location=loc, rotation=rot); bpy.context.object.scale = d; return ajoute(bpy.context.object, mat, False)
def boule(r, loc=(0, 0, 0), mat="antenne", n=16):
    bpy.ops.mesh.primitive_uv_sphere_add(radius=r, segments=n, ring_count=n // 2, location=loc); return ajoute(bpy.context.object, mat)
def tige(p0, p1, r, mat, n=8):
    p0, p1 = Vector(p0), Vector(p1); d = p1 - p0
    return cyl(r, d.length, (p0 + p1) / 2, d.to_track_quat("Z", "Y").to_euler(), mat, n)
def depuis_bm(bm, mat, lisse=False):
    me = bpy.data.meshes.new("m"); bm.to_mesh(me); bm.free(); o = bpy.data.objects.new("m", me); SC.collection.objects.link(o)
    return ajoute(o, mat, lisse)
def arc(a0, a1, z0, z1, r, ep, mat, n=8):
    bm = bmesh.new(); g = []
    for i in range(n + 1):
        a = a0 + (a1 - a0) * i / n; c, s = math.cos(a), math.sin(a)
        g.append([bm.verts.new((rr * c, rr * s, z)) for rr, z in ((r, z0), (r + ep, z0), (r + ep, z1), (r, z1))])
    for A, B in zip(g, g[1:]):
        for j in range(4): bm.faces.new((A[j], A[(j + 1) % 4], B[(j + 1) % 4], B[j]))
    bm.faces.new(g[0]); bm.faces.new(g[-1][::-1]); bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return depuis_bm(bm, mat)
def barre(bm, p0, p1, t):
    p0, p1 = Vector(p0), Vector(p1); d = p1 - p0; r = bmesh.ops.create_cube(bm, size=1.0)
    bmesh.ops.transform(bm, matrix=Matrix.Translation((p0 + p1) / 2) @ d.to_track_quat("Z", "Y").to_matrix().to_4x4() @ Matrix.Diagonal((t, t, d.length, 1)), verts=r["verts"])
def treillis(pts, t0, t1):
    """pts : liste (z, demi-largeur) ; membrures orange, cadres et diagonales gris."""
    b1, b2 = bmesh.new(), bmesh.new(); coins = ((-1, -1), (1, -1), (1, 1), (-1, 1)); n = len(pts) - 1
    for k in range(n + 1):
        z, w = pts[k]; t = t0 + (t1 - t0) * k / n
        for i in range(4):
            a, b = coins[i], coins[(i + 1) % 4]; barre(b2, (a[0] * w, a[1] * w, z), (b[0] * w, b[1] * w, z), t)
            if k < n:
                z2, w2 = pts[k + 1]; barre(b1, (a[0] * w, a[1] * w, z), (a[0] * w2, a[1] * w2, z2), t * 1.5)
                u, v = (a, b) if (k + i) % 2 else (b, a); barre(b2, (u[0] * w, u[1] * w, z), (v[0] * w2, v[1] * w2, z2), t * 0.7)
    depuis_bm(b1, "orange"); depuis_bm(b2, "gris")
TOUS = {}
def exporte(nom, k=K, uv=True):
    """Joint les pièces, met à l'échelle, UV par projection en boîte (panneaux du matériau), écrit le FBX."""
    bpy.ops.object.select_all(action="DESELECT")
    for o in P: o.select_set(True)
    bpy.context.view_layer.objects.active = P[0]
    if len(P) > 1: bpy.ops.object.join()
    o = bpy.context.view_layer.objects.active; P.clear(); o.name = "SM_Arche_" + nom
    o.data.transform(Matrix.Scale(k, 4)); me = o.data
    if uv:
        while me.uv_layers: me.uv_layers.remove(me.uv_layers[0])
        l = me.uv_layers.new(name="UVMap")
        for f in me.polygons:
            ax = max(range(3), key=lambda i: abs(f.normal[i])); i, j = [q for q in range(3) if q != ax]
            if me.materials[f.material_index].name == "antenne": i, j = 0, 2      # UV.y = hauteur : les bobines s'allument de la base vers la pointe
            for li in f.loop_indices: v = me.vertices[me.loops[li].vertex_index].co; l.data[li].uv = (v[i] / 20, v[j] / 20)
    bpy.ops.object.select_all(action="DESELECT"); o.select_set(True)
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, o.name + ".fbx"), use_selection=True, apply_unit_scale=True, apply_scale_options="FBX_SCALE_UNITS",
                             axis_forward="-Z", axis_up="Y", mesh_smooth_type="FACE", add_leaf_bones=False, bake_anim=False)
    tri = sum(len(f.vertices) - 2 for f in me.polygons)
    print("MAILLAGE", o.name, tri, [round(x, 1) for x in o.dimensions], [m.name for m in me.materials]); TOUS[nom] = o; o.hide_render = True
    return o

# ---------------------------------------------------------------- segments des trois anneaux (centrés sur l'angle 0)
# 22/12 (tktoma : « ajoute des détails aux segments, rajoute plus de nuance de couleur en gardant le style du jeu ») : gris dominant,
# orange en accent ; trois variantes qui alternent : A technique (tuyaux, coffrets), B habitée (rangées de hublots), C équipement (paraboles, radiateurs)
rs_ = random.Random(5)
for k, (R, H, ep) in enumerate(((165, 22, 14), (215, 18, 12), (265, 16, 11))):
    da = math.pi / 24 - 0.01
    def P_(a, r, z): return (r * math.cos(a), r * math.sin(a), z)
    def B_(d, a, r, z, mat): return boite(d, P_(a, r, z), (0, 0, a), mat)
    def T_(a0, a1, r, z, e, mat, n=6):
        p = [P_(a0 + (a1 - a0) * i / n, r, z) for i in range(n + 1)]
        for u, v in zip(p, p[1:]): tige(u, v, e, mat, 6)
    for v in "ABC":
        fond, bande = {"A": ("gris", "orange"), "B": ("ivoire", "gris"), "C": ("ardoise", "orange")}[v]
        arc(-da, da, -H / 2 + .4, H / 2 - .4, R, ep, fond)
        for s_ in (-1, 1):                                       # semelles, liseré, panneaux de deux teintes
            arc(-da * .97, da * .97, s_ * H / 2 - (1.6 if s_ > 0 else 0), s_ * H / 2 + (0 if s_ > 0 else 1.6), R - .8, ep + 2.0, "sombre", 6)
            arc(-da * .95, da * .95, s_ * H * .36 - .5, s_ * H * .36 + .5, R + ep - .2, .7, bande, 6)
            for i in range(4):
                a = (-.72 + .48 * i) * da; w = da * .21
                arc(a - w, a + w, s_ * H * .25 - H * .085, s_ * H * .25 + H * .085, R + ep - .3, .8 if (i + (s_ > 0)) % 2 else .45, (("ardoise", "gris"), ("gris", "ardoise"), ("gris", "ivoire"))["ABC".index(v)][(i + (s_ > 0)) % 2], 2)
        B_((ep * 1.6, 5, H * 1.3), -da, R + ep / 2, 0, "acier"); B_((ep * 1.7, 2, H * 1.36), -da, R + ep / 2, 0, "orange")      # bride d'assemblage
        for s_ in (-1, 1):
            for z in (-.45, 0, .45): B_((1.2, 1.2, 1.2), -da + .012 * s_ + .001, R + ep * 1.32, z * H, "sombre")
        arc(-da * .8, da * .8, -H * .09, H * .09, R - .7, 1.0, "bandeau", 6)
        if v == "A":
            arc(-da * .8, da * .8, -H * .1, H * .1, R + ep, .9, "bandeau", 6)
            for z, e, m_ in ((-.16, .9, "cuivre"), (.17, .7, "acier"), (.21, .5, "sombre")): T_(-da * .95, da * .95, R + ep + 1.6, z * H, e, m_)
            for i in range(5): B_((1.8, 3.6, H * .2), (-.76 + .38 * i) * da, R + ep + .7, (1 if i % 2 else -1) * H * .29, "acier" if i % 2 else "sombre")
            B_((3.2, 6, H * .3), da * .35, R + ep + 1.4, -H * .3, "ardoise"); B_((.6, 4, H * .08), da * .35, R + ep + 3.1, -H * .26, "feu")
        elif v == "B":
            for z in (-.17, -.03, .11, .25):
                for i in range(11):
                    if rs_.random() < .82: B_((.7, 2.1, H * .055), (-.8 + .16 * i) * da, R + ep + .15, z * H, "fenetre" if rs_.random() < .72 else "sombre")
            arc(-da * .85, da * .85, -H * .27, -H * .235, R + ep, 1.8, "sombre", 6)
            B_((5, 9, H * .22), -da * .45, R + ep * .5, H * .58, "gris"); B_((3, 5, H * .1), -da * .45, R + ep * .5, H * .73, "fenetre"); cyl(.5, H * .5, P_(da * .5, R + ep * .5, H * .72), mat="acier", n=6)
        else:
            arc(-da * .5, da * .5, -H * .07, H * .07, R + ep, .9, "bandeau", 4)
            for i in range(7): B_((4.2, .5, H * .42), (.25 + .09 * i) * da, R + ep + 2, 0, "acier")
            for a, z, r_ in ((-.55, .02, 4.4), (-.25, -.24, 2.8)):
                c = Vector(P_(a * da, R + ep + 3.4, z * H)); d = Vector(P_(a * da, 1, 0)); q_ = d.to_track_quat("Z", "Y").to_euler()
                cyl(r_ * .35, 1.6, c + d * .8, q_, "ivoire", 14, r2=r_); tige(c, c + d * 3.6, .22, "acier", 6); tige(Vector(P_(a * da, R + ep, z * H)), c, .7, "sombre", 6)
            for i in range(3): tige(P_((-.8 + .1 * i) * da, R + ep * .5, H * .5), P_((-.8 + .1 * i) * da, R + ep * .5, H * (.8 + .18 * i)), .3, "acier", 5)
            boule(.8, P_(-.6 * da, R + ep * .5, H * 1.18), "balise", 8)
        exporte("Seg%d%s" % (k, v))
# ---------------------------------------------------------------- pylône (origine au pied, part vers +X)
treillis([(k * 150 / 11, 7) for k in range(12)], 1.2, 1.2)
for o in P: o.data.transform(Matrix.Rotation(math.pi / 2, 4, "Y"))
for x in (30, 75, 120): boite((8, 10, 6), (x, 0, 0), mat="sombre")
tige((0, 0, 3), (150, 0, 3), 1.4, "cuivre")
# 22/12 (« tuyaux et câbles le long du treillis ») : alimentation, chemin de câbles, coffrets, voyants de charge, platine du propulseur
for y, z, e, m_ in ((3.4, 2, 1.0, "acier"), (-3.4, 2, .8, "laiton"), (5.6, -5.4, .5, "sombre"), (5.0, -6.2, .4, "sombre"), (6.2, -6.0, .4, "orange")): tige((2, y, z), (148, y, z), e, m_, 8)
for k in range(12): boite((1.2, 11, 1.2), (6 + k * 12.4, 0, -.2), mat="acier"); boite((2.2, 1.1, 1.1), (12 + k * 12.2, 7.6, 7.6), mat="feu") if k < 11 else None
for x, m_ in ((22, "ardoise"), (52, "ivoire"), (97, "ardoise")): boite((12, 7, 5), (x, 0, 9.6), mat=m_); boite((8, 7.4, 1), (x, 0, 10), mat="sombre")
for x in (0, 148): boite((5, 19, 19), (x, 0, 0), mat="acier"); boite((6, 21, 3), (x, 0, 0), mat="orange")
exporte("Pylone")
# ---------------------------------------------------------------- propulseur (origine au centre) avec la couronne de l'antenne
# 22/12 (tktoma : « utilise le modèle du craft ») : c'est l'objet « Propulseur à antimatière » livré à l'ascenseur, debout, tuyère en bas.
# Géométrie : BRUT=jeu/propulseur_objet.obj python3 ../Objets/design_objets.py -- /tmp ArchePropulseur (tuyère z 0, tête z 50, rayon 21)
bpy.ops.wm.obj_import(filepath=os.path.join(OUT, "propulseur_objet.obj"), forward_axis="Y", up_axis="Z"); o = bpy.context.object
corr = {"cuivre_g": "cuivre", "col_bleui": "bleui", "int_tuyere": "sombre", "annihilation": "tuyere", "or_g": "laiton"}
for i, m in enumerate(o.data.materials): o.data.materials[i] = MAT[corr[m.name.split(".")[0]]]
o.data.transform(o.matrix_world); o.matrix_world = Matrix.Identity(4); E = 1.42; o.data.transform(Matrix.Translation((0, 0, -46)) @ Matrix.Scale(E, 4)); P.append(o)
ZA = -46 + 38 * E                                             # anneau de fixation de l'objet : c'est lui qui tient au pylône
for i in range(4):
    a = i * math.pi / 2 + math.pi / 4; boite((9, 7, 9), (24 * E * math.cos(a), 24 * E * math.sin(a), ZA), (0, 0, a), "ardoise"); boite((9.8, 7.8, 1.6), (24 * E * math.cos(a), 24 * E * math.sin(a), ZA + 3), (0, 0, a), "orange"); boite((9.8, 7.8, 1.2), (24 * E * math.cos(a), 24 * E * math.sin(a), ZA - 3.4), (0, 0, a), "sombre"); [cyl(.7, 1, ((24 * E + 5) * math.cos(a) - 2.4 * q_ * math.sin(a), (24 * E + 5) * math.sin(a) + 2.4 * q_ * math.cos(a), ZA), (0, math.pi / 2, a), "acier", 6) for q_ in (-1, 1)]; tige((23 * E * math.cos(a), 23 * E * math.sin(a), ZA), (12 * math.cos(a), 12 * math.sin(a), 30), 1.6, "acier")
boite((16, 22, 22), (-26 * E - 4, 0, ZA - 8), mat="gris"); boite((17, 23, 4), (-26 * E - 4, 0, ZA - 8), mat="orange"); tige((-26 * E, 6, ZA - 10), (-9, 5, 14), 1.4, "acier"); tige((-26 * E, -6, ZA - 10), (-9, -5, 14), 1.4, "laiton")
cyl(15, 4, (0, 0, 27), mat="ardoise", n=28); cyl(17, 2, (0, 0, 24.4), mat="feu", n=28); tore(17.4, 1.2, (0, 0, 27), "orange")
for i in range(8): a = i * math.pi / 4 + .2; tige((8 * math.cos(a), 8 * math.sin(a), 24), (13 * math.cos(a), 13 * math.sin(a), 8), .7, "sombre")
for i in range(3): a = i * 2 * math.pi / 3 + .5; tige((14 * math.cos(a), 14 * math.sin(a), 27), (19 * math.cos(a), 19 * math.sin(a), 56 + 6 * i), .5, "acier"); boule(.9, (19 * math.cos(a), 19 * math.sin(a), 56 + 6 * i), "balise", 8)
exporte("Propulseur")
# ---------------------------------------------------------------- antenne : fourche (tourne en cap) et tête (s'incline, tir selon +Z)
for s in (-1, 1): boite((9, 3, 24), (0, s * 9, 10)); cyl(4.5, 5, (0, s * 9.5, 20), (math.pi / 2, 0, 0), "acier", 20)
boite((14, 16, 3), (0, 0, 0), mat="sombre")
exporte("Fourche")
cyl(6.5, 26, mat="gris"); cyl(4.5, 66, (0, 0, 45), mat="acier", r2=1.6); cyl(7.4, 4, (0, 0, -13), mat="cuivre")
for j, z in enumerate((18, 28, 38, 48, 58)): tore(8.5 - j * 1.1, 1.3, (0, 0, z), "cuivre"); tore(7.6 - j * 1.1, 0.7, (0, 0, z + 5), "antenne")
for j in range(4):
    b = j * math.pi / 2 + math.pi / 4; c, s = math.cos(b), math.sin(b)
    tige((9 * c, 9 * s, 12), (11 * c, 11 * s, 62), 1.1, "orange"); tige((11 * c, 11 * s, 62), (3.4 * c, 3.4 * s, 86), 0.8, "acier"); boule(1.5, (3.4 * c, 3.4 * s, 86))
boule(3.2, (0, 0, 80))
# 22/12 : câbles de la culasse vers les bobines, dissipateur arrière, capot
for j in range(3):
    b = j * 2 * math.pi / 3 + .3; c, s_ = math.cos(b), math.sin(b); pp = [Vector((5 * c, 5 * s_, -15)), Vector((11 * c, 11 * s_, -12)), Vector((12 * c, 12 * s_, 4)), Vector((9.4 * c, 9.4 * s_, 18))]
    for u, v in zip(pp, pp[1:]): tige(u, v, .9, "sombre" if j else "orange", 7)
for j in range(8): b = j * math.pi / 4; boite((3.4, .7, 16), (8 * math.cos(b), 8 * math.sin(b), -1), (0, 0, b), "acier")
cyl(6.9, 7, (0, 0, 9), mat="ivoire", n=20); boite((5, 5, 7), (0, 0, -17), mat="ardoise")
exporte("Tete")
# ---------------------------------------------------------------- colonne : fine en bas (tour de l'ascenseur), large en haut ; hauteur 400 unités
# pied à ~1 km au-dessus du sol : 0,2 unité de demi-largeur = 25 m de large en jeu, comme la tour de l'ascenseur
def demi(u): return 0.2 + 7.7 * u ** 1.7
N = 60; treillis([((k / N) ** 0.75 * 400, demi((k / N) ** 0.75)) for k in range(N + 1)], 0.04, 1.6)
for k in range(1, 13):
    u = k / 12; w = demi(u); boite((w * 2.5, w * 2.5, 0.28 * w), (0, 0, u * 400 - 0.4 * w), mat="sombre"); boite((w * 2.6, w * 2.6, 0.09 * w), (0, 0, u * 400 - 0.4 * w), mat="bandeau")
cyl(0.05, 400, (0, 0, 200), mat="bandeau", n=8, r2=0.8)
# 22/12 : quatre stations le long de la colonne (la même maille se répétait sur 25 km) : anneau habité, quais, antennes, feux d'obstacle
for u, m_ in ((.34, "ivoire"), (.54, "gris"), (.72, "ivoire"), (.88, "ardoise")):
    w = demi(u); z = u * 400; f = 1.9 * w + 1.1
    cyl(f, .5 * f, (0, 0, z), mat=m_, n=20); cyl(f * 1.25, .09 * f, (0, 0, z - .26 * f), mat="sombre", n=20); tore(f * 1.25, .06 * f, (0, 0, z - .22 * f), "orange", 24, 5); cyl(f * 1.02, .06 * f, (0, 0, z + .08 * f), mat="fenetre", n=20); cyl(f * .8, .22 * f, (0, 0, z + .34 * f), mat="gris", n=16)
    for i in range(4):
        a = i * math.pi / 2 + .4; c, s_ = math.cos(a), math.sin(a); boite((.9 * f, .34 * f, .16 * f), (1.55 * f * c, 1.55 * f * s_, z - .2 * f), (0, 0, a), "ardoise" if i % 2 else "orange"); boite((.2 * f, .5 * f, .1 * f), (2.0 * f * c, 2.0 * f * s_, z - .2 * f), (0, 0, a), "feu")
        tige((.7 * f * c, .7 * f * s_, z + .4 * f), (.7 * f * c, .7 * f * s_, z + (1.0 + .2 * i) * f), .025 * f, "acier", 5); boule(.07 * f, (.7 * f * c, .7 * f * s_, z + (1.0 + .2 * i) * f), "balise", 8)
exporte("Colonne", 1.0)
# ---------------------------------------------------------------- effets (taille 1, mis à l'échelle par le code)
cyl(1, 1, (0, 0, 0.5), mat="rayon", n=20); exporte("Rayon", 1.0)
# panache (22/12) : jet évasé puis effilé, 0 en haut → -1 en bas ; UV.y = distance à la tuyère, UV.x = tour. Le détail (disques de Mach,
# filaments, cœur blanc) est dans le matériau M_PFArchePanache. Deux enveloppes : cœur et gaine.
bm = bmesh.new(); uvl = bm.loops.layers.uv.new("UVMap"); n, m_ = 28, 22
for couche, ech in ((0, 1.0), (1, .52)):
    g = []
    for i in range(m_ + 1):
        t = i / m_; r_ = ech * ((.72 + .42 * math.sin(min(1, t * 2.4) * math.pi / 2)) * (1 - t ** 1.7) + .02)
        g.append([bm.verts.new((r_ * math.cos(2 * math.pi * j / n), r_ * math.sin(2 * math.pi * j / n), -t * (1 if couche == 0 else .8))) for j in range(n)])
    for i in range(m_):
        for j in range(n):
            f = bm.faces.new((g[i][j], g[i + 1][j], g[i + 1][(j + 1) % n], g[i][(j + 1) % n])); f.normal_update()
            for l, (u, v) in zip(f.loops, ((j / n, i / m_), (j / n, (i + 1) / m_), ((j + 1) / n, (i + 1) / m_), ((j + 1) / n, i / m_))): l[uvl].uv = (u + couche, v)
bmesh.ops.recalc_face_normals(bm, faces=bm.faces); o = depuis_bm(bm, "panache", True); exporte("Panache", 1.0, uv=False)
# capsule qui monte le long de la colonne (22/12 : elles étaient dans la démo, pas dans le jeu)
cyl(.5, .9, mat="ivoire", n=14); cyl(.5, .35, (0, 0, .6), mat="orange", n=14, r2=.28); cyl(.3, .3, (0, 0, -.58), mat="sombre", n=14, r2=.5); cyl(.52, .14, mat="orange", n=14); cyl(.53, .1, (0, 0, .24), mat="fenetre", n=14); cyl(.36, .12, (0, 0, -.76), mat="tuyere", n=12)
exporte("Capsule", 1.0)
boule(1, mat="rayon", n=24); exporte("Eclat", 1.0)
# éclair (22/12 : « plus de boule blanche nue ») : carré tourné vers la caméra par le code, étoile et halo dessinés par M_PFArcheEtoile
bpy.ops.mesh.primitive_plane_add(size=2); ajoute(bpy.context.object, "etoile", False); o = P[0]; l = o.data.uv_layers.active or o.data.uv_layers.new(name="UVMap")
for f in o.data.polygons:
    for li in f.loop_indices: v = o.data.vertices[o.data.loops[li].vertex_index].co; l.data[li].uv = (.5 + v.x / 2, .5 + v.y / 2)
exporte("Etoile", 1.0, uv=False)
# débris aspirés par la faille
bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=1, radius=1); o = bpy.context.object; rd_ = random.Random(3)
for v in o.data.vertices: v.co *= rd_.uniform(.55, 1.15); v.co.z *= .6
ajoute(o, "ardoise", False); exporte("Debris", 1.0)
tore(1, 0.05, mat="rayon", n=96, m=10); tore(.86, 0.1, mat="rayon", n=96, m=10); exporte("Onde", 1.0)
# faille : rayon 100 unités, creux vers +Z (derrière), UV = position (le tourbillon est dans le matériau)
rnd = random.Random(12); n = 112; RF = 100.0
def bord(j): return 1 + 0.10 * math.sin(j * 5 * 2 * math.pi / n + 1) + 0.06 * math.sin(j * 11 * 2 * math.pi / n) + (0.16 if j % 7 == 0 else 0)
bm = bmesh.new(); C = []
for k, r in enumerate((0.0, 0.1, 0.2, 0.32, 0.46, 0.62, 0.8, 1.0)):
    z = 0.55 * RF * (1 - r) ** 1.7
    if k == 0: C.append([bm.verts.new((0, 0, z))]); continue
    C.append([bm.verts.new((RF * r * (1 + (bord(j) - 1) * r ** 3) * math.cos(j * 2 * math.pi / n), RF * r * (1 + (bord(j) - 1) * r ** 3) * math.sin(j * 2 * math.pi / n), z)) for j in range(n)])
for A, B in zip(C, C[1:]):
    for j in range(n):
        if len(A) == 1: bm.faces.new((A[0], B[j], B[(j + 1) % n]))
        else: bm.faces.new((A[j], B[j], B[(j + 1) % n], A[(j + 1) % n]))
o = depuis_bm(bm, "faille", True); l = o.data.uv_layers.new(name="UVMap")
for f in o.data.polygons:
    for li in f.loop_indices: v = o.data.vertices[o.data.loops[li].vertex_index].co; l.data[li].uv = (0.5 + v.x / (2 * RF), 0.5 + v.y / (2 * RF))
exporte("Faille", 1.0, uv=False)
def ligne(pts, r):
    for a, b in zip(pts, pts[1:]): tige(a, b, r, "rayon", 6)
pts = [(RF * bord(j) * math.cos(j * 2 * math.pi / n), RF * bord(j) * math.sin(j * 2 * math.pi / n), 0) for j in range(n)]
# 22/12 : plus de contour blanc uni : couronne de lumière dégradée (matériau M_PFArcheHalo : UV.y = 0 au bord intérieur, 1 à l'extérieur)
bm = bmesh.new(); uvl = bm.loops.layers.uv.new("UVMap"); g = [[bm.verts.new((x * f_, y * f_, z_)) for x, y, _ in pts] for f_, z_ in ((.8, 6), (1.0, 0), (1.62, -5))]
for i in range(2):
    for j in range(n):
        f = bm.faces.new((g[i][j], g[i + 1][j], g[i + 1][(j + 1) % n], g[i][(j + 1) % n]))
        for l, (u, v) in zip(f.loops, ((j / n, i / 2), (j / n, (i + 1) / 2), ((j + 1) / n, (i + 1) / 2), ((j + 1) / n, i / 2))): l[uvl].uv = (u, v)
depuis_bm(bm, "halo", True); exporte("FailleHalo", 1.0, uv=False)
for k in range(16):
    a = k * 2 * math.pi / 16 + rnd.uniform(-0.15, 0.15); r = RF * 0.98; pp = [(r * math.cos(a), r * math.sin(a), 0)]
    for j in range(rnd.randint(3, 6)): r += rnd.uniform(7, 16); a += rnd.uniform(-0.11, 0.11); pp.append((r * math.cos(a), r * math.sin(a), rnd.uniform(-4, 4)))
    ligne(pp, 0.7)
exporte("FailleBord", 1.0)
for q in range(4):
    for k in range(3):
        a = rnd.uniform(0, 6.28); r = RF * rnd.uniform(1.0, 1.2); pp = []
        for j in range(11): pp.append((r * math.cos(a) + rnd.uniform(-5, 5), r * math.sin(a) + rnd.uniform(-5, 5), rnd.uniform(-16, 3))); a += 0.13; r *= rnd.uniform(0.97, 1.05)
        ligne(pp, 0.6)
    exporte("FailleEclair%d" % q, 1.0)

# ---------------------------------------------------------------- aperçu : assemblage comme dans PFArcheRig.cpp
if "--sans-apercu" not in sys.argv:
    def pose(nom, M, mats=None):
        o = TOUS[nom].copy(); o.data = o.data.copy() if mats else o.data; SC.collection.objects.link(o); o.matrix_basis = M; o.hide_render = False
        if mats:
            for i, m in enumerate(o.data.materials):
                if m.name in mats: o.data.materials[i] = MAT[mats[m.name]]
        return o
    T, Rz = Matrix.Translation, lambda a: Matrix.Rotation(a, 4, "Z")
    C0 = T((0, 0, 125)); ue = lambda p: Vector((p[0], -p[1], p[2])); F = ue((-367, 1664, 828)); AXE = (ue((-1145, 3955, 2163)) - ue((-25, 525, 166))).normalized()
    q0 = (Matrix.Identity(4), Rz(math.radians(-30)) @ Matrix.Rotation(math.radians(62), 4, "X"), Rz(math.radians(60)) @ Matrix.Rotation(math.radians(62), 4, "Y"))
    for k in range(3):
        for i in range(24): pose("Seg%d%s" % (k, "ABC"[i % 3]), C0 @ q0[k] @ Rz(i * math.pi / 12))
    for i in range(6):
        A = C0 @ Rz(i * math.pi / 3); pose("Pylone", A @ T((118 * K, 0, -18 * K))); pose("Propulseur", A @ T((278 * K, 0, -18 * K)))
        pied = (A @ T((278 * K, 0, 30 * K))).translation; piv = pied + Vector((0, 0, 20 * K)); v = (F - piv).normalized(); cap = math.atan2(v.y, v.x)
        pose("Fourche", T(pied) @ Rz(cap)); pose("Tete", T(piv) @ Rz(cap) @ Matrix.Rotation(math.acos(v.z), 4, "Y"))
        pose("Panache", T((A @ T((278 * K, 0, -64 * K))).translation) @ Matrix.Diagonal((30, 30, 100, 1)))
    pose("Colonne", T((0, 0, -355)) @ Matrix.Diagonal((1, 1, 355 / 400, 1)))
    SC.render.engine = "CYCLES"; SC.cycles.samples = 24; SC.cycles.use_denoising = True; SC.render.resolution_x, SC.render.resolution_y = 1100, 800
    w = bpy.data.worlds.new("w"); SC.world = w; w.use_nodes = True; w.node_tree.nodes["Background"].inputs[0].default_value = (0.35, 0.45, 0.6, 1)
    bpy.ops.object.light_add(type="SUN", rotation=(math.radians(50), 0, math.radians(30))); bpy.context.object.data.energy = 4
    bpy.ops.object.camera_add(location=(750, -1050, 480)); cam = bpy.context.object; SC.camera = cam; cam.data.clip_end = 9000; cam.data.lens = 30
    cam.rotation_euler = (Vector((0, 0, 60)) - cam.location).to_track_quat("-Z", "Y").to_euler(); SC.view_settings.view_transform = "AgX"
    SC.render.filepath = os.path.join(OUT, "apercu_arche_jeu.png"); bpy.ops.render.render(write_still=True)
    cam.location = (300, -640, 190); cam.data.lens = 60; cam.rotation_euler = (Vector((230, -330, 95)) - cam.location).to_track_quat("-Z", "Y").to_euler(); SC.render.filepath = "/tmp/arche_pres.png"; bpy.ops.render.render(write_still=True)
