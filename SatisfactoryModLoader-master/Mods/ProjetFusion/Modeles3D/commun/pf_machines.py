"""Outils communs aux machines du Projet Fusion (2026-12-15), par-dessus pf_commun.py.

Repères : Blender +X = Unreal +X, Blender +Y = Unreal -Y (ue2b). Origine au sol, au centre du Blueprint.
Raccords : pièces du kit FICSIT (SF_CommonParts.blend), dont l'origine = position du composant de raccord du Blueprint
(sortie vers +X local, 50 cm du module derrière ce point → la paroi de la machine se met à 25-50 cm derrière).
Les positions viennent de Machines/raccords_bp.json (relevé des Blueprints du PC, outil bpread),
corrigées par machine quand le Blueprint avait un raccord mal placé (voir CORRECTIONS dans chaque script).
Port thermique : son modèle (SM_PortThermique, posé par le code) occupe les 24 cm derrière son point ;
on met une embase sur la paroi, et le point du port à paroi + 24 (table GamePortSpots du C++).
"""
import json, math, os
from mathutils import Vector, Matrix, Euler
import bpy, bmesh
import pf_commun as C
from pf_commun import box, cyl, decal, decal_tri, kit, join, noms_du_jeu, collision_boite, bilan, export, HAZARD, LOGO

ICI = os.path.dirname(os.path.abspath(__file__))
RACCORDS = json.load(open(os.path.join(ICI, "..", "Machines", "raccords_bp.json"), encoding="utf-8"))


def ue2b(p):
    return (p[0], -p[1], p[2])


def normale_ue(yaw):
    a = math.radians(yaw)
    return Vector((round(math.cos(a), 6), round(math.sin(a), 6), 0))


RACCORD_KITS = []      # (objet du kit, type) : pour le contrôle DANS_RACCORD de finir


def raccords(nom, corrections=None, group=None, prise="PowerConnector_Hazard"):
    """Pose les modules du kit sur les raccords du Blueprint. corrections = {nom du composant: dict(pos=[x,y,z], yaw=…)}
    (coordonnées Unreal). Renvoie la liste des raccords utilisés (après corrections)."""
    corrections = corrections or {}
    faits = []
    for r in RACCORDS[nom]["raccords"]:
        if r["nom"] in corrections and corrections[r["nom"]] is None:
            continue                                    # raccord supprimé du Blueprint (ex. entrée du piège, 16/12)
        r = dict(r); r.update(corrections.get(r["nom"], {}))
        if r["type"] == "thermique":
            continue
        loc = ue2b(r["pos"])
        if r["type"] == "tapis":
            o = kit("FactoryBelt_Out" if r["sens"] == "sortie" else "FactoryBelt_In", loc, -r["yaw"], group)
        elif r["type"] == "tuyau":
            o = kit("FactoryPipe_Out" if r["sens"] == "sortie" else "FactoryPipe_In", loc, -r["yaw"], group)
        else:
            # prise : le mât du kit a son dos vers -Y local ; on le tourne pour que +Y local sorte de la paroi
            n = normale_ue(r["yaw"])
            nb = Vector((n.x, -n.y, 0))
            ang = math.degrees(math.atan2(nb.y, nb.x)) - 90
            o = kit(prise, loc, ang, group)
        RACCORD_KITS.append((o, r["type"]))
        faits.append(r)
    return faits


def pieds(demi_x, demi_y, group=None, pas=100.0):
    """Pieds FICSIT (coins + traverses du kit) sur le contour d'un rectangle (demi-tailles en cm)."""
    for sx in (-1, 1):
        for sy in (-1, 1):
            for ang in (0, 90, 180, 270):
                r = Matrix.Rotation(math.radians(ang), 3, "Z")
                a, b = r @ Vector((1, 0, 0)), r @ Vector((0, -1, 0))
                if {(round(a.x), round(a.y)), (round(b.x), round(b.y))} == {(-sx, 0), (0, -sy)}:
                    kit("Foot_Bar_Corner", (sx * demi_x, sy * demi_y, 0), ang, group)
                    break
    for s in (-1, 1):
        nx = max(1, int((2 * demi_x - 100) // pas))
        for i in range(nx):
            t = -demi_x + 75 + (2 * demi_x - 150) * (i + 0.5) / nx
            kit("Foot_Bar_CrossSection", (t, s * demi_y, 0), 0, group)
        ny = max(1, int((2 * demi_y - 100) // pas))
        for i in range(ny):
            t = -demi_y + 75 + (2 * demi_y - 150) * (i + 0.5) / ny
            kit("Foot_Bar_CrossSection", (s * demi_x, t, 0), 90, group)


def dalle(demi_x, demi_y, z0=25.0, h=20.0, group=None, logo=True):
    """Dalle d'acier sur les pieds, bandes « attention » sur les 4 chants, logo FICSIT sur deux faces."""
    box((2 * demi_x - 10, 2 * demi_y - 10, h), (0, 0, z0 + h / 2), "acier", 3, group=group)
    zc = z0 + h / 2
    for s in (-1, 1):
        decal((2 * demi_y - 60, h - 4), (s * (demi_x - 4.4), 0, zc), HAZARD, "+X" if s > 0 else "-X", group)
        decal((2 * demi_x - 60, h - 4), (0, s * (demi_y - 4.4), zc), HAZARD, "+Y" if s > 0 else "-Y", group)
    return z0 + h


def embase_port(spot_ue, yaw_ue, group=None, taille=84):
    """Embase du port thermique : plaque sur la paroi, 24 cm derrière le point du port (même logique que le réservoir)."""
    n = normale_ue(yaw_ue)
    face = Vector(spot_ue) - n * 24
    fb = Vector(ue2b(face)); nb = Vector((n.x, -n.y, 0))
    c = fb - nb * 4
    if abs(nb.x) > 0.5:
        box((8, taille, taille), tuple(c), "acier", 1.5, group=group)
    else:
        box((taille, 8, taille), tuple(c), "acier", 1.5, group=group)
    # plaque « froid » au-dessus
    p = fb + Vector((0, 0, taille / 2 + 30)) - nb * 1
    if abs(nb.x) > 0.5:
        box((4, 44, 40), tuple(p), "primaire", 1.5, group=group)
    else:
        box((44, 4, 40), tuple(p), "primaire", 1.5, group=group)
    nom = "+X" if nb.x > 0.5 else "-X" if nb.x < -0.5 else "+Y" if nb.y > 0.5 else "-Y"
    decal_tri(34, tuple(p + nb * 2.2), "attention", nom, group)


def lumiere(loc_b, rot_deg, group=None):
    return kit("LightCage_Simple", loc_b, rot_deg, group)


ECHELLES = []     # échelles posées par le script → composants BP_LadderComponent à mettre dans le Blueprint


def echelle(x, y, z0, z1, rot_deg, group=None):
    """Échelle (montants + barreaux) de z0 à z1. Le plan de l'échelle fait face à l'axe X local tourné de rot_deg :
    rot 0 = échelle posée contre une paroi ±X, rot 90 = contre une paroi ±Y. Enregistre le composant d'échelle du jeu
    à mettre dans le Blueprint (boîte 80 x 80 cm sur la hauteur, X du composant tourné vers la paroi, comme le jeu)."""
    parts = []
    h = z1 - z0
    for s in (-1, 1):
        parts.append(box((5, 5, h + 60), (0, s * 28, z0 + (h + 60) / 2), "acier", 0.8, group=[]))   # montants qui dépassent (main courante)
    n = int(h // 30)
    for i in range(n):
        parts.append(box((4, 56, 4), (0, 0, z0 + 20 + i * 30), "gris", 0.5, group=[]))
    M = Matrix.Translation((x, y, 0)) @ Matrix.Rotation(math.radians(rot_deg), 4, "Z")
    for o in parts:
        o.matrix_world = M @ o.matrix_world
    (C.body_parts if group is None else group).extend(parts)
    nl = Vector((math.cos(math.radians(rot_deg)), math.sin(math.radians(rot_deg)), 0))
    mur = -nl if nl.dot(Vector((x, y, 0))) > 0 else nl          # vers le centre de la machine = vers la paroi
    yaw_ue = round(math.degrees(math.atan2(-mur.y, mur.x)))
    ECHELLES.append(dict(pos=[round(x), round(-y), round((z0 + z1) / 2)], yaw=yaw_ue, extent=[40, 40, round(h / 2 + 30)],
                         bx=x, by=y, ztop=z1))


def finir(nom_sm, parts, boites, out_dir, vues=None, cible=(0, 0, 200), port=None):
    """Assemble, ajoute les collisions UCX (boites = [(taille, centre)] en Blender), exporte le FBX et fait les rendus.
    port = (point Unreal, yaw) pour poser SM_PortThermique dans l'aperçu."""
    for r in RAMBARDES:
        _rambarde_maintenant(r[0], r[1], r[2], r[3], parts if r[4] is None else r[4])
    RAMBARDES.clear()
    noms_du_jeu()
    bpy.context.view_layer.update()      # positions à jour (sinon une pièce posée en dernier garde sa place d'origine : faux FLOTTANT)
    boites_p = []
    for o in parts:
        if o.type == "MESH" and o.data.vertices:
            pts = [o.matrix_world @ v.co for v in o.data.vertices]
            if min(p.z for p in pts) < -2: print("SOUS LE SOL", o.name, round(min(p.z for p in pts)))
            boites_p.append((o, [min(p[i] for p in pts) for i in range(3)], [max(p[i] for p in pts) for i in range(3)]))
    # pièces qui ne touchent rien (2026-12-15 : « éléments volants ») : boîte englobante isolée, au-dessus du sol
    for o, mn, mx in boites_p:
        if mn[2] < 1:
            continue
        seule = True
        for q, mn2, mx2 in boites_p:
            if q is o:
                continue
            if all(mn[i] - 2 <= mx2[i] and mn2[i] - 2 <= mx[i] for i in range(3)):
                seule = False; break
        if seule:
            print("FLOTTANT", o.name, [round((mn[i] + mx[i]) / 2) for i in range(3)], [round(mx[i] - mn[i]) for i in range(3)])
    # groupes de pièces qui se touchent entre eux mais pas la machine (16/12 : cadre de barres en l'air) :
    # tout doit être relié au sol (dalle, pieds) par une chaîne de pièces en contact
    n = len(boites_p)
    voisins = [[] for _ in range(n)]
    for a in range(n):
        _, mna, mxa = boites_p[a]
        for b in range(a + 1, n):
            _, mnb, mxb = boites_p[b]
            if all(mna[i] - 2 <= mxb[i] and mnb[i] - 2 <= mxa[i] for i in range(3)):
                voisins[a].append(b); voisins[b].append(a)
    relie = [boites_p[a][1][2] < 1 for a in range(n)]
    pile = [a for a in range(n) if relie[a]]
    while pile:
        a = pile.pop()
        for b in voisins[a]:
            if not relie[b]:
                relie[b] = True; pile.append(b)
    vus = set()
    for a in range(n):
        if relie[a] or a in vus or not voisins[a]:
            continue
        groupe, pile = [], [a]; vus.add(a)
        while pile:
            c = pile.pop(); groupe.append(c)
            for b in voisins[c]:
                if b not in vus:
                    vus.add(b); pile.append(b)
        mn = [min(boites_p[c][1][i] for c in groupe) for i in range(3)]
        mx = [max(boites_p[c][2][i] for c in groupe) for i in range(3)]
        print("GROUPE FLOTTANT", len(groupe), "pièces", [round((mn[i] + mx[i]) / 2) for i in range(3)], [round(mx[i] - mn[i]) for i in range(3)],
              [boites_p[c][0].name for c in groupe][:6])
    # pièces dans l'AVANT d'un module de raccord ou d'une prise (2026-12-15 : ventilateur dans l'anneau, prise enfoncée
    # dans un bloc). Contrôle dans le repère du module : sa plaque arrière peut s'appuyer sur la paroi, pas l'avant.
    kits = {id(k): t for k, t in RACCORD_KITS}
    for k, t in RACCORD_KITS:
        inv = k.matrix_world.inverted()
        lv = [v.co for v in k.data.vertices]
        lmn = [min(p[i] for p in lv) + 6 for i in range(3)]; lmx = [max(p[i] for p in lv) - 6 for i in range(3)]
        lmn[2] += 24                                    # le pied peut reposer sur la dalle
        if t == "prise":
            lmn[1] = -20.0                              # mât : dos vers -Y local
        else:
            lmn[0] = -15.0                              # tuyau / tapis : sortie vers +X local, 50 cm de module derrière
        for o, mn, mx in boites_p:
            if id(o) in kits or o.name.startswith(("Foot_", "Decal")):
                continue
            pts = [inv @ (o.matrix_world @ v.co) for v in o.data.vertices]
            pmn = [min(p[i] for p in pts) for i in range(3)]; pmx = [max(p[i] for p in pts) for i in range(3)]
            if all(pmn[i] < lmx[i] and lmn[i] < pmx[i] for i in range(3)):
                print("DANS_RACCORD", k.name, "←", o.name, [round((mn[i] + mx[i]) / 2) for i in range(3)], [round(mx[i] - mn[i]) for i in range(3)])
    RACCORD_KITS.clear()
    corps = join(parts, nom_sm)
    if HELICES or PISTONS or GYROS or BRAS_MAILLAGES or LANCEUR_MAILLAGES:   # pièces animées : un FBX chacune, origine = moyeu / pied de tige
        os.makedirs(os.path.join(out_dir, "anim"), exist_ok=True)
        deja = set()
        for h in HELICES + PISTONS + GYROS + BRAS_MAILLAGES + LANCEUR_MAILLAGES:
            o = h["obj"]
            if h["nom"] in deja:                    # maillage partagé déjà exporté
                continue
            deja.add(h["nom"])
            o.name = o.data.name = "%s_%s" % (nom_sm, h["nom"])
            o.matrix_world = Matrix.Identity(4)
            export([o], os.path.join(out_dir, "anim", o.name + ".fbx"))
            o.matrix_world = h["M"]
            print("HELICE", o.name, h.get("pos"), h.get("axe"))
    for p in PIECES:
        o = p["obj"]; o.name = o.data.name = "%s_%s" % (nom_sm, p["nom"])
        pc = []
        for i, (t, c) in enumerate(p["boites"]):
            b = collision_boite(o.name, t, c); b.name = "UCX_%s_%02d" % (o.name, i); pc.append(b)
        bilan(o)
        export([o] + pc, os.path.join(out_dir, o.name + ".fbx"))
        for b in pc: b.hide_render = True
        print("PIECE", o.name, len(pc), "collision(s)")
    PIECES.clear()
    cols = []
    for i, (t, c) in enumerate(boites):
        b = collision_boite(nom_sm, t, c); b.name = "UCX_%s_%02d" % (nom_sm, i); cols.append(b)
    for o in COLLISIONS:
        o.name = "UCX_%s_%02d" % (nom_sm, len(cols)); cols.append(o)
    COLLISIONS.clear()
    print("COLLISIONS", len(cols))
    bilan(corps)
    export([corps] + cols, os.path.join(out_dir, nom_sm + ".fbx"))
    for b in cols: b.hide_render = True
    if port:
        chemin = os.path.join(ICI, "..", "PortThermique", "SM_PortThermique.fbx")
        if os.path.exists(chemin):
            avant = set(bpy.data.objects)
            bpy.ops.import_scene.fbx(filepath=chemin, axis_forward="-Z", axis_up="Y")
            for o in [q for q in bpy.data.objects if q not in avant]:
                if o.type != "MESH": bpy.data.objects.remove(o, do_unlink=True); continue
                o.rotation_euler = (0, 0, math.radians(-port[1])); o.scale = (1, 1, 1); o.location = ue2b(port[0])
                for i in range(len(o.data.materials)): o.data.materials[i] = C.MAT if i == 0 else C.DECAL
    if vues and not os.environ.get("PF_SANS_RENDU"):          # PF_SANS_RENDU=1 : contrôles seuls (rapide)
        C.rendus(out_dir, vues, target=cible)
    return corps


def demi_cyl(r, longueur, centre_b, cell, axe="X", bevel=1.5, verts=32, group=None):
    """Voûte : cylindre couché (axe X ou Y Blender) dont la moitié basse est cachée dans le bloc qui le porte."""
    rot = (0, math.pi / 2, 0) if axe == "X" else (math.pi / 2, 0, 0)
    return cyl(r, longueur, centre_b, cell, bevel, rot=rot, verts=verts, group=group)


def tore(R, r, centre_b, cell, rot=(0, 0, 0), segs=(48, 16), group=None):
    """Tore (anneau plein) : grand rayon R, petit rayon r, axe Z avant rotation."""
    bpy.ops.mesh.primitive_torus_add(major_radius=R, minor_radius=r, major_segments=segs[0], minor_segments=segs[1],
                                     location=centre_b, rotation=rot)
    o = bpy.context.object
    for p in o.data.polygons: p.use_smooth = True
    return C.finish(o, cell, 0, C.body_parts if group is None else group)


def sphere(r, centre_b, cell, segs=(32, 16), group=None):
    bpy.ops.mesh.primitive_uv_sphere_add(radius=r, location=centre_b, segments=segs[0], ring_count=segs[1])
    o = bpy.context.object
    for p in o.data.polygons: p.use_smooth = True
    return C.finish(o, cell, 0, C.body_parts if group is None else group)


# ---------------------------------------------------------------------------- outils de construction (v2, 2026-12-15)
def poutre(A, B, section, cell, bevel=1.0, group=None):
    """Poutre de section carrée entre deux points Blender."""
    A, B = Vector(A), Vector(B); d = B - A
    rot = Vector((0, 0, 1)).rotation_difference(d.normalized()).to_euler()
    return box((section, section, d.length), tuple((A + B) / 2), cell, bevel, rot=rot, group=group)


def tube(A, B, r, cell, verts=16, bevel=0.5, group=None):
    """Tuyau droit entre deux points Blender."""
    A, B = Vector(A), Vector(B); d = B - A
    rot = Vector((0, 0, 1)).rotation_difference(d.normalized()).to_euler()
    return cyl(r, d.length, tuple((A + B) / 2), cell, bevel, rot=rot, verts=verts, group=group)


def coude(P, d1, d2, r, cell, rb=None, verts=16, pas=10, brides=True, group=None):
    """Coude cintré au point P (Blender) entre la direction d'arrivée d1 et celle de départ d2.
    rb = rayon de cintrage (défaut 1,5 × r). Renvoie le recul t (le tuyau droit s'arrête à t du point P)."""
    P, d1, d2 = Vector(P), Vector(d1).normalized(), Vector(d2).normalized()
    th = d1.angle(d2)
    if th < 1e-3:
        return 0.0
    rb = rb or 1.5 * r
    t = rb * math.tan(th / 2)
    w = d1.cross(d2).normalized()                            # axe du cintrage
    S = P - d1 * t
    n = (d2 - d1 * d1.dot(d2)).normalized()
    Cc = S + n * rb                                          # centre du cintrage
    u0 = (S - Cc).normalized()
    bm = bmesh.new(); anneaux = []
    m = max(3, int(math.degrees(th) / pas))
    for i in range(m + 1):
        R = Matrix.Rotation(th * i / m, 3, w)
        c = Cc + R @ (S - Cc); u = R @ u0
        anneaux.append([bm.verts.new(c + r * (math.cos(2 * math.pi * k / verts) * u + math.sin(2 * math.pi * k / verts) * w)) for k in range(verts)])
    for a, b in zip(anneaux[:-1], anneaux[1:]):
        for k in range(verts):
            bm.faces.new((a[k], a[(k + 1) % verts], b[(k + 1) % verts], b[k]))
    bm.normal_update()                                       # (sans ça, f.normal est nul et rien n'est retourné)
    for f in bm.faces:                                       # normales vers l'extérieur du tuyau (Unreal n'affiche qu'une face)
        ctr = f.calc_center_median(); i = min(range(len(anneaux)), key=lambda j: (anneaux[j][0].co - ctr).length)
        axe_c = sum((v.co for v in anneaux[i]), Vector()) / verts
        if f.normal.dot(ctr - axe_c) < 0: f.normal_flip()
    me = bpy.data.meshes.new("Coude"); bm.to_mesh(me); bm.free(); me.uv_layers.new(name="UVMap")
    o = bpy.data.objects.new("Coude", me); C.sc.collection.objects.link(o)
    for p in me.polygons: p.use_smooth = True
    C.finish(o, cell, 0, C.body_parts if group is None else group)
    if brides:                                               # brides boulonnées aux deux bouts du coude
        for Q, d in ((S, d1), (P + d2 * t, d2)):
            tube(Q - d * 4, Q + d * 4, r * 1.22, "acier", verts, group=group)
    return t


def tuyauterie(points, r, cell, coudes="cintre", verts=16, group=None, rb=None):
    """Tuyau qui suit une polyligne (points Blender). coudes=True : sphère à chaque coude ;
    coudes="cintre" : vrais coudes cintrés avec brides (rayon rb, défaut 1,5 × r) ; False : rien."""
    if coudes == "cintre":
        pts = [Vector(p) for p in points]
        reculs = [0.0] * len(pts)
        boules = []
        for i in range(1, len(pts) - 1):
            d1, d2 = pts[i] - pts[i - 1], pts[i + 1] - pts[i]
            th = d1.angle(d2) if d1.length > 1e-3 and d2.length > 1e-3 else 0.0
            if th < 1e-3:
                continue
            # recul possible : toute la longueur côté bout, la moitié côté autre coude
            dispo = min(d1.length * (1.0 if i == 1 else 0.5), d2.length * (1.0 if i == len(pts) - 2 else 0.5))
            r_c = min(rb or 1.5 * r, dispo / math.tan(th / 2))
            if r_c < 0.6 * r:                                       # trop serré pour un coude : boule (comme avant)
                boules.append(pts[i]); continue
            reculs[i] = coude(pts[i], d1, d2, r, cell, rb=r_c, verts=verts, group=group)
        for p in boules:
            sphere(r * 1.05, tuple(p), cell, segs=(verts, max(6, verts // 2)), group=group)
        for i in range(len(pts) - 1):
            A, B = pts[i], pts[i + 1]; d = (B - A).normalized()
            A2, B2 = A + d * reculs[i], B - d * reculs[i + 1]
            if (B2 - A2).dot(d) > 1:
                tube(tuple(A2), tuple(B2), r, cell, verts, group=group)
        return
    for a, b in zip(points[:-1], points[1:]):
        tube(a, b, r, cell, verts, group=group)
    if coudes:
        for p in points[1:-1]:
            sphere(r * 1.05, tuple(p), cell, segs=(verts, max(6, verts // 2)), group=group)


RAMBARDES = []    # garde-corps construits à la fin (finir) pour laisser une ouverture en haut de chaque échelle


def rambarde(points, h=100, cell="primaire", pas=100, group=None):
    """Garde-corps le long d'une polyligne (points Blender, z = plancher) : poteaux, main courante, lisse.
    Construit dans finir() : une ouverture de 1 m est laissée là où une échelle arrive."""
    RAMBARDES.append((points, h, cell, pas, group))


def _rambarde_maintenant(points, h, cell, pas, group):
    hauts = [(Vector((e["bx"], e["by"], 0)), e["ztop"]) for e in ECHELLES]
    for a, b in zip(points[:-1], points[1:]):
        A, B = Vector(a), Vector(b); L = (B - A).length
        if L < 1: continue
        coupes = []
        for P, ztop in hauts:
            if abs(ztop - A.z) > 60: continue
            d = Vector((B.x - A.x, B.y - A.y, 0)); t = (P - Vector((A.x, A.y, 0))).dot(d) / (L * L)
            proche = Vector((A.x, A.y, 0)) + d * t
            if 0 <= t <= 1 and (proche - P).length < 90:
                coupes.append((t - 50 / L, t + 50 / L))
        morceaux, t0 = [], 0.0
        for c0, c1 in sorted(coupes):
            if c0 > t0: morceaux.append((t0, c0))
            t0 = max(t0, c1)
        if t0 < 1: morceaux.append((t0, 1.0))
        for u0, u1 in morceaux:
            P0, P1 = A + (B - A) * u0, A + (B - A) * u1
            l = (P1 - P0).length
            if l < 5: continue
            n = max(1, int(l // pas))
            for i in range(n + 1):
                p = P0 + (P1 - P0) * (i / n)
                box((5, 5, h), (p.x, p.y, p.z + h / 2), cell, 0.5, group=group)
            for z in (h, h * 0.5):
                poutre(P0 + Vector((0, 0, z)), P1 + Vector((0, 0, z)), 4, cell, 0.3, group=group)
            d = P1 - P0                                     # collision : le joueur ne passe pas par-dessus
            col_boite((l + 4, 8, h + 10), ((P0.x + P1.x) / 2, (P0.y + P1.y) / 2, P0.z + (h + 10) / 2), math.atan2(d.y, d.x))


def passerelle(x0, y0, x1, y1, z, cotes="NSEW", group=None):
    """Plancher de passerelle (acier) + garde-corps sur les côtés demandés (N = +Y, S = -Y, E = +X, W = -X Blender)."""
    box((abs(x1 - x0), abs(y1 - y0), 8), ((x0 + x1) / 2, (y0 + y1) / 2, z - 4), "acier", 1, group=group)
    xa, xb, ya, yb = min(x0, x1), max(x0, x1), min(y0, y1), max(y0, y1)
    if "N" in cotes: rambarde([(xa, yb - 3, z), (xb, yb - 3, z)], group=group)
    if "S" in cotes: rambarde([(xa, ya + 3, z), (xb, ya + 3, z)], group=group)
    if "E" in cotes: rambarde([(xb - 3, ya, z), (xb - 3, yb, z)], group=group)
    if "W" in cotes: rambarde([(xa + 3, ya, z), (xa + 3, yb, z)], group=group)


def isolateur(loc, n=6, r=22, pas=14, cell="plastique", group=None):
    """Isolateur haute tension : pile de disques + tige chromée."""
    x, y, z = loc
    cyl(6, n * pas + 20, (x, y, z + (n * pas + 20) / 2), "chrome", 0.3, verts=10, group=group)
    for i in range(n):
        cyl(r, 5, (x, y, z + 10 + i * pas), cell, 0.8, verts=16, group=group)


HELICES = []      # hélices animées : maillages à part (SM_<Nom>_Helice<k>), tournées par le C++ quand la machine produit
EFFETS = []       # effets du jeu (fumée, vapeur, flamme) allumés par le C++ quand la machine produit


def b2ue(p):
    return [round(p[0]), round(-p[1]), round(p[2])]


def helice(loc, r, pales=6, cell="gris", axe="Z", group=None, anime=True, vitesse=1.0):
    """Hélice de ventilateur (moyeu + pales inclinées), axe Z, X ou Y (Blender).
    anime=True (défaut, 2026-12-15 « ventilateurs animés quand la machine marche ») : l'hélice n'est PAS fondue dans le corps,
    elle est exportée seule (origine = moyeu, axe = Z local) dans <sortie>/anim/SM_<Nom>_Helice<k>.fbx ; la fiche donne sa
    place et son axe (Unreal) au C++ (table PFMachineFxTable.inl). vitesse = tours par seconde à 100 %."""
    g = [] if anime else (C.body_parts if group is None else group)
    parts = [cyl(r * 0.18, r * 0.25, (0, 0, 0), "chrome", 1, verts=16, group=g)]
    for k in range(pales):
        a = 2 * math.pi * k / pales
        parts.append(box((r * 0.8, r * 0.28, 3), (r * 0.5 * math.cos(a), r * 0.5 * math.sin(a), 0), cell, 0.5, rot=(0.35, 0, a), group=g))
    return rotor(parts, loc, axe, vitesse, anime)


def rotor(parts, loc, axe="Z", vitesse=1.0, anime=True):
    """Pièce tournante quelconque (2026-12-16, cylindre du piège magnétique) : parts construites autour de l'origine avec
    group=[], axe de rotation = Z local ; posée en loc, axe Z/X/Y Blender. Exportée comme une hélice (anim/SM_<Nom>_Helice<k>)."""
    rot0 = (0, 0, 0) if axe == "Z" else ((0, math.pi / 2, 0) if axe == "X" else (math.pi / 2, 0, 0))
    bpy.context.view_layer.update()
    M = Matrix.Translation(loc) @ Euler(rot0).to_matrix().to_4x4()
    if anime:
        # le maillage joint garde l'origine de la 1re pièce : on applique sa transformation (sinon toute la pièce est
        # décalée de la position de la 1re pièce ; 16/12 : convoyeur de la chambre d'irradiation à 5,85 m de sa place)
        o = _fige(join(parts, "Helice%d" % (len(HELICES) + 1)))
        bpy.context.view_layer.update()
        axe_b = Euler(rot0).to_matrix() @ Vector((0, 0, 1))
        HELICES.append(dict(obj=o, M=M, nom=o.name, pos=b2ue(loc), axe=[round(axe_b.x, 3), round(-axe_b.y, 3), round(axe_b.z, 3)],
                            vitesse=vitesse))
        o.matrix_world = M
        return o
    for o in parts:
        o.matrix_world = M @ o.matrix_world
        if not any(o is q for q in C.body_parts):
            C.body_parts.append(o)


GYROS = []        # pièces tournantes imbriquées (cardan de l'accumulateur, 16/12) : anim/SM_<Nom>_<nom>, origine = centre


def _fige(o):
    """Applique la transformation de l'objet à son maillage (objet à l'identité)."""
    o.data.transform(o.matrix_world)
    o.matrix_world = Matrix.Identity(4)
    return o


def gyro(nom, parts, centre, axe, vitesse, parent=None):
    """Pièce qui tourne autour de `axe` (Blender) passant par `centre`, jusqu'à `vitesse` tr/s (2026-12-16, cardan de
    l'accumulateur). parts construites avec group=[] dans le repère de la machine. parent = nom d'un autre gyro déclaré
    avant : l'enfant est accroché au parent et tourne en plus de lui (cardan imbriqué). Exporté seul dans
    anim/SM_<Nom>_<nom>.fbx, origine = centre, axes de la machine. Au repos (angles multiples de 360°) = modèle d'origine."""
    o = _fige(join(parts, nom))
    o.data.transform(Matrix.Translation(-Vector(centre)))
    M = Matrix.Translation(centre)
    o.matrix_world = M
    ax = Vector(axe).normalized()
    GYROS.append(dict(obj=o, M=M, nom=nom, pos=b2ue(centre), axe=[round(ax.x, 4), round(-ax.y, 4), round(ax.z, 4)],
                      vitesse=vitesse, parent=parent))
    return o


BRAS = []         # tiges télescopiques (accumulateur, 16/12) : fourreau + coulisse partagés, une entrée par tige
BRAS_MAILLAGES = []


def bras(base, bout, r_fourreau=7.0, l_fourreau=120.0, r_tige=5.0, debut_tige=100.0, r_bout=18.0, retrait=93.0, haut=84.0):
    """Tige de décharge télescopique : un fourreau pivote sur `base` (charnière), la coulisse (tige + globe lumineux au bout)
    glisse dedans. Repos = modèle (fourreau orienté vers `bout`, coulisse sortie, globe en `bout`). Le C++ rentre la coulisse
    de `retrait` cm puis redresse le fourreau jusqu'à `haut` degrés au-dessus de l'horizontale (dans son plan vertical),
    quand la machine démarre, et l'inverse à l'arrêt.
    Maillages partagés anim/SM_<Nom>_TigeFourreau et anim/SM_<Nom>_TigeCoulisse (axe = +X local, origine = charnière)."""
    d = Vector(bout) - Vector(base)
    L = d.length
    if not BRAS_MAILLAGES:
        g = []
        cyl(r_fourreau, l_fourreau, (l_fourreau / 2, 0, 0), "acier", 1, rot=(0, math.pi / 2, 0), verts=12, group=g)
        cyl(r_fourreau + 3, 10, (l_fourreau - 5, 0, 0), "chrome", 0.5, rot=(0, math.pi / 2, 0), verts=12, group=g)   # bague
        f = _fige(join(g, "TigeFourreau"))
        g = []
        cyl(r_tige, L - debut_tige, ((L + debut_tige) / 2, 0, 0), "chrome", 0.5, rot=(0, math.pi / 2, 0), verts=10, group=g)
        sphere(r_bout, (L, 0, 0), "lumiere", segs=(12, 6), group=g)
        c = _fige(join(g, "TigeCoulisse"))
        for o in (f, c):
            o.hide_render = True
            BRAS_MAILLAGES.append(dict(obj=o, M=Matrix.Identity(4), nom=o.name))
    # copies visibles pour les rendus (pas exportées dans le corps)
    rot = Vector((1, 0, 0)).rotation_difference(d.normalized()).to_matrix().to_4x4()
    for m in BRAS_MAILLAGES:
        o = m["obj"].copy(); bpy.context.scene.collection.objects.link(o)
        o.hide_render = False
        o.matrix_world = Matrix.Translation(base) @ rot
    du = d.normalized()
    BRAS.append(dict(pos=b2ue(base), dir=[round(du.x, 4), round(-du.y, 4), round(du.z, 4)], retrait=retrait, haut=haut))


LANCEUR = {}      # lanceur de la catapulte orbitale (17/12) : capsule, parachute, voyants, volets de l'iris (voir genere_fx)
LANCEUR_MAILLAGES = []
CHENILLARD = {}   # (17/12) vague de lumière qui fait le tour d'une machine quand elle produit : lumieres = [dict(mesh, pos, yaw,
                  # angle, couleur, base)], vitesse (tours/s), queue (degrés) ; maillages faits avec maillage_anime


def maillage_anime(nom, parts, copies=()):
    """Maillage à part animé par le C++ (anim/SM_<Nom>_<nom>.fbx), parts construites avec group=[] autour de leur origine ;
    copies = matrices Blender où en poser une copie visible pour les rendus (pas dans le corps)."""
    o = _fige(join(parts, nom))
    o.hide_render = True
    LANCEUR_MAILLAGES.append(dict(obj=o, M=Matrix.Identity(4), nom=nom))
    for M in copies:
        c = o.copy(); bpy.context.scene.collection.objects.link(c)
        c.hide_render = False; c.matrix_world = M
    return o


def plaque(points, z0, ep, cell, group=None):
    """Plaque plane d'épaisseur ep (polygone convexe [(x, y)], sens trigonométrique), de z0 à z0 + ep."""
    bm = bmesh.new()
    bas = [bm.verts.new((x, y, z0)) for x, y in points]
    haut = [bm.verts.new((x, y, z0 + ep)) for x, y in points]
    bm.faces.new(list(reversed(bas))); bm.faces.new(haut)
    n = len(points)
    for i in range(n):
        j = (i + 1) % n
        bm.faces.new((bas[i], bas[j], haut[j], haut[i]))
    bm.normal_update()
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new("Plaque"); bm.to_mesh(me); bm.free(); me.uv_layers.new(name="UVMap")
    o = bpy.data.objects.new("Plaque", me); bpy.context.scene.collection.objects.link(o)
    return C.finish(o, cell, 0, C.body_parts if group is None else group)


def vitre(taille, centre, rot=(0, 0, 0), group=None):
    """Vitre (2026-12-16, chambre d'irradiation) : plaque dans un emplacement de matériau à part nommé « Verre »
    (dans Unreal : le verre des bâtiments du jeu, MI_GlassBuilding, comme l'encodeur quantique). Rien derrière n'est
    accessible : la collision de la machine reste pleine."""
    o = box(taille, centre, "gris", 0, rot=rot, group=group)
    v = bpy.data.materials.get("Verre")
    if v is None:
        v = bpy.data.materials.new("Verre"); v.use_nodes = True
        b = v.node_tree.nodes["Principled BSDF"]
        b.inputs["Base Color"].default_value = (0.82, 0.9, 0.86, 1)
        b.inputs["Roughness"].default_value = 0.04
        for n in ("Transmission Weight", "Transmission"):
            if n in b.inputs: b.inputs[n].default_value = 1.0; break
    o.data.materials.clear(); o.data.materials.append(v)
    return o


PIECES = []       # maillages à part posés par le C++ (ex. liaison piège ↔ accumulateur) : SM_<Nom>_<nom>.fbx, repère de la machine


def piece_a_part(nom, parts, boites=()):
    """parts construites avec group=[] dans le repère de la machine ; boites = [(taille, centre)] Blender → collisions UCX."""
    o = join(parts, nom)
    PIECES.append(dict(obj=o, nom=nom, boites=list(boites)))
    return o


PISTONS = []      # pistons animés : maillages à part (SM_<Nom>_Piston<k>), montent et descendent quand la machine produit


def piston(loc, course=25.0, freq=1.5, phase=0.0, r=8.0, cell="chrome"):
    """Tige de piston + traverse qui sortent d'un cylindre (2026-12-15, « animation de pompage de l'air »).
    loc = point bas de la tige au repos (Blender), elle monte de `course` cm, `freq` coups par seconde à 100 %,
    `phase` en tours (0 à 1) pour décaler les pistons entre eux. Exportée seule (anim/SM_<Nom>_Piston<k>.fbx)."""
    g = []
    cyl(r, 50, (0, 0, 25), cell, 0.5, verts=12, group=g)
    box((r * 4.5, r * 2, 10), (0, 0, 50), "acier", 1, group=g)
    cyl(r * 0.7, r * 2.2 + 2, (0, 0, 50), "chrome", 0.3, rot=(math.pi / 2, 0, 0), verts=10, group=g)
    bpy.context.view_layer.update()
    o = join(g, "Piston_tmp%d" % (len(PISTONS) + 1))
    o.matrix_world = Matrix.Identity(4)
    M = Matrix.Translation(loc)
    # un seul maillage (SM_<Nom>_Piston) partagé par tous les pistons de la machine
    PISTONS.append(dict(obj=o, M=M, nom="Piston", pos=b2ue(loc), axe=[0.0, 0.0, 1.0], course=course, freq=freq, phase=phase))
    o.matrix_world = M
    return o


def effet(genre, loc, axe=(0, 0, 1), echelle=1.0):
    """Effet du jeu posé en loc (Blender), orienté selon axe (Blender) : 'vapeur_tour', 'vapeur', 'fumee', 'flamme',
    'fumee_torchere', 'brume_froide', 'vapeur_geo' ; arc électrique : voir arc() (correspondance avec les effets du jeu dans PFMachineFx.cpp). Rien n'est dessiné dans le modèle."""
    EFFETS.append(dict(genre=genre, pos=b2ue(loc), axe=[axe[0], -axe[1], axe[2]], echelle=echelle))


def arc(a, b, echelle=1.0, alim=False, genre=None):
    """Arc électrique du jeu (électricité de l'accélérateur de particules) entre deux points Blender, allumé par le C++
    quand la machine produit. Dans la fiche : genre 'arc', pos = départ, axe = vecteur départ → arrivée (Unreal, en cm)."""
    A, B = b2ue(a), b2ue(b)
    # alim=True (genre « arc_alim », 16/12) : allumé dès que la machine est branchée, même sans produire
    # genre="arc_charge" (17/12, catapulte) : allumé par le lanceur pendant la charge
    EFFETS.append(dict(genre=genre or ("arc_alim" if alim else "arc"), pos=A, axe=[B[0] - A[0], B[1] - A[1], B[2] - A[2]], echelle=echelle))


def entonnoir(centre, profil, cotes, cell, cell_int="caoutchouc", ep=4.0, fond=True, group=None):
    """Trémie / jupe ouverte d'axe Z (2026-12-15, capture de tktoma : on voyait à travers la trémie du refroidisseur).
    Une surface de révolution n'a qu'une face : vue de l'intérieur elle disparaît. Ici : paroi extérieure, paroi intérieure
    (ep cm plus près de l'axe, couleur sombre), lèvre plate en haut et, si fond, un fond sombre + une grille en bas.
    profil = [(z, rayon), ...] de bas en haut, centre = (x, y) Blender."""
    g = C.body_parts if group is None else group
    x, y = centre
    C.lathe(profil, cotes, cell, g, lisse=False, axe="Z").location = (x, y, 0)
    inter = [(z, max(r - ep, 0.5)) for z, r in reversed(profil)]
    C.lathe(inter, cotes, cell_int, g, lisse=False, interieur=True, axe="Z").location = (x, y, 0)
    zt, rt = profil[-1]
    C.lathe([(zt, rt), (zt, max(rt - ep, 0.5))], cotes, cell, g, lisse=False, axe="Z").location = (x, y, 0)
    if fond:
        z0, r0 = profil[0]
        cyl(r0 - ep + 0.5, 3, (x, y, z0 + 2), cell_int, 0, verts=cotes, group=g)
        for k in range(-2, 3):
            box((6, 2 * (r0 - ep) * (1 - (k / 3) ** 2) ** 0.5, 4), (x + k * (r0 - ep) / 3, y, z0 + 6), "acier", 0.3, group=g)


def grille(centre, larg, haut, normal, n=8, cell="gris", group=None):
    """Grille à lames horizontales sur une face (normal '+X', '-X', '+Y', '-Y'), creux sombre derrière."""
    x, y, z = centre
    ax = normal[1]; s = 1 if normal[0] == "+" else -1
    if ax == "X":
        box((6, larg, haut), (x - s * 3, y, z), "caoutchouc", 0.5, group=group)
        for i in range(n):
            box((5, larg, haut / n * 0.45), (x + s * 1, y, z - haut / 2 + (i + 0.5) * haut / n), cell, 0.3, rot=(0, s * 0.5, 0), group=group)
    else:
        box((larg, 6, haut), (x, y - s * 3, z), "caoutchouc", 0.5, group=group)
        for i in range(n):
            box((larg, 5, haut / n * 0.45), (x, y + s * 1, z - haut / 2 + (i + 0.5) * haut / n), cell, 0.3, rot=(-s * 0.5, 0, 0), group=group)


def fiche_bp(out_dir, nom, garder, supprimer, corrections, clearance, port=None):
    """Écrit Machines/<Nom>/<Nom>_bp.json : ce que tktoma règle dans le Blueprint (positions Unreal)."""
    data = dict(nom=nom, garder=garder, supprimer=supprimer, clearance=clearance, port=port,
                raccords={k: v for k, v in corrections.items()},
                echelles=[{k: e[k] for k in ("pos", "yaw", "extent")} for e in ECHELLES],
                animations=dict(helices=[dict(mesh="SM_%s_%s" % (nom, h["nom"]), pos=h["pos"], axe=h["axe"], vitesse=h["vitesse"])
                                         for h in HELICES],
                                pistons=[dict(mesh="SM_%s_%s" % (nom, p["nom"]), pos=p["pos"], axe=p["axe"], course=p["course"],
                                              freq=p["freq"], phase=p["phase"]) for p in PISTONS],
                                effets=list(EFFETS),
                                gyros=[dict(mesh="SM_%s_%s" % (nom, g["nom"]), parent=g["parent"], pos=g["pos"], axe=g["axe"],
                                            vitesse=g["vitesse"]) for g in GYROS],
                                bras=[dict(fourreau="SM_%s_TigeFourreau" % nom, coulisse="SM_%s_TigeCoulisse" % nom, pos=b["pos"],
                                           dir=b["dir"], retrait=b["retrait"], haut=b["haut"]) for b in BRAS],
                                **(dict(lanceur=LANCEUR) if LANCEUR else {}),
                                **(dict(chenillard=CHENILLARD) if CHENILLARD else {})))
    json.dump(data, open(os.path.join(out_dir, nom + "_bp.json"), "w", encoding="utf-8"), ensure_ascii=False, indent=1)


COLLISIONS = []   # collisions convexes en plus des boîtes de finir (plateformes, garde-corps, coques) -> UCX du FBX


def col_convexe(points):
    """Collision convexe = enveloppe convexe des points (Blender, cm). Ajoutée aux UCX du FBX par finir."""
    import bmesh
    me = bpy.data.meshes.new("col"); bm = bmesh.new()
    for p in points:
        bm.verts.new(p)
    bmesh.ops.convex_hull(bm, input=bm.verts)
    bm.to_mesh(me); bm.free()
    o = bpy.data.objects.new("col", me); bpy.context.scene.collection.objects.link(o)
    o.display_type = "WIRE"; o.hide_render = True
    COLLISIONS.append(o)
    return o


def col_boite(taille, centre, rot_z=0.0):
    """Boîte de collision tournée de rot_z (radians) autour de Z."""
    hx, hy, hz = taille[0] / 2, taille[1] / 2, taille[2] / 2
    c, s_ = math.cos(rot_z), math.sin(rot_z)
    return col_convexe([(centre[0] + x * c - y * s_, centre[1] + x * s_ + y * c, centre[2] + z)
                        for x in (-hx, hx) for y in (-hy, hy) for z in (-hz, hz)])


def col_tronc(cx, cy, z0, r0, z1, r1, cotes=16):
    """Tronc de cône plein (coque, fût) entre z0 et z1."""
    return col_convexe([(cx + r * math.cos(2 * math.pi * k / cotes), cy + r * math.sin(2 * math.pi * k / cotes), z)
                        for z, r in ((z0, r0), (z1, r1)) for k in range(cotes)])


def _dans(p, trappes, marge=0.0):
    return any(x0 - marge <= p[0] <= x1 + marge and y0 - marge <= p[1] <= y1 + marge for (x0, x1), (y0, y1) in trappes)


def plateforme_ronde(cx, cy, z, r_in, r_out, ep, cell, trappes=(), cotes=48, group=None):
    """Plancher circulaire (couronne) dont le DESSUS est à z, percé de trappes rectangulaires (2026-12-15 : l'échelle
    de la cheminée était bloquée par les plateformes). trappes = [((x0, x1), (y0, y1))] en Blender."""
    g = C.body_parts if group is None else group
    sol = cyl(r_out, ep, (cx, cy, z - ep / 2), cell, 0, verts=cotes, group=[])
    coupes = [cyl(r_in, ep + 20, (cx, cy, z - ep / 2), cell, 0, verts=cotes, group=[])]
    for (x0, x1), (y0, y1) in trappes:
        coupes.append(box((x1 - x0, y1 - y0, ep + 20), ((x0 + x1) / 2, (y0 + y1) / 2, z - ep / 2), cell, 0, group=[]))
    bpy.context.view_layer.objects.active = sol
    for c in coupes:
        m = sol.modifiers.new("Trou", "BOOLEAN"); m.operation = "DIFFERENCE"; m.object = c; m.solver = "EXACT"
        bpy.ops.object.modifier_apply(modifier=m.name)
    for c in coupes:
        bpy.data.objects.remove(c, do_unlink=True)
    C.uv_into_cell(sol, cell)
    g.append(sol)
    # collision praticable : secteurs convexes, sauf ceux qui touchent une trappe
    n = 32
    for k in range(n):
        a0, a1 = 2 * math.pi * k / n, 2 * math.pi * (k + 1) / n
        coins = [(cx + r * math.cos(a), cy + r * math.sin(a)) for r in (r_in, r_out) for a in (a0, a1)]
        milieu = (cx + (r_in + r_out) / 2 * math.cos((a0 + a1) / 2), cy + (r_in + r_out) / 2 * math.sin((a0 + a1) / 2))
        if any(_dans(c, trappes) for c in coins + [milieu]):
            continue
        col_convexe([(x, y, z_) for x, y in coins for z_ in (z - ep, z)])
    return sol


def anneau_z(cx, cy, z, longueur, r_in, r_out, cotes, cell, group=None):
    """Anneau creux d'axe vertical centré en (cx, cy, z)."""
    g = C.body_parts if group is None else group
    n = len(g)
    C.anneau(z, longueur, r_in, r_out, cotes, cell, g, axe="Z")
    for o in g[n:]:
        o.location = (cx, cy, 0)
