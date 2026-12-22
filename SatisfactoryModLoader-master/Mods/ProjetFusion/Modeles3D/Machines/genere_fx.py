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
          "// Tiges : fourreau, coulisse, charnière, direction au repos, retrait de la coulisse (cm), angle levé (degrés).",
          "// Lanceur : capsule, parachute, voyant, lame d'iris, repos de la capsule, haut du tube, hauteur de disparition,",
          "//   hauteur de retour sous parachute, voyants (position, lacet), voyants par anneau, lames (pivot, lacet fermée, lacet d'ouverture).",
          "// Chenillard : lumières (maillage, position, lacet, angle autour de la machine, couleur, lueur de fond), tours/s, queue (degrés).", ""]
machines = []
for fiche in sorted(glob.glob(os.path.join(ICI, "*", "*_bp.json"))):
    d = json.load(open(fiche, encoding="utf-8"))
    anim = d.get("animations") or {}
    helices, effets, pistons = anim.get("helices", []), anim.get("effets", []), anim.get("pistons", [])
    gyros, bras, lanceur = anim.get("gyros", []), anim.get("bras", []), anim.get("lanceur")
    chen = anim.get("chenillard")
    if not helices and not effets and not pistons and not gyros and not bras and not lanceur and not chen:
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
    if lanceur:
        L = lanceur
        lignes.append("static const FPFFxLightDef GPFLights_%s[] = {" % nom)
        for v in L["voyants"]:
            lignes.append("\t{ %s, %.2ff }," % (vec(v["pos"]), v["yaw"]))
        lignes.append("};")
        lignes.append("static const FPFFxBladeDef GPFBlades_%s[] = {" % nom)
        for v in L["volets"]:
            lignes.append("\t{ FVector(%.1f, %.1f, %.1f), %.2ff, %.3ff }," % (tuple(v["pos"]) + (v["yaw"], v["ouvert"])))
        lignes.append("};")
        lignes.append('static const FPFFxLauncherDef GPFLauncher_%s = { TEXT("%s"), TEXT("%s"), TEXT("%s"), TEXT("%s"), %s, %.1ff, %.1ff, %.1ff, GPFLights_%s, %d, %d, GPFBlades_%s, %d };' % (
            nom, L["capsule"], L["parachute"], L["voyant"], L["volet"], vec(L["culasse"]), L["bouche_z"], L["vol_z"], L["para_z"],
            nom, len(L["voyants"]), L["par_niveau"], nom, len(L["volets"])))
    if chen:
        lignes.append("static const FPFFxChaseLightDef GPFChaseLights_%s[] = {" % nom)
        for v in chen["lumieres"]:
            lignes.append('\t{ TEXT("%s"), FVector(%.1f, %.1f, %.1f), %.2ff, %.2ff, FLinearColor(%.3ff, %.3ff, %.3ff), %.2ff },' % (
                (v["mesh"],) + tuple(v["pos"]) + (v["yaw"], v["angle"]) + tuple(v["couleur"]) + (v["base"],)))
        lignes.append("};")
        lignes.append("static const FPFFxChaseDef GPFChase_%s = { GPFChaseLights_%s, %d, %.3ff, %.1ff };" % (
            nom, nom, len(chen["lumieres"]), chen["vitesse"], chen["queue"]))
    machines.append('\t{ TEXT("%s"), %s, %d, %s, %d, %s, %d, %s, %d, %s, %d, %s, %s },' % (
        nom, ("GPFRotors_" + nom) if helices else "nullptr", len(helices),
        ("GPFEffects_" + nom) if effets else "nullptr", len(effets),
        ("GPFPistons_" + nom) if pistons else "nullptr", len(pistons),
        ("GPFGyros_" + nom) if gyros else "nullptr", len(gyros),
        ("GPFArms_" + nom) if bras else "nullptr", len(bras),
        ("&GPFLauncher_" + nom) if lanceur else "nullptr", ("&GPFChase_" + nom) if chen else "nullptr"))
lignes += ["", "static const FPFFxMachineDef GPFMachineFx[] = {"] + machines + ["};", ""]
open(SORTIE, "w", encoding="utf-8-sig", newline="\n").write("\n".join(lignes))
print("ÉCRIT", os.path.normpath(SORTIE), len(machines), "machines")

# ---------------------------------------------------------------- voyant d'état et sons (22/12) → PFMachineSignalsTable.inl
# Sons continus du jeu (dossier /Game/WwiseAudio/Events/Buildable/Factory/), point d'émission (repère du bâtiment).
SONS = {
    "Accumulateur": (["HadronCollider/Play_HadronCollider_Ambience", "HadronCollider/Play_HadronCollider_Ring01"], (0, 0, 900)),
    "CatapulteOrbitale": (["Portal/Play_F_Portal_IdleLoop"], (0, 0, 800)),
    "CentraleFusion": (["HadronCollider/Play_HadronCollider_Chamber", "HadronCollider/Play_HadronCollider_Ambience"], (0, 0, 700)),
    "MachineTri": (["Blender/Play_Blender_Ambience", "Blender/Play_Blender_Rattle"], (-300, 0, 500)),
    "Refroidisseur": (["Smelter/_Shared/Play_Smelter_Shared_EngineLoop", "Packager/Play_Packager_Ambience"], (0, 0, 350)),
    "CollecteurGaz": (["Smelter/_Shared/Play_Smelter_Shared_ExhaustLoop", "Pipeline/Play_PipelinePumpMk2_Engine"], (0, 0, 700)),
    "Cheminee": (["Generator/Generator_Fuel/Play_F_Generator_Fuel_Exhaust"], (0, 0, 1500)),
    "PiegeMagnetique": (["HadronCollider/Play_HadronCollider_Ring03"], (0, 0, 450)),
    "Radiateur": (["Smelter/_Shared/Play_Smelter_Shared_ExhaustLoop"], (0, 0, 300)),
    "ModuleForeuse": (["Blender/Play_Blender_Rattle"], (0, 0, 280)),
    "ModuleForeuseMk2": (["Blender/Play_Blender_Rattle", "Converter/Play_Converter_Idle_Powered"], (0, 0, 280)),
    "ModuleForeuseMk3": (["Blender/Play_Blender_Rattle", "HadronCollider/Play_HadronCollider_Ring02"], (0, 0, 300)),
    "ModuleExtracteurMk1": (["Pipeline/Play_PipelinePumpMk2_Engine"], (0, 0, 200)),
    "ModuleExtracteurMk2": (["Pipeline/Play_PipelinePumpMk2_Engine", "Pump/Pump_Oil/Play_F_Pump_Oil_Pump_Engine"], (0, 0, 200)),
}
# Machines gardées telles quelles par tktoma (revue du 22/12 : « Garder ») : places trouvées par cherche_voyant.py et sons choisis, pas
# activés. Mettre True pour les ajouter.
GARDEES = {
    "ChambreIrradiation": (False, (675, -640, 190), 90, ["Converter/Play_Converter_Idle_Producing"], (0, 0, 400)),
    "Electrolyseur": (False, (650, 520, 70), 90, ["Blender/Play_Blender_Residue", "Converter/Play_Converter_Idle_Powered"], (0, 0, 350)),
    "TourRefroidissement": (False, (480, 120, 210), 90, ["Generator/Generator_GeoThermal/Play_GeoThermal_Producing"], (0, 0, 900)),
    "TurbineVapeur": (False, (750, 320, 70), 90, ["Generator/Generator_Coal/MixDown/Play_B_Generator_Coal_MixDown_TurbineLoop"], (0, 0, 400)),
}
L = ["// Généré par Modeles3D/Machines/genere_fx.py (voyants des fiches <Nom>_bp.json, sons choisis dans ce script) : ne pas modifier à la main.",
     "static const FPFMachineSignalsDef GPFMachineSignals[] = {"]
VOY = {}
for fiche in glob.glob(os.path.join(ICI, "*", "*_bp.json")):
    d = json.load(open(fiche, encoding="utf-8")); v = (d.get("animations") or {}).get("voyant")
    if v: VOY[d["nom"]] = (v["pos"], v["yaw"])
SIG = {n: (VOY.get(n), s, p) for n, (s, p) in SONS.items()}
SIG.update({n: ((pos, yaw), s, p) for n, (actif, pos, yaw, s, p) in GARDEES.items() if actif})
for n in sorted(SIG):
    v, s, p = SIG[n]; s = s + [None] * (2 - len(s))
    L.append('\t{ TEXT("%s"), %s, %s, %.1ff, %s, { %s } },' % (n, "true" if v else "false", vec(v[0]) if v else "FVector::ZeroVector", v[1] if v else 0, vec(p),
                                                              ", ".join('TEXT("%s")' % x if x else "nullptr" for x in s)))
L.append("};")
S2 = os.path.join(os.path.dirname(SORTIE), "PFMachineSignalsTable.inl")
open(S2, "w", encoding="utf-8").write("\n".join(L) + "\n")
print("signaux :", len(SIG), "machines,", sum(1 for v in SIG.values() if v[0]), "voyants")
