# -*- coding: utf-8 -*-
"""
Projet Fusion — RELEVÉ des bâtiments du jeu de base pour l'outil d'équilibrage (lecture seule, ne modifie rien).

Lancer dans l'éditeur : Tools > Execute Python Script... > choisir ce fichier.
Rapport : Saved/ProjetFusion_batiments_jeu.txt (lu par Outils/pf_equilibrage.py).

Relève, dans les Blueprints du jeu :
  - machines : électricité (MW), exposant de l'overclock, horloge min / max, emplacements de somersloop ;
  - extracteurs (foreuses, puits, pétrole, eau) : durée d'un cycle, objets par cycle ;
  - centrales : production (MW), carburants acceptés, eau consommée, géothermie (production variable) ;
  - carburants nucléaires : déchets rendus ;
  - recettes à électricité variable (accélérateur de particules, convertisseur, encodeur) : constante et facteur.
"""
import os
import unreal

lines = []


def out(text=""):
    lines.append(text)


def prop(obj, *names):
    for name in names:
        try:
            return obj.get_editor_property(name)
        except Exception:
            pass
    return None


def nom(value):
    if value is None:
        return ""
    try:
        return value.get_name()
    except Exception:
        text = str(value)
        return text.split(".")[-1].strip("'\" >")


def cdo_of(package):
    try:
        bp = unreal.load_asset(package)
        gen = bp.generated_class() if hasattr(bp, "generated_class") else None
        return unreal.get_default_object(gen) if gen else None
    except Exception:
        return None


registry = unreal.AssetRegistryHelpers.get_asset_registry()

# ------------------------------------------------------------------ Bâtiments
CHAMPS = [
    ("mw", ("m_power_consumption",)),
    ("exposant", ("m_power_consumption_exponent",)),
    ("horloge_min", ("m_min_potential",)),
    ("horloge_max", ("m_max_potential",)),
    ("somersloops", ("m_production_shard_slot_size",)),
    ("somersloop_bonus", ("m_production_shard_boost_multiplier",)),
    ("somersloop_exposant", ("m_production_boost_power_consumption_exponent",)),
    ("cycle_s", ("m_extract_cycle_time",)),
    ("objets_par_cycle", ("m_items_per_cycle",)),
    ("production_mw", ("m_power_production",)),
    ("chargement", ("m_fuel_load_amount",)),
    ("eau_par_mw", ("m_supplemental_to_power_ratio",)),
    ("geo_constante", ("m_variable_power_production_constant",)),
    ("geo_facteur", ("m_variable_power_production_factor",)),
]
out("=== 1. BÂTIMENTS (/Game/FactoryGame/Buildable)")
out("nom | classe parente | valeurs")
for data in sorted(registry.get_assets_by_path("/Game/FactoryGame/Buildable", recursive=True), key=lambda d: str(d.asset_name)):
    name = str(data.asset_name)
    if not name.startswith("Build_"):
        continue
    cdo = cdo_of(str(data.package_name))
    if cdo is None:
        continue
    valeurs = []
    for cle, noms in CHAMPS:
        v = prop(cdo, *noms)
        if v is not None:
            try:
                valeurs.append("%s=%g" % (cle, float(v)))
            except Exception:
                pass
    if not any(v.startswith(("mw=", "production_mw=", "cycle_s=")) for v in valeurs):
        continue
    carburants = prop(cdo, "m_default_fuel_classes") or []
    if carburants:
        valeurs.append("carburants=" + ",".join(nom(c).replace("Desc_", "").replace("_C", "") for c in carburants))
    supplement = prop(cdo, "m_supplemental_resource_class")
    if supplement:
        valeurs.append("supplement=" + nom(supplement).replace("Desc_", "").replace("_C", ""))
    parent = ""
    try:
        parent = cdo.get_class().get_super_class().get_name()
    except Exception:
        pass
    out("%s | %s | %s" % (name, parent, "; ".join(valeurs)))

# ------------------------------------------------------------------ Carburants nucléaires
out("")
out("=== 2. CARBURANTS (énergie, déchets)")
out("nom | énergie MJ | déchet | déchets par unité")
for data in sorted(registry.get_assets_by_path("/Game/FactoryGame/Resource", recursive=True), key=lambda d: str(d.asset_name)):
    name = str(data.asset_name)
    if not name.startswith("Desc_"):
        continue
    cdo = cdo_of(str(data.package_name))
    if cdo is None:
        continue
    energie = prop(cdo, "m_energy_value") or 0
    dechet = prop(cdo, "m_spent_fuel_class")
    quantite = prop(cdo, "m_amount_of_waste")
    if not energie and dechet is None:
        continue
    out("%s | %g | %s | %s" % (name.replace("Desc_", ""), float(energie), nom(dechet).replace("Desc_", "").replace("_C", "") if dechet else "-",
                               quantite if quantite is not None else "-"))

# ------------------------------------------------------------------ Recettes à électricité variable
out("")
out("=== 3. RECETTES À ÉLECTRICITÉ VARIABLE")
out("recette | constante MW | facteur MW")
for data in sorted(registry.get_assets_by_path("/Game/FactoryGame/Recipes", recursive=True), key=lambda d: str(d.asset_name)):
    name = str(data.asset_name)
    if not name.startswith("Recipe_"):
        continue
    cdo = cdo_of(str(data.package_name))
    if cdo is None:
        continue
    constante = prop(cdo, "m_variable_power_consumption_constant") or 0
    facteur = prop(cdo, "m_variable_power_consumption_factor") or 0
    if constante or facteur:
        out("%s | %g | %g" % (name, float(constante), float(facteur)))

path = os.path.join(unreal.Paths.project_saved_dir(), "ProjetFusion_batiments_jeu.txt")
with open(path, "w", encoding="utf-8") as f:
    f.write("\n".join(lines))
unreal.log("Projet Fusion : relevé des bâtiments écrit dans %s" % path)
