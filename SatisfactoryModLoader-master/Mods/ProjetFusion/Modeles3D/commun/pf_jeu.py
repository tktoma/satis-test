"""Maillages du jeu extraits (OBJ, cm, repère Unreal) chargés dans la scène du kit avec le matériau des machines du mod
(2026-12-21) : sert à poser une pièce du mod sur une machine du jeu (tête laser) et à faire son icône.
Les OBJ viennent de PFExtract : /home/claude/jeu/m2/<Maillage>/<Maillage>.obj."""
import bpy, bmesh, os, math
import pf_commun as C

DOSSIER = "/home/claude/jeu/m2"


def maillage_jeu(nom, decalage_ue=(0, 0, 0), groupe=None, normales_decal=False):
    """Importe le maillage du jeu `nom`, Y inversé (Unreal → Blender), décalé de decalage_ue (cm, repère Unreal : le
    décalage de son composant dans le Blueprint du jeu). Emplacement Factory_Inst → MI_MyNewMachine, Decal_Color →
    décalque ; les autres (normales des décalques, LOD, imposteur) sont retirés. Renvoie l'objet."""
    chemin = os.path.join(DOSSIER, nom, nom + ".obj")
    avant = set(bpy.data.objects)
    bpy.ops.wm.obj_import(filepath=chemin, forward_axis="Y", up_axis="Z", global_scale=1.0)
    nouveaux = [o for o in bpy.data.objects if o not in avant]
    o = [q for q in nouveaux if q.type == "MESH"][0]
    for q in nouveaux:
        if q is not o: bpy.data.objects.remove(q, do_unlink=True)
    bpy.ops.object.select_all(action="DESELECT")
    bpy.context.view_layer.objects.active = o
    o.select_set(True)
    o.scale.y = -o.scale.y
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    try:
        bpy.ops.mesh.customdata_custom_splitnormals_clear()
    except Exception:
        pass
    garder = {}
    for i, m in enumerate(o.data.materials):
        n = m.name.lower() if m else ""
        if "factory_inst" in n or "factory_base" in n: garder[i] = C.MAT
        elif "decal_color" in n: garder[i] = C.DECAL
        elif normales_decal and "decal_normal" in n: garder[i] = C.DECAL_N
    bm = bmesh.new(); bm.from_mesh(o.data)
    bmesh.ops.delete(bm, geom=[f for f in bm.faces if f.material_index not in garder], context="FACES")
    # le miroir en Y retourne les faces : on les remet vers l'extérieur (sinon on voit à travers en jeu, tktoma 22/12)
    bmesh.ops.reverse_faces(bm, faces=bm.faces[:])
    bm.to_mesh(o.data); bm.free()
    for i, m in garder.items():
        o.data.materials[i] = m
    # emplacements vides retirés (normales des décalques, LOD, imposteur) : l'export n'en garde que 2 (ou 3)
    bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o
    bpy.ops.object.material_slot_remove_unused()
    o.location = (decalage_ue[0], -decalage_ue[1], decalage_ue[2])
    o.name = "JEU_" + nom
    if groupe is not None: groupe.append(o)
    return o


def lentille_tournante(nom_ref, parts, poses, vitesse):
    """Pièce tournante partagée (maillage unique anim/SM_<Nom>_<nom_ref>) posée à plusieurs endroits, chacune autour de son
    propre axe. parts construites autour de l'origine, axe Z. poses = [(point Blender, axe Blender)]."""
    from mathutils import Matrix, Vector
    import pf_machines as PM
    o = PM._fige(C.join(parts, nom_ref))
    for k, (pt, ax) in enumerate(poses):
        ax = Vector(ax).normalized()
        M = Matrix.Translation(pt) @ Vector((0, 0, 1)).rotation_difference(ax).to_matrix().to_4x4()
        q = o if k == 0 else o.copy()
        if k: bpy.context.scene.collection.objects.link(q)
        q.matrix_world = M
        PM.HELICES.append(dict(obj=q, M=M, nom=nom_ref, pos=PM.b2ue(pt), axe=[round(ax.x, 4), round(-ax.y, 4), round(ax.z, 4)],
                               vitesse=vitesse))
    return o


def finir_ajout(nom, out_dir, jeu, decalage, vues, cible, icone=(1.0, -0.95, 0.6)):
    """Pièces du mod posées sur une machine du jeu (foreuse laser, extracteur laser : enfants des Blueprints du jeu, 21/12) :
    pas de corps SM_<Nom> ; toutes les pièces sont des maillages à part (anim/) que le C++ pose sur la machine
    (PFMachineFx : hélice de vitesse 0 = pièce fixe). Écrit la fiche (avec le maillage du jeu pour les icônes), exporte les
    pièces, contrôle les contacts avec la machine du jeu et fait les rendus."""
    import json
    import pf_machines as PM
    from mathutils import Matrix
    from mathutils.bvhtree import BVHTree
    os.makedirs(os.path.join(out_dir, "anim"), exist_ok=True)
    corps = maillage_jeu(jeu, decalage)
    bpy.context.view_layer.update()
    pts = [corps.matrix_world @ v.co for v in corps.data.vertices]
    T = BVHTree.FromPolygons(pts, [list(p.vertices) for p in corps.data.polygons])
    deja = set()
    for h in PM.HELICES:
        o = h["obj"]
        bpy.context.view_layer.update()
        P = [o.matrix_world @ v.co for v in o.data.vertices]
        To = BVHTree.FromPolygons(P, [list(p.vertices) for p in o.data.polygons])
        print("CONTACT", h["nom"], h["pos"], "touche la machine du jeu" if To.overlap(T) else "ne touche pas la machine")
        if h["nom"] in deja: continue
        deja.add(h["nom"])
        o.name = o.data.name = "SM_%s_%s" % (nom, h["nom"])
        o.matrix_world = Matrix.Identity(4)
        C.export([o], os.path.join(out_dir, "anim", o.name + ".fbx"))
        o.matrix_world = h["M"]
        print("PIECE", o.name)
    PM.fiche_bp(out_dir, nom, "(maillage du jeu)", [], {}, None)
    chemin = os.path.join(out_dir, nom + "_bp.json")
    d = json.load(open(chemin, encoding="utf-8"))
    d["jeu"] = dict(maillage=jeu, decalage=list(decalage), icone=list(icone))   # icone : direction de la caméra (Blender)
    json.dump(d, open(chemin, "w", encoding="utf-8"), ensure_ascii=False, indent=1)
    if vues and not os.environ.get("PF_SANS_RENDU"):
        C.rendus(out_dir, vues, target=cible)


def echange_cases(o, paires):
    """Repeint des parties d'un maillage du jeu en changeant de case de la planche : paires = [(case_a, case_b)] (noms de
    pf_commun.CELL) ; les faces de a passent dans b et inversement (ex. primaire <-> secondaire). Emplacement 0 seulement."""
    bm = bmesh.new(); bm.from_mesh(o.data); uv = bm.loops.layers.uv[0]
    dec = {}
    for a, b in paires:
        (ca, ra), (cb, rb) = C.CELL[a], C.CELL[b]
        dec[(ca, ra)] = ((cb - ca) / 3, -(rb - ra) / 3)
        dec[(cb, rb)] = ((ca - cb) / 3, -(ra - rb) / 3)
    n = 0
    for f in bm.faces:
        if f.material_index != 0: continue
        cases = {(math.floor(l[uv].uv.x * 3 + 1e-4), math.floor((1 - l[uv].uv.y) * 3 + 1e-4)) for l in f.loops}
        cases |= {(math.floor(l[uv].uv.x * 3 - 1e-4), math.floor((1 - l[uv].uv.y) * 3 - 1e-4)) for l in f.loops}
        if len(cases) != 1: continue                       # face à cheval sur deux cases (ou qui se répète) : on n'y touche pas
        k = cases.pop()
        if k in dec:
            du, dv = dec[k]
            for l in f.loops: l[uv].uv = (l[uv].uv.x + du, l[uv].uv.y + dv)
            n += 1
    bm.to_mesh(o.data); bm.free()
    return n


def bandes(o, z0, z1, marge=0.0):
    """Boîte englobante (Blender) des sommets de o entre z0 et z1 : (xmin, xmax, ymin, ymax)."""
    bpy.context.view_layer.update()
    P = [o.matrix_world @ v.co for v in o.data.vertices]
    P = [p for p in P if z0 <= p.z <= z1]
    return (min(p.x for p in P) - marge, max(p.x for p in P) + marge, min(p.y for p in P) - marge, max(p.y for p in P) + marge)
