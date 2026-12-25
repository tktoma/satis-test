# -*- coding: utf-8 -*-
"""
Projet Fusion — archives À PARTAGER, sans les fichiers de débogage .pdb (2026-12-25, demande de tktoma).

À lancer après « Alpakit Release » : Tools > Execute Python Script... > Mods/ProjetFusion/Outils/pf_archive_partage.py
Lit les archives de Saved/ArchivedPlugins/ProjetFusion/ et en écrit une copie allégée dans Saved/ArchivedPlugins/ProjetFusion/Partage/.
Les archives d'Alpakit et le mod installé ne changent pas : garder l'archive complète de chaque version partagée, ses .pdb servent à lire
les rapports de plantage des joueurs.
Rapport : Saved/ProjetFusion_partage.txt
"""
import glob
import os
import sys
import zipfile


def allege(source, cible):
    """Copie une archive sans ses .pdb, la relit pour la contrôler. Renvoie (taille avant, taille après) en octets."""
    essai = cible + ".tmp"
    with zipfile.ZipFile(source) as a, zipfile.ZipFile(essai, "w", zipfile.ZIP_DEFLATED) as b:
        garde = [i for i in a.infolist() if not i.filename.lower().endswith(".pdb")]
        if not any(i.filename.endswith("ProjetFusion.uplugin") for i in garde) or not any(i.filename.endswith(".dll") for i in garde):
            raise RuntimeError("archive incomplète")
        for i in garde:
            if i.is_dir():
                continue
            fiche = zipfile.ZipInfo(i.filename, i.date_time)
            fiche.compress_type, fiche.external_attr, fiche.file_size = zipfile.ZIP_DEFLATED, i.external_attr, i.file_size
            with a.open(i) as lu, b.open(fiche, "w") as ecrit:
                while True:
                    bloc = lu.read(1 << 20)
                    if not bloc:
                        break
                    ecrit.write(bloc)
    with zipfile.ZipFile(source) as a, zipfile.ZipFile(essai) as b:      # même contenu : tailles et sommes de contrôle
        voulu = {i.filename: (i.file_size, i.CRC) for i in a.infolist() if not i.is_dir() and not i.filename.lower().endswith(".pdb")}
        obtenu = {i.filename: (i.file_size, i.CRC) for i in b.infolist()}
        if voulu != obtenu or b.testzip():
            raise RuntimeError("la copie ne correspond pas à l'original")
    os.replace(essai, cible)
    return os.path.getsize(source), os.path.getsize(cible)


def tout(projet):
    dossier = os.path.join(projet, "Saved", "ArchivedPlugins", "ProjetFusion")
    lignes, erreurs = [], 0
    sources = sorted(glob.glob(os.path.join(dossier, "*.zip")))
    if not sources:
        lignes.append("ERREUR  aucune archive dans %s : lancer d'abord Alpakit Release" % dossier)
        erreurs = 1
    os.makedirs(os.path.join(dossier, "Partage"), exist_ok=True)
    for s in sources:
        try:
            avant, apres = allege(s, os.path.join(dossier, "Partage", os.path.basename(s)))
            lignes.append("OK      %s : %.0f Mo au lieu de %.0f" % (os.path.basename(s), apres / 1e6, avant / 1e6))
        except Exception as e:
            erreurs += 1
            lignes.append("ERREUR  %s : %s" % (os.path.basename(s), e))
    lignes += ["", "Archives à partager : " + os.path.join(dossier, "Partage"), "TOUT EST BON" if not erreurs else "%d erreur(s)" % erreurs]
    with open(os.path.join(projet, "Saved", "ProjetFusion_partage.txt"), "w", encoding="utf-8") as f:
        f.write("\n".join(lignes) + "\n")
    return lignes


if __name__ == "__main__":
    try:
        import unreal
        for l in tout(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())):
            (unreal.log_error if l.startswith("ERREUR") else unreal.log)("[ProjetFusion partage] " + l)
    except ImportError:                                                      # hors de l'éditeur : python pf_archive_partage.py <dossier du projet>
        print("\n".join(tout(sys.argv[1])))
