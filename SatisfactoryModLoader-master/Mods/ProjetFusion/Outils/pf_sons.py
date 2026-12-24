# -*- coding: utf-8 -*-
"""
Projet Fusion — IMPORT des sons des machines (2026-12-23).

Lancer dans l'éditeur : Tools > Execute Python Script... > Mods/ProjetFusion/Outils/pf_sons.py
Modeles3D/Sons/wav/<Nom>/SW_<Nom>_<NN>[_<variante>].wav  ->  /ProjetFusion/Sounds/<Nom>/SW_<Nom>_<NN>[_<variante>]
Les fonds (liste dans wav/fonds.txt) sont mis en boucle. Relançable sans risque : seuls les nouveaux sons et ceux dont le fichier a changé sont importés.
Tant que les sons d'une machine ne sont pas tous importés, le C++ garde pour elle les anciennes boucles du jeu.
Rapport : Saved/ProjetFusion_sons.txt
"""
import glob
import os
import unreal

projet = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
racine = os.path.join(projet, "Mods", "ProjetFusion", "Modeles3D", "Sons", "wav")
eal = unreal.EditorAssetLibrary
lignes = ["Dossier source : " + racine]
fonds = set()
if os.path.exists(os.path.join(racine, "fonds.txt")):
    with open(os.path.join(racine, "fonds.txt"), encoding="utf-8") as f:
        fonds = set(l.strip() for l in f if l.strip())
else:
    lignes.append("ERREUR  wav/fonds.txt introuvable : les fonds ne seraient pas en boucle")

TOTAL = 359                                                                   # machines 240, train 33, phase 6 34, équipements 17, nobélisques 16, fuite de gaz 8, wagon 15
fichiers = sorted(glob.glob(os.path.join(racine, "*", "SW_*.wav")))
contenu = os.path.join(projet, "Mods", "ProjetFusion", "Content", "Sounds")


def a_jour(chemin):
    """Déjà importé, et le fichier n'a pas changé depuis : on ne le refait pas (l'import complet est long)."""
    u = os.path.join(contenu, os.path.basename(os.path.dirname(chemin)), os.path.splitext(os.path.basename(chemin))[0] + ".uasset")
    return os.path.exists(u) and os.path.getmtime(u) > os.path.getmtime(chemin)


taches = []
deja = 0
for chemin in fichiers:
    if a_jour(chemin):
        deja += 1
        continue
    t = unreal.AssetImportTask()
    t.set_editor_property("filename", chemin)
    t.set_editor_property("destination_path", "/ProjetFusion/Sounds/" + os.path.basename(os.path.dirname(chemin)))
    t.set_editor_property("destination_name", os.path.splitext(os.path.basename(chemin))[0])
    t.set_editor_property("automated", True)
    t.set_editor_property("replace_existing", True)
    t.set_editor_property("save", False)
    taches.append(t)

bons, rates = 0, []
par_machine = {}
with unreal.ScopedSlowTask(len(taches), "Sons des machines") as barre:
    barre.make_dialog(True)
    for t in taches:
        if barre.should_cancel():
            lignes.append("ARRÊTÉ par l'utilisateur : relancer le script pour finir")
            break
        nom = str(t.get_editor_property("destination_name"))
        dossier = str(t.get_editor_property("destination_path"))
        barre.enter_progress_frame(1, nom)
        cible = dossier + "/" + nom
        try:
            unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
            son = unreal.load_asset(cible) if eal.does_asset_exist(cible) else None
            if not isinstance(son, unreal.SoundWave):
                rates.append("%s : pas importé" % nom)
                continue
            son.set_editor_property("looping", nom in fonds)
            if not eal.save_asset(cible, False):
                rates.append("%s : pas enregistré" % nom)
                continue
            bons += 1
            machine = dossier.rsplit("/", 1)[1]
            par_machine[machine] = par_machine.get(machine, 0) + 1
        except Exception as e:
            rates.append("%s : %s" % (nom, e))

for machine in sorted(par_machine):
    lignes.append("%-22s %3d sons" % (machine, par_machine[machine]))
lignes.append("")
lignes.append("%d sons importés, %d déjà à jour, sur %d fichiers (attendu : %d), %d en boucle prévus" % (bons, deja, len(fichiers), TOTAL, len(fonds)))
lignes += ["ERREUR  " + r for r in rates]
if not rates and bons + deja == len(fichiers) == TOTAL and fonds:
    lignes.append("TOUT EST BON")
rapport = os.path.join(projet, "Saved", "ProjetFusion_sons.txt")
with open(rapport, "w", encoding="utf-8") as f:
    f.write("\n".join(lignes))
for l in lignes:
    (unreal.log_error if l.startswith("ERREUR") else unreal.log_warning if l.startswith("ARR") else unreal.log)("[ProjetFusion sons] " + l)
