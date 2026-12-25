# -*- coding: utf-8 -*-
"""
Projet Fusion — logo lumineux des ports thermiques (2026-12-25, demande de tktoma).

Lancé tout seul par pf_optimise.py quand le port n'a pas encore son logo. À la main : Tools > Execute Python Script... > pf_logo_port.py
Crée les deux couleurs (MI_LogoFroid, MI_LogoChaud, instances de M_PFEffetCable) et réimporte SM_PortThermique.
Pour changer une couleur ou la force de la lumière : modifier COULEURS puis relancer ce script.
"""
import os
import unreal

COULEURS = {"LogoFroid": (0.02, 0.70, 1.0, 2.5), "LogoChaud": (1.0, 0.20, 0.01, 2.5)}         # rouge, vert, bleu, intensité
DOSSIER, MATIERES = "/ProjetFusion/Buildings/PortThermique", "/ProjetFusion/Materials"
USINE = {"MI_Factory_Base_01": "/Game/FactoryGame/-Shared/Material/MI_Factory_Base_01", "DecalColor_Masked": "/Game/FactoryGame/Buildable/-Shared/Material/DecalColor_Masked"}


def logo_port():
    """Renvoie une phrase pour le rapport ; lève une erreur si quelque chose manque."""
    eal, mel = unreal.EditorAssetLibrary, unreal.MaterialEditingLibrary
    outils = unreal.AssetToolsHelpers.get_asset_tools()
    parent = unreal.load_asset(MATIERES + "/M_PFEffetCable")
    if not isinstance(parent, unreal.Material):
        raise RuntimeError("M_PFEffetCable introuvable")
    mats = {n: unreal.load_asset(c) for n, c in USINE.items()}
    for nom, (r, v, b, force) in COULEURS.items():
        chemin = MATIERES + "/MI_" + nom
        mi = unreal.load_asset(chemin) if eal.does_asset_exist(chemin) else outils.create_asset("MI_" + nom, MATIERES, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        mel.set_material_instance_parent(mi, parent)
        mel.set_material_instance_vector_parameter_value(mi, "Couleur", unreal.LinearColor(r, v, b, 1.0))
        mel.set_material_instance_scalar_parameter_value(mi, "Intensite", force)
        mel.update_material_instance(mi)
        lu = mel.get_material_instance_vector_parameter_value(mi, "Couleur")
        if abs(lu.r - r) + abs(lu.g - v) + abs(lu.b - b) > 0.01 or abs(mel.get_material_instance_scalar_parameter_value(mi, "Intensite") - force) > 0.01:
            raise RuntimeError("MI_%s : couleur refusée" % nom)
        eal.save_loaded_asset(mi, False)
        mats[nom] = mi

    fbx = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Mods", "ProjetFusion", "Modeles3D", "PortThermique", "SM_PortThermique.fbx")
    ui = unreal.FbxImportUI()
    for k, v in (("import_mesh", True), ("import_materials", False), ("import_textures", False), ("import_as_skeletal", False), ("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)):
        ui.set_editor_property(k, v)
    sm = ui.get_editor_property("static_mesh_import_data")
    for k, v in (("combine_meshes", True), ("auto_generate_collision", False), ("generate_lightmap_u_vs", False), ("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)):
        sm.set_editor_property(k, v)
    t = unreal.AssetImportTask()
    for k, v in (("filename", fbx), ("destination_path", DOSSIER), ("destination_name", "SM_PortThermique"), ("replace_existing", True), ("automated", True), ("save", False), ("options", ui)):
        t.set_editor_property(k, v)
    outils.import_asset_tasks([t])
    port = unreal.load_asset(DOSSIER + "/SM_PortThermique")
    if not isinstance(port, unreal.StaticMesh):
        raise RuntimeError("SM_PortThermique pas importé")
    vus = []
    for k, s in enumerate(port.get_editor_property("static_materials")):
        nom = str(s.get_editor_property("material_slot_name"))
        if not mats.get(nom):
            raise RuntimeError("SM_PortThermique : matériau inconnu « %s »" % nom)
        port.set_material(k, mats[nom])
        vus.append(nom)
    if not set(COULEURS) <= set(vus):
        raise RuntimeError("SM_PortThermique : logo absent après l'import (%s)" % ", ".join(vus))
    d = port.get_bounding_box().max - port.get_bounding_box().min
    if abs(d.x - 24) > 1 or abs(d.y - 72) > 1 or abs(d.z - 72) > 1:
        raise RuntimeError("SM_PortThermique : mauvaise taille (%.0f x %.0f x %.0f)" % (d.x, d.y, d.z))
    eal.save_loaded_asset(port, False)
    return "logo des ports thermiques posé, %d triangles" % port.get_num_triangles(0)


def a_son_logo():
    port = unreal.load_asset(DOSSIER + "/SM_PortThermique") if unreal.EditorAssetLibrary.does_asset_exist(DOSSIER + "/SM_PortThermique") else None
    if not isinstance(port, unreal.StaticMesh):
        return False
    poses = {str(s.get_editor_property("material_slot_name")): s.get_editor_property("material_interface") for s in port.get_editor_property("static_materials")}
    return all(poses.get(n) and poses[n].get_name() == "MI_" + n for n in COULEURS)


if __name__ == "__main__":
    unreal.log("[ProjetFusion] " + logo_port())
