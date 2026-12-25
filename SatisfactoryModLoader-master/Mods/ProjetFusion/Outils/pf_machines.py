# -*- coding: utf-8 -*-
"""
Projet Fusion — RÉIMPORT des modèles de machines et de leurs pièces mobiles (2026-12-22).

Lancer dans l'éditeur : Tools > Execute Python Script... > Mods/ProjetFusion/Outils/pf_machines.py
Pour chaque machine de LISTE : Modeles3D/Machines/<Nom>/SM_*.fbx et Modeles3D/Machines/<Nom>/anim/SM_*.fbx sont importés dans
/ProjetFusion/Buildings/<Nom>/mesh (le dossier que le C++ et les Blueprints utilisent), par-dessus les anciens, avec les collisions
UCX_ du fichier et les matériaux du jeu selon le nom de l'emplacement. Les Blueprints ne changent pas : ils pointent sur les mêmes maillages.
Rapport : Saved/ProjetFusion_machines.txt
"""
import glob
import os
import unreal

LISTE = ["Accumulateur", "CatapulteOrbitale", "CentraleFusion", "MachineTri", "Refroidisseur", "CollecteurGaz", "Cheminee", "PiegeMagnetique",
         "ModuleForeuse", "ModuleForeuseMk2", "ModuleForeuseMk3", "ModuleExtracteurMk1", "ModuleExtracteurMk2",
         # 22/12 (allègement des polygones) : toutes les machines sont refaites
         "ChambreIrradiation", "Electrolyseur", "TourRefroidissement", "TurbineVapeur", "ForeuseLaser", "ExtracteurLaser",
         "GareMk2", "QuaiFretMk2", "QuaiFluideMk2"]          # la locomotive Mk2 : pf_trains.py
AUTRES = [("ConvoyeurMagnetique/SM_ConvoyeurMagnetique.fbx", "ConvoyeurMagnetique"), ("JonctionThermique/SM_JonctionThermique.fbx", "FusionneurThermique"),
          ("Radiateur/v3/SM_Radiateur.fbx", "Radiateur"), ("Radiateur/v3/SM_Radiateur_Ventilateur.fbx", "Radiateur"),
          ("ReservoirFroid/SM_ReservoirFroid.fbx", "ReservoirFroid"), ("PortThermique/SM_PortThermique.fbx", "PortThermique")]
AUTRES += [("SupportCable/SM_%s.fbx" % n, "SupportCable") for n in ("SupportCable", "SupportCableMural", "SupportCablePoteau1", "SupportCablePoteau2",
                                                                   "SupportCablePoteau3", "SupportCablePoteau4", "ManchonCableMk1", "ManchonCableMk2", "ManchonCableMk3")]
SANS_MESH = ("PortThermique",)          # rangé dans Buildings/<Nom> directement
# Niveaux de détail : (part des triangles, taille à l'écran à partir de laquelle il sert). De près rien ne change ; au loin Unreal
# affiche une version plus légère. Liste vide = pas de niveaux de détail. Seulement au-dessus de MINI triangles.
NIVEAUX = [(1.0, 1.0), (0.5, 0.15), (0.2, 0.05)]
MINI = 3000
MATERIAUX = {
    "MI_Factory_Base_01": "/Game/FactoryGame/-Shared/Material/MI_Factory_Base_01",
    "MI_MyNewMachine": "/Game/FactoryGame/-Shared/Material/MI_Factory_Base_01",
    "DecalColor_Masked": "/Game/FactoryGame/Buildable/-Shared/Material/DecalColor_Masked",
    "Decal_Normal": "/Game/FactoryGame/Buildable/-Shared/Material/Decal_Normal",
    "ChampMagnetique": "/ProjetFusion/Materials/MI_ChampMagnetique",
    "LogoFroid": "/ProjetFusion/Materials/MI_LogoFroid", "LogoChaud": "/ProjetFusion/Materials/MI_LogoChaud",     # pf_logo_port.py
}

racine = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Mods", "ProjetFusion", "Modeles3D")
outils = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary
lignes = ["Dossier source : " + racine]
mats = {n: (unreal.load_asset(c) if eal.does_asset_exist(c) else None) for n, c in MATERIAUX.items()}
for n, m in mats.items():
    if m is None:
        lignes.append("ATTENTION  matériau introuvable : " + MATERIAUX[n])


def niveaux(mesh):
    """Niveaux de détail automatiques de l'éditeur ; renvoie un texte pour le rapport."""
    try:
        n = mesh.get_num_triangles(0)
        if not NIVEAUX or n < MINI:
            return "%d triangles" % n
        reglages = []
        for part, taille in NIVEAUX:
            q = unreal.StaticMeshReductionSettings()
            q.set_editor_property("percent_triangles", part)
            q.set_editor_property("screen_size", taille)
            reglages.append(q)
        o = unreal.StaticMeshReductionOptions()
        o.set_editor_property("auto_compute_lod_screen_size", False)
        o.set_editor_property("reduction_settings", reglages)
        k = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem).set_lods_with_notification(mesh, o, False)
        return "%d triangles, %s niveaux de détail" % (n, k)
    except Exception as e:
        return "niveaux de détail non faits (%s)" % e


def importe(chemin, destination):
    nom = os.path.splitext(os.path.basename(chemin))[0]
    cible = destination + "/" + nom
    neuf = not eal.does_asset_exist(cible)
    avant = {}
    if not neuf:
        ancien = unreal.load_asset(cible)
        if isinstance(ancien, unreal.StaticMesh):
            for s in ancien.get_editor_property("static_materials"):
                avant[str(s.get_editor_property("material_slot_name"))] = s.get_editor_property("material_interface")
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
    chemins = list(t.get_editor_property("imported_object_paths") or [])
    mesh = unreal.load_asset(chemins[0]) if chemins else None
    if not isinstance(mesh, unreal.StaticMesh):
        lignes.append("ÉCHEC  " + nom)
        return False
    poses = []
    for k, s in enumerate(mesh.get_editor_property("static_materials")):
        sn = str(s.get_editor_property("material_slot_name"))
        m = mats.get(sn) or avant.get(sn)
        if m:
            mesh.set_material(k, m)
        poses.append(sn if m else sn + " (INCONNU)")
    try:
        geo = mesh.get_editor_property("body_setup").get_editor_property("agg_geom")
        n = sum(len(geo.get_editor_property(e)) for e in ("convex_elems", "box_elems", "sphere_elems", "sphyl_elems"))
    except Exception:
        n = "?"
    detail = niveaux(mesh)
    eal.save_loaded_asset(mesh, False)
    b = mesh.get_bounding_box()
    d = b.max - b.min
    lignes.append("%s %s  %.0f x %.0f x %.0f, collisions %s, %s  (%s)" % ("NOUVEAU" if neuf else "OK     ", nom, d.x, d.y, d.z, n, detail, ", ".join(poses)))
    return True


travail = []
for machine in LISTE:
    dossier = os.path.join(racine, "Machines", machine)
    for chemin in sorted(glob.glob(os.path.join(dossier, "SM_*.fbx"))) + sorted(glob.glob(os.path.join(dossier, "anim", "SM_*.fbx"))):
        travail.append((chemin, "/ProjetFusion/Buildings/%s/mesh" % machine))
for chemin, machine in AUTRES:
    travail.append((os.path.join(racine, *chemin.split("/")), "/ProjetFusion/Buildings/%s%s" % (machine, "" if machine in SANS_MESH else "/mesh")))

ok = 0
with unreal.ScopedSlowTask(len(travail), "Projet Fusion : réimport des machines") as barre:
    barre.make_dialog(True)
    for chemin, destination in travail:
        if barre.should_cancel():
            lignes.append("ARRÊTÉ par l'utilisateur")
            break
        barre.enter_progress_frame(1, os.path.basename(chemin))
        if not os.path.exists(chemin):
            lignes.append("ABSENT " + chemin)
            continue
        ok += bool(importe(chemin, destination))
lignes.append("%d / %d maillage(s) importé(s)" % (ok, len(travail)))

rapport = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "ProjetFusion_machines.txt")
with open(rapport, "w", encoding="utf-8") as f:
    f.write("\n".join(lignes) + "\n")
for ligne in lignes:
    unreal.log(ligne)
unreal.log("Rapport : " + rapport)
