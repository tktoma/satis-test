# -*- coding: utf-8 -*-
"""
Projet Fusion — RELEVÉ des objets, jalons et recherches M.A.M. du jeu de base (lecture seule, ne modifie rien).

Lancer dans l'éditeur : Tools > Execute Python Script... > choisir ce fichier.
Rapport : Saved/ProjetFusion_jeu.txt (lu par Claude directement sur le disque).
  1. Objets (/Game/FactoryGame/Resource) : nom, nom affiché, forme, pile, énergie, radioactivité.
  2. Jalons, recherches M.A.M., etc. (/Game/FactoryGame/Schematics) : type, palier, coût, durée, dépendances, déblocages.
  3. Arbres de recherche du M.A.M. : noeuds et schémas reliés (relevé des propriétés lisibles).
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


def short(value):
    try:
        return value.get_name()
    except Exception:
        text = str(value)
        return text.split(".")[-1].strip("'\" >")


def load_cdo(data):
    try:
        bp = unreal.load_asset(str(data.package_name))
        if bp is None:
            return None, None
        gen = bp.generated_class() if hasattr(bp, "generated_class") else None
        if gen is None:
            return bp, None
        return bp, unreal.get_default_object(gen)
    except Exception:
        return None, None


def amounts(list_value):
    parts = []
    for entry in list_value or []:
        item = prop(entry, "item_class", "ItemClass")
        amount = prop(entry, "amount", "Amount") or 0
        if item is not None:
            parts.append("%g %s" % (amount, short(item).replace("Desc_", "").replace("_C", "")))
    return ", ".join(parts) if parts else "-"


registry = unreal.AssetRegistryHelpers.get_asset_registry()

# ------------------------------------------------------------------ 1. Objets
out("=== 1. OBJETS (/Game/FactoryGame/Resource)")
out("nom | nom affiché | forme | pile | énergie MJ | radioactivité")
for data in sorted(registry.get_assets_by_path("/Game/FactoryGame/Resource", recursive=True), key=lambda d: str(d.asset_name)):
    name = str(data.asset_name)
    if not (name.startswith("Desc_") or name.startswith("BP_EquipmentDescriptor") or name.startswith("BP_ItemDescriptor")):
        continue
    _, cdo = load_cdo(data)
    if cdo is None:
        continue
    out("%s | %s | %s | %s | %s | %s" % (
        name, prop(cdo, "m_display_name", "mDisplayName"), str(prop(cdo, "m_form", "mForm")).split(".")[-1],
        str(prop(cdo, "m_stack_size", "mStackSize")).split(".")[-1], prop(cdo, "m_energy_value", "mEnergyValue"),
        prop(cdo, "m_radioactive_decay", "mRadioactiveDecay")))

# ------------------------------------------------------------------ 2. Schémas
out("")
out("=== 2. SCHÉMAS (/Game/FactoryGame/Schematics) : jalons, M.A.M., boutique, disques durs…")
out("nom | nom affiché | type | palier | durée | coût | dépendances | déblocages")
for data in sorted(registry.get_assets_by_path("/Game/FactoryGame/Schematics", recursive=True), key=lambda d: str(d.package_name)):
    name = str(data.asset_name)
    if not (name.startswith("Schematic_") or name.startswith("Research_") or name.startswith("ResourceSink_") or name.startswith("Recipe")):
        if "Schematic" not in name and "Research" not in name:
            continue
    _, cdo = load_cdo(data)
    if cdo is None or prop(cdo, "m_type", "mType") is None:
        continue
    deps = []
    for dep in prop(cdo, "m_schematic_dependencies", "mSchematicDependencies") or []:
        for sub in (prop(dep, "m_schematics", "mSchematics") or []):
            deps.append(short(sub))
    unlocks = []
    for unlock in prop(cdo, "m_unlocks", "mUnlocks") or []:
        kind = short(unlock.get_class()).replace("BP_Unlock", "").replace("FGUnlock", "")
        recipes = prop(unlock, "m_recipes", "mRecipes")
        if recipes:
            unlocks.append("%s[%s]" % (kind, ", ".join(short(r) for r in recipes)))
            continue
        schematics = prop(unlock, "m_schematics", "mSchematics")
        if schematics:
            unlocks.append("%s[%s]" % (kind, ", ".join(short(s) for s in schematics)))
            continue
        unlocks.append(kind)
    out("%s | %s | %s | %s | %s | %s | %s | %s" % (
        str(data.package_name).replace("/Game/FactoryGame/Schematics/", ""), prop(cdo, "m_display_name", "mDisplayName"),
        str(prop(cdo, "m_type", "mType")).split(".")[-1], prop(cdo, "m_tech_tier", "mTechTier"),
        prop(cdo, "m_time_to_complete", "mTimeToComplete"), amounts(prop(cdo, "m_cost", "mCost")),
        ", ".join(deps) or "-", "; ".join(unlocks) or "-"))

# ------------------------------------------------------------------ 3. Arbres M.A.M.
out("")
out("=== 3. ARBRES DE RECHERCHE M.A.M.")
for data in sorted(registry.get_assets_by_path("/Game/FactoryGame/Schematics/Research", recursive=True), key=lambda d: str(d.asset_name)):
    name = str(data.asset_name)
    if "ResearchTree" not in name:
        continue
    bp, cdo = load_cdo(data)
    obj = cdo or bp
    out("")
    out("-- %s : %s" % (name, prop(obj, "m_display_name", "mDisplayName")))
    out("   pré-requis : %s" % ", ".join(short(s) for s in (prop(obj, "m_preliminary_schematics", "mPreliminarySchematics") or [])))
    nodes = prop(obj, "m_nodes", "mNodes") or []
    out("   %d noeud(s)" % len(nodes))
    for node in nodes:
        info = []
        data_struct = prop(node, "m_node_data_struct", "mNodeDataStruct")
        for field in ("schematic", "Schematic", "coordinates", "Coordinates", "parents", "Parents", "unhidden_by", "UnHiddenBy"):
            value = prop(data_struct, field) if data_struct is not None else None
            if value is not None:
                info.append("%s=%s" % (field, short(value) if field.lower() == "schematic" else str(value)))
        if not info:
            info.append(str(node))
        out("   - " + " ; ".join(info))

path = os.path.join(unreal.Paths.project_saved_dir(), "ProjetFusion_jeu.txt")
with open(path, "w", encoding="utf-8") as f:
    f.write("\n".join(lines))
unreal.log("Projet Fusion : relevé du jeu écrit dans %s" % path)
