"""Outils des modèles du Train Mk2 (2026-12-23, tktoma : « on a oublié les train mk2 »).
Base = maillages du jeu extraits (quais, gare, locomotive) : couleurs inversées (primaire <-> secondaire, comme la foreuse laser),
collisions du jeu reprises telles quelles (boîtes et enveloppes du BodySetup), puis les ajouts du mod."""
import bpy, bmesh, json, math, os
from mathutils import Vector, Matrix, Quaternion
import pf_commun as C
import pf_machines as PM
from pf_commun import box, cyl, kit, decal, HAZARD
from pf_machines import tube, tore, sphere, poutre, col_convexe, cable
from pf_jeu import maillage_jeu, echange_cases, DOSSIER


def _cherche(o, k, a):
    if isinstance(o, dict):
        for kk, v in o.items():
            if kk == k: a.append(v)
            _cherche(v, k, a)
    elif isinstance(o, list):
        for v in o: _cherche(v, k, a)
    return a


def collisions_jeu(nom):
    """Collisions simples du maillage du jeu, en enveloppes convexes (repère Blender)."""
    n = 0
    for g in _cherche(json.load(open(os.path.join(DOSSIER, nom, nom + ".json"))), "AggGeom", []):
        for b in g.get("BoxElems", []):
            r = b.get("Rotation", {}); p, y, ro = (math.radians(r.get(k, 0)) for k in ("Pitch", "Yaw", "Roll"))
            cp, sp, cy, sy, cr, sr = math.cos(p), math.sin(p), math.cos(y), math.sin(y), math.cos(ro), math.sin(ro)
            X = Vector((cp * cy, cp * sy, sp)); Y = Vector((sr * sp * cy - cr * sy, sr * sp * sy + cr * cy, -sr * cp))
            Z = Vector((-(cr * sp * cy + sr * sy), cy * sr - cr * sp * sy, cr * cp)); c = b["Center"]; O = Vector((c["X"], c["Y"], c["Z"]))
            pts = [O + X * (i * b["X"] / 2) + Y * (j * b["Y"] / 2) + Z * (k * b["Z"] / 2) for i in (-1, 1) for j in (-1, 1) for k in (-1, 1)]
            col_convexe([(q.x, -q.y, q.z) for q in pts]); n += 1
        for c in g.get("ConvexElems", []):
            col_convexe([(v["X"], -v["Y"], v["Z"]) for v in c["VertexData"]]); n += 1
        for s in g.get("SphylElems", []):
            c = s["Center"]; r, l = s["Radius"], s["Length"]
            PM.col_tronc(c["X"], -c["Y"], c["Z"] - l / 2 - r, r, c["Z"] + l / 2 + r, r, 10); n += 1
    print("COLLISIONS DU JEU", nom, n)


def base_jeu(nom, P):
    o = maillage_jeu(nom, groupe=P)
    print("CASES", echange_cases(o, [("primaire", "secondaire")]))
    collisions_jeu(nom)
    return o


def squelette_jeu(nom, inverser=False, matieres=None, sans=()):
    """Pièces d'un maillage squeletté du jeu en pose de référence, pour les aperçus et les icônes (jamais exporté)."""
    dos = os.path.join(DOSSIER, nom); faits = []
    import glob
    for f in sorted(glob.glob(os.path.join(dos, "os_*.obj"))):
        if int(os.path.basename(f)[3:-4]) in sans: continue
        avant = set(bpy.data.objects)
        bpy.ops.wm.obj_import(filepath=f, forward_axis="Y", up_axis="Z")
        for m in bpy.data.materials:                       # sinon les noms « MI_Factory_Base_01 » sont pris et l'export écrit « .027 »
            if m.name.startswith(("MI_Factory_Base_01", "DecalColor_Masked", "Decal_Normal")) and m not in (C.MAT, C.DECAL, C.DECAL_N): m.name = "JEU_" + m.name
        for o in [q for q in bpy.data.objects if q not in avant]:
            bpy.context.view_layer.objects.active = o; o.select_set(True)
            try: bpy.ops.mesh.customdata_custom_splitnormals_clear()
            except Exception: pass
            o.data.transform(Matrix.Diagonal((1, -1, 1, 1))); o.matrix_world = Matrix.Identity(4)
            bm = bmesh.new(); bm.from_mesh(o.data); bmesh.ops.reverse_faces(bm, faces=bm.faces[:]); bm.to_mesh(o.data); bm.free()
            garde = []
            for i, m in enumerate(o.data.materials):
                n = m.name.removeprefix("JEU_") if m else ""
                if n.startswith(("MI_Locomotive", "MI_Factory_Base")): o.data.materials[i] = C.MAT
                elif n.startswith("DecalColor"): o.data.materials[i] = C.DECAL
                elif matieres and any(n.startswith(k) for k in matieres): o.data.materials[i] = next(v for k, v in matieres.items() if n.startswith(k))
                else: continue
                garde.append(i)
            bm = bmesh.new(); bm.from_mesh(o.data)
            bmesh.ops.delete(bm, geom=[q for q in bm.faces if q.material_index not in garde], context="FACES"); bm.to_mesh(o.data); bm.free()
            if inverser and C.MAT in list(o.data.materials) and o.data.materials[0] is C.MAT: echange_cases(o, [("primaire", "secondaire")])
            faits.append(o)
    return faits


def matieres_train():
    """MI_Train (texture du jeu) et vitre, pour les aperçus."""
    t = bpy.data.materials.new("ApercuTrain"); t.use_nodes = True; nt = t.node_tree; b = nt.nodes["Principled BSDF"]
    x = nt.nodes.new("ShaderNodeTexImage"); x.image = bpy.data.images.load(os.path.join(DOSSIER, "T_TrainEngine_BC.png"))
    nt.links.new(x.outputs["Color"], b.inputs["Base Color"]); b.inputs["Metallic"].default_value = 0.4; b.inputs["Roughness"].default_value = 0.5
    v = bpy.data.materials.new("ApercuVitre"); v.use_nodes = True; b = v.node_tree.nodes["Principled BSDF"]
    b.inputs["Base Color"].default_value = (0.04, 0.07, 0.09, 1); b.inputs["Roughness"].default_value = 0.08
    return {"MI_TrainGlass": v, "MI_Train": t}


# ---------------------------------------------------------------- pièces communes aux quais et à la gare
def collier(x0, x1, y, z0, z1, ep=26, larg=60, cote=1, groupe=None):
    """Collier de bobine en U posé par-dessus une poutre d'axe Y (faces x0/x1, de z0 au dessus z1), avec liseré lumineux."""
    zc = (z0 + z1) / 2
    for s, x in ((-1, x0), (1, x1)):
        box((ep, larg, z1 - z0 + ep), (x + s * ep / 2, y, zc + ep / 2), "primaire", 4, group=groupe)
        box((4, larg * 0.35, z1 - z0 - 20), (x + s * (ep + 1.5), y, zc), "lumiere_vive", 0.5, group=groupe)
        box((ep + 14, larg + 14, 26), (x + s * ep / 2, y, z0 + 13), "acier", 3, group=groupe)
    box((x1 - x0 + 2 * ep, larg, ep), ((x0 + x1) / 2, y, z1 + ep / 2), "primaire", 4, group=groupe)
    box((x1 - x0 - 30, larg * 0.35, 4), ((x0 + x1) / 2, y, z1 + ep + 1.5), "lumiere_vive", 0.5, group=groupe)


def volant(nom, centre, R, vitesse, socle_z):
    """Volant d'inertie à cardan (stockage de l'énergie du quai) : anneau extérieur + anneau intérieur + cœur lumineux.
    Deux anneaux qui tournent sur des axes croisés, posés sur deux montants fixes."""
    x, y, z = centre
    for s in (-1, 1):                                                       # montants et paliers
        box((44, 40, z - socle_z + 24), (x + s * (R + 40), y, (z + socle_z) / 2 + 12), "acier", 4)
        box((60, 64, 20), (x + s * (R + 40), y, socle_z + 10), "primaire", 3)
        cyl(24, 58, (x + s * (R + 36), y, z), "chrome", 1.5, rot=(0, math.pi / 2, 0), verts=20)
    cyl(R * 0.72, 22, (x, y, socle_z + 11), "gris", 3, verts=32)
    cyl(R * 0.6, 6, (x, y, socle_z + 24), "lumiere_vive", 0.5, verts=32)
    ax = (1, 0, 0); g = []
    tore(R, R * 0.09, centre, "secondaire", segs=(40, 10), group=g)
    tore(R, R * 0.035, (x, y, z + R * 0.09), "lumiere_vive", segs=(40, 6), group=g); tore(R, R * 0.035, (x, y, z - R * 0.09), "lumiere_vive", segs=(40, 6), group=g)
    for s in (-1, 1): cyl(12, 20, (x + s * (R + 12), y, z), "chrome", 1, rot=(0, math.pi / 2, 0), verts=14, group=g)
    PM.gyro(nom + "A", g, centre, ax, vitesse)
    r2 = R * 0.74; g = []
    tore(r2, R * 0.08, centre, "chrome", rot=(math.pi / 2, 0, 0), segs=(36, 10), group=g)
    for s in (-1, 1): cyl(9, R - r2 + 4, (x, y + s * (R + r2) / 2, z), "acier", 1, rot=(math.pi / 2, 0, 0), verts=12, group=g)
    sphere(R * 0.34, centre, "lumiere_vive", segs=(20, 10), group=g)
    tore(R * 0.42, R * 0.05, centre, "acier", segs=(28, 8), group=g)
    for k in range(4):
        a = math.pi / 4 + k * math.pi / 2
        poutre((x + R * 0.42 * math.cos(a), y, z + R * 0.42 * math.sin(a)), (x + r2 * math.cos(a), y, z + r2 * math.sin(a)), 9, "acier", 0.5, group=g)
    PM.gyro(nom + "B", g, centre, (0, 1, 0), vitesse * 1.6, parent=nom + "A")


def tour_port(sx, genre):
    """Tour de raccordement au bord du quai (Unreal +Y, côté sx de X) : les 2 raccords en plus, l'un au-dessus de l'autre, à
    x = sx * 670 (bas z 100, haut z 500 ; tuyaux z 175 et 575). genre = 'tapis' ou 'tuyau'."""
    X = sx * 672.0; sens = "In" if sx < 0 else "Out"                        # entrées à gauche, sorties à droite, comme sur le quai du jeu
    Y0, Y1 = -1548.0, -1410.0; yc = (Y0 + Y1) / 2; ZT = 742.0               # Blender : -Y = côté des tapis
    box((222, Y1 - Y0 - 16, ZT - 100), (X, yc, (ZT + 100) / 2 - 6), "gris", 3)                    # noyau
    for s in (-1, 1):                                                       # montants et flancs
        box((24, Y1 - Y0 + 14, ZT - 70), (X + s * 113, yc - 3, (ZT + 70) / 2), "primaire", 5)
        box((3, 60, 420), (X + s * 126, yc + 10, 400), "lumiere_vive" if s == sx else "acier", 0.5)
    box((252, Y1 - Y0 + 22, 44), (X, yc - 3, 392), "acier", 5)                                     # ceinture entre les 2 niveaux
    box((262, Y1 - Y0 + 26, 46), (X, yc - 3, ZT), "primaire", 7)                                   # couronnement
    box((200, 4, 12), (X, Y0 - 18, ZT + 2), "lumiere_vive", 0.5)
    box((262, Y1 - Y0 + 30, 34), (X, yc - 3, 100), "acier", 5)                                     # embase
    decal((220, 26), (X, Y0 - 14.6, 392), HAZARD, "-Y")
    for z in (100, 500) if genre == "tapis" else (175, 575):
        kit(("FactoryBelt_" if genre == "tapis" else "FactoryPipe_") + sens, (sx * 670, -1600, z), -90)
    if genre == "tapis":                                                    # colonne à condensateurs + ventilateur sur le toit
        # Décalé vers le bord : le bâtiment du quai (SM_DockingContainer_01, un maillage à part) avance jusqu'à y = -1425 (tktoma, 25/12)
        yv = -1494.0
        cyl(60, 60, (X, yv, ZT + 50), "secondaire", 4, verts=32); cyl(63, 10, (X, yv, ZT + 40), "lumiere_vive", 0.5, verts=32)
        PM.entonnoir((X, yv), [(ZT + 78, 57), (ZT + 112, 63)], 32, "primaire")
        PM.helice((X, yv, ZT + 104), 52, pales=7, cell="chrome", vitesse=2.2 * sx)
    # liaison avec le bâtiment : gaine et câbles
    xb = sx * 548
    for z in (640, 300): box((abs(X - xb) - 90, 70, 60), ((X - sx * 113 + xb) / 2 + sx * 4, yc + 20, z), "acier", 4)
    # marche-pied éclairé devant les raccords
    box((230, 40, 14), (X, -1662, 7 + 95), "acier", 3)
    PM.col_boite((260, Y1 - Y0 + 20, ZT + 20 - 60), (X, yc, (ZT + 20 + 60) / 2))


def bandes_quai():
    """Bandes lumineuses au bord du quai, le long de la voie (repère de freinage)."""
    for s in (-1, 1):
        for k in range(8):
            box((120, 14, 7), (-700 + 200 * k, s * 566, 98.5), "lumiere_vive", 0.5)
            box((132, 26, 5), (-700 + 200 * k, s * 566, 96.5), "acier", 0.5)


def loco_jeu():
    """Locomotive du jeu en pose de référence, couleurs inversées (le C++ échange les 2 couleurs) : aperçu et icône seulement."""
    return squelette_jeu("sk_loco", inverser=True, matieres=matieres_train())


def prisme(profil_a, profil_b, cell, bevel=0.0, group=None):
    """Volume convexe entre deux contours (listes de points Blender)."""
    bm = bmesh.new()
    for p in list(profil_a) + list(profil_b): bm.verts.new(p)
    r = bmesh.ops.convex_hull(bm, input=bm.verts)
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context="VERTS")
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces); bmesh.ops.dissolve_limit(bm, angle_limit=0.02, verts=bm.verts, edges=bm.edges)
    me = bpy.data.meshes.new("prisme"); bm.to_mesh(me); bm.free(); me.uv_layers.new(name="UVMap")
    o = bpy.data.objects.new("prisme", me); C.sc.collection.objects.link(o)
    bpy.context.view_layer.objects.active = o
    return C.finish(o, cell, bevel, C.body_parts if group is None else group)
