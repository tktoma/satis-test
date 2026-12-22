# -*- coding: utf-8 -*-
"""
Projet Fusion — roches des gisements du mod : lithium et terres rares (2026-12-22).

Lancer dans l'éditeur : Tools > Execute Python Script... > Mods/ProjetFusion/Outils/pf_gisements.py
(après pf_objets.py : le matériau /ProjetFusion/Items/M_PFObjetJeu doit exister).
Importe Modeles3D/Gisements dans /ProjetFusion/World/Gisements : textures T_Gisement<Nom>_BC / _MRE / _N, instance
MI_Gisement<Nom>, maillage SM_Gisement<Nom> avec sa collision. Le C++ (PFSitesSubsystem) les pose tout seul.
Rapport : Saved/ProjetFusion_gisements.txt
"""
import os
import unreal

DEST = "/ProjetFusion/World/Gisements"
projet = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
source = os.path.join(projet, "Mods", "ProjetFusion", "Modeles3D", "Gisements")
outils = unreal.AssetToolsHelpers.get_asset_tools()
mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
lignes = ["Dossier source : " + source]


def importe(chemin, dest, nom, options=None):
    t = unreal.AssetImportTask()
    t.set_editor_property("filename", chemin)
    t.set_editor_property("destination_path", dest)
    t.set_editor_property("destination_name", nom)
    t.set_editor_property("replace_existing", True)
    t.set_editor_property("automated", True)
    t.set_editor_property("save", False)
    if options is not None:
        t.set_editor_property("options", options)
    outils.import_asset_tasks([t])
    chemins = list(t.get_editor_property("imported_object_paths") or [])
    return unreal.load_asset(chemins[0]) if chemins else None


mat = unreal.load_asset("/ProjetFusion/Items/M_PFObjetJeu") if eal.does_asset_exist("/ProjetFusion/Items/M_PFObjetJeu") else None
if mat is None:
    lignes.append("ÉCHEC  M_PFObjetJeu absent : lancer d'abord pf_objets.py")
C = unreal.TextureCompressionSettings
for nom in ("GisementLithium", "GisementTerresRares") if mat else ():
    mi_nom = "MI_" + nom
    chemin = DEST + "/" + mi_nom
    mi = unreal.load_asset(chemin) if eal.does_asset_exist(chemin) else outils.create_asset(mi_nom, DEST, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, mat)
    mel.clear_all_material_instance_parameters(mi)
    for suf, param, srgb, comp in (("BC", "Couleur", True, C.TC_DEFAULT), ("MRE", "Reflexion", False, C.TC_MASKS), ("N", "Relief", False, C.TC_NORMALMAP)):
        t_nom = "T_%s_%s" % (nom, suf)
        tex = importe(os.path.join(source, t_nom + ".png"), DEST, t_nom)
        if not isinstance(tex, unreal.Texture2D):
            lignes.append("ÉCHEC  " + t_nom)
            continue
        tex.set_editor_property("srgb", srgb)
        tex.set_editor_property("compression_settings", comp)
        tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP if suf == "N" else unreal.TextureGroup.TEXTUREGROUP_WORLD)
        eal.save_loaded_asset(tex, False)
        mel.set_material_instance_texture_parameter_value(mi, param, tex)
        lignes.append("OK     " + t_nom)
    mel.set_material_instance_scalar_parameter_value(mi, "AvecReflexion", 1.0)
    mel.set_material_instance_scalar_parameter_value(mi, "Lumiere", 4.0)
    mel.update_material_instance(mi)
    eal.save_loaded_asset(mi, False)
    ui = unreal.FbxImportUI()
    for k, v in (("import_mesh", True), ("import_materials", False), ("import_textures", False), ("import_as_skeletal", False),
                 ("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)):
        ui.set_editor_property(k, v)
    sm = ui.get_editor_property("static_mesh_import_data")
    for k, v in (("combine_meshes", True), ("auto_generate_collision", False), ("one_convex_hull_per_ucx", True), ("generate_lightmap_u_vs", False),
                 ("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)):
        sm.set_editor_property(k, v)
    mesh = importe(os.path.join(source, "SM_%s.fbx" % nom), DEST, "SM_" + nom, ui)
    if not isinstance(mesh, unreal.StaticMesh):
        lignes.append("ÉCHEC  SM_" + nom)
        continue
    for k in range(len(mesh.get_editor_property("static_materials"))):
        mesh.set_material(k, mi)
    corps = mesh.get_editor_property("body_setup")
    try:
        n = len(corps.get_editor_property("agg_geom").get_editor_property("convex_elems"))
    except Exception:
        n = "?"
    eal.save_loaded_asset(mesh, False)
    b = mesh.get_bounding_box()
    d = b.max - b.min
    lignes.append("OK     SM_%s  taille %.0f x %.0f x %.0f, collisions convexes : %s" % (nom, d.x, d.y, d.z, n))

rapport = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "ProjetFusion_gisements.txt")
with open(rapport, "w", encoding="utf-8") as f:
    f.write("\n".join(lignes) + "\n")
for ligne in lignes:
    unreal.log(ligne)
unreal.log("Rapport : " + rapport)
