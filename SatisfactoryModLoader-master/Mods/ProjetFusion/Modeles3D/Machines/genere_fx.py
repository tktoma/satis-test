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
          "// Effets : genre (voir PFMachineFx.cpp), position, axe, échelle.",
          "// Pistons : maillage partagé, pied de tige, axe, course (cm), coups/s à 100 %, décalage (tours).",
          "// Cardans : maillage, indice du parent (-1 : bâtiment), centre, axe (repère du parent au repos = celui du bâtiment), tours/s max.",
          "// Tiges : fourreau, coulisse, charnière, direction au repos, retrait de la coulisse (cm), angle levé (degrés).", ""]
machines = []
for fiche in sorted(glob.glob(os.path.join(ICI, "*", "*_bp.json"))):
    d = json.load(open(fiche, encoding="utf-8"))
    anim = d.get("animations") or {}
    helices, effets, pistons = anim.get("helices", []), anim.get("effets", []), anim.get("pistons", [])
    gyros, bras = anim.get("gyros", []), anim.get("bras", [])
    if not helices and not effets and not pistons and not gyros and not bras:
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
            # arc : l'axe est le vecteur départ → arrivée (cm), pas une direction
            lignes.append('\t{ TEXT("%s"), %s, %s, %.2ff },' % (e["genre"], vec(e["pos"]), vec(e["axe"]) if e["genre"].startswith("arc") else axe(e["axe"]), e["echelle"]))
        lignes.append("};")
    if pistons:
        lignes.append("static const FPFFxPistonDef GPFPistons_%s[] = {" % nom)
        for p in pistons:
            lignes.append('\t{ TEXT("%s"), %s, %s, %.2ff, %.2ff, %.3ff },' % (p["mesh"], vec(p["pos"]), axe(p["axe"]), p["course"], p["freq"], p["phase"]))
        lignes.append("};")
    if gyros:
        noms = [g["mesh"].split("_")[-1] for g in gyros]
        lignes.append("static const FPFFxGyroDef GPFGyros_%s[] = {" % nom)
        for g in gyros:
            par = g.get("parent")
            ip = noms.index(par) if par else -1
            assert ip < len([x for x in noms[:noms.index(g["mesh"].split("_")[-1])]]), "parent après l'enfant : " + g["mesh"]
            lignes.append('\t{ TEXT("%s"), %d, %s, %s, %.3ff },' % (g["mesh"], ip, vec(g["pos"]), axe(g["axe"]), g["vitesse"]))
        lignes.append("};")
    if bras:
        lignes.append("static const FPFFxArmDef GPFArms_%s[] = {" % nom)
        for b in bras:
            lignes.append('\t{ TEXT("%s"), TEXT("%s"), %s, %s, %.1ff, %.1ff },' % (b["fourreau"], b["coulisse"], vec(b["pos"]), axe(b["dir"]), b["retrait"], b.get("haut", 90.0)))
        lignes.append("};")
    machines.append('\t{ TEXT("%s"), %s, %d, %s, %d, %s, %d, %s, %d, %s, %d },' % (
        nom, ("GPFRotors_" + nom) if helices else "nullptr", len(helices),
        ("GPFEffects_" + nom) if effets else "nullptr", len(effets),
        ("GPFPistons_" + nom) if pistons else "nullptr", len(pistons),
        ("GPFGyros_" + nom) if gyros else "nullptr", len(gyros),
        ("GPFArms_" + nom) if bras else "nullptr", len(bras)))
lignes += ["", "static const FPFFxMachineDef GPFMachineFx[] = {"] + machines + ["};", ""]
open(SORTIE, "w", encoding="utf-8-sig", newline="\n").write("\n".join(lignes))
print("ÉCRIT", os.path.normpath(SORTIE), len(machines), "machines")
