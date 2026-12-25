# -*- coding: utf-8 -*-
"""
Projet Fusion — TRAIN MK2 (2026-12-23) : importe les modèles et les icônes, crée les 5 Blueprints (wagon Mk2 ajouté le 24/12).

Lancer dans l'éditeur, APRÈS le Build de Visual Studio : Tools > Execute Python Script... > Mods/ProjetFusion/Outils/pf_trains.py
  1. Modeles3D/Machines/<Nom>/ (corps et pièces mobiles) -> /ProjetFusion/Buildings/<Nom>/mesh, et les 5 icônes -> /ProjetFusion/Icons ;
  2. Blueprints enfants de ceux du jeu : Build_GareMk2, Build_QuaiFretMk2, Build_QuaiFluideMk2, BP_LocomotiveMk2, BP_WagonMk2 ;
  3. dans la gare et les quais : le modèle Mk2 à la place de celui du jeu ; dans les quais : 2 entrées et 2 sorties de plus ;
     dans la locomotive et le wagon : le modèle complet, pour l'aperçu avant la pose (en jeu, PFLocoMk2.cpp et PFWagonMk2.cpp posent les
     pièces animées ; les bogies, roues et attelages du wagon sont ceux de la locomotive).
Relançable sans risque : ce qui est déjà fait est gardé, les modèles sont mis à jour. Les fichiers du jeu ne sont jamais modifiés.
Rapport : Saved/ProjetFusion_trains.txt
"""
import glob
import os
import unreal

eal = unreal.EditorAssetLibrary
outils = unreal.AssetToolsHelpers.get_asset_tools()
lib = unreal.SubobjectDataBlueprintFunctionLibrary
sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
lignes = []
erreurs = 0
MODELES = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Mods", "ProjetFusion", "Modeles3D")
DOSSIER = "/ProjetFusion/Buildings/"
STATION = "/Game/FactoryGame/Buildable/Factory/Train/Station/"
X, Y = 670.0, 1600.0                                                         # place des raccords en plus (voir quai_fret_mk2.py)
# nom, Blueprint, parent du jeu, raccords en plus : (nouveau, modèle du jeu à copier, position)
TRAINS = [
    ("GareMk2", "Build_GareMk2", STATION + "Build_TrainStation", []),
    ("QuaiFretMk2", "Build_QuaiFretMk2", STATION + "Build_TrainDockingStation", [
        ("Input2", "Input0", (-X, Y, 100.0)), ("Input3", "Input1", (-X, Y, 500.0)),
        ("Output2", "Output0", (X, Y, 100.0)), ("Output3", "Output1", (X, Y, 500.0))]),
    ("QuaiFluideMk2", "Build_QuaiFluideMk2", STATION + "Build_TrainDockingStationLiquid", [
        ("PipeFactoryInput2", "PipeFactoryInput0", (-X, Y, 175.0)), ("PipeFactoryInput3", "PipeFactoryInput1", (-X, Y, 575.0)),
        ("PipeFactoryOutput2", "PipeFactoryOutput0", (X, Y, 175.0)), ("PipeFactoryOutput3", "PipeFactoryOutput1", (X, Y, 575.0))]),
    ("LocomotiveMk2", "BP_LocomotiveMk2", "/Game/FactoryGame/Buildable/Vehicle/Train/Locomotive/BP_Locomotive", []),
    ("WagonMk2", "BP_WagonMk2", "/Game/FactoryGame/Buildable/Vehicle/Train/Wagon/BP_FreightWagon", []),
]
REGLAGES = {"FGFactoryConnectionComponent": ("mDirection", "mConnector", "mConnectorClearance", "mForwardPeekAndGrabToBuildable"),
            "FGPipeConnectionComponent": ("mPipeConnectionType", "mConnectorClearance"),
            "FGPipeConnectionFactory": ("mPipeConnectionType", "mConnectorClearance")}
# Niveaux de détail : (part des triangles gardée, taille à l'écran sous laquelle il sert), comme pf_machines.py.
NIVEAUX = ((1.0, 1.0), (0.5, 0.15), (0.2, 0.05))
# Caisse de la locomotive : allégée plus tard (vers 260 m au lieu de 100 m), sinon une fente s'ouvre dans l'anneau de queue.
NIVEAUX_PAR_MODELE = {"SM_LocomotiveMk2_Caisse": ((1.0, 1.0), (0.6, 0.06), (0.3, 0.035)),
                      # roues et bogies (25/12) : une roue simplifiée tourne de travers ; réduite seulement vers 60 m
                      "SM_LocomotiveMk2_Roue": ((1.0, 1.0), (0.5, 0.025), (0.25, 0.01)), "SM_LocomotiveMk2_Bogie": ((1.0, 1.0), (0.5, 0.06), (0.25, 0.03))}
OBLIGATOIRES = ("mDirection", "mForwardPeekAndGrabToBuildable", "mPipeConnectionType")
MATERIAUX = {"MI_Factory_Base_01": "/Game/FactoryGame/-Shared/Material/MI_Factory_Base_01",
             "DecalColor_Masked": "/Game/FactoryGame/Buildable/-Shared/Material/DecalColor_Masked",
             "Decal_Normal": "/Game/FactoryGame/Buildable/-Shared/Material/Decal_Normal",
             "MI_TrainGlass": "/Game/FactoryGame/Buildable/Vehicle/Train/Locomotive/Material/MI_TrainGlass"}


def dit(etat, texte):
    global erreurs
    if etat == "ERREUR":
        erreurs += 1
    lignes.append("%-8s%s" % (etat, texte))


# ---------------------------------------------------------------- 1. modèles et icônes
mats = {n: (unreal.load_asset(c) if eal.does_asset_exist(c) else None) for n, c in MATERIAUX.items()}


def materiau(emplacement):
    return next((m for n, m in mats.items() if emplacement.startswith(n)), None)


def importe_maillage(chemin, destination):
    nom = os.path.splitext(os.path.basename(chemin))[0]
    ui = unreal.FbxImportUI()
    for k, v in (("import_mesh", True), ("import_materials", False), ("import_textures", False), ("import_as_skeletal", False),
                 ("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)):
        ui.set_editor_property(k, v)
    sm = ui.get_editor_property("static_mesh_import_data")
    for k, v in (("combine_meshes", True), ("auto_generate_collision", False), ("one_convex_hull_per_ucx", True), ("generate_lightmap_u_vs", False),
                 ("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)):
        sm.set_editor_property(k, v)
    t = unreal.AssetImportTask()
    for k, v in (("filename", chemin), ("destination_path", destination), ("destination_name", nom), ("replace_existing", True), ("automated", True),
                 ("save", False), ("options", ui)):
        t.set_editor_property(k, v)
    outils.import_asset_tasks([t])
    mesh = unreal.load_asset(destination + "/" + nom) if eal.does_asset_exist(destination + "/" + nom) else None
    if not isinstance(mesh, unreal.StaticMesh):
        dit("ERREUR", "modèle pas importé : " + nom)
        return None
    inconnus = []
    for k, s in enumerate(mesh.get_editor_property("static_materials")):
        sn = str(s.get_editor_property("material_slot_name"))
        m = materiau(sn)
        if m:
            mesh.set_material(k, m)
        else:
            inconnus.append(sn)
    triangles = mesh.get_num_triangles(0)
    if triangles >= 3000:
        try:
            reglages = []
            for part, taille in NIVEAUX_PAR_MODELE.get(nom, NIVEAUX):
                q = unreal.StaticMeshReductionSettings()
                q.set_editor_property("percent_triangles", part)
                q.set_editor_property("screen_size", taille)
                reglages.append(q)
            o = unreal.StaticMeshReductionOptions()
            o.set_editor_property("auto_compute_lod_screen_size", False)
            o.set_editor_property("reduction_settings", reglages)
            unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem).set_lods_with_notification(mesh, o, False)
        except Exception as e:
            dit("NOTE", "%s : niveaux de détail non faits (%s)" % (nom, e))
    eal.save_loaded_asset(mesh, False)
    b = mesh.get_bounding_box()
    d = b.max - b.min
    dit("ERREUR" if inconnus else "OK", "%s  %.0f x %.0f x %.0f, %d triangles%s" % (nom, d.x, d.y, d.z, triangles, ("  matériau inconnu : " + ", ".join(inconnus)) if inconnus else ""))
    return mesh


def importe_icone(nom):
    chemin = os.path.join(MODELES, "Icones", "T_%s.png" % nom)
    t = unreal.AssetImportTask()
    for k, v in (("filename", chemin), ("destination_path", "/ProjetFusion/Icons"), ("destination_name", "T_" + nom), ("replace_existing", True), ("automated", True), ("save", False)):
        t.set_editor_property(k, v)
    outils.import_asset_tasks([t])
    x = unreal.load_asset("/ProjetFusion/Icons/T_" + nom) if eal.does_asset_exist("/ProjetFusion/Icons/T_" + nom) else None
    if not isinstance(x, unreal.Texture2D):
        dit("ERREUR", "icône pas importée : T_" + nom)
        return
    for k, v in (("compression_settings", unreal.TextureCompressionSettings.TC_BC7), ("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS),
                 ("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI), ("srgb", True)):
        x.set_editor_property(k, v)
    eal.save_loaded_asset(x, False)
    dit("OK", "icône T_" + nom)


# ---------------------------------------------------------------- 2. Blueprints
def composants(bp):
    """[(poignée, données, nom)] de tous les composants, hérités compris."""
    faits = []
    for h in sds.k2_gather_subobject_data_for_blueprint(bp):
        d = lib.get_data(h)
        faits.append((h, d, str(lib.get_variable_name(d))))
    return faits


def cherche(bp, nom):
    return next(((h, d) for h, d, n in composants(bp) if n == nom), (None, None))


def modele(bp, donnees):
    """Objet à régler pour ce composant dans ce Blueprint ; None s'il appartient au jeu (on n'y touche jamais)."""
    for lire in (lambda: lib.get_object_for_blueprint(donnees, bp), lambda: lib.get_object(donnees)):
        try:
            o = lire()
        except Exception:
            o = None
        if o and o.get_path_name().startswith("/ProjetFusion/"):
            return o
    return None


def cree(nom, asset, parent):
    chemin = DOSSIER + "%s/%s" % (nom, asset)
    classe = unreal.load_class(None, "%s.%s_C" % (parent, parent.rsplit("/", 1)[1]))
    if not classe:
        dit("ERREUR", "Blueprint du jeu introuvable : " + parent)
        return None
    if eal.does_asset_exist(chemin):
        bp = unreal.load_asset(chemin)
        dit("OK", asset + " existe déjà")
    else:
        f = unreal.BlueprintFactory()
        f.set_editor_property("parent_class", classe)
        bp = outils.create_asset(asset, DOSSIER + nom, unreal.Blueprint, f)
        if not bp:
            dit("ERREUR", "%s pas créé. À la main : clic droit sur %s > Create Child Blueprint Class, nom %s, rangé dans Content/Buildings/%s" % (asset, parent.rsplit("/", 1)[1], asset, nom))
            return None
        dit("NOUVEAU", "%s, enfant de %s" % (asset, parent.rsplit("/", 1)[1]))
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    g = unreal.load_class(None, "%s.%s_C" % (chemin, asset))
    if not g or not isinstance(unreal.get_default_object(g), type(unreal.get_default_object(classe))):
        dit("ERREUR", "%s n'est pas un enfant de %s" % (asset, parent.rsplit("/", 1)[1]))
    return bp


def ajoute(bp, parent, classe, nom):
    p = unreal.AddNewSubobjectParams()
    for k, v in (("parent_handle", parent), ("new_class", classe), ("blueprint_context", bp)):
        p.set_editor_property(k, v)
    r = sds.add_new_subobject(p)
    h = r[0] if isinstance(r, tuple) else r
    d = lib.get_data(h)
    if not lib.get_object(d):
        raise RuntimeError("composant refusé : %s" % (r[1] if isinstance(r, tuple) else "?"))
    sds.rename_subobject(h, unreal.Text(nom))
    return cherche(bp, nom)


def pose_modele(bp, asset, nom, mesh):
    _, d = cherche(bp, "FGColoredInstanceMeshProxy")
    o = modele(bp, d) if d else None
    if o:
        o.modify()
        o.set_editor_property("static_mesh", mesh)
        o.set_editor_property("override_materials", [])
    if not o or o.get_editor_property("static_mesh") != mesh:
        dit("ERREUR", "%s : modèle pas posé. À la main : ouvrir %s, composant FGColoredInstanceMeshProxy, Static Mesh = SM_%s, "
            "Materials > flèches jaunes de remise à zéro, Compile, Save" % (asset, asset, nom))
    else:
        dit("OK", "%s : modèle SM_%s" % (asset, nom))


def pose_raccord(bp, asset, nom, source, position):
    _, ds = cherche(bp, source)
    src = lib.get_object(ds) if ds else None                                 # lu seulement
    if not src:
        dit("ERREUR", "%s : %s introuvable dans le Blueprint du jeu" % (asset, source))
        return
    h, d = cherche(bp, nom)
    neuf = h is None
    if neuf:
        racine = next((hh for hh, dd, n in composants(bp) if lib.is_root_component(dd)), None)
        if racine is None:
            dit("ERREUR", asset + " : racine introuvable")
            return
        h, d = ajoute(bp, racine, src.get_class(), nom)
    o = modele(bp, d) if d else None
    if not o:
        dit("ERREUR", "%s : %s pas ajouté" % (asset, nom))
        return
    o.modify()
    o.set_editor_property("relative_location", unreal.Vector(*position))
    o.set_editor_property("relative_rotation", src.get_editor_property("relative_rotation"))
    o.set_editor_property("mobility", src.get_editor_property("mobility"))
    manque = []
    for r in REGLAGES.get(src.get_class().get_name(), OBLIGATOIRES):
        try:
            v = src.get_editor_property(r)
            o.set_editor_property(r, v)
            if o.get_editor_property(r) != v:
                manque.append(r)
        except Exception:
            if r in OBLIGATOIRES and any(r in x for x in REGLAGES.get(src.get_class().get_name(), ())):
                manque.append(r)
    dit("ERREUR" if manque else ("NOUVEAU" if neuf else "OK"), "%s : %s en (%.0f, %.0f, %.0f)%s" % ((asset, nom) + position + (("  à régler à la main comme %s : %s" % (source, ", ".join(manque))) if manque else "",)))


def pose_carenage(bp, asset, mesh):
    """Visible dès l'hologramme. S'il ne peut pas être posé ici, le jeu le crée quand même sur la locomotive (PFTrains.cpp)."""
    try:
        h, d = cherche(bp, "Carenage")
        if h is None:
            porteur = next((hh for hh, dd, n in composants(bp) if isinstance(lib.get_object(dd), unreal.SkeletalMeshComponent)), None)
            if porteur is None:
                raise RuntimeError("maillage du véhicule du jeu introuvable")
            h, d = ajoute(bp, porteur, unreal.StaticMeshComponent.static_class(), "Carenage")
        o = modele(bp, d)
        o.modify()
        o.set_editor_property("static_mesh", mesh)
        o.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
        o.set_collision_profile_name("NoCollision")
        dit("OK", asset + " : modèle Mk2 (aperçu avant la pose)")
    except Exception as e:
        dit("NOTE", "%s : modèle pas posé dans le Blueprint (%s) ; en jeu le véhicule sera le bon, seul l'aperçu avant la pose ne la montrera pas" % (asset, e))


for nom, asset, parent, raccords in TRAINS:
    lignes.append("")
    lignes.append("--- " + nom)
    corps = None
    for sous in ("",) if nom in ("LocomotiveMk2", "WagonMk2") else ("", "anim"):           # locomotive v2 : plus de dossier anim (restes de la première version)
        for f in sorted(glob.glob(os.path.join(MODELES, "Machines", nom, sous, "SM_*.fbx"))):
            m = importe_maillage(f, DOSSIER + nom + "/mesh")
            if os.path.basename(f) == "SM_%s.fbx" % nom:
                corps = m
    importe_icone(nom)
    if not corps:
        dit("ERREUR", "modèle SM_%s absent" % nom)
        continue
    try:
        bp = cree(nom, asset, parent)
        if not bp:
            continue
        if asset.startswith("Build_"):
            pose_modele(bp, asset, nom, corps)
            for r in raccords:
                pose_raccord(bp, asset, *r)
        else:
            pose_carenage(bp, asset, corps)
        unreal.BlueprintEditorLibrary.compile_blueprint(bp)
        if not eal.save_loaded_asset(bp, False):
            dit("ERREUR", asset + " pas enregistré")
        # relecture après compilation : ce qui compte pour le jeu
        if raccords:
            noms = [n for _, _, n in composants(bp)]
            absents = [r[0] for r in raccords if r[0] not in noms]
            dit("ERREUR" if absents else "OK", "%s relu : %s" % (asset, ("raccords absents " + ", ".join(absents)) if absents else "4 entrées et 4 sorties"))
    except Exception as e:
        dit("ERREUR", "%s : %s" % (asset, e))

lignes.append("")
lignes.append("TOUT EST BON" if not erreurs else "%d erreur(s)" % erreurs)
rapport = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "ProjetFusion_trains.txt")
with open(rapport, "w", encoding="utf-8") as f:
    f.write("\n".join(lignes) + "\n")
for l in lignes:
    (unreal.log_error if l.startswith("ERREUR") else unreal.log)("[ProjetFusion trains] " + l)
