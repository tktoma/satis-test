"""Génère Source/ProjetFusion/Private/Buildables/PFMachineFxTable.inl depuis les fiches Machines/<Nom>/<Nom>_bp.json
(champ « animations » écrit par pf_machines.fiche_bp : hélices animées et effets du jeu).
Lancer après avoir régénéré les machines : python3 genere_fx.py
"""
import glob, json, os

ICI = os.path.dirname(os.path.abspath(__file__))
SORTIE = os.path.join(ICI, "..", "..", "Source", "ProjetFusion", "Private", "Buildables", "PFMachineFxTable.inl")


def vec(v):
    return "FVector(%.0f, %.0f, %.0f)" % tuple(float(x) + 0.0 for x in v)


def axe(v):
    return "FVector(%.3f, %.3f, %.3f)" % tuple(float(x) + 0.0 for x in v)


lignes = ["// Généré par Modeles3D/Machines/genere_fx.py depuis les fiches <Nom>_bp.json : ne pas modifier à la main.",
          "// Hélices : maillage /ProjetFusion/Buildings/<Nom>/mesh/<Mesh>, position et axe dans le repère du bâtiment, tours/s à 100 %.",
          "// Effets : genre (voir PFMachineFx.cpp), position, axe, échelle.", ""]
machines = []
for fiche in sorted(glob.glob(os.path.join(ICI, "*", "*_bp.json"))):
    d = json.load(open(fiche, encoding="utf-8"))
    anim = d.get("animations") or {}
    helices, effets = anim.get("helices", []), anim.get("effets", [])
    if not helices and not effets:
        continue
    nom = d["nom"]
    if helices:
        lignes.append("static const FPFFxRotorDef GPFRotors_%s[] = {" % nom)
        for h in helices:
            lignes.append('\t{ TEXT("%s"), %s, %s, %.2ff },' % (h["mesh"], vec(h["pos"]), axe(h["axe"]), h["vitesse"]))
        lignes.append("};")
    if effets:
        lignes.append("static const FPFFxEffectDef GPFEffects_%s[] = {" % nom)
        for e in effets:
            lignes.append('\t{ TEXT("%s"), %s, %s, %.2ff },' % (e["genre"], vec(e["pos"]), axe(e["axe"]), e["echelle"]))
        lignes.append("};")
    machines.append('\t{ TEXT("%s"), %s, %d, %s, %d },' % (
        nom, ("GPFRotors_" + nom) if helices else "nullptr", len(helices),
        ("GPFEffects_" + nom) if effets else "nullptr", len(effets)))
lignes += ["", "static const FPFFxMachineDef GPFMachineFx[] = {"] + machines + ["};", ""]
open(SORTIE, "w", encoding="utf-8-sig", newline="\n").write("\n".join(lignes))
print("ÉCRIT", os.path.normpath(SORTIE), len(machines), "machines")
