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
from mathutils import Vector, Matrix
import bpy
import pf_commun as C
from pf_commun import box, cyl, decal, decal_tri, kit, join, noms_du_jeu, collision_boite, bilan, export, HAZARD, LOGO

ICI = os.path.dirname(os.path.abspath(__file__))
RACCORDS = json.load(open(os.path.join(ICI, "..", "Machines", "raccords_bp.json"), encoding="utf-8"))


def ue2b(p):
    return (p[0], -p[1], p[2])


def normale_ue(yaw):
    a = math.radians(yaw)
    return Vector((round(math.cos(a), 6), round(math.sin(a), 6), 0))


def raccords(nom, corrections=None, group=None, prise="PowerConnector_Hazard"):
    """Pose les modules du kit sur les raccords du Blueprint. corrections = {nom du composant: dict(pos=[x,y,z], yaw=…)}
    (coordonnées Unreal). Renvoie la liste des raccords utilisés (après corrections)."""
    corrections = corrections or {}
    faits = []
    for r in RACCORDS[nom]["raccords"]:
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


def echelle(x, y, z0, z1, rot_deg, group=None):
    """Échelle simple (montants + barreaux) de z0 à z1, tournée de rot_deg autour de Z (barreaux le long de X local)."""
    parts = []
    h = z1 - z0
    for s in (-1, 1):
        parts.append(box((5, 5, h), (0, s * 28, z0 + h / 2), "acier", 0.8, group=[]))
    n = int(h // 30)
    for i in range(n):
        parts.append(box((4, 56, 4), (0, 0, z0 + 20 + i * 30), "gris", 0.5, group=[]))
    M = Matrix.Translation((x, y, 0)) @ Matrix.Rotation(math.radians(rot_deg), 4, "Z")
    for o in parts:
        o.matrix_world = M @ o.matrix_world
    (C.body_parts if group is None else group).extend(parts)


def finir(nom_sm, parts, boites, out_dir, vues=None, cible=(0, 0, 200), port=None):
    """Assemble, ajoute les collisions UCX (boites = [(taille, centre)] en Blender), exporte le FBX et fait les rendus.
    port = (point Unreal, yaw) pour poser SM_PortThermique dans l'aperçu."""
    noms_du_jeu()
    for o in parts:
        if o.type == "MESH" and o.data.vertices:
            zs = [(o.matrix_world @ v.co).z for v in o.data.vertices]
            if min(zs) < -2: print("SOUS LE SOL", o.name, round(min(zs)))
    corps = join(parts, nom_sm)
    cols = []
    for i, (t, c) in enumerate(boites):
        b = collision_boite(nom_sm, t, c); b.name = "UCX_%s_%02d" % (nom_sm, i); cols.append(b)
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
    if vues:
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
