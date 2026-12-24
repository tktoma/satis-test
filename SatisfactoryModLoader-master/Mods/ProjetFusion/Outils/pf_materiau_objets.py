# -*- coding: utf-8 -*-
"""
Projet Fusion — refait seulement le matériau commun des objets, M_PFObjetJeu (2026-12-25), sans réimporter maillages ni textures.

Lancer : Tools > Execute Python Script... > Mods/ProjetFusion/Outils/pf_materiau_objets.py, puis Alpakit Dev.
Reprend la partie 1 de pf_objets.py, pour n'avoir qu'une seule description du matériau. pf_tout.py le fait aussi.
Rapport : Saved/ProjetFusion_materiau.txt
"""
import os
import unreal

racine = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
with open(os.path.join(racine, "Mods", "ProjetFusion", "Outils", "pf_objets.py"), encoding="utf-8-sig") as f:
    code = f.read().split("# ---------------------------------------------------------------- 1 bis.")[0]
g = {"__name__": "pf_materiau"}
try:
    exec(compile(code, "pf_objets.py", "exec"), g)
    lignes = [l for l in g["lignes"] if not l.startswith("Dossier")]
except Exception as ex:
    lignes = ["ERREUR %s" % ex]
lignes.append("" if any(l.startswith("ERREUR") for l in lignes) else "TOUT EST BON")
with open(os.path.join(racine, "Saved", "ProjetFusion_materiau.txt"), "w", encoding="utf-8") as f:
    f.write("\n".join(lignes) + "\n")
for l in lignes:
    (unreal.log_error if l.startswith("ERREUR") else unreal.log)("[Matériau] " + l)
