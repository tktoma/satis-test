"""Modèles de l'Arche pour le JEU (2026-12-22, tktoma : « ok niquel fait moi ça » après la démo v3).
python3 arche_jeu.py            écrit jeu/SM_Arche_*.fbx et jeu/apercu_arche_jeu.png
Même dessin que arche_demo3.py. Unité : celle du maillage de Project Assembly (anneau de 390 unités) ; en jeu le
composant MainMesh est à l'échelle 6350, l'Arche est posée dans le même repère (PFArcheRig.cpp).
1 m de la démo = 1 / 0,6 unité (K). Blender (x, y, z) -> Unreal (x, -y, z).
Emplacements de matériau : orange, gris, acier, sombre, cuivre, bandeau, antenne, tuyere, feu, rayon, faille.
"""
import bpy, bmesh, math, os, random, sys
from mathutils import Vector, Matrix
ICI = os.path.dirname(os.path.abspath(__file__)); OUT = os.path.join(ICI, "jeu"); os.makedirs(OUT, exist_ok=True)
K = 1 / 0.6
bpy.ops.wm.read_factory_settings(use_empty=True); SC = bpy.context.scene
SC.unit_settings.system = "METRIC"; SC.unit_settings.scale_length = 0.01
COUL = dict(orange=(0.96, 0.3, 0.07), gris=(0.12, 0.14, 0.27), acier=(0.4, 0.42, 0.45), sombre=(0.03, 0.03, 0.04), cuivre=(0.75, 0.32, 0.13),
            bandeau=(1, 0.55, 0.2), antenne=(0.35, 0.75, 1), tuyere=(0.6, 0.15, 1), feu=(1, 0.45, 0.1), rayon=(0.4, 0.75, 1), faille=(0.4, 0.1, 0.9))
MAT = {}
for n, c in COUL.items():
    m = bpy.data.materials.new(n); m.use_nodes = True; p = m.node_tree.nodes["Principled BSDF"]
    p.inputs["Base Color"].default_value = (*c, 1); p.inputs["Metallic"].default_value = 0.9 if n in ("acier", "cuivre", "sombre") else 0.2
    p.inputs["Roughness"].default_value = 0.4
    if n in ("bandeau", "antenne", "tuyere", "feu", "rayon", "faille"):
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
            for li in f.loop_indices: v = me.vertices[me.loops[li].vertex_index].co; l.data[li].uv = (v[i] / 20, v[j] / 20)
    bpy.ops.object.select_all(action="DESELECT"); o.select_set(True)
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, o.name + ".fbx"), use_selection=True, apply_unit_scale=True, apply_scale_options="FBX_SCALE_UNITS",
                             axis_forward="-Z", axis_up="Y", mesh_smooth_type="FACE", add_leaf_bones=False, bake_anim=False)
    tri = sum(len(f.vertices) - 2 for f in me.polygons)
    print("MAILLAGE", o.name, tri, [round(x, 1) for x in o.dimensions], [m.name for m in me.materials]); TOUS[nom] = o; o.hide_render = True
    return o

# ---------------------------------------------------------------- segments des trois anneaux (centrés sur l'angle 0)
for k, (R, H, ep) in enumerate(((165, 22, 14), (215, 18, 12), (265, 16, 11))):
    da = math.pi / 24 - 0.01
    arc(-da, da, -H / 2, H / 2, R, ep, "orange")
    for s in (-1, 1): arc(-da * 0.96, da * 0.96, s * H / 2 - (1.6 if s > 0 else 0), s * H / 2 + (0 if s > 0 else 1.6), R - 0.8, ep + 1.8, "sombre")
    arc(-da * 0.8, da * 0.8, -H * 0.12, H * 0.12, R + ep, 0.9, "bandeau"); arc(-da * 0.8, da * 0.8, -H * 0.1, H * 0.1, R - 0.7, 0.7, "bandeau")
    for i in range(5):                       # nervures et coffrets
        a = (-0.8 + 0.4 * i) * da; r = R + ep + 0.6
        for s in (-1, 1): boite((1.4, 3.4, H * 0.2), (r * math.cos(a), r * math.sin(a), s * H * 0.28), (0, 0, a), "acier" if i % 2 else "sombre")
    boite((ep * 1.6, 5, H * 1.3), ((R + ep / 2) * math.cos(-da), (R + ep / 2) * math.sin(-da), 0), (0, 0, -da), "acier")
    exporte("Seg%d" % k)
# ---------------------------------------------------------------- pylône (origine au pied, part vers +X)
treillis([(k * 150 / 11, 7) for k in range(12)], 1.2, 1.2)
for o in P: o.data.transform(Matrix.Rotation(math.pi / 2, 4, "Y"))
for x in (30, 75, 120): boite((8, 10, 6), (x, 0, 0), mat="sombre")
tige((0, 0, 3), (150, 0, 3), 1.4, "cuivre")
exporte("Pylone")
# ---------------------------------------------------------------- propulseur (origine au centre) avec la couronne de l'antenne
cyl(16, 60, (0, 0, 10), mat="gris", n=32)
for z in (-12, 10, 32): tore(16.5, 2.4, (0, 0, z), "orange")
for i in range(8):
    a = i * math.pi / 4; boite((3, 5, 14), (16.4 * math.cos(a), 16.4 * math.sin(a), 0), (0, 0, a), "acier")
    tige((14 * math.cos(a), 14 * math.sin(a), -16), (18 * math.cos(a), 18 * math.sin(a), -40), 0.9, "cuivre")
cyl(22, 26, (0, 0, -33), mat="sombre", n=32, r2=12); cyl(19, 20, (0, 0, -38), mat="tuyere", n=32, r2=8)
for z in (-26, -34, -42): tore(22 - (z + 46) * 0.38 + 0.4, 0.9, (0, 0, z), "cuivre")
cyl(17, 3, (0, 0, 21), mat="feu", n=32)
cyl(13, 8, (0, 0, 45), mat="sombre", n=32); tore(13, 2, (0, 0, 48), "orange")
for i in range(3):
    a = i * 2 * math.pi / 3 + 0.5; tige((15 * math.cos(a), 15 * math.sin(a), 38), (22 * math.cos(a), 22 * math.sin(a), 68 + 6 * i), 0.6, "acier")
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
exporte("Tete")
# ---------------------------------------------------------------- colonne : fine en bas (tour de l'ascenseur), large en haut ; hauteur 400 unités
# pied à ~1 km au-dessus du sol : 0,2 unité de demi-largeur = 25 m de large en jeu, comme la tour de l'ascenseur
def demi(u): return 0.2 + 7.7 * u ** 1.7
N = 60; treillis([((k / N) ** 0.75 * 400, demi((k / N) ** 0.75)) for k in range(N + 1)], 0.04, 1.6)
for k in range(1, 13):
    u = k / 12; w = demi(u); boite((w * 2.5, w * 2.5, 0.28 * w), (0, 0, u * 400 - 0.4 * w), mat="sombre"); boite((w * 2.6, w * 2.6, 0.09 * w), (0, 0, u * 400 - 0.4 * w), mat="bandeau")
cyl(0.05, 400, (0, 0, 200), mat="bandeau", n=8, r2=0.8)
exporte("Colonne", 1.0)
# ---------------------------------------------------------------- effets (taille 1, mis à l'échelle par le code)
cyl(1, 1, (0, 0, 0.5), mat="rayon", n=20); exporte("Rayon", 1.0)
cyl(0.25, 1, (0, 0, -0.5), mat="rayon", n=24, r2=1.0); exporte("Panache", 1.0)       # base large en z = 0, pointe en bas
boule(1, mat="rayon", n=24); exporte("Eclat", 1.0)
tore(1, 0.05, mat="rayon", n=96, m=10); exporte("Onde", 1.0)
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
ligne(pts + pts[:1], 1.4)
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
        for i in range(24): pose("Seg%d" % k, C0 @ q0[k] @ Rz(i * math.pi / 12), {"orange": "gris"} if i % 2 else None)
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
