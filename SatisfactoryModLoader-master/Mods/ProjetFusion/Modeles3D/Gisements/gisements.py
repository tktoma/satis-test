"""Gisements du mod (2026-12-22, tktoma : « les dépôts de ressources ajoutés en rapport avec les visuels que tu leur as faits »).
Mêmes roches et mêmes matières que les minerais dessinés (Objets/design_objets.py), à la taille d'un gisement du jeu
(ResourceNode_OreIron_01 : 10 x 9,5 m, dessus à ~60 cm). Dessin à l'échelle 1/20 pour garder le grain des matières.
Pivot au centre, z = 0 au sol ; la roche descend à -60 cm pour les terrains en pente. Collision : une dalle convexe
(dessus à ~35 cm, comme celle du jeu). Le centre reste bas (< 65 cm) : la foreuse se pose dessus.
22/12 (revue de tktoma) : terre et cailloux autour pour fondre le bord dans le terrain, ~10 000 triangles au lieu de 21 à 24 000, mica moins
régulier ; les terres rares, uniques sur la carte, sont 30 % plus grandes avec des cristaux géants autour (hors de l'emprise de la foreuse).
python3 gisements.py [-- Nom ...]   -> SM_Gisement<Nom>.fbx, T_Gisement<Nom>_BC / _MRE / _N.png, apercu_<Nom>.png
"""
import os, sys
ICI_G = os.path.dirname(os.path.abspath(__file__)); SRC = os.path.join(ICI_G, "..", "Objets", "design_objets.py")
CHOIX = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
sys.argv = [SRC]; __file__ = SRC
exec(compile(open(SRC, encoding="utf-8").read().split("# ================================================================== boucle")[0].replace("SC.cycles.samples = 24; SC.render.bake", "SC.cycles.samples = 12; SC.render.bake"), SRC, "exec"))
ICI = ICI_G; TEX = 2048; ECH = 20.0; R0 = 23.5
from mathutils import noise as _n

def socle(mat, graine):
    """Dalle rocheuse irrégulière : bosselée, fissurée, bord cassé qui plonge dans le sol."""
    bm = bmesh.new(); NA, NR = 56, 9; A = []
    off = Vector((graine * 5.3, graine * 2.9, 0))
    for i in range(NR + 1):
        t = i / NR; L = []
        for k in range(NA if i else 1):
            a = 2 * math.pi * k / NA; r = R0 * t * (1 + 0.13 * _n.noise(Vector((math.cos(a) * 1.6, math.sin(a) * 1.6, graine))) + 0.05 * _n.noise(Vector((math.cos(a) * 5, math.sin(a) * 5, graine + 3))))
            p = Vector((r * math.cos(a), r * math.sin(a), 0)); c = _n.cell(p * 0.22 + off)          # plaques à des hauteurs différentes
            z = 0.75 + 0.55 * c + 0.7 * _n.noise(p * 0.16 + off) + 0.25 * _n.noise(p * 0.6 + off)
            z = max(z, 0.35 + 0.2 * c) if t < 0.85 else z
            z = z * (1 - max(0, (t - 0.82) / 0.18) ** 2) - 3.0 * max(0, (t - 0.82) / 0.18) ** 1.5
            L.append(bm.verts.new((p.x, p.y, z)))
        A.append(L)
    for P, Q in zip(A, A[1:]):
        for k in range(NA):
            if len(P) == 1: bm.faces.new((P[0], Q[k], Q[(k + 1) % NA]))
            else: bm.faces.new((P[k], Q[k], Q[(k + 1) % NA], P[(k + 1) % NA]))
    me = bpy.data.meshes.new("socle"); bm.to_mesh(me); bm.free(); o = bpy.data.objects.new("socle", me); SC.collection.objects.link(o)
    return aretes_vives(fin(o, mat, lisse=True), 28)

def terre(mat, caillou, rnd, graine):
    """Couronne de terre bosselée qui part de la dalle et s'enfonce dans le sol, bord irrégulier ; cailloux de plus en plus rares vers l'extérieur."""
    bm = bmesh.new(); NA = 60; off = Vector((graine * 3.7, graine * 7.1, 1)); A = []
    for t in (-.9, 0, .22, .45, .68, .86, 1):         # le premier rang passe sous la dalle
        L = []
        for k in range(NA):
            a = 2 * math.pi * k / NA; bord = 7.5 + 5.5 * _n.noise(Vector((math.cos(a) * 1.9, math.sin(a) * 1.9, graine + 9))) + 2.2 * _n.noise(Vector((math.cos(a) * 6, math.sin(a) * 6, graine)))
            r = R0 * .84 + (R0 * .16 + bord) * t if t >= 0 else R0 * .64; p = Vector((r * math.cos(a), r * math.sin(a), 0))
            z = -.35 if t < 0 else .8 * (1 - t) ** 1.3 + (.45 * _n.noise(p * .35 + off) + .22 * _n.noise(p * .9 + off)) * (1 - t) ** .5 - 2.6 * max(0, (t - .72) / .28) ** 1.6; L.append(bm.verts.new((p.x, p.y, z)))
        A.append(L)
    for P, Q in zip(A, A[1:]):
        for k in range(NA): bm.faces.new((P[k], Q[k], Q[(k + 1) % NA], P[(k + 1) % NA]))
    me = bpy.data.meshes.new("terre"); bm.to_mesh(me); bm.free(); o = bpy.data.objects.new("terre", me); SC.collection.objects.link(o); fin(o, mat, lisse=True)
    for _ in range(60):
        a = rnd.uniform(0, 2 * math.pi); r = R0 * .96 + 9.5 * rnd.random() ** 1.7; bloc(Vector((r * math.cos(a), r * math.sin(a), 0)), rnd.uniform(.25, 1.0) * (1.25 - (r - R0) / 14), rnd.uniform(.35, .95), caillou, rnd, incl=.6, fin_=7)

def semis(rnd, n, rmin, rmax, ecart):
    """Points répartis (rejet), rayon entre rmin et rmax."""
    P = []
    for _ in range(4000):
        if len(P) == n: break
        a = rnd.uniform(0, 2 * math.pi); r = math.sqrt(rnd.uniform(rmin ** 2, rmax ** 2)); p = Vector((r * math.cos(a), r * math.sin(a), 0))
        if all((p - q).length > ecart for q in P): P.append(p)
    return P

BAS = 1.0        # réduit la hauteur du centre quand le gisement est agrandi : la foreuse se pose dessus
def haut_max(p): return (2.8 if p.length < 15 else 2.8 + (min(p.length, 22) - 15) / 7 * 1.6) * BAS

def bloc(p, r, haut, mat, rnd, biseau=0.12, incl=0.22, fin_=None):
    """Bloc taillé (enveloppe convexe de points tirés sur un ellipsoïde) planté dans la dalle : seul le haut dépasse,
    dessus à z = haut ; les flancs descendent dans la roche, rien ne flotte."""
    bm = bmesh.new(); ax, ay = r * rnd.uniform(0.8, 1.25), r * rnd.uniform(0.7, 1.0); prof = haut + 2.2; n = fin_ or (rnd.randint(10, 13) if r > 1.2 else 7)
    for k in range(n):
        a = 2 * math.pi * k / n + rnd.uniform(-0.2, 0.2); e = rnd.uniform(0.85, 1.12)
        bm.verts.new((ax * e * math.cos(a), ay * e * math.sin(a), -prof * rnd.uniform(0.45, 0.7))); f = rnd.uniform(0.45, 0.8)
        bm.verts.new((ax * f * math.cos(a), ay * f * math.sin(a), -prof * rnd.uniform(0.0, 0.16)))
        if k % 3 == 0: bm.verts.new((ax * 0.8 * math.cos(a), ay * 0.8 * math.sin(a), -prof))
    bmesh.ops.convex_hull(bm, input=bm.verts[:]); bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context="VERTS")
    bmesh.ops.dissolve_limit(bm, angle_limit=math.radians(12), verts=bm.verts[:], edges=bm.edges[:]); bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new("bloc"); bm.to_mesh(me); bm.free(); o = bpy.data.objects.new("bloc", me); SC.collection.objects.link(o)
    M = Matrix.Rotation(rnd.uniform(0, 6.28), 4, "Z") @ Matrix.Rotation(rnd.uniform(-incl, incl), 4, "X"); me.transform(M)
    dz = haut - max(v.co.z for v in me.vertices); me.transform(Matrix.Translation(Vector((p.x, p.y, dz))))
    o = fin(o, mat, lisse=False, bevel=biseau * min(1, r / 2.5) if r > 2.6 else 0, seg=1); return o

def filons(rnd, n):
    """Filons : bandes sinueuses qui traversent la dalle ; renvoie des points (position, rayon conseillé), gros au milieu."""
    P = []
    for q in range(n):
        a = math.pi * q / n + rnd.uniform(-0.25, 0.25); d = Vector((math.cos(a), math.sin(a), 0)); t = Vector((-d.y, d.x, 0)); dec = rnd.uniform(-7, 7); x = -21
        while x < 21:
            r = rnd.uniform(1.3, 3.9); p = d * (x + r) + t * (dec + 2.2 * math.sin(x * 0.25 + q) + rnd.uniform(-1, 1)); x += r * 1.35
            if p.length < 20 and all((p - o).length > (r + ro) * 0.72 for o, ro in P): P.append((p, r))
    return P

def G_Lithium():
    lepi = matiere("lepidolite", (176, 118, 172), met=0.35, rug=0.32, bruit=0.28, usure=0.55, salete=0.45, sombre=(70, 38, 75), relief=0.6, grain=2.2, reflets=0.25)
    mica = matiere("mica", (232, 196, 232), met=0.75, rug=0.14, bruit=0.12, usure=0.2, relief=0.3, grain=3.0)
    spod = matiere("spodumene", (192, 224, 196), met=0.0, rug=0.12, bruit=0.1, relief=0.2, reflets=0.5)
    gangue = matiere("gangue", (118, 112, 114), met=0.05, rug=0.8, bruit=0.25, usure=0.45, salete=0.6, sombre=(48, 44, 48), relief=0.8, grain=2.0)
    sol = matiere("terre", (112, 92, 70), met=0.0, rug=0.95, bruit=0.3, usure=0.2, salete=0.5, sombre=(66, 52, 38), relief=0.9, grain=1.4)
    rnd = random.Random(4); socle(gangue, 1); terre(sol, gangue, random.Random(41), 1); F = filons(rnd, 6)
    for p in semis(rnd, 26, 4, 21, 4.6):                              # blocs de gangue
        bloc(p, rnd.uniform(1.6, 3.6), haut_max(p) * rnd.uniform(0.4, 0.8), gangue, rnd)
    for k, (p, r) in enumerate(F):                                    # filons de lépidolite, livres de mica dessus
        h = haut_max(p) * rnd.uniform(0.7, 1.0); bloc(p, r, h, lepi, rnd)
        if k % 3 == 0 and r > 2.2:
            cap, inc = rnd.uniform(0, 3.1), rnd.uniform(0.25, 0.5); q = r * rnd.uniform(0.35, 0.5)
            for j in range(rnd.randint(3, 6)):                        # feuillets empilés, plantés de biais, contours cassés (22/12)
                e = q * rnd.uniform(0.6, 1.25); b = prisme([(x * rnd.uniform(0.6, 1.15), y * rnd.uniform(0.6, 1.15)) for x, y in hexa(e)], rnd.uniform(0.08, 0.2), mat=mica, bevel=0)
                b.data.transform(Matrix.Translation(p + Vector((0, 0, h - 0.35))) @ Matrix.Rotation(cap + rnd.uniform(-.25, .25), 4, "Z") @ Matrix.Rotation(inc + rnd.uniform(-.16, .16), 4, "X") @ Matrix.Translation(Vector((rnd.uniform(-0.5, 0.5), rnd.uniform(-0.5, 0.5), 0.2 * j))))
    for p in semis(rnd, 46, 2, 21, 1.9): bloc(p, rnd.uniform(0.45, 1.0), rnd.uniform(1.1, 1.8), rnd.choice((lepi, gangue)), rnd, incl=0.6)   # éclats
    for p in semis(rnd, 12, 5, 18.5, 5.5):                            # gerbes de spodumène vert pâle
        cap = rnd.uniform(0, 6.28)
        for j in range(rnd.randint(3, 5)):
            a = cap + rnd.uniform(-0.9, 0.9); d = Vector((math.cos(a), math.sin(a), rnd.uniform(0.5, 1.5))).normalized(); r = rnd.uniform(0.35, 0.8)
            cristal_pointe(p + Vector((0, 0, 0.4)), d, min(rnd.uniform(3.5, 6.0), haut_max(p) / d.z), r, spod, n=6)

def G_TerresRares():
    roc = matiere("bastnasite", (128, 64, 40), met=0.15, rug=0.45, bruit=0.3, usure=0.5, salete=0.55, sombre=(50, 22, 15), relief=0.7, grain=2.0, reflets=0.15)
    miel = matiere("monazite", (236, 156, 60), met=0.2, rug=0.12, bruit=0.1, lum=0.3, lum_rgb=(255, 150, 60), reflets=0.6)
    gangue = matiere("gangue", (92, 78, 70), met=0.05, rug=0.8, bruit=0.25, usure=0.45, salete=0.6, sombre=(34, 26, 22), relief=0.8, grain=2.0)
    sol = matiere("terre", (104, 80, 60), met=0.0, rug=0.95, bruit=0.3, usure=0.2, salete=0.5, sombre=(58, 40, 28), relief=0.9, grain=1.4)
    rnd = random.Random(9); socle(gangue, 2); terre(sol, gangue, random.Random(91), 2); F = filons(rnd, 7)
    for p in semis(rnd, 22, 4, 21, 4.6): bloc(p, rnd.uniform(1.6, 3.4), haut_max(p) * rnd.uniform(0.4, 0.8), gangue, rnd)
    for p in semis(rnd, 46, 2, 21, 1.9): bloc(p, rnd.uniform(0.45, 1.0), rnd.uniform(1.1, 1.8), rnd.choice((roc, gangue)), rnd, incl=0.6)   # éclats
    for k, (p, r) in enumerate(F):
        h = haut_max(p) * rnd.uniform(0.65, 1.0); bloc(p, r, h, roc, rnd)
        if k % 2 == 0:                                                # monazite : grappes de cristaux trapus nées au bord des blocs
            a0 = rnd.uniform(0, 6.28); c = p + Vector((math.cos(a0), math.sin(a0), 0)) * r * 0.75
            if c.length > 19: continue
            for j in range(rnd.randint(3, 5)):
                a = a0 + rnd.uniform(-1.3, 1.3); d = Vector((math.cos(a), math.sin(a), rnd.uniform(0.5, 1.9))).normalized(); q = rnd.uniform(0.3, 0.75)
                b = c + Vector((rnd.uniform(-0.7, 0.7), rnd.uniform(-0.7, 0.7), 0.5)); cristal_pointe(b, d, min(rnd.uniform(2.2, 4.4), (haut_max(p) + 0.2) / d.z), q, miel, n=6)

    # cristaux géants (22/12) : cinq gerbes de 2 à 4 m au bord, penchées vers l'extérieur ; pas de collision
    for q_, a0 in enumerate((0.35, 1.55, 2.75, 3.9, 5.2)):
        c = Vector((math.cos(a0), math.sin(a0), 0)) * (R0 + 1.5)
        for k in range(4): a = rnd.uniform(0, 6.28); bloc(c + Vector((math.cos(a), math.sin(a), 0)) * rnd.uniform(1.5, 3.2), rnd.uniform(1.2, 2.4), rnd.uniform(1.2, 2.6), roc, rnd)
        for k in range(5 if q_ % 2 else 7):
            a = a0 + rnd.uniform(-1.1, 1.1); d = Vector((math.cos(a) * .55, math.sin(a) * .55, rnd.uniform(.7, 1.5))).normalized(); gros = k == 0
            cristal_pointe(c + Vector((rnd.uniform(-1.2, 1.2), rnd.uniform(-1.2, 1.2), -.4)), d, rnd.uniform(11, 15) if gros else rnd.uniform(4, 9), rnd.uniform(1.25, 1.6) if gros else rnd.uniform(.5, 1.0), miel, n=6)

def exporte_gisement(o, nom):
    c = o.copy(); c.data = o.data.copy(); SC.collection.objects.link(c); c.data.transform(Matrix.Scale(ECH, 4)); o.name = "origine"; c.name = "SM_" + nom
    for p in c.data.polygons: p.material_index = 0
    c.data.materials.clear(); c.data.materials.append(bpy.data.materials.new("PF_%s_0" % nom))
    bm = bmesh.new()                                                # collision : dalle convexe
    for z, r in ((-60, 24 * ECH), (12, 23.5 * ECH), (35, 19 * ECH)):
        for k in range(12): bm.verts.new((r * math.cos(k * math.pi / 6), r * math.sin(k * math.pi / 6), z))
    bmesh.ops.convex_hull(bm, input=bm.verts[:]); me = bpy.data.meshes.new("ucx"); bm.to_mesh(me); bm.free()
    u = bpy.data.objects.new("UCX_SM_%s_00" % nom, me); SC.collection.objects.link(u)
    bpy.ops.object.select_all(action="DESELECT"); c.select_set(True); u.select_set(True); bpy.context.view_layer.objects.active = c
    bpy.ops.export_scene.fbx(filepath=os.path.join(ICI, "SM_%s.fbx" % nom), use_selection=True, apply_unit_scale=True, apply_scale_options="FBX_SCALE_UNITS",
                             axis_forward="-Z", axis_up="Y", mesh_smooth_type="FACE", add_leaf_bones=False, bake_anim=False)
    z = [v.co.z for v in c.data.vertices]; zc = [v.co.z for v in c.data.vertices if v.co.xy.length < 300]
    print("GISEMENT", nom, sum(len(p.vertices) - 2 for p in c.data.polygons), [round(x) for x in c.dimensions], "z %.0f..%.0f, centre max %.0f" % (min(z), max(z), max(zc)))
    bpy.data.objects.remove(u, do_unlink=True); return c

for court, f in (("Lithium", G_Lithium), ("TerresRares", G_TerresRares)):
    if CHOIX and court not in CHOIX: continue
    nom = "Gisement" + court
    ECH, BAS = (26.0, 20 / 26) if court == "TerresRares" else (20.0, 1.0)
    SC = scene_vide(); MATS.clear(); OBJS.clear(); VERRES.clear(); CENTRES.clear()
    f()
    for x in bpy.context.view_layer.objects: x.select_set(False)
    for x in OBJS: x.select_set(True)
    bpy.context.view_layer.objects.active = OBJS[0]; bpy.ops.object.join(); o = bpy.context.object
    if "vite" not in os.environ.get("PF_MODE", ""):
        w = bpy.data.worlds.new("w"); SC.world = w; w.use_nodes = True
        deplie(o); imgs = cuisson(o, nom)
    c = exporte_gisement(o, nom)
    if "vite" not in os.environ.get("PF_MODE", ""):                 # aperçu avec les textures cuites (ce qu'Unreal affichera)
        c.data.materials[0] = mat_cuit(nom, imgs); o.hide_render = True
    else: bpy.data.objects.remove(c, do_unlink=True); o.scale = (ECH,) * 3
    bpy.ops.mesh.primitive_plane_add(size=8000); s = bpy.context.object; m = bpy.data.materials.new("sol"); m.use_nodes = True
    m.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.16, 0.17, 0.09, 1); m.node_tree.nodes["Principled BSDF"].inputs["Roughness"].default_value = 0.95; s.data.materials.append(m)
    bpy.ops.mesh.primitive_cylinder_add(radius=28, depth=180, location=(-560, 260, 90)); bpy.context.object.data.materials.append(m)     # repère : un joueur (1,80 m)
    w = SC.world or bpy.data.worlds.new("w"); SC.world = w; w.use_nodes = True; w.node_tree.nodes["Background"].inputs[0].default_value = (0.5, 0.62, 0.8, 1); w.node_tree.nodes["Background"].inputs[1].default_value = 0.7
    bpy.ops.object.light_add(type="SUN", rotation=(math.radians(48), 0, math.radians(-40))); bpy.context.object.data.energy = 4; bpy.context.object.data.angle = 0.02
    bpy.ops.object.camera_add(location=tuple(v * ECH / 20 * (1.15 if ECH > 20 else 1) for v in (820, -1150, 620))); cam = bpy.context.object; SC.camera = cam; cam.data.clip_end = 1e5; cam.data.lens = 38
    cam.rotation_euler = (Vector((0, 0, 20)) - cam.location).to_track_quat("-Z", "Y").to_euler()
    SC.cycles.samples = 48 if "vite" not in os.environ.get("PF_MODE", "") else 16; SC.cycles.use_denoising = True; SC.render.film_transparent = False; SC.render.resolution_x, SC.render.resolution_y = 1000, 700; SC.view_settings.view_transform = "AgX"
    SC.render.filepath = os.path.join(ICI, "apercu_%s.png" % court); bpy.ops.render.render(write_still=True)
