# -*- coding: utf-8 -*-
"""
Projet Fusion — IMPORT de toutes les icônes des bâtiments (2026-12-21).

Lancer dans l'éditeur : Tools > Execute Python Script... > choisir ce fichier (Mods/ProjetFusion/Outils/pf_icones.py).
Importe chaque Modeles3D/Icones/T_<Nom>.png dans /ProjetFusion/Icons/ (Content/Icons du mod) sous le nom T_<Nom>,
en remplaçant celles qui existent déjà, avec les réglages des icônes du jeu : Compression UserInterface2D (RGBA),
Mip Gen Settings NoMipmaps, Texture Group UI, sRGB. Puis enregistre les textures.
Rien à brancher ensuite : le C++ charge tout seul /ProjetFusion/Icons/T_<Nom> pour le bâtiment du même nom.
Rapport : Saved/ProjetFusion_icones.txt (et le journal Output Log, catégorie LogPython).
"""
import glob
import os
import unreal

DESTINATION = "/ProjetFusion/Icons"

projet = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
source = os.path.join(projet, "Mods", "ProjetFusion", "Modeles3D", "Icones")
fichiers = sorted(glob.glob(os.path.join(source, "T_*.png")))
lignes = ["Dossier source : " + source, "%d icône(s) trouvée(s)" % len(fichiers)]

taches = []
for chemin in fichiers:
    tache = unreal.AssetImportTask()
    tache.set_editor_property("filename", chemin)
    tache.set_editor_property("destination_path", DESTINATION)
    tache.set_editor_property("destination_name", os.path.splitext(os.path.basename(chemin))[0])
    tache.set_editor_property("replace_existing", True)
    tache.set_editor_property("automated", True)
    tache.set_editor_property("save", False)
    taches.append(tache)
if taches:
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(taches)

ok = 0
for tache in taches:
    nom = tache.get_editor_property("destination_name")
    chemins = list(tache.get_editor_property("imported_object_paths") or [])
    if not chemins:
        lignes.append("ÉCHEC  " + nom + " (rien d'importé)")
        continue
    texture = unreal.load_asset(chemins[0])
    if not isinstance(texture, unreal.Texture2D):
        lignes.append("ÉCHEC  " + nom + " (pas une texture : " + str(type(texture)) + ")")
        continue
    texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    texture.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    texture.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
    texture.set_editor_property("srgb", True)
    unreal.EditorAssetLibrary.save_loaded_asset(texture, False)
    ok += 1
    lignes.append("OK     " + nom + "  ->  " + chemins[0])

lignes.append("%d / %d icône(s) importée(s) et enregistrée(s) dans %s" % (ok, len(fichiers), DESTINATION))
rapport = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "ProjetFusion_icones.txt")
with open(rapport, "w", encoding="utf-8") as f:
    f.write("\n".join(lignes) + "\n")
for ligne in lignes:
    unreal.log(ligne)
unreal.log("Rapport : " + rapport)
