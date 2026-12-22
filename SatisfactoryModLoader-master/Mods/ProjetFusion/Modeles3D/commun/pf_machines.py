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
import pf_commun as C, pf_allege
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
    if C.SEUIL > 0:
        for _ in range(5):                               # trois pièces au même endroit : plusieurs tours
            if not pf_allege.anti_scintille([o for o in parts if o.type == "MESH"])[0]: break
    corps = join(parts, nom_sm)
    if C.SEUIL > 0: pf_allege.retire_cachees(corps)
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
            if C.SEUIL > 0: pf_allege.retire_cachees(o)
            export([o], os.path.join(out_dir, "anim", o.name + ".fbx"))
            o.matrix_world = h["M"]
            print("HELICE", o.name, h.get("pos"), h.get("axe"))
    for p in PIECES:
        o = p["obj"]; o.name = o.data.name = "%s_%s" % (nom_sm, p["nom"])
        pc = []
        for i, (t, c) in enumerate(p["boites"]):
            b = collision_boite(o.name, t, c); b.name = "UCX_%s_%02d" % (o.name, i); pc.append(b)
        if C.SEUIL > 0: pf_allege.retire_cachees(o)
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
    if C.SEUIL > 0: segs = (C.cotes_utiles(R + r, segs[0]), C.cotes_utiles(r, segs[1], 0.3) if segs[1] > 6 else segs[1])
    bpy.ops.mesh.primitive_torus_add(major_radius=R, minor_radius=r, major_segments=segs[0], minor_segments=segs[1],
                                     location=centre_b, rotation=rot)
    o = bpy.context.object
    for p in o.data.polygons: p.use_smooth = True
    return C.finish(o, cell, 0, C.body_parts if group is None else group)


def sphere(r, centre_b, cell, segs=(32, 16), group=None):
    if C.SEUIL > 0: n_ = C.cotes_utiles(r, segs[0]); segs = (n_, min(segs[1], max(5, n_ // 2)))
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
    if C.SEUIL > 0: verts = C.cotes_utiles(r, verts); pas = max(pas, 15)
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


# ---------------------------------------------------------------------------- socle technique ouvert (2026-12-22, revue)
def _repere_face(face, dx, dy):
    """Face « +X », « -X », « +Y », « -Y » (Blender) → (u le long de la face, n vers l'extérieur, demi-longueur, distance du centre)."""
    s = 1 if face[0] == "+" else -1
    return (Vector((0, 1, 0)), Vector((s, 0, 0)), dy, dx) if face[1] == "X" else (Vector((1, 0, 0)), Vector((0, s, 0)), dx, dy)


def socle_ouvert(dx, dy, z0, z1, rac=None, port=None, retrait=80.0, pas=260.0, graine=1, libres=(), pleins=(), group=None, themes=None):
    """Remplace le « bloc orange uni » : même encombrement (donc mêmes collisions, raccords, échelles et toit), mais un étage
    technique ouvert. Châssis d'acier (poteaux, longerons, liseré orange), noyau en retrait, et dans chaque travée quelque chose
    à voir : tuyaux à brides et vannes, armoires électriques à voyants, réservoirs, faisceaux de câbles, grilles, contreventements,
    trappes orange. Chaque raccord et le port thermique gardent un panneau plein à la paroi.
    rac / port : comme dans le script de la machine (Unreal). libres = [(face, u0, u1)] : travées laissées vides ;
    pleins = [(face, u, largeur)] : panneaux pleins en plus (échelles, prises)."""
    import random
    rnd = random.Random(graine); H = z1 - z0; zc = (z0 + z1) / 2; k = lambda *a, **q: box(*a, group=group, **q)
    k((2 * (dx - retrait), 2 * (dy - retrait), H), (0, 0, zc), "acier", 0)
    # longerons bas et haut, liseré orange, poteaux d'angle
    for s in (-1, 1):
        for z, h, c, ep in ((z0 + 11, 22, "acier", 34), (z1 - 17, 34, "primaire", 30), (z1 - 40, 10, "acier", 38)):
            k((2 * dx - 60, ep, h), (0, s * (dy - ep / 2), z), c, 1.5); k((ep, 2 * dy - 60, h), (s * (dx - ep / 2), 0, z), c, 1.5)
        for t in (-1, 1):
            k((44, 44, H + 4), (s * (dx - 20), t * (dy - 20), zc), "acier", 3)
            k((50, 50, 26), (s * (dx - 20), t * (dy - 20), z0 + H * 0.5), "primaire", 2)
    # panneaux pleins derrière les raccords, par face : [(u, demi-largeur, hauteur)]
    pan = {f: [] for f in ("+X", "-X", "+Y", "-Y")}
    def face_de(yaw):
        n = normale_ue(yaw); nb = (n.x, -n.y)
        return "+X" if nb[0] > .5 else "-X" if nb[0] < -.5 else "+Y" if nb[1] > .5 else "-Y"
    for nom, r in (rac or {}).items():
        if not r: continue
        f = face_de(r["yaw"]); u, n, demi, dist = _repere_face(f, dx, dy); b = Vector(ue2b(r["pos"]))
        pan[f].append((b.dot(u), 105.0 if "Factory" in nom and "Pipe" not in nom else 95.0 if "Pipe" in nom else 60.0))
    if port:
        f = face_de(port[1]); u, n, demi, dist = _repere_face(f, dx, dy); pan[f].append((Vector(ue2b(port[0])).dot(u), 75.0))
    for f, uu, l in pleins: pan[f].append((uu, l / 2))
    themes = themes or ["tuyaux", "armoire", "grille", "cuves", "cables", "trappe", "croix"]; it = 0
    for f in ("+X", "-X", "+Y", "-Y"):
        u, n, demi, dist = _repere_face(f, dx, dy); rz = math.atan2(u.y, u.x)
        def P3(uu, recul, z): return tuple(u * uu + n * (dist - recul) + Vector((0, 0, z)))
        def B3(l, ep, h, uu, recul, z, cell, bev=1.0): return k((l, ep, h), P3(uu, recul, z), cell, bev, rot=(0, 0, rz))
        for uu, l in pan[f]:                       # panneau plein + cadre
            B3(2 * l, retrait, H - 56, uu, retrait / 2, zc - 11, "gris", 2)
            for s in (-1, 1): B3(12, retrait + 4, H - 50, uu + s * l, retrait / 2 - 1, zc - 10, "primaire", 1)
        # travées restantes
        occ = sorted([(uu - l - 8, uu + l + 8) for uu, l in pan[f]] + [(a, b) for g_, a, b in libres if g_ == f]); t = -demi + 44; travees = []
        for a, b in occ + [(demi - 44, demi)]:
            if a - t > 50: travees.append((t, a))
            t = max(t, b)
        for a, b in travees:
            nb = max(1, round((b - a) / pas)); L = (b - a) / nb
            for i in range(nb):
                c0 = a + (i + .5) * L; w = L - 22; zb, zh = z0 + 24, z1 - 46; h = zh - zb; zm = (zb + zh) / 2
                if i: B3(20, 26, h + 6, a + i * L, 15, zm, "acier", 1)
                th = themes[it % len(themes)]; it += 1
                if w < 90: th = "grille" if th in ("cuves", "croix") else th
                if th == "tuyaux":
                    B3(w, 6, h, c0, retrait - 3, zm, "secondaire", 0)
                    for j, (r, cell) in enumerate(((15, "gris"), (10, "primaire"), (12, "secondaire"))):
                        z = zb + h * (.2 + .3 * j); tube(P3(c0 - L / 2, 38, z), P3(c0 + L / 2, 38, z), r, cell, 12, 0, group=group)
                        for q in (-.3, .3): tube(P3(c0 + q * w - 4, 38, z), P3(c0 + q * w + 4, 38, z), r * 1.35, "acier", 12, 0, group=group)
                    z = zb + h * .5; tube(P3(c0, 38, z), P3(c0, 12, z), 4, "chrome", 8, 0, group=group); a_ = P3(c0, 12, z)
                    tore(17, 3, a_, "primaire", rot=(math.pi / 2, 0, rz), segs=(16, 5), group=group); B3(32, 3, 4, c0, 12, z, "primaire", 0)
                elif th == "armoire":
                    m = max(1, int(w // 95)); lw = w / m
                    for j in range(m):
                        cu = c0 - w / 2 + (j + .5) * lw; B3(lw - 8, retrait - 22, h - 6, cu, retrait / 2 + 10, zm, "secondaire" if (j + it) % 3 else "gris", 2)
                        B3(lw - 24, 3, h - 26, cu, 20, zm, "gris" if (j + it) % 3 else "secondaire", .5); B3(4, 5, 26, cu + lw / 2 - 22, 17, zm, "chrome", 0)
                        for q in range(3): B3(9, 3, 6, cu - lw / 2 + 26 + q * 15, 18, zh - 26, "lumiere", 0)
                        for q in range(4): B3(lw - 44, 3, 4, cu, 18, zb + 22 + q * 9, "caoutchouc", 0)
                elif th == "grille":
                    ce = P3(c0, retrait - 12, zm); grille(ce, w - 8, h - 8, f, n=max(5, int(h // 26)), cell="acier", group=group)
                    for s in (-1, 1): B3(6, retrait - 14, h, c0 + s * w / 2, retrait / 2 + 6, zm, "gris", 0)
                elif th == "cuves":
                    m = max(1, int(w // 78)); lw = w / m
                    for j in range(m):
                        x_, y_, _ = P3(c0 - w / 2 + (j + .5) * lw, 42, 0); r = min(31, lw / 2 - 5)
                        cyl(r, h - 26, (x_, y_, zm), "secondaire" if j % 2 else "gris", 3, verts=18, group=group); cyl(r * .45, h - 4, (x_, y_, zm), "chrome", 0, verts=10, group=group)
                        for z in (zb + h * .25, zb + h * .75): cyl(r + 2, 7, (x_, y_, z), "primaire", 0, verts=18, group=group)
                    B3(w, 8, 12, c0, 14, zb + h * .25, "acier", .5)
                elif th == "cables":
                    B3(w, 6, h, c0, retrait - 3, zm, "gris", 0)
                    for z in (zb + h * .3, zb + h * .68):
                        B3(w, 34, 4, c0, retrait - 22, z, "acier", 0)
                        for j in range(4): tube(P3(c0 - L / 2, retrait - 12 - j * 8, z + 6), P3(c0 + L / 2, retrait - 12 - j * 8, z + 6), 3.6, "caoutchouc" if j != 1 else "primaire", 6, 0, group=group)
                    B3(44, 26, 52, c0, retrait - 18, zb + h * .5, "secondaire", 1.5); B3(12, 3, 8, c0, retrait - 33, zb + h * .5 + 12, "lumiere", 0)
                elif th == "trappe":
                    B3(w - 6, 8, h - 4, c0, 22, zm, "primaire", 2); [B3(8, retrait - 18, h - 12, c0 + s * (w / 2 - 12), retrait / 2 + 10, zm, "acier", 0) for s in (-1, 1)]; B3(w - 40, 4, h - 38, c0, 17, zm, "primaire", 1.5)
                    for s in (-1, 1):
                        for t_ in (-1, 1): p_ = P3(c0 + s * (w / 2 - 12), 17, zm + t_ * (h / 2 - 11)); cyl(3.4, 4, p_, "chrome", 0, rot=(math.pi / 2, 0, rz), verts=6, group=group)
                        B3(5, 9, 30, c0 + s * 20, 12, zm, "acier", 1)
                    tri = min(w - 60, 44); decal_tri(tri, P3(c0, 14.6, zm + h * .25), "attention", f, group) if w > 110 and h > 130 else None
                else:                              # croix de contreventement, noyau garni derrière
                    B3(w, 8, h * .5, c0, retrait - 4, zm, "secondaire", 1)
                    for q in range(max(2, int(w // 46))): B3(8, 14, h * .5, c0 - w / 2 + 20 + q * 46, retrait - 10, zm, "gris", 0)
                    for s in (-1, 1): poutre(P3(c0 - s * w / 2, 22 + s * 3, zb), P3(c0 + s * w / 2, 22 + s * 3, zh), 11, "acier", 0, group=group)
                    p_ = P3(c0, 22, zm); cyl(15, 20, p_, "acier", 1, rot=(math.pi / 2, 0, rz), verts=12, group=group)


def habille_dessus(dx, dy, z, graine=1, libres=(), pas=118.0, bande=True, dens=0.8, group=None):
    """Dessus de machine praticable à la place d'une plaque noire vide (22/12, deuxième revue) : dalles de deux gris boulonnées,
    caillebotis, trappes orange à poignée, tampons ronds, bande de danger au sol le long du bord. Les endroits déjà occupés
    (pièces posées plus tôt) sont laissés libres ; libres = [(x0, x1, y0, y1)] : zones à garder nues. Appeler en dernier."""
    import random
    rnd = random.Random(graine); bpy.context.view_layer.update(); occ = [tuple(q) for q in libres]
    from shapely.geometry import MultiPoint, box as rect
    from shapely.ops import unary_union
    from shapely.prepared import prep
    formes = [rect(q[0], q[2], q[1], q[3]) for q in occ]
    for o in (C.body_parts if group is None else group) + [h["obj"] for h in HELICES]:      # empreinte réelle entre le sol et 2 m
        if o.type != "MESH" or not o.data.vertices: continue
        V = [o.matrix_world @ v.co for v in o.data.vertices]; a, b = z + 1, z + 200; P_ = [(p.x, p.y) for p in V if a <= p.z <= b]
        for e in o.data.edges:
            p, q = V[e.vertices[0]], V[e.vertices[1]]
            for h in (a, b):
                if (p.z - h) * (q.z - h) < 0: t = (h - p.z) / (q.z - p.z); P_.append((p.x + (q.x - p.x) * t, p.y + (q.y - p.y) * t))
        if len(P_) > 2: formes.append(MultiPoint(P_).convex_hull.buffer(3))
    tout = prep(unary_union(formes))
    def libre(x, y, a, b): return not tout.intersects(rect(x - a, y - b, x + a, y + b))
    k = lambda *a, **q: box(*a, group=group, **q); bord = 34.0 if bande else 14.0
    if bande:                                      # bande de danger peinte, coupée là où quelque chose est posé
        for s in (-1, 1):
            for cote in (0, 1):
                L = (dx if cote == 0 else dy) - 26; n = max(2, int(2 * L // 150)); l = 2 * L / n
                for i in range(n):
                    t = -L + (i + .5) * l; x, y = (t, s * (dy - 20)) if cote == 0 else (s * (dx - 20), t)
                    if not libre(x, y, *((l / 2, 6) if cote == 0 else (6, l / 2))): continue
                    o = decal((l, 12), (0, 0, 0), HAZARD, "+Z", group); o.data.transform(Matrix.Translation((x, y, z + .6)) @ Matrix.Rotation(math.pi / 2 if cote == 0 else 0, 4, "Z"))
    nx, ny = int(2 * (dx - bord) // pas), int(2 * (dy - bord) // pas); px, py = 2 * (dx - bord) / nx, 2 * (dy - bord) / ny
    for i in range(nx):
        for j in range(ny):
            x, y = -dx + bord + (i + .5) * px, -dy + bord + (j + .5) * py; a, b = px / 2 - 3, py / 2 - 3
            if not libre(x, y, a, b):                # case entamée par une pièce : quarts de dalle là où il reste de la place
                for s in (-1, 1):
                    for t in (-1, 1):
                        xx, yy = x + s * px / 4, y + t * py / 4
                        if libre(xx, yy, px / 4 - 3, py / 4 - 3): k((px / 2 - 6, py / 2 - 6, 2.4), (xx, yy, z + 1.2), "gris" if rnd.random() < .88 else "composite", 0)
                continue
            if rnd.random() > dens: continue
            q = rnd.random()
            if q < .24:                            # caillebotis : cadre, fond sombre, lames
                k((2 * a, 2 * b, 2), (x, y, z + 1), "caoutchouc", 0)
                for s in (-1, 1): k((2 * a, 6, 5), (x, y + s * (b - 3), z + 2.5), "gris", 0); k((6, 2 * b - 12, 5), (x + s * (a - 3), y, z + 2.5), "gris", 0)
                for t in range(8): k((3.5, 2 * b - 12, 3.5), (x - a + 6 + (t + .5) * (2 * a - 12) / 8, y, z + 3), "gris", 0)
            elif q < .36:                          # trappe
                k((2 * a - 8, 2 * b - 8, 4), (x, y, z + 2), "gris", 0); k((2 * a - 26, 2 * b - 26, 3), (x, y, z + 5.5), "primaire", 0); k((30, 5, 5), (x, y - b + 26, z + 8.5), "acier", 0)
                for s in (-1, 1): k((8, 14, 6), (x + s * a * .5, y + b - 10, z + 6), "acier", 0)
            elif q < .44:                          # tampon rond
                k((2 * a, 2 * b, 2.4), (x, y, z + 1.2), "secondaire", 0); cyl(min(a, b) * .62, 4, (x, y, z + 3.6), "acier", 0, verts=18, group=group); k((min(a, b) * .7, 5, 3), (x, y, z + 6.5), "gris", 0)
            else:                                  # dalle boulonnée, parfois en deux moitiés
                c = rnd.choice(("gris", "gris", "gris", "gris", "composite", "composite", "secondaire"))
                if rnd.random() < .3:
                    for s in (-1, 1): k((a - 2, 2 * b, 2.4), (x + s * (a / 2 + 1), y, z + 1.2), c, 0)
                else: k((2 * a, 2 * b, 2.4), (x, y, z + 1.2), c, 0)
                for s in (-1, 1):
                    for t in (-1, 1): k((5, 5, 1.6), (x + s * (a - 8), y + t * (b - 8), z + 3.2), "acier", 0)


def habille_boite(taille, centre, porte="+X", cell="secondaire", clim=True, graine=1, group=None):
    """Local technique à la place d'une boîte lisse (22/12) : soubassement, montants, nervures, corniche, porte à hublot, grilles,
    climatiseur et gaine sur le toit, plaque de danger. Même encombrement que la boîte (centre et taille Blender)."""
    import random
    rnd = random.Random(graine); L, W, H = taille; cx, cy, cz = centre; z0, z1 = cz - H / 2, cz + H / 2; k = lambda *a, **q: box(*a, group=group, **q)
    k((L - 14, W - 14, H - 10), (cx, cy, cz), cell, 2); k((L, W, 34), (cx, cy, z0 + 17), "acier", 2); k((L + 6, W + 6, 14), (cx, cy, z1 - 7), "acier", 2); k((L - 2, W - 2, 12), (cx, cy, z1 - 24), "primaire", 1)
    for sx in (-1, 1):
        for sy in (-1, 1): k((20, 20, H - 20), (cx + sx * (L / 2 - 9), cy + sy * (W / 2 - 9), cz), "gris", 2)
    for f in ("+X", "-X", "+Y", "-Y"):
        u, n, demi, dist = _repere_face(f, L / 2, W / 2); rz = math.atan2(u.y, u.x)
        def P3(a, b, z): v = Vector((cx, cy, 0)) + u * a + n * (dist + b); return (v.x, v.y, z)
        if f == porte and H < 246:                 # trop bas pour une porte d'homme (elle dépassait du toit) : portes d'armoire électrique
            m = max(1, round((2 * demi - 44) / 85)); lw = (2 * demi - 44) / m; hh = H - 78; zz = z0 + 40 + hh / 2
            for j in range(m):
                c = -demi + 22 + (j + .5) * lw; k((lw - 6, 5, hh), P3(c, -4, zz), "primaire" if j == 0 else "gris", 0, rot=(0, 0, rz)); k((4, 6, 24), P3(c + lw / 2 - 14, 0, zz), "chrome", 0, rot=(0, 0, rz))
                for q in range(3): k((7, 3, 6), P3(c - 14 + q * 14, 0, zz + hh / 2 - 14), "lumiere", 0, rot=(0, 0, rz)); k((lw - 30, 3, 4), P3(c, 0, zz - hh / 2 + 12 + q * 9), "caoutchouc", 0, rot=(0, 0, rz))
            continue
        if f == porte:
            k((92, 8, 206), P3(-demi + 80, -4, z0 + 137), "gris", 1.5, rot=(0, 0, rz)); k((78, 5, 192), P3(-demi + 80, 0, z0 + 134), "primaire", 1.5, rot=(0, 0, rz)); k((34, 4, 44), P3(-demi + 80, 3, z0 + 186), "lumiere", .5, rot=(0, 0, rz))
            k((5, 8, 26), P3(-demi + 48, 5, z0 + 128), "chrome", 0, rot=(0, 0, rz)); (k((104, 30, 7), P3(-demi + 80, 6, z0 + 246), "acier", 1, rot=(0, 0, rz)) if H > 268 else None); a0 = -demi + 140
        else: a0 = -demi + 24
        a = a0
        while a + 60 < demi - 20:
            w = min(rnd.choice((80, 110, 140)), demi - 20 - a); c = a + w / 2; q = rnd.choice(("grille", "panneau", "panneau", "nervures"))
            if q == "grille" and w > 60: grille(P3(c, -5, cz + H * .1), w - 16, min(110, H * .4), f, n=6, cell="acier", group=group)
            elif q == "panneau": k((w - 12, 4, H - 84), P3(c, -5, cz - 2), rnd.choice(("gris", cell)), 1.5, rot=(0, 0, rz)); [k((5, 4, 5), P3(c + s * (w / 2 - 13), -2, cz + t * (H / 2 - 52)), "chrome", 0) for s in (-1, 1) for t in (-1, 1)]
            else: [k((7, 6, H - 84), P3(c - w / 2 + 14 + j * 19, -5, cz - 2), "acier", 0, rot=(0, 0, rz)) for j in range(int((w - 14) // 19))]
            a += w
    if clim:
        x, y = cx + L * .18, cy - W * .08; k((min(110, L * .4), min(84, W * .5), 52), (x, y, z1 + 26), "gris", 2); cyl(min(30, W * .16), 6, (x, y, z1 + 54), "acier", 0, verts=18, group=group)
        for j in range(3): k((min(56, W * .3), 4, 3), (x, y, z1 + 58), "acier", 0, rot=(0, 0, j * math.pi / 3))
        tuyauterie([(cx - L * .3, y, z1), (cx - L * .3, y, z1 + 30), (x - 50, y, z1 + 30)], 9, "gris", verts=10, group=group)


def cable(points, r=6.0, cell="caoutchouc", group=None, verts=8, pas=10):
    """Câble souple : courbe lissée (Catmull-Rom) qui passe par les points Blender."""
    p = [Vector(q) for q in points]; p = [2 * p[0] - p[1]] + p + [2 * p[-1] - p[-2]]; pts = []
    for i in range(1, len(p) - 2):
        for t in [j / pas for j in range(pas)]:
            a, b, c, d = p[i - 1], p[i], p[i + 1], p[i + 2]
            pts.append(.5 * ((2 * b) + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3))
    pts.append(p[-2])
    if C.SEUIL > 0:                                          # points gardés seulement là où le câble tourne (7 mm d'écart au plus)
        def utile(a, b):
            if b - a < 2: return []
            d = pts[b] - pts[a]; L2 = max(d.length_squared, 1e-6)
            e, k = max(((pts[i] - pts[a] - d * max(0, min(1, (pts[i] - pts[a]).dot(d) / L2))).length, i) for i in range(a + 1, b))
            return utile(a, k) + [k] + utile(k, b) if e > .7 else []
        pts = [pts[i] for i in [0] + utile(0, len(pts) - 1) + [len(pts) - 1]]; verts = C.cotes_utiles(r, verts) if verts > 8 else (6 if r < 6 else verts)
    bm = bmesh.new(); an = []; ref = Vector((0, 0, 1))
    for i, q in enumerate(pts):
        d = (pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]).normalized(); x = d.cross(ref)
        if x.length < .1: x = d.cross(Vector((1, 0, 0)))
        x.normalize(); y = x.cross(d).normalized(); ref = y
        an.append([bm.verts.new(q + r * (math.cos(2 * math.pi * k / verts) * x + math.sin(2 * math.pi * k / verts) * y)) for k in range(verts)])
    for a, b in zip(an, an[1:]):
        for k in range(verts): bm.faces.new((a[k], a[(k + 1) % verts], b[(k + 1) % verts], b[k]))
    bm.faces.new(an[0]); bm.faces.new(an[-1]); bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new("Cable"); bm.to_mesh(me); bm.free(); me.uv_layers.new(name="UVMap")
    o = bpy.data.objects.new("Cable", me); C.sc.collection.objects.link(o)
    for q in me.polygons: q.use_smooth = True
    return C.finish(o, cell, 0, C.body_parts if group is None else group)


VOYANT = {}       # voyant d'état du jeu (22/12) : plaque contre une paroi, posé par le C++ (PFMachineSignals)
def voyant(face, u, z, dist):
    """Voyant du jeu (mât de 3,3 m) contre la face Blender « +X »… à la distance dist du centre, à la position u le long de la face,
    bas de la plaque à z. Écrit dans la fiche ; rien n'est ajouté au modèle."""
    v, n, _, _ = _repere_face(face, dist, dist); p = v * u + n * dist + Vector((0, 0, z)); nu = (n.x, -n.y)
    VOYANT.update(pos=b2ue(p), yaw=round(math.degrees(math.atan2(nu[0], -nu[1]))))


def va_et_vient(nom, parts, loc, axe, course, freq, phase=0.0):
    """Pièce quelconque qui va et vient (22/12 : pont roulant, tamis, balancier de pompe) : parts construites autour de l'origine
    (group=[]), course le long de axe (Blender). Passe par la table des pistons du C++."""
    o = _fige(join(parts, nom)); a = Vector(axe).normalized()
    # le C++ oriente le Z local du maillage le long de l'axe : on tourne le maillage à l'envers pour qu'il reste comme dessiné
    au = Vector((a.x, -a.y, a.z)); o.data.transform(_rot_ue(au).inverted()); M = Matrix.Translation(loc) @ _rot_ue(au); o.matrix_world = M
    PISTONS.append(dict(obj=o, M=M, nom=nom, pos=b2ue(loc), axe=[round(au.x, 3), round(au.y, 3), round(au.z, 3)], course=course, freq=freq, phase=phase))
    return o


def _rot_ue(au):
    """Rotation Blender équivalente à FRotationMatrix::MakeFromZ(au) d'Unreal (axe au en repère Unreal)."""
    z = au.normalized(); up = Vector((0, 0, 1)) if abs(z.z) < 1 - 1e-4 else Vector((1, 0, 0))
    # MakeFromZ : XAxis = Up ^ Z (normalisé), YAxis = Z ^ X, avec Up = (0,0,1) ou (1,0,0)
    x = up.cross(z).normalized(); y = z.cross(x); S = Matrix.Diagonal((1, -1, 1))
    R = Matrix((x, y, z)).transposed()
    return (S @ R @ S).to_4x4()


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
                                **(dict(voyant=VOYANT) if VOYANT else {}),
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


def plateforme_ronde(cx, cy, z, r_in, r_out, ep, cell, trappes=(), cotes=48, group=None, secteurs=32):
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
    n = secteurs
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
