# -*- coding: utf-8 -*-
"""Projet Fusion — textes anglais (2026-12-24).

Le code est écrit en français (LOCTEXT / NSLOCTEXT, espace de noms « ProjetFusion »). Ce script lit toutes les phrases du code,
prend leur version anglaise dans Outils/textes_anglais.txt (une ligne « clé|texte », \\n pour un retour à la ligne) et écrit
Source/ProjetFusion/Private/Core/PFEnglish.inl, donné à Unreal au démarrage par PFText::RegisterEnglish.
À relancer après chaque changement de texte (python3 Outils/pf_textes.py) : Unreal compare la phrase française mot à mot, une phrase
modifiée sans relance s'affiche en français. Les commandes de test (/pf_…) restent en français.
Contrôles : phrase sans anglais, anglais en trop, clé utilisée deux fois avec deux textes, variables {0} différentes.
"""
import glob
import os
import re
import sys

ICI = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(os.path.dirname(ICI), "Source", "ProjetFusion")
SORTIE = os.path.join(SRC, "Private", "Core", "PFEnglish.inl")


def litteraux(s, i):
    """Suite de chaînes C collées à partir de i : (texte, position après)."""
    out, n = "", 0
    while True:
        while s[i] in " \t\r\n":
            i += 1
        if s.startswith("//", i):
            i = s.index("\n", i)
            continue
        if s[i] != '"':
            return (out if n else None), i
        i += 1
        n += 1
        while s[i] != '"':
            if s[i] == "\\":
                out += {"n": "\n", "t": "\t", '"': '"', "\\": "\\", "r": "\r"}[s[i + 1]]
                i += 2
            else:
                out += s[i]
                i += 1
        i += 1


def phrases():
    trouve, erreurs = {}, []
    for f in sorted(glob.glob(os.path.join(SRC, "P*", "**", "*.*"), recursive=True)):
        if f.endswith("PFEnglish.inl"):
            continue
        s = open(f, encoding="utf-8-sig").read()
        for m in re.finditer(r"\b(NS)?LOCTEXT\s*\(", s):
            i = m.end()
            if m.group(1):
                _, i = litteraux(s, i)
                i += 1
            cle, i = litteraux(s, i)
            texte, i = litteraux(s, i + 1) if s[i] == "," else (None, i)
            if cle is None or texte is None or s[i] != ")":
                erreurs.append("illisible : %s, position %d" % (os.path.basename(f), m.start()))
                continue
            if cle in trouve and trouve[cle] != texte:
                erreurs.append("clé « %s » avec deux textes (%s)" % (cle, os.path.basename(f)))
            trouve[cle] = texte
    return trouve, erreurs


def c(t):
    return t.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n")


def main():
    fr, erreurs = phrases()
    en = {}
    for ligne in open(os.path.join(ICI, "textes_anglais.txt"), encoding="utf-8"):
        ligne = ligne.rstrip("\r\n")
        if ligne:
            cle, texte = ligne.split("|", 1)
            en[cle] = texte.replace("\\n", "\n")
    manque = [k for k in fr if k not in en and not k.startswith("Usage_")]
    trop = [k for k in en if k not in fr]
    for k in fr:
        if k in en and sorted(set(re.findall(r"\{\w+\}", fr[k]))) != sorted(set(re.findall(r"\{\w+\}", en[k]))):
            erreurs.append("variables différentes : " + k)
        if k in en and fr[k].count("\n") != en[k].count("\n"):
            erreurs.append("retours à la ligne différents : " + k)
    lignes = ["// Écrit par Outils/pf_textes.py : ne pas modifier à la main.\n"]
    for k in fr:
        if k in en:
            lignes.append('{ TEXT("%s"), TEXT("%s"), TEXT("%s") },\n' % (c(k), c(fr[k]), c(en[k])))
    with open(SORTIE, "w", encoding="utf-8", newline="\n") as f:
        f.writelines(lignes)
    print("%d phrases, %d en anglais ; sans anglais : %s ; en trop : %s" % (len(fr), len(lignes) - 1, manque or "aucune", trop or "aucune"))
    for e in erreurs:
        print("!!", e)
    return 1 if erreurs or manque else 0


if __name__ == "__main__":
    sys.exit(main())
