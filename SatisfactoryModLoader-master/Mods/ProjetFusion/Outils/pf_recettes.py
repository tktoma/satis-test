# -*- coding: utf-8 -*-
"""
Projet Fusion — RELEVÉ des recettes du jeu de base (lecture seule, ne modifie rien).

Lancer dans l'éditeur : Tools > Execute Python Script... > choisir ce fichier.
Rapport : Saved/ProjetFusion_recettes.txt (lu par Claude directement sur le disque).
Pour chaque recette de /Game/FactoryGame/Recipes : machine, durée, ingrédients et produits (solides / fluides),
places d'entrée libres dans la machine (règle « place libre ou ingrédient le plus simple » du plan de contenu).
"""
import os
import unreal

ROOT = "/Game/FactoryGame/Recipes"

# Entrées des machines du jeu : (solides, fluides)
MACHINES = {
    "Build_SmelterMk1": ("Fonderie simple", 1, 0),
    "Build_FoundryMk1": ("Fonderie", 2, 0),
    "Build_ConstructorMk1": ("Constructeur", 1, 0),
    "Build_AssemblerMk1": ("Assembleuse", 2, 0),
    "Build_ManufacturerMk1": ("Façonneuse", 4, 0),
    "Build_OilRefinery": ("Raffinerie", 1, 1),
    "Build_Blender": ("Mélangeur", 2, 2),
    "Build_Packager": ("Conditionneur", 1, 1),
    "Build_HadronCollider": ("Accélérateur de particules", 2, 1),
    "Build_Converter": ("Convertisseur", 2, 0),
    "Build_QuantumEncoder": ("Encodeur quantique", 3, 1),
}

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


def cls_name(value):
    try:
        return value.get_name()
    except Exception:
        text = str(value)
        return text.split(".")[-1].strip("'\" >")


form_cache = {}


def item_info(item_class):
    """(nom court, nom affiché, est fluide)"""
    name = cls_name(item_class)
    if name in form_cache:
        return form_cache[name]
    display, fluid = name, False
    try:
        cdo = unreal.get_default_object(item_class)
        form = str(prop(cdo, "m_form", "mForm"))
        fluid = ("LIQUID" in form.upper()) or ("GAS" in form.upper())
        text = prop(cdo, "m_display_name", "mDisplayName")
        if text is not None and str(text):
            display = str(text)
    except Exception:
        pass
    form_cache[name] = (name.replace("Desc_", "").replace("_C", ""), display, fluid)
    return form_cache[name]


def amounts(list_value):
    result = []
    for entry in list_value or []:
        item = prop(entry, "item_class", "ItemClass")
        amount = prop(entry, "amount", "Amount") or 0
        if item is None:
            continue
        short, display, fluid = item_info(item)
        if fluid:
            result.append((short, display, amount / 1000.0, True))
        else:
            result.append((short, display, amount, False))
    return result


def fmt(items):
    parts = []
    for short, display, amount, fluid in items:
        parts.append("%s %s%s" % (("%g" % amount), short, " (m³)" if fluid else ""))
    return ", ".join(parts) if parts else "-"


registry = unreal.AssetRegistryHelpers.get_asset_registry()
assets = sorted(registry.get_assets_by_path(ROOT, recursive=True), key=lambda d: str(d.package_name))
count = 0
rows = []
for data in assets:
    name = str(data.asset_name)
    if not name.startswith("Recipe_"):
        continue
    try:
        bp = unreal.load_asset(str(data.package_name))
        gen = bp.generated_class() if hasattr(bp, "generated_class") else None
        cdo = unreal.get_default_object(gen) if gen else None
    except Exception as error:
        rows.append("!! %s : chargement impossible (%s)" % (name, error))
        continue
    if cdo is None:
        continue
    ingredients = amounts(prop(cdo, "m_ingredients", "mIngredients"))
    products = amounts(prop(cdo, "m_product", "mProduct"))
    duration = prop(cdo, "m_manufactoring_duration", "mManufactoringDuration") or 0
    produced = prop(cdo, "m_produced_in", "mProducedIn") or []
    machines = []
    for soft in produced:
        text = str(soft)
        for key in MACHINES:
            if key in text:
                machines.append(key)
        if "BuildGun" in text or "Build_Gun" in text:
            machines.append("BuildGun")
        if "WorkBench" in text or "Workshop" in text:
            machines.append("Établi")
    machine = next((m for m in machines if m in MACHINES), machines[0] if machines else "?")
    free = ""
    if machine in MACHINES:
        label, solid_slots, fluid_slots = MACHINES[machine]
        used_solid = len([i for i in ingredients if not i[3]])
        used_fluid = len([i for i in ingredients if i[3]])
        free = "libres : %d solide(s), %d fluide(s)" % (solid_slots - used_solid, fluid_slots - used_fluid)
        machine = label
    folder = str(data.package_path).replace(ROOT, "").strip("/")
    display = str(prop(cdo, "m_display_name", "mDisplayName") or "")
    rows.append("%s | %s | %s | %s | %g s | ENTRÉE : %s | SORTIE : %s | %s" % (
        folder, name, display, machine, duration, fmt(ingredients), fmt(products), free))
    count += 1

out("Projet Fusion — relevé des recettes du jeu (%d recettes)" % count)
out("dossier | recette | nom affiché | machine | durée | entrées | sorties | places libres")
for row in rows:
    out(row)

path = os.path.join(unreal.Paths.project_saved_dir(), "ProjetFusion_recettes.txt")
with open(path, "w", encoding="utf-8") as f:
    f.write("\n".join(lines))
unreal.log("Projet Fusion : relevé des recettes écrit dans %s (%d recettes)" % (path, count))
