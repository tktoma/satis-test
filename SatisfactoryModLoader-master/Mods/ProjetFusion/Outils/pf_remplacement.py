# -*- coding: utf-8 -*-
"""
Projet Fusion — REMPLACEMENT SUR PLACE des câbles thermiques (2026-12-23).

Lancer dans l'éditeur, APRÈS le Build de Visual Studio : Tools > Execute Python Script... > Mods/ProjetFusion/Outils/pf_remplacement.py
Met la nouvelle classe C++ PFThermalCableHologram comme parente de Holo_CableThermique (avant : FGPipelineHologram). Les réglages de
l'hologramme sont gardés. Vérifie aussi l'hologramme des 3 câbles et des 5 modules. Relançable sans risque.
Rapport : Saved/ProjetFusion_remplacement.txt
"""
import os
import unreal

eal = unreal.EditorAssetLibrary
lignes = []
erreurs = 0
DOSSIER = "/ProjetFusion/Buildings/"
HOLO = DOSSIER + "CableThermiqueMk1/Holo_CableThermique"
REGLAGES = ("mBendRadius", "mBendRadius2D", "mMinBendRadius", "mMaxSplineLength", "mDefaultPipelineSupportRecipe", "mDefaultPipelineWallSupportRecipe",
            "mDefaultBuildMode", "mBuildModeAuto", "mBuildModeAuto2D", "mBuildModeNoodle", "mBuildModeHorzToVert", "mBuildModeCurve", "mBuildModeStraight")


def defauts(chemin):
    classe = unreal.load_class(None, "%s.%s_C" % (chemin, chemin.rsplit("/", 1)[1]))
    return unreal.get_default_object(classe) if classe else None


def lire(objet, noms):
    valeurs = {}
    for n in noms:
        try:
            valeurs[n] = objet.get_editor_property(n)
        except Exception:
            pass
    return valeurs


parent = unreal.load_class(None, "/Script/ProjetFusion.PFThermalCableHologram")
bp = unreal.load_asset(HOLO) if eal.does_asset_exist(HOLO) else None
if not parent:
    erreurs += 1
    lignes.append("ERREUR  classe PFThermalCableHologram absente : fermer l'éditeur, Build dans Visual Studio (Development Editor / Win64), rouvrir, relancer")
elif not bp:
    erreurs += 1
    lignes.append("ERREUR  introuvable : " + HOLO)
elif isinstance(defauts(HOLO), unreal.PFThermalCableHologram):
    lignes.append("OK      Holo_CableThermique a déjà la bonne classe parente")
else:
    avant = lire(defauts(HOLO), REGLAGES)
    unreal.BlueprintEditorLibrary.reparent_blueprint(bp, parent)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    d = defauts(HOLO)
    for n, v in avant.items():                       # les réglages doivent survivre au changement de parent
        try:
            if d.get_editor_property(n) != v:
                d.set_editor_property(n, v)
                lignes.append("        réglage remis : %s" % n)
        except Exception as e:
            erreurs += 1
            lignes.append("ERREUR  réglage %s : %s" % (n, e))
    if isinstance(d, unreal.PFThermalCableHologram) and eal.save_loaded_asset(bp, False):
        lignes.append("OK      Holo_CableThermique : nouvelle classe parente PFThermalCableHologram, %d réglages gardés" % len(avant))
    else:
        erreurs += 1
        lignes.append("ERREUR  Holo_CableThermique pas changé ou pas enregistré. À la main : l'ouvrir, File > Reparent Blueprint > PFThermalCableHologram, Compile, Save")

for nom, attendu in [("CableThermiqueMk%d" % i, "PFThermalCableHologram") for i in (1, 2, 3)] + [
        (n, "PFDrillModuleHologram") for n in ("ModuleForeuse", "ModuleForeuseMk2", "ModuleForeuseMk3", "ModuleExtracteurMk1", "ModuleExtracteurMk2")]:
    d = defauts(DOSSIER + "%s/Build_%s" % (nom, nom))
    if not d:
        erreurs += 1
        lignes.append("ERREUR  Build_%s introuvable" % nom)
        continue
    try:
        classe = d.get_editor_property("mHologramClass")
        bon = classe is not None and isinstance(unreal.get_default_object(classe), getattr(unreal, attendu))
        lignes.append("%s Build_%s : hologramme %s" % ("OK     " if bon else "ERREUR ", nom, classe.get_name() if classe else "aucun"))
        erreurs += 0 if bon else 1
    except Exception as e:
        lignes.append("?       Build_%s : hologramme illisible (%s)" % (nom, e))

lignes.append("")
lignes.append("TOUT EST BON" if not erreurs else "%d erreur(s)" % erreurs)
rapport = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "ProjetFusion_remplacement.txt")
with open(rapport, "w", encoding="utf-8") as f:
    f.write("\n".join(lignes) + "\n")
for l in lignes:
    (unreal.log_error if l.startswith("ERREUR") else unreal.log)("[ProjetFusion remplacement] " + l)
