# -*- coding: utf-8 -*-
"""
Projet Fusion — TOUT IMPORTER puis tout optimiser, en un seul lancement (2026-12-24).

Tools > Execute Python Script... > Mods/ProjetFusion/Outils/pf_tout.py
Lance les scripts d'import dans le bon ordre, puis pf_optimise.py. Un script en échec n'arrête pas les suivants.
Pour n'en faire que quelques-uns : raccourcir la liste ETAPES.
Non compris : pf_arche.py (phase 6), pf_remplacement.py, pf_batiments_jeu.py, déjà faits et inchangés.
Rapport : Saved/ProjetFusion_tout.txt (le détail de chacun reste dans son propre rapport).
"""
import os
import time
import traceback
import unreal

# script, rapport écrit dans Saved/
ETAPES = (("pf_objets.py", "ProjetFusion_objets.txt"), ("pf_gisements.py", "ProjetFusion_gisements.txt"), ("pf_machines.py", "ProjetFusion_machines.txt"),
          ("pf_icones.py", "ProjetFusion_icones.txt"), ("pf_equipements.py", "ProjetFusion_equipements.txt"),
          ("pf_trains.py", "ProjetFusion_trains.txt"), ("pf_sons.py", "ProjetFusion_sons.txt"), ("pf_optimise.py", "ProjetFusion_optimise.txt"))

projet = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
outils = os.path.join(projet, "Mods", "ProjetFusion", "Outils")
bilan = []
for script, rapport in ETAPES:
    debut = time.time()
    chemin = os.path.join(outils, script)
    try:
        with open(chemin, encoding="utf-8") as f:
            code = f.read()
        exec(compile(code, chemin, "exec"), {"__name__": "__main__", "__file__": chemin})
        etat = "OK"
    except Exception:
        etat = "ERREUR"
        unreal.log_error("[ProjetFusion tout] " + script + "\n" + traceback.format_exc())
        bilan.append("        " + traceback.format_exc().strip().replace("\n", "\n        "))
    texte = os.path.join(projet, "Saved", rapport)
    mauvais = []
    if os.path.exists(texte) and os.path.getmtime(texte) >= debut - 2:
        with open(texte, encoding="utf-8") as f:
            mauvais = [l.strip() for l in f if l.startswith(("ERREUR", "ÉCHEC", "ABSENT"))]
    elif etat == "OK":
        etat, mauvais = "ERREUR", ["pas de rapport écrit"]
    if mauvais:
        etat = "ERREUR"
    bilan.append("%-7s %-20s %4.0f s" % (etat, script, time.time() - debut))
    bilan += ["        " + m for m in mauvais[:15]]

bilan.append("")
bilan.append("TOUT EST BON" if not any(l.startswith("ERREUR") for l in bilan) else "À REVOIR : envoyer ce fichier à Claude")
with open(os.path.join(projet, "Saved", "ProjetFusion_tout.txt"), "w", encoding="utf-8") as f:
    f.write("\n".join(bilan) + "\n")
for l in bilan:
    (unreal.log_error if l.startswith("ERREUR") else unreal.log)("[ProjetFusion tout] " + l)
