# -*- coding: utf-8 -*-
"""
Projet Fusion — IMPORT des maillages des objets du mod (2026-12-21).

Lancer dans l'éditeur : Tools > Execute Python Script... > Mods/ProjetFusion/Outils/pf_objets.py
1. Importe la palette Modeles3D/Objets/T_PFPalette.png (couleurs, sRGB) et T_PFPaletteParams.png (R = métal,
   G = rugosité, B = lumière / 10, linéaire) dans /ProjetFusion/Items, sans mipmap, filtrage au plus proche.
2. Crée (ou refait) le matériau /ProjetFusion/Items/M_PFObjets :
   Base Color = palette, Metallic = Params.R, Roughness = Params.G, Emissive = palette × Params.B × 10.
3. Importe chaque Modeles3D/Objets/SM_<Nom>.fbx dans /ProjetFusion/Items/SM_<Nom> (remplace l'existant),
   sans matériau ni texture du FBX, puis met M_PFObjets dans l'emplacement 0. Enregistre tout.
Rien à brancher ensuite : le C++ charge tout seul /ProjetFusion/Items/SM_<IconName> pour l'objet du même nom
(log « [Objets] N objet(s) du mod avec leur propre maillage »).
Les icônes des objets sont dans Modeles3D/Icones avec celles des bâtiments : relancer aussi pf_icones.py.
Rapport : Saved/ProjetFusion_objets.txt
"""
import glob
import os
import unreal

DEST = "/ProjetFusion/Items"
projet = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
source = os.path.join(projet, "Mods", "ProjetFusion", "Modeles3D", "Objets")
outils = unreal.AssetToolsHelpers.get_asset_tools()
mel = unreal.MaterialEditingLibrary
lignes = ["Dossier source : " + source]


def importe(chemin, nom, options=None):
    t = unreal.AssetImportTask()
    t.set_editor_property("filename", chemin)
    t.set_editor_property("destination_path", DEST)
    t.set_editor_property("destination_name", nom)
    t.set_editor_property("replace_existing", True)
    t.set_editor_property("automated", True)
    t.set_editor_property("save", False)
    if options is not None:
        t.set_editor_property("options", options)
    outils.import_asset_tasks([t])
    chemins = list(t.get_editor_property("imported_object_paths") or [])
    return unreal.load_asset(chemins[0]) if chemins else None


# ---------------------------------------------------------------- 1. palette
textures = {}
for nom, srgb in (("T_PFPalette", True), ("T_PFPaletteParams", False)):
    tex = importe(os.path.join(source, nom + ".png"), nom)
    if not isinstance(tex, unreal.Texture2D):
        lignes.append("ÉCHEC  " + nom)
        continue
    tex.set_editor_property("srgb", srgb)
    tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP)
    tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    tex.set_editor_property("filter", unreal.TextureFilter.TF_NEAREST)
    tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD)
    unreal.EditorAssetLibrary.save_loaded_asset(tex, False)
    textures[nom] = tex
    lignes.append("OK     " + nom)

# ---------------------------------------------------------------- 2. matériau
chemin_mat = DEST + "/M_PFObjets"
mat = unreal.load_asset(chemin_mat) if unreal.EditorAssetLibrary.does_asset_exist(chemin_mat) else None
if mat is None:
    mat = outils.create_asset("M_PFObjets", DEST, unreal.Material, unreal.MaterialFactoryNew())
else:
    mel.delete_all_material_expressions(mat)
if mat and len(textures) == 2:
    couleur = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -700, -100)
    couleur.set_editor_property("texture", textures["T_PFPalette"])
    couleur.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    params = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -700, 250)
    params.set_editor_property("texture", textures["T_PFPaletteParams"])
    params.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    mel.connect_material_property(couleur, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(params, "R", unreal.MaterialProperty.MP_METALLIC)
    mel.connect_material_property(params, "G", unreal.MaterialProperty.MP_ROUGHNESS)
    fois = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -350, 350)
    mel.connect_material_expressions(couleur, "RGB", fois, "A")
    mel.connect_material_expressions(params, "B", fois, "B")
    dix = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -150, 350)
    dix.set_editor_property("const_b", 10.0)
    mel.connect_material_expressions(fois, "", dix, "A")
    mel.connect_material_property(dix, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat, False)
    lignes.append("OK     M_PFObjets")
else:
    lignes.append("ÉCHEC  M_PFObjets (palette manquante)")

# ---------------------------------------------------------------- 3. maillages
fichiers = sorted(glob.glob(os.path.join(source, "SM_*.fbx")))
ok = 0
for chemin in fichiers:
    nom = os.path.splitext(os.path.basename(chemin))[0]
    ui = unreal.FbxImportUI()
    ui.set_editor_property("import_mesh", True)
    ui.set_editor_property("import_materials", False)
    ui.set_editor_property("import_textures", False)
    ui.set_editor_property("import_as_skeletal", False)
    ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
    sm = ui.get_editor_property("static_mesh_import_data")
    sm.set_editor_property("combine_meshes", True)
    sm.set_editor_property("auto_generate_collision", True)
    sm.set_editor_property("generate_lightmap_u_vs", False)
    mesh = importe(chemin, nom, ui)
    if not isinstance(mesh, unreal.StaticMesh):
        lignes.append("ÉCHEC  " + nom)
        continue
    if mat:
        mesh.set_material(0, mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mesh, False)
    ok += 1
    lignes.append("OK     " + nom)

lignes.append("%d / %d maillage(s) importé(s) dans %s" % (ok, len(fichiers), DEST))
rapport = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "ProjetFusion_objets.txt")
with open(rapport, "w", encoding="utf-8") as f:
    f.write("\n".join(lignes) + "\n")
for ligne in lignes:
    unreal.log(ligne)
unreal.log("Rapport : " + rapport)
