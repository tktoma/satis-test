"""Icônes des bâtiments du Projet Fusion (2026-12-14) : rendus des modèles du mod, fond transparent, 512 x 512.
À importer dans /ProjetFusion/Icons/ (le code branche tout seul T_<Nom> sur le bâtiment du même nom).
Lancement : python3 icones.py -- <dossier de sortie>   (module bpy ; les FBX sont relus depuis les dossiers voisins)
"""
import sys, os, math
ICI = os.path.dirname(os.path.abspath(__file__))
MOD3D = os.path.dirname(ICI)
for d in ("..", os.path.join("..", "..")):
    sys.path.insert(0, os.path.join(ICI, d, "commun"))
from pf_commun import *
import pf_commun as C
from pf_machines import _rot_ue

OUT = debut(sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "/home/claude/m3d/icones/out")
# Noms après le dossier de sortie : ne refaire que ces icônes (ex. -- out Refroidisseur MachineTri)
SEULS = set(sys.argv[sys.argv.index("--") + 2:]) if "--" in sys.argv else set()
TAILLE = 512
def couleurs_du_jeu():
    """La planche d'aperçu du kit a des couleurs vives (secondaire violette) : on met les couleurs par défaut du jeu."""
    noeud = next(n for n in C.MAT.node_tree.nodes if n.type == "TEX_IMAGE")
    im = noeud.image
    px = list(im.pixels)
    w, h = im.size
    remplace = {(255, 139, 0): (250, 149, 73), (137, 133, 255): (95, 102, 140)}
    lin = lambda c: ((c / 255) / 12.92) if c / 255 <= 0.04045 else (((c / 255) + 0.055) / 1.055) ** 2.4
    for r in range(3):
        for c in range(3):
            i = ((h - 1 - int((r + 0.5) * h / 3)) * w + int((c + 0.5) * w / 3)) * 4
            src = tuple(round(v * 255) for v in px[i:i + 3])
            print("CASE", r, c, src)
    neuf = bpy.data.images.new("Factory_Base_Jeu", w, h)
    for k in range(0, len(px), 4):
        rgb = (round(px[k] * 255), round(px[k + 1] * 255), round(px[k + 2] * 255))
        for a, b in remplace.items():
            if max(abs(rgb[j] - a[j]) for j in range(3)) <= 12:
                px[k], px[k + 1], px[k + 2] = b[0] / 255, b[1] / 255, b[2] / 255
                break
    neuf.pixels = px
    noeud.image = neuf
couleurs_du_jeu()
SCENE = C.sc
for o in list(SCENE.objects):
    o.hide_render = True

# ------------------------------------------------------------ import des modèles
VRAIES = {}
from mathutils import Matrix

def verre():
    """Vitres (emplacement « Verre », 16/12) : verre transparent pour les icônes (MI_GlassBuilding dans le jeu)."""
    v = bpy.data.materials.get("VerreIcone")
    if v is None:
        v = bpy.data.materials.new("VerreIcone"); v.use_nodes = True
        p = v.node_tree.nodes["Principled BSDF"]
        p.inputs["Base Color"].default_value = (0.82, 0.9, 0.86, 1); p.inputs["Roughness"].default_value = 0.04
        for n in ("Transmission Weight", "Transmission"):
            if n in p.inputs: p.inputs[n].default_value = 1.0; break
    return v

def champ():
    """Champ magnétique du convoyeur (21/12) : bleu lumineux (M_PFEffetCable additif dans le jeu)."""
    m = bpy.data.materials.get("ChampIcone")
    if m is None:
        m = bpy.data.materials.new("ChampIcone"); m.use_nodes = True
        p = m.node_tree.nodes["Principled BSDF"]
        p.inputs["Base Color"].default_value = (0.3, 0.65, 1.0, 1)
        for n in ("Emission Color", "Emission"):
            if n in p.inputs: p.inputs[n].default_value = (0.3, 0.65, 1.0, 1); break
        if "Emission Strength" in p.inputs: p.inputs["Emission Strength"].default_value = 1.4
    return m

def verriere():
    """Verrière de la locomotive Mk2 (MI_TrainGlass dans le jeu) : noire et brillante."""
    m = bpy.data.materials.get("VerriereIcone")
    if m is None:
        m = bpy.data.materials.new("VerriereIcone"); m.use_nodes = True; p = m.node_tree.nodes["Principled BSDF"]
        p.inputs["Base Color"].default_value = (0.012, 0.02, 0.028, 1); p.inputs["Roughness"].default_value = 0.08; p.inputs["Metallic"].default_value = 0.3
    return m

def importe(chemin):
    """Importe un FBX du mod, rebranche les matériaux du kit, enlève les collisions. Renvoie l'objet maillage."""
    avant = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=os.path.join(MOD3D, chemin), axis_forward="-Z", axis_up="Y")
    neufs = [o for o in bpy.data.objects if o not in avant]
    garde = None
    for o in neufs:
        if o.name.startswith("UCX_") or o.type != "MESH":
            bpy.data.objects.remove(o, do_unlink=True); continue
        for slot in o.material_slots:
            n = slot.material.name if slot.material else ""
            slot.material = C.DECAL if n.startswith("DecalColor") else (C.DECAL_N if n.startswith("Decal_Normal") else
                            (verre() if n.startswith("Verre") else (champ() if n.startswith("Champ") else (verriere() if n.startswith("MI_TrainGlass") else C.MAT))))
        o.hide_render = True
        garde = o
    # les FBX sont écrits en cm avec FBX_SCALE_UNITS : on remet 1 unité Blender = 1 cm
    bpy.context.view_layer.update()   # sans ça matrix_world est encore l'identité (hélices réduites à 1 % sur les icônes)
    # vraie place du maillage en cm, sans l'échelle d'import (0,01 ou 1 selon la scène) : pour y raccrocher les hélices
    mw = garde.matrix_world; ech = mw.to_scale().x or 1.0
    VRAIES[garde.name] = Matrix.Translation(mw.to_translation() / ech) @ mw.to_quaternion().to_matrix().to_4x4()
    # 22/12 : la vraie place est appliquée au maillage. Avant, on remettait seulement la position à 0 : le corps du radiateur et du
    # réservoir descendait de la hauteur de son origine, et l'hélice / la jauge se retrouvaient au mauvais endroit sur l'icône
    garde.data.transform(VRAIES[garde.name]); VRAIES[garde.name] = Matrix.Identity(4)
    garde.location = (0, 0, 0); garde.rotation_mode = "XYZ"; garde.rotation_euler = (0, 0, 0); garde.scale = (1, 1, 1)
    bpy.context.view_layer.update()
    return garde

def copie(src, loc=(0, 0, 0), rot=(0, 0, 0), scale=(1, 1, 1)):
    o = src.copy(); o.data = src.data; SCENE.collection.objects.link(o)
    o.location = loc; o.rotation_euler = rot; o.scale = scale; o.hide_render = False
    return o

M = {}
for nom, chemin in (("rad", "Radiateur/v3/SM_Radiateur.fbx"), ("fan", "Radiateur/v3/SM_Radiateur_Ventilateur.fbx"),
                    ("res", "ReservoirFroid/SM_ReservoirFroid.fbx"), ("jauge", "ReservoirFroid/SM_ReservoirFroid_Jauge.fbx"),
                    ("tete", "SupportCable/SM_SupportCable.fbx"), ("pot1", "SupportCable/SM_SupportCablePoteau1.fbx"),
                    ("mural", "SupportCable/SM_SupportCableMural.fbx"),
                    ("man1", "SupportCable/SM_ManchonCableMk1.fbx"), ("man2", "SupportCable/SM_ManchonCableMk2.fbx"),
                    ("man3", "SupportCable/SM_ManchonCableMk3.fbx"),
                    ("c1", "CableThermique/SM_CableThermiqueMk1.fbx"), ("c2", "CableThermique/SM_CableThermiqueMk2.fbx"),
                    ("c3", "CableThermique/SM_CableThermiqueMk3.fbx"), ("jonc", "JonctionThermique/SM_JonctionThermique.fbx")):
    M[nom] = importe(chemin)
# Contrôle d'échelle : la jonction fait 420 cm de large
larg = M["jonc"].dimensions.x
print("ECHELLE jonction", round(larg, 2))
if abs(larg - 420) > 5:
    f = 420.0 / larg
    for o in M.values(): o.data.transform(Matrix.Scale(f, 4))
    print("ECHELLE corrigée ×", f)

# ------------------------------------------------------------ éclairage, caméra (logique des icônes du jeu)
# Icônes du jeu (IconDesc_ConstructorMk1_512, PipeSupportWall_512, IconDesc_PipeMK2_512, PipelineJunction_512,
# IconDesc_ConveyorPole_512) : 512 x 512, fond transparent, pas d'ombre au sol, vue de trois quarts un peu plongeante,
# perspective légère, objet seul (pas de câble ni de tuyau autour) qui remplit toute la largeur, centré en hauteur.
from bpy_extras.object_utils import world_to_camera_view
SCENE.render.engine = "CYCLES"; SCENE.cycles.device = "CPU"; SCENE.cycles.samples = 64; SCENE.cycles.use_denoising = True
SCENE.render.film_transparent = True
SCENE.render.resolution_x = SCENE.render.resolution_y = TAILLE
SCENE.render.image_settings.file_format = "PNG"; SCENE.render.image_settings.color_mode = "RGBA"
SCENE.view_settings.view_transform = "Standard"; SCENE.view_settings.look = "Medium High Contrast"
w = bpy.data.worlds.new("Ciel"); SCENE.world = w; w.use_nodes = True
w.node_tree.nodes["Background"].inputs["Color"].default_value = (0.8, 0.84, 0.9, 1)
w.node_tree.nodes["Background"].inputs["Strength"].default_value = 1.0
bpy.ops.object.light_add(type="SUN", rotation=(math.radians(40), math.radians(-20), math.radians(-35)))
bpy.context.object.data.energy = 3.5; bpy.context.object.data.angle = math.radians(10)
bpy.ops.object.light_add(type="SUN", rotation=(math.radians(110), 0, math.radians(150)))     # contre-jour (liseré)
bpy.context.object.data.energy = 1.2
bpy.ops.object.camera_add(); cam = bpy.context.object; SCENE.camera = cam
cam.data.type = "PERSP"; cam.data.lens = 85; cam.data.sensor_width = 36; cam.data.clip_start = 1; cam.data.clip_end = 1e6

def rendu(nom, objets, direction=(1.0, -0.95, 0.6), remplissage=0.985):
    """Cadre les objets comme une icône du jeu et écrit T_<nom>.png."""
    if SEULS and nom not in SEULS:
        for o in objets: bpy.data.objects.remove(o, do_unlink=True)
        return
    d = Vector(direction).normalized()
    rot = (-d).to_track_quat("-Z", "Y")
    cam.rotation_euler = rot.to_euler()
    bpy.context.view_layer.update()     # positions des copies à jour avant de mesurer
    pts = [o.matrix_world @ v.co for o in objets if o.type == "MESH" for v in list(o.data.vertices)[::max(1, len(o.data.vertices) // 4000)]]
    centre = sum(pts, Vector()) / len(pts)
    rayon = max((p - centre).length for p in pts)
    dist = rayon * 8
    cam.data.shift_x = cam.data.shift_y = 0
    M3 = rot.to_matrix(); droite = M3 @ Vector((1, 0, 0)); haut = M3 @ Vector((0, 1, 0))
    decal_ = Vector()
    for _ in range(10):
        cam.location = centre + decal_ + d * dist
        bpy.context.view_layer.update()
        ndc = [world_to_camera_view(SCENE, cam, p) for p in pts]
        x0 = min(p.x for p in ndc); x1 = max(p.x for p in ndc)
        y0 = min(p.y for p in ndc); y1 = max(p.y for p in ndc)
        largeur = dist * cam.data.sensor_width / cam.data.lens        # champ vu à la distance du centre
        decal_ += droite * ((x0 + x1) / 2 - 0.5) * largeur + haut * ((y0 + y1) / 2 - 0.5) * largeur
        dist *= max(x1 - x0, y1 - y0) / remplissage
    cam.location = centre + decal_ + d * dist
    bpy.context.view_layer.update()     # sinon le rendu garde la position de la caméra de l'avant-dernier essai
    SCENE.render.filepath = os.path.join(OUT, "T_" + nom + ".png")
    bpy.ops.render.render(write_still=True)
    for o in objets:
        bpy.data.objects.remove(o, do_unlink=True)
    print("ICONE", nom)

def disque(r, x, cell, epaisseur=1.2):
    """Bouchon pour fermer un bout de câble (axe X)."""
    return cyl(r, epaisseur, (x, 0, 0), cell, 0.3, rot=(0, math.pi / 2, 0), verts=24, group=[])

def cable_courbe(src, r, nb=2, flex=1.0):
    """Tronçon de câble légèrement courbé, bouts fermés (logique de l'icône du tuyau du jeu : un morceau seul)."""
    parts = [copie(src, (200 * i, 0, 0)) for i in range(nb)]
    for x in (0.6, 200.0 * nb - 0.6):
        b = disque(r - 0.5, x, "acier"); b.hide_render = False; parts.append(b)
        c = disque(r * 0.45, x + (-0.4 if x < 1 else 0.4), "lumiere_vive", 0.6); c.hide_render = False; parts.append(c)
    bpy.ops.object.select_all(action="DESELECT")
    for p in parts:
        p.data = p.data.copy(); p.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    bpy.ops.object.join(); cab = bpy.context.object
    L = 200.0 * nb
    cu = bpy.data.curves.new("chemin", "CURVE"); cu.dimensions = "3D"
    sp = cu.splines.new("BEZIER"); sp.bezier_points.add(1)
    for bp, p in zip(sp.bezier_points, [(0, 0, 0), (L, 0, 0)]):
        bp.co = p
    sp.bezier_points[0].handle_left_type = sp.bezier_points[0].handle_right_type = "FREE"
    sp.bezier_points[1].handle_left_type = sp.bezier_points[1].handle_right_type = "FREE"
    sp.bezier_points[0].handle_right = (L * 0.35, -L * 0.22 * flex, 0); sp.bezier_points[0].handle_left = (-L * 0.35, L * 0.22 * flex, 0)
    sp.bezier_points[1].handle_left = (L * 0.65, -L * 0.22 * flex, 0); sp.bezier_points[1].handle_right = (L * 1.35, L * 0.22 * flex, 0)
    chemin = bpy.data.objects.new("chemin", cu); SCENE.collection.objects.link(chemin)
    m = cab.modifiers.new("C", "CURVE"); m.object = chemin; m.deform_axis = "POS_X"
    bpy.context.view_layer.objects.active = cab
    bpy.ops.object.modifier_apply(modifier="C")
    bpy.data.objects.remove(chemin, do_unlink=True)
    cab.hide_render = False
    return cab

# ------------------------------------------------------------ bâtiments
rendu("Radiateur", [copie(M["rad"]), copie(M["fan"], (0, 0, 356))])
rendu("ReservoirFroid", [copie(M["res"]), copie(M["jauge"], (128, 0, 110), scale=(1, 1, 0.65))])
rendu("FusionneurThermique", [copie(M["jonc"])], direction=(1.0, -0.75, 0.55))
for mk, r in ((1, 7.0), (2, 9.5), (3, 11.5)):
    rendu("CableThermiqueMk%d" % mk, [cable_courbe(M["c%d" % mk], r, nb=2, flex=1.7)], direction=(0.35, -1.0, 1.0))
# Supports : seuls, comme les icônes de supports du jeu (pas de câble)
rendu("SupportCable", [copie(M["pot1"]), copie(M["tete"], (0, 0, 75))], direction=(1.0, -0.8, 0.45))
rendu("SupportCableMural", [copie(M["mural"])], direction=(1.0, -1.1, 0.5))
rendu("SupportCablePlafond", [copie(M["mural"], rot=(0, math.pi / 2, 0))], direction=(1.0, -1.0, 0.3))

# ------------------------------------------------------------ tuyau Mk3 (texture peinte du mod, tube en arc)
img = bpy.data.images.load(os.path.join(MOD3D, "TuyauMk3", "apercu_peint.png"))
mt = bpy.data.materials.new("TuyauMk3"); mt.use_nodes = True
nt = mt.node_tree; bsdf = nt.nodes["Principled BSDF"]
tex = nt.nodes.new("ShaderNodeTexImage"); tex.image = img
nt.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
bsdf.inputs["Metallic"].default_value = 0.35; bsdf.inputs["Roughness"].default_value = 0.45

def tuyau(R=75.0, L=330.0, cotes=40):
    """Tronçon droit (axe X) avec la texture peinte du mod (U = longueur / 150 cm, V = tour) et un bouchon boulonné
    au bout visible, comme l'icône IconDesc_PipeMK2 du jeu."""
    bm = bmesh.new(); uvl = bm.loops.layers.uv.new("UVMap")
    n = 12
    rings = [[bm.verts.new((L * i / n, R * math.cos(2 * math.pi * k / cotes), R * math.sin(2 * math.pi * k / cotes))) for k in range(cotes + 1)] for i in range(n + 1)]
    for i in range(n):
        for k in range(cotes):
            f = bm.faces.new((rings[i][k], rings[i][k + 1], rings[i + 1][k + 1], rings[i + 1][k]))
            for l, (ii, kk) in zip(f.loops, ((i, k), (i, k + 1), (i + 1, k + 1), (i + 1, k))):
                l[uvl].uv = (L * ii / n / 150.0 + 0.2, kk / cotes)
    me = bpy.data.meshes.new("tuyau"); bm.to_mesh(me); bm.free()
    for p in me.polygons: p.use_smooth = True
    o = bpy.data.objects.new("tuyau", me); SCENE.collection.objects.link(o); me.materials.append(mt)
    bpy.context.view_layer.objects.active = o; o.select_set(True)
    bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT"); bpy.ops.mesh.normals_make_consistent(inside=False)
    bpy.ops.object.mode_set(mode="OBJECT")
    out = [o]
    RXX = (0, math.pi / 2, 0)
    for x in (0.0, L):     # brides boulonnées et bouchons
        s_ = -1 if x == 0 else 1
        out.append(cyl(R + 9, 14, (x - s_ * 7, 0, 0), "primaire", 2.0, rot=RXX, verts=40, group=[]))
        out.append(cyl(R - 6, 6, (x + s_ * 2, 0, 0), "primaire", 2.0, rot=RXX, verts=40, group=[]))
        out.append(cyl(R - 10, 1.5, (x + s_ * 5.2, 0, 0), "caoutchouc", 0.3, rot=RXX, verts=40, group=[]))   # joint
        out.append(cyl(R - 16, 3, (x + s_ * 6.2, 0, 0), "primaire", 1.0, rot=RXX, verts=40, group=[]))        # bouchon
        for k in range(12):
            a_ = 2 * math.pi * k / 12
            out.append(cyl(3.2, 5, (x + s_ * 1.5, (R + 3) * math.cos(a_), (R + 3) * math.sin(a_)), "chrome", 0, rot=RXX, verts=6, group=[]))
    for q in out: q.hide_render = False
    return out

def indicateur(x=165.0, R=75.0):
    """Indicateur de débit du tuyau du jeu (22/12 : les deux icônes de tuyau Mk3 étaient identiques) : bague vitrée et anneaux lumineux."""
    out = []; RXX = (0, math.pi / 2, 0)
    for d, r_, l_, c_ in ((0, R + 4, 74, "caoutchouc"), (-40, R + 13, 14, "gris"), (40, R + 13, 14, "gris"), (-18, R + 7, 9, "lumiere_vive"), (0, R + 7, 9, "lumiere_vive"), (18, R + 7, 9, "lumiere_vive")):
        out.append(cyl(r_, l_, (x + d, 0, 0), c_, 1.0, rot=RXX, verts=40, group=[]))
    for k in range(4): a_ = math.pi / 2 * k + .4; out.append(box((86, 16, 9), (x, (R + 11) * math.cos(a_), (R + 11) * math.sin(a_)), "gris", 1, rot=(a_ + math.pi / 2, 0, 0), group=[]))
    for q in out: q.hide_render = False
    return out

rendu("TuyauMk3", tuyau() + indicateur(), direction=(-1.0, -0.75, 0.45))
rendu("TuyauMk3SansIndicateur", tuyau(), direction=(-1.0, -0.75, 0.45))
# ------------------------------------------------------------ machines (Modeles3D/Machines/<Nom>/SM_<Nom>.fbx)
import glob
for chemin in sorted(glob.glob(os.path.join(MOD3D, "Machines", "*", "SM_*.fbx"))):
    nom = os.path.basename(os.path.dirname(chemin))
    if SEULS and nom not in SEULS: continue
    if os.path.basename(chemin) != "SM_%s.fbx" % nom: continue      # pièces à part (ex. SM_PiegeMagnetique_Liaison)
    src = importe(os.path.relpath(chemin, MOD3D))
    objets = [copie(src)]
    # hélices animées (exportées à part dans anim/) : remises à leur place pour l'icône
    fiche = os.path.join(os.path.dirname(chemin), nom + "_bp.json")
    if os.path.exists(fiche):
        import json
        from mathutils import Vector
        anim = json.load(open(fiche, encoding="utf-8")).get("animations", {})
        for h in anim.get("helices", []) + anim.get("pistons", []):
            fbx = os.path.join(os.path.dirname(chemin), "anim", h["mesh"] + ".fbx")
            if not os.path.exists(fbx): continue
            # place vraie de l'hélice, ramenée dans le repère où l'icône pose le corps (importe remet sa rotation à 0)
            R = Matrix.Translation((h["pos"][0], -h["pos"][1], h["pos"][2])) @ \
                _rot_ue(Vector(h["axe"]))
            px = json.load(open(fiche, encoding="utf-8")).get("proxy")      # corps décalé dans le Blueprint (extracteur laser)
            if px: R = Matrix.Translation((-px[0], px[1], -px[2])) @ R
            bpy.context.view_layer.update()
            Mi = objets[0].matrix_world @ VRAIES[src.name].inverted() @ R
            o = copie(importe(os.path.relpath(fbx, MOD3D)))
            o.matrix_world = Mi
            objets.append(o)
        # cardans (au repos : sans rotation, origine au centre) et tiges télescopiques (au repos : le long de leur direction)
        poses = [(g["mesh"], g["pos"], Matrix.Identity(4)) for g in anim.get("gyros", [])]
        for t in anim.get("bras", []):
            Rt = Vector((1, 0, 0)).rotation_difference(Vector((t["dir"][0], -t["dir"][1], t["dir"][2]))).to_matrix().to_4x4()
            poses += [(t["fourreau"], t["pos"], Rt), (t["coulisse"], t["pos"], Rt)]
        for mesh, pos, Rt in poses:
            fbx = os.path.join(os.path.dirname(chemin), "anim", mesh + ".fbx")
            if not os.path.exists(fbx): continue
            bpy.context.view_layer.update()
            Mi = objets[0].matrix_world @ VRAIES[src.name].inverted() @ Matrix.Translation((pos[0], -pos[1], pos[2])) @ Rt
            o = copie(importe(os.path.relpath(fbx, MOD3D)))
            o.matrix_world = Mi
            objets.append(o)
        # halos, feux (chenillard) : à leur place, allumés
        for v in (anim.get("chenillard") or {}).get("lumieres", []):
            fbx = os.path.join(os.path.dirname(chemin), "anim", v["mesh"] + ".fbx")
            if not os.path.exists(fbx) or nom == "CentraleFusion": continue
            o = copie(importe(os.path.relpath(fbx, MOD3D))); o.matrix_world = Matrix.Translation((v["pos"][0], -v["pos"][1], v["pos"][2])) @ Matrix.Rotation(math.radians(-v["yaw"]), 4, "Z")
            m_ = bpy.data.materials.new("Chen"); m_.use_nodes = True; p_ = m_.node_tree.nodes["Principled BSDF"]; p_.inputs["Base Color"].default_value = (*v["couleur"], 1); p_.inputs["Emission Color"].default_value = (*v["couleur"], 1); p_.inputs["Emission Strength"].default_value = 3
            o.data.materials.clear(); o.data.materials.append(m_); objets.append(o)
    # Train Mk2 (23/12) : la grue du jeu sur les quais (pièces du jeu non exportées)
    if nom in ("QuaiFretMk2", "QuaiFluideMk2"):
        from pf_trains3d import squelette_jeu
        for o in squelette_jeu("sk_quai"):
            o.hide_render = False; objets.append(o)
    rendu(nom, objets)
# ------------------------------------------------------------ pièces du mod sur une machine du jeu (21/12 : foreuse laser,
# extracteur laser) : fiche <Nom>_bp.json avec « jeu » (maillage du jeu + décalage), pièces dans anim/, faisceaux = arcs
import json, glob as _glob
from pf_jeu import maillage_jeu
for fiche in sorted(_glob.glob(os.path.join(MOD3D, "Machines", "*", "*_bp.json"))):
    d = json.load(open(fiche, encoding="utf-8"))
    if "jeu" not in d: continue
    nom = d["nom"]
    if SEULS and nom not in SEULS: continue
    dossier = os.path.dirname(fiche)
    corps = maillage_jeu(d["jeu"]["maillage"], d["jeu"]["decalage"])
    corps.hide_render = False
    objets = [corps]
    anim = d.get("animations", {})
    for h in anim.get("helices", []):
        fbx = os.path.join(dossier, "anim", h["mesh"] + ".fbx")
        if not os.path.exists(fbx): continue
        R = Matrix.Translation((h["pos"][0], -h["pos"][1], h["pos"][2])) @ \
            Vector((0, 0, 1)).rotation_difference(Vector((h["axe"][0], -h["axe"][1], h["axe"][2]))).to_matrix().to_4x4()
        o = copie(importe(os.path.relpath(fbx, MOD3D)))
        o.matrix_world = R
        objets.append(o)
    for e in anim.get("effets", []):           # faisceaux laser : trait lumineux de l'émetteur au point visé
        if not e["genre"].startswith("arc"): continue
        A = Vector((e["pos"][0], -e["pos"][1], e["pos"][2])); V = Vector((e["axe"][0], -e["axe"][1], e["axe"][2]))
        f = cyl(9, V.length, A + V / 2, "lumiere_vive", 0, rot=Vector((0, 0, 1)).rotation_difference(V).to_euler(), verts=12, group=[])
        f.hide_render = False
        objets.append(f)
    rendu(nom, objets, direction=tuple(d["jeu"].get("icone", (1.0, -0.95, 0.6))))
# ------------------------------------------------------------ convoyeur magnétique (tapis) : 2 tronçons et 2 objets qui lévitent
if not SEULS or "ConvoyeurMagnetique" in SEULS:
    src = importe("ConvoyeurMagnetique/SM_ConvoyeurMagnetique.fbx")
    objets = [copie(src, (0, 0, 0)), copie(src, (200, 0, 0))]
    for x in (110, 290):
        b = box((46, 46, 36), (x, 0, 20), "gris", 3, group=[]); b.hide_render = False; objets.append(b)
        b2 = box((48, 48, 4), (x, 0, 3), "acier", 0.5, group=[]); b2.hide_render = False; objets.append(b2)
    rendu("ConvoyeurMagnetique", objets, direction=(0.75, -1.0, 0.7))
print("FINI")
# ------------------------------------------------------------ recherche « Double raccord thermique » (24/12) : les deux ports et leurs câbles
if not SEULS or "DoubleRaccord" in SEULS:
    p_, d_ = importe("PortThermique/SM_PortThermique.fbx"), importe("PortThermique/SM_PortThermiqueDouble.fbx")
    objets = [copie(p_, (0, 0, 0)), copie(p_, (0, 0, -78)), copie(d_, (0, 0, 0))]
    for z in (0, -78):
        objets.append(copie(M["c2"], (0, 0, z), scale=(0.42, 1, 1)))
        b = disque(8, 84.4, "lumiere_vive", 0.6); b.location.z = z; b.hide_render = False; objets.append(b)
    rendu("DoubleRaccord", objets, direction=(1.0, -0.8, 0.5))
