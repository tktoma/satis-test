#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Projet Fusion — outil d'équilibrage de la carte (Claude, 2026-12-10).

Question posée : avec TOUTES les ressources de la carte, partagées entre les produits finaux selon un poids
(pf_poids.txt), combien de chaque produit final peut-on fabriquer par minute ? Avec quelles machines,
quelle électricité, quel refroidissement (mode difficile), et à chaque phase de l'ascenseur spatial ?

Méthode (simple à expliquer) :
  1. Maximum de chaque ressource de base par minute (gisements de la 1.0, selon la foreuse : Mk1, Mk2, Mk3,
     Mk3 + module de foreuse du mod), plafonné par le meilleur tapis de la phase. Eau, air, gaz collectés :
     illimités (plafond PLAFOND_ILLIMITE, signalé dans le rapport).
  2. Toutes les recettes disponibles à la phase (classiques ET alternatives ; chaque produit n'est compté
     qu'une fois : il peut venir de plusieurs recettes, mais c'est le même objet).
  3. Partage par « remplissage progressif » : on augmente tous les produits finaux en même temps,
     proportionnellement à leur poids ; quand une ressource est épuisée, les produits qui en ont besoin
     s'arrêtent, les autres continuent avec ce qui reste. Résultat = le maximum possible pour chacun,
     sans en privilégier un au-delà de son poids.
  4. Plan final : on refait le calcul des machines au plus économe (moins de ressources rares, puis moins
     de machines) pour compter machines, électricité et refroidissement.
  5. Chaînes de A à Z : pour chaque produit final, sa chaîne seule à son débit (recettes, machines,
     entrées / sorties par minute, ressources de base, sous-produits).

Entrées : Saved/ProjetFusion_recettes.txt et Saved/ProjetFusion_jeu.txt (scripts pf_recettes.py, pf_jeu.py),
          Source/ProjetFusion/Private/Content/PFContent.cpp et PFItems.cpp (recettes et objets du mod),
          Public/PFBalance.h (électricité des bâtiments du mod, sous-produits du module de foreuse),
          Outils/pf_poids.txt (poids des produits finaux).
Sortie  : un rapport Markdown.

Utilisation : python3 pf_equilibrage.py [--sortie rapport.md] [--classiques] [--oc-foreuses 100]
              [--chaines "Phase 4" "Mk3+modules"] [--saved DOSSIER]
Besoin : Python 3 + numpy + scipy.
"""
import argparse
import math
import os
import re
import sys
from collections import defaultdict

import numpy as np
from scipy.optimize import linprog

ICI = os.path.dirname(os.path.abspath(__file__))
MOD = os.path.dirname(ICI)                                   # Mods/ProjetFusion
SML = os.path.dirname(os.path.dirname(MOD))                  # SatisfactoryModLoader-master

# ====================================================================== Données du jeu 1.0
# Gisements par pureté (impur, normal, pur) — satisfactory.wiki.gg, page « Resource Node » (1.0).
GISEMENTS = {
    "OreIron": (39, 42, 46), "OreCopper": (13, 29, 13), "Stone": (15, 50, 29), "Coal": (15, 31, 16),
    "OreGold": (0, 9, 8), "RawQuartz": (3, 7, 7), "Sulfur": (6, 5, 5), "OreUranium": (3, 2, 0),
    "OreBauxite": (5, 6, 6), "SAM": (10, 6, 3),
    # Mod : 3 gisements normaux de lithium, 1 gisement pur de terres rares.
    "Lithium": (0, 3, 0), "TerresRares": (0, 0, 1),
}
PURETE = (0.5, 1.0, 2.0)
FOREUSE = {"Mk1": 60.0, "Mk2": 120.0, "Mk3": 240.0}            # gisement normal, 100 %
FOREUSE_MW = {"Mk1": 5.0, "Mk2": 15.0, "Mk3": 45.0}
MODES = ["Mk1", "Mk2", "Mk3", "Mk3+modules"]
TAPIS = [60, 120, 270, 480, 780, 1200]                        # Mk1 → Mk6 (objets/min)
# Pétrole (extracteur 120 m³/min sur normal) ; puits (satellites 60 m³/min sur normal, pressuriseur 150 MW).
PETROLE_NOEUDS = (10, 12, 8)
PUITS = {"LiquidOil": (8, 6, 4), "NitrogenGas": (2, 7, 36)}
PUITS_PAR_PRESSURISEUR = 7.5                                  # moyenne : 45 satellites d'azote pour 6 puits
# Phases de l'ascenseur spatial → palier maximal (wiki : phase 1 → paliers 3-4, 2 → 5-6, 3 → 7-8, 4 → 9).
PHASES = [("Début", 2), ("Phase 1", 4), ("Phase 2", 6), ("Phase 3", 8), ("Phase 4", 9)]
PLAFOND_ILLIMITE = 1000000.0                                  # /min pour l'eau et la matière photonique (vraiment illimitées)
# Gaz du collecteur (air, gaz toxique, gaz riche en hélium) : illimités dans le jeu (autant de collecteurs qu'on veut).
# Pour que le partage ait un sens, on les plafonne à un nombre de collecteurs par gaz (option --collecteurs).
COLLECTEURS_PAR_GAZ = 50
# Eau : illimitée dans le jeu, mais l'eau lourde → électrolyse donne de l'oxygène (qui remplace le charbon dans l'acier…) :
# sans plafond, plus d'eau = toujours plus de produits. Plafond réglable (option --eau), marqué † comme les collecteurs.
EAU_PAR_MINUTE = 100000.0
# Électricité des machines du jeu (MW à 100 %) ; machines à consommation variable : moyenne.
MACHINE_MW = {"Smelter": 4, "Constructor": 4, "Assembler": 15, "Foundry": 16, "Manufacturer": 55,
              "Refinery": 30, "Blender": 75, "Packager": 10, "ParticleAccelerator": 500, "Converter": 250,
              "QuantumEncoder": 1000, "GeneratorNuclear": 0}
MACHINE_FR = {"Smelter": "fonderie simple", "Foundry": "fonderie", "Constructor": "constructeur",
              "Assembler": "assembleuse", "Manufacturer": "façonneuse", "Refinery": "raffinerie",
              "Blender": "mélangeur", "Packager": "conditionneur", "ParticleAccelerator": "accélérateur de particules",
              "Converter": "convertisseur", "QuantumEncoder": "encodeur quantique", "MachineTri": "machine de tri",
              "Electrolyseur": "électrolyseur", "ChambreIrradiation": "chambre d'irradiation",
              "CollecteurGaz": "collecteur de gaz", "GeneratorNuclear": "centrale nucléaire",
              "WaterPump": "extracteur d'eau", "OilPump": "extracteur de pétrole", "Fracking": "puits (pressuriseur)"}
DUMP_MACHINES = {"Fonderie simple": "Smelter", "Fonderie": "Foundry", "Constructeur": "Constructor",
                 "Assembleuse": "Assembler", "Façonneuse": "Manufacturer", "Raffinerie": "Refinery",
                 "Mélangeur": "Blender", "Conditionneur": "Packager", "Accélérateur de particules": "ParticleAccelerator",
                 "Convertisseur": "Converter", "Encodeur quantique": "QuantumEncoder"}
# Recettes de bâtiments du jeu → machine (pour savoir à quel palier elle arrive).
BATIMENTS = {"Recipe_SmelterBasicMk1": "Smelter", "Recipe_SmelterMk1": "Foundry", "Recipe_ConstructorMk1": "Constructor",
             "Recipe_AssemblerMk1": "Assembler", "Recipe_ManufacturerMk1": "Manufacturer", "Recipe_OilRefinery": "Refinery",
             "Recipe_Blender": "Blender", "Recipe_Packager": "Packager", "Recipe_HadronCollider": "ParticleAccelerator",
             "Recipe_Converter": "Converter", "Recipe_QuantumEncoder": "QuantumEncoder", "Recipe_MinerMk1": "Mk1",
             "Recipe_MinerMk2": "Mk2", "Recipe_MinerMk3": "Mk3", "Recipe_WaterPump": "WaterPump", "Recipe_OilPump": "OilPump",
             "Recipe_FrackingExtractor": "Fracking", "Recipe_GeneratorNuclear": "GeneratorNuclear"}
for _i in range(1, 7):
    BATIMENTS["Recipe_ConveyorBeltMk%d" % _i] = "Tapis%d" % _i

# Chaleur (PFBalance) : facile 40 × (charge − 1), difficile 40 × charge ; charge = horloge^1,3219 ; seuil 100 °C.
CHALEUR_PAR_CHARGE = 40.0
AMBIANT, SEUIL = 25.0, 100.0
EXPOSANT = math.log2(2.5)
RADIATEUR_C, RADIATEUR_MW = 30.0, 15.0

NOMS_FR = {
    "OreIron": "Minerai de fer", "OreCopper": "Minerai de cuivre", "Stone": "Calcaire", "Coal": "Charbon",
    "OreGold": "Minerai de catérium", "RawQuartz": "Quartz brut", "Sulfur": "Soufre", "OreBauxite": "Bauxite",
    "OreUranium": "Uranium", "SAM": "SAM", "LiquidOil": "Pétrole brut", "NitrogenGas": "Azote", "Water": "Eau",
    "IronIngot": "Lingot de fer", "CopperIngot": "Lingot de cuivre", "GoldIngot": "Lingot de catérium",
    "SteelIngot": "Lingot d'acier", "AluminumIngot": "Lingot d'aluminium", "IronPlate": "Plaque de fer",
    "IronRod": "Tige de fer", "IronScrew": "Vis", "IronPlateReinforced": "Plaque de fer renforcée", "Wire": "Fil",
    "Cable": "Câble", "Cement": "Béton", "CopperSheet": "Tôle de cuivre", "Rotor": "Rotor", "Stator": "Stator",
    "Motor": "Moteur", "ModularFrame": "Cadre modulaire", "ModularFrameHeavy": "Cadre modulaire lourd",
    "ModularFrameFused": "Cadre modulaire fusionné", "SteelPlate": "Poutre en acier", "SteelPipe": "Tuyau en acier",
    "SteelPlateReinforced": "Poutre industrielle encastrée", "Plastic": "Plastique", "Rubber": "Caoutchouc",
    "PolymerResin": "Résine polymère", "HeavyOilResidue": "Résidu de pétrole lourd", "LiquidFuel": "Carburant",
    "LiquidTurboFuel": "Turbocarburant", "RocketFuel": "Carburant de fusée", "IonizedFuel": "Carburant ionisé",
    "PetroleumCoke": "Coke de pétrole", "CircuitBoard": "Circuit imprimé", "Computer": "Ordinateur",
    "ComputerSuper": "Supercalculateur", "HighSpeedWire": "Filactif", "HighSpeedConnector": "Connecteur haute vitesse",
    "CircuitBoardHighSpeed": "Limiteur d'IA", "QuartzCrystal": "Cristal de quartz", "Silica": "Silice",
    "CrystalOscillator": "Oscillateur à cristal", "AluminaSolution": "Solution d'alumine",
    "AluminumScrap": "Débris d'aluminium", "AluminumPlate": "Tôle d'aluminium plaquée",
    "AluminumCasing": "Boîtier en aluminium", "AluminumPlateReinforced": "Dissipateur thermique",
    "ModularFrameLightweight": "Unité de radiocontrôle", "MotorLightweight": "Turbomoteur",
    "CoolingSystem": "Système de refroidissement", "Battery": "Batterie", "SulfuricAcid": "Acide sulfurique",
    "NitricAcid": "Acide nitrique", "UraniumCell": "Cellule d'uranium encastrée",
    "ElectromagneticControlRod": "Barre de contrôle électromagnétique", "NuclearFuelRod": "Barre de combustible à l'uranium",
    "NuclearWaste": "Déchets d'uranium", "NonFissibleUranium": "Uranium non fissile", "PlutoniumPellet": "Pastille de plutonium",
    "PlutoniumCell": "Cellule de plutonium encastrée", "PlutoniumFuelRod": "Barre de combustible au plutonium",
    "PlutoniumWaste": "Déchets de plutonium", "PressureConversionCube": "Cube de conversion de pression",
    "CopperDust": "Poudre de cuivre", "CompactedCoal": "Charbon compacté", "Gunpowder": "Poudre noire",
    "GunpowderMK2": "Poudre sans fumée", "Fabric": "Tissu", "Filter": "Filtre à gaz", "HazmatFilter": "Filtre iodé",
    "GasTank": "Bouteille de gaz vide", "FluidCanister": "Bidon vide", "SAMIngot": "SAM réanimé",
    "SAMFluctuator": "Fluctuateur SAM", "FicsiteIngot": "Lingot de ficsite", "FicsiteMesh": "Trigone de ficsite",
    "DarkEnergy": "Résidu de matière noire", "DarkMatter": "Cristal de matière noire", "Diamond": "Diamants",
    "TimeCrystal": "Cristal temporel", "QuantumEnergy": "Matière photonique excitée", "Ficsonium": "Ficsonium",
    "FicsoniumFuelRod": "Barre de combustible au ficsonium", "SingularityCell": "Cellule de singularité",
    "SpaceElevatorPart_1": "Placage intelligent", "SpaceElevatorPart_2": "Charpente polyvalente",
    "SpaceElevatorPart_3": "Câblage automatisé", "SpaceElevatorPart_4": "Moteur modulaire",
    "SpaceElevatorPart_5": "Unité de contrôle adaptative", "SpaceElevatorPart_6": "Générateur de champ magnétique",
    "SpaceElevatorPart_7": "Système directeur d'assemblage", "SpaceElevatorPart_8": "Fusée à propulsion thermique",
    "SpaceElevatorPart_9": "Pâte nucléaire", "SpaceElevatorPart_10": "Sculpteur biochimique",
    "SpaceElevatorPart_11": "Propulseur de distorsion balistique", "SpaceElevatorPart_12": "Serveur d'extension d'IA",
    "DissolvedSilica": "Silice dissoute", "HydrogenGas": "Hydrogène", "NaturalGas": "Gaz naturel",
}


# ====================================================================== Lecture
def nombre(txt):
    return float(txt.rstrip("f"))


def lire_quantites(txt):
    """ "10 OreUranium, 8 SulfuricAcid (m³)" → {"OreUranium": 10, "SulfuricAcid": 8} (fluides en m³)."""
    sortie = {}
    txt = txt.split(":", 1)[1].strip() if ":" in txt else txt.strip()
    if txt in ("", "-"):
        return sortie
    for morceau in txt.split(","):
        m = re.match(r"\s*([\d.]+)\s+(\w+)", morceau)
        if m:
            sortie[m.group(2)] = sortie.get(m.group(2), 0.0) + float(m.group(1))
    return sortie


class Recette:
    def __init__(self, nom, affiche, machine, duree, entrees, sorties, alternative, origine):
        self.nom, self.affiche, self.machine, self.duree = nom, affiche, machine, duree
        self.entrees, self.sorties = dict(entrees), dict(sorties)
        self.alternative, self.origine = alternative, origine
        self.palier = None                          # palier où elle devient disponible (None = jamais)

    @property
    def par_minute(self):                           # cycles par minute d'une machine à 100 %
        return 60.0 / self.duree


def lire_recettes_jeu(chemin):
    recettes = {}
    with open(chemin, encoding="utf-8") as f:
        for ligne in f.readlines()[2:]:
            champs = [c.strip() for c in ligne.split(" | ")]
            if len(champs) < 7:
                continue
            dossier, nom, affiche, machine, duree, entrees, sorties = champs[:7]
            if machine not in DUMP_MACHINES:
                continue                            # bâtiments, établi, inconnus
            if machine == "Conditionneur":
                continue                            # conditionnement : ne crée rien (et ferait des boucles)
            if dossier.startswith("Converter/ResourceConversion"):
                continue                            # conversion de minerais : hors du « maximum de la carte »
            recettes[nom] = Recette(nom, affiche, DUMP_MACHINES[machine], nombre(duree.split()[0]),
                                    lire_quantites(entrees), lire_quantites(sorties), "Alternate" in nom, "jeu")
    return recettes


def lire_schemas(chemin):
    """Renvoie {recette: palier}, {machine: palier} à partir des jalons, sous-jalons, M.A.M. et alternatives."""
    schemas = {}
    with open(chemin, encoding="utf-8") as f:
        lignes = f.read().split("=== 3.")[0].split("=== 2.")[1].splitlines()[2:]
    for ligne in lignes:
        champs = [c.strip() for c in ligne.split(" | ")]
        if len(champs) < 8:
            continue
        cle = champs[0].split("/")[-1]
        type_ = champs[2].split(":")[0]
        try:
            palier = int(champs[3])
        except ValueError:
            palier = 0
        dependances = [d.strip()[:-2] if d.strip().endswith("_C") else d.strip() for d in champs[6].split(",") if d.strip() not in ("", "-")]
        recettes = re.findall(r"(Recipe_\w+?)_C\b", champs[7])
        schemas[cle] = dict(type=type_, palier=palier, deps=dependances, recettes=recettes)

    def palier_effectif(cle, pile=()):
        s = schemas.get(cle)
        if s is None or cle in pile:
            return 0
        if s["type"] == "EST_ALTERNATE":
            return max([palier_effectif(d, pile + (cle,)) for d in s["deps"]] or [0])
        if s["type"] in ("EST_MILESTONE", "EST_CUSTOM", "EST_MAM", "EST_TUTORIAL"):
            return s["palier"]
        if cle in ("Schematic_StartingRecipes", "Schematic_SaveCompatibility"):
            return 0
        return None                                  # boutique AWESOME, cosmétiques, disques durs : ignorés

    paliers, alternatives = {}, set()
    for cle in schemas:
        p = palier_effectif(cle)
        if p is None:
            continue
        for r in schemas[cle]["recettes"]:
            paliers[r] = min(paliers.get(r, 99), p)
            if schemas[cle]["type"] == "EST_ALTERNATE":
                alternatives.add(r)
    machines = {BATIMENTS[r]: p for r, p in paliers.items() if r in BATIMENTS}
    return paliers, machines, alternatives


def decouper_arguments(txt):
    """Découpe « a, { b, c }, d(e, f) » au niveau 0 des parenthèses et accolades."""
    morceaux, profondeur, courant, dans_chaine = [], 0, "", False
    for c in txt:
        if c == '"':
            dans_chaine = not dans_chaine
        if not dans_chaine:
            if c in "({":
                profondeur += 1
            elif c in ")}":
                profondeur -= 1
            elif c == "," and profondeur == 0:
                morceaux.append(courant.strip())
                courant = ""
                continue
        courant += c
    if courant.strip():
        morceaux.append(courant.strip())
    return morceaux


def bloc_parentheses(txt, debut):
    """Contenu entre la parenthèse ouvrante à txt[debut] et sa fermante."""
    profondeur, i = 0, debut
    while i < len(txt):
        if txt[i] == "(":
            profondeur += 1
        elif txt[i] == ")":
            profondeur -= 1
            if profondeur == 0:
                return txt[debut + 1:i]
        i += 1
    return txt[debut + 1:]


def lire_mod(contenu_cpp, items_cpp, balance_h):
    """Recettes, jalons, modifications des recettes du jeu, sous-produits et noms du mod."""
    variables = {}
    for var, expr in re.findall(r"const auto (\w+) = LoadItem\((.*?)\);", contenu_cpp):
        noms = re.findall(r'TEXT\("([^"]+)"\)', expr)
        if noms:
            variables[var] = noms[-1].replace("Desc_", "")
    for var, nom in re.findall(r"const auto (\w+) = I<UPFDesc_(\w+)>\(\);", contenu_cpp):
        variables[var] = nom
    machines_var = {}
    for var, expr in re.findall(r"const TArray<TSoftClassPtr<UObject>> (M_\w+) = \{ In\((.*?)\) \};", contenu_cpp):
        m = re.search(r'BuildPath\(TEXT\("(\w+)"\)\)', expr)
        if m:
            machines_var[var] = m.group(1)
        else:
            fonction = re.match(r"(\w+)", expr).group(1)
            machines_var[var] = {"Smelter": "Smelter", "Foundry": "Foundry", "Constructor": "Constructor",
                                 "Assembler": "Assembler", "Manufacturer": "Manufacturer", "Refinery": "Refinery",
                                 "Blender": "Blender", "Packager": "Packager"}.get(fonction, fonction)

    def quantites(txt):
        q = {}
        for var, n in re.findall(r"Amt\((\w+),\s*([\d.]+)f?\)", txt):
            if var in variables:
                q[variables[var]] = q.get(variables[var], 0.0) + float(n)
        return q

    recettes = {}
    for m in re.finditer(r"CDO<UPFRecipe_(\w+)>\(\)->PFSet\(", contenu_cpp):
        args = decouper_arguments(bloc_parentheses(contenu_cpp, m.end() - 1))
        if len(args) < 5:
            continue
        nom = m.group(1)
        affiche = re.findall(r'"([^"]*)"', args[0])
        recettes["PF_" + nom] = Recette("PF_" + nom, affiche[-1] if affiche else nom, machines_var.get(args[4], args[4]),
                                        nombre(args[3]), quantites(args[1]), quantites(args[2]), nom.startswith("Alt"), "mod")

    paliers, machines = {}, {}
    for m in re.finditer(r"CDO<UPFSchematic_(\w+)>\(\)->PFSet\(", contenu_cpp):
        args = decouper_arguments(bloc_parentheses(contenu_cpp, m.end() - 1))
        palier = int(args[2])
        for classe in re.findall(r"UPF(Recipe|Build)_(\w+)::StaticClass", args[4]):
            if classe[0] == "Recipe":
                paliers["PF_" + classe[1]] = min(paliers.get("PF_" + classe[1], 99), palier)
            else:
                machines[classe[1]] = min(machines.get(classe[1], 99), palier)
    for jalon, liste in re.findall(r"PFAddUnlockedRecipes\(S_(\d)_\d, \{(.*?)\}\);", contenu_cpp, re.S):
        for nom in re.findall(r"UPFRecipe_(\w+)::StaticClass", liste):
            paliers["PF_" + nom] = min(paliers.get("PF_" + nom, 99), int(jalon))

    modifs = []
    for chemin, ancien, nouveau, n in re.findall(r'PFChangeIngredient\(Recipe\(TEXT\("([^"]+)"\)\),\s*(\w+),\s*Amt\((\w+),\s*([\d.]+)f?\)\);', contenu_cpp):
        modifs.append((chemin.split("/")[-1], variables.get(ancien) if ancien != "nullptr" else None, variables[nouveau], float(n)))

    sous_produits = {}
    for ressource, objet, gaz in re.findall(r"AddByproduct\((\w+),\s*(\w+),\s*(true|false)\);", contenu_cpp):
        sous_produits[variables[ressource]] = variables[objet]
    ratio = float(re.search(r"ByproductRatio = ([\d.]+)f", balance_h).group(1))
    puissances = {n: float(v) for n, v in re.findall(r'\{ TEXT\("(\w+)"\), ([\d.]+)f \}', balance_h)}

    noms = {}
    for classe, corps in re.findall(r"UPFDesc_(\w+)::UPFDesc_\1\(\)\s*\{(.*?)\n\}", items_cpp, re.S):
        m = re.search(r'LOCTEXT\("[^"]*",\s*"([^"]*)"\)', corps)
        if m:
            noms[classe] = m.group(1)
    return recettes, paliers, machines, modifs, sous_produits, ratio, puissances, noms


def lire_poids(chemin):
    poids = {}
    with open(chemin, encoding="utf-8") as f:
        for ligne in f:
            ligne = ligne.split("#")[0].strip()
            if "=" in ligne:
                nom, valeur = [x.strip() for x in ligne.split("=", 1)]
                if float(valeur) > 0:
                    poids[nom] = float(valeur)
    return poids


# ====================================================================== Modèle
class Monde:
    def __init__(self, args):
        saved = args.saved or os.path.join(SML, "Saved")
        src = os.path.join(MOD, "Source", "ProjetFusion")
        self.recettes = lire_recettes_jeu(os.path.join(saved, "ProjetFusion_recettes.txt"))
        paliers_jeu, self.palier_machine, alternatives = lire_schemas(os.path.join(saved, "ProjetFusion_jeu.txt"))
        with open(os.path.join(src, "Private", "Content", "PFContent.cpp"), encoding="utf-8-sig") as f:
            contenu = f.read()
        with open(os.path.join(src, "Private", "Content", "PFItems.cpp"), encoding="utf-8-sig") as f:
            items = f.read()
        with open(os.path.join(src, "Public", "PFBalance.h"), encoding="utf-8-sig") as f:
            balance = f.read()
        (recettes_mod, paliers_mod, machines_mod, modifs, self.sous_produits, self.ratio_sous_produit,
         puissances_mod, noms_mod) = lire_mod(contenu, items, balance)
        self.noms = dict(NOMS_FR)
        self.noms.update(noms_mod)
        self.noms_mod = set(noms_mod)
        for r in self.recettes.values():
            r.palier = paliers_jeu.get(r.nom)
            r.alternative = r.alternative or r.nom in alternatives
        # Recettes du jeu modifiées par le mod
        self.modifs = []
        for nom, ancien, nouveau, n in modifs:
            r = self.recettes.get(nom)
            if not r:
                continue
            if ancien and ancien in r.entrees:
                del r.entrees[ancien]
            r.entrees[nouveau] = r.entrees.get(nouveau, 0) + n
            self.modifs.append((nom, ancien, nouveau, n))
        # Recettes du mod utiles au calcul (pas les refroidisseurs, la tour, la turbine, le conditionneur)
        self.illimites = {}            # objet → (machine, débit/min par machine, palier)
        for r in recettes_mod.values():
            r.palier = paliers_mod.get(r.nom)
            if r.machine in ("Refroidisseur", "TourRefroidissement", "TurbineVapeur", "Packager", "Cheminee"):
                continue
            if r.machine == "CollecteurGaz":
                for objet, n in r.sorties.items():
                    self.illimites[objet] = ("CollecteurGaz", n * r.par_minute, machines_mod.get("CollecteurGaz", 99))
                continue
            self.recettes[r.nom] = r
        for machine, palier in machines_mod.items():
            self.palier_machine[machine] = palier
        for machine, mw in puissances_mod.items():
            MACHINE_MW.setdefault(machine, mw)
        # Recettes sans ingrédient (ex. matière photonique excitée) : sources illimitées
        for nom in list(self.recettes):
            r = self.recettes[nom]
            if not r.entrees:
                for objet, n in r.sorties.items():
                    self.illimites[objet] = (r.machine, n * r.par_minute, max(r.palier or 0, self.palier_machine.get(r.machine, 0)))
                del self.recettes[nom]
        # Centrales nucléaires (pseudo-recettes) : seule source de déchets ; consomment de l'eau.
        for barre, dechet, n_dechets, duree in (("NuclearFuelRod", "NuclearWaste", 50, 300.0),
                                                 ("PlutoniumFuelRod", "PlutoniumWaste", 10, 600.0)):
            r = Recette("Centrale_" + barre, "Centrale nucléaire (" + self.nom(barre) + ")", "GeneratorNuclear", duree,
                        {barre: 1, "Water": 240 * duree / 60}, {dechet: n_dechets}, False, "jeu")
            r.palier = 8
            self.recettes[r.nom] = r
        self.poids = lire_poids(args.poids)
        self.args = args

    def nom(self, objet):
        return self.noms.get(objet, objet)

    def libelle(self, r):
        """Nom lisible d'une recette (les noms anglais du relevé du jeu sont parfois faux)."""
        if r.machine == "GeneratorNuclear":
            return r.affiche
        if r.origine == "mod":
            # Recette sans nom (NoName dans PFContent.cpp) : le jeu affiche le nom du produit.
            return r.affiche if r.affiche != r.nom[3:] else self.nom(next(iter(r.sorties), ""))
        principal = next(iter(r.sorties), "")
        if r.alternative:
            return "Alt. %s (%s)" % (r.nom.replace("Recipe_Alternate_", "").replace("Recipe_", ""), self.nom(principal))
        return self.nom(principal)

    # ------------------------------------------------------------ ressources par phase et par mode
    def ressources(self, palier_max, mode, oc_foreuses=1.0):
        """{objet: (plafond /min, illimité?)} et le détail des extracteurs."""
        dispo = {}
        if mode != "Mk1" and self.palier_machine.get(mode.split("+")[0], 0) > palier_max:
            return None                                                      # foreuse pas encore débloquée
        tapis = max([v for i, v in enumerate(TAPIS) if self.palier_machine.get("Tapis%d" % (i + 1), 0) <= palier_max] or [60])
        foreuse = mode.split("+")[0]
        for objet, comptes in GISEMENTS.items():
            total = sum(n * min(FOREUSE[foreuse] * p * oc_foreuses, tapis) for n, p in zip(comptes, PURETE))
            dispo[objet] = (total, "carte")
        if self.palier_machine.get("OilPump", 99) <= palier_max:
            dispo["LiquidOil"] = (sum(n * 120 * p * oc_foreuses for n, p in zip(PETROLE_NOEUDS, PURETE)), "carte")
        if self.palier_machine.get("Fracking", 99) <= palier_max:
            for objet, comptes in PUITS.items():
                extra = sum(n * 60 * p * oc_foreuses for n, p in zip(comptes, PURETE))
                dispo[objet] = (dispo.get(objet, (0, "carte"))[0] + extra, "carte")
        if self.palier_machine.get("WaterPump", 99) <= palier_max:
            dispo["Water"] = (self.args.eau, "plafond")
        for objet, (machine, debit, palier) in self.illimites.items():
            if palier <= palier_max:
                if machine == "CollecteurGaz":
                    dispo[objet] = (self.args.collecteurs * debit, "plafond")
                else:
                    dispo[objet] = (PLAFOND_ILLIMITE, "illimite")
        if mode == "Mk3+modules":
            for ressource, objet in self.sous_produits.items():
                if ressource in dispo and dispo[ressource][1] == "carte":
                    plafond, genre = dispo.get(objet, (0.0, "sous-produit"))
                    if genre in ("carte", "sous-produit"):
                        dispo[objet] = (plafond + dispo[ressource][0] * self.ratio_sous_produit, genre)
        return dispo

    def recettes_dispo(self, palier_max):
        sortie = []
        for r in self.recettes.values():
            if r.palier is None or r.palier > palier_max:
                continue
            if self.palier_machine.get(r.machine, 0) > palier_max:
                continue
            if self.args.classiques and r.alternative:
                continue
            sortie.append(r)
        return sortie


class Probleme:
    """Programme linéaire d'une phase et d'un mode : x = cycles/min de chaque recette, s = ressources extraites."""

    def __init__(self, monde, recettes, ressources):
        self.monde, self.recettes, self.ressources = monde, recettes, ressources
        objets = set(ressources)
        for r in recettes:
            objets.update(r.entrees)
            objets.update(r.sorties)
        objets.update(monde.poids)
        self.objets = sorted(objets)
        self.idx = {o: i for i, o in enumerate(self.objets)}
        self.noms_s = sorted(ressources)
        nR, nS = len(recettes), len(self.noms_s)
        self.nR, self.nS = nR, nS
        # Bilan net : M @ [x, s] = production nette de chaque objet par minute
        self.M = np.zeros((len(self.objets), nR + nS))
        for j, r in enumerate(recettes):
            for o, n in r.sorties.items():
                self.M[self.idx[o], j] += n
            for o, n in r.entrees.items():
                self.M[self.idx[o], j] -= n
        for k, o in enumerate(self.noms_s):
            self.M[self.idx[o], nR + k] += 1.0
        self.plafonds = np.array([ressources[o][0] for o in self.noms_s])
        # Coût d'une recette : machines × (électricité + 1) ; coût d'une ressource : part de son maximum (les rares coûtent cher).
        self.cout_x = np.array([(MACHINE_MW.get(r.machine, 30) + 1.0) / r.par_minute for r in recettes])
        self.cout_s = np.array([1000.0 / max(ressources[o][0], 1e-9) for o in self.noms_s])

    def resoudre(self, fixes, croissants, mode="max", borne_t=1e7):
        """
        fixes : {objet: débit demandé} ; croissants : {objet: poids} (débit = poids × t).
        mode "max" : maximise t ; mode "min" : t = 0, minimise le coût (plan le plus économe).
        Renvoie (t, x, s) ou None si impossible.
        """
        n = self.nR + self.nS + 1
        demande = np.zeros(len(self.objets))
        croissance = np.zeros(len(self.objets))
        for o, v in fixes.items():
            demande[self.idx[o]] += v
        for o, w in croissants.items():
            croissance[self.idx[o]] += w
        # -(M @ v) + croissance * t <= -demande
        A = np.hstack([-self.M, croissance[:, None]])
        b = -demande
        if mode == "max":
            c = np.concatenate([1e-9 * self.cout_x, 1e-9 * self.cout_s, [-1.0]])
            bornes = [(0, None)] * self.nR + [(0, p) for p in self.plafonds] + [(0, borne_t)]
        else:
            c = np.concatenate([self.cout_x * 1e-3, self.cout_s, [0.0]])
            bornes = [(0, None)] * self.nR + [(0, p) for p in self.plafonds] + [(0, 0)]
        res = linprog(c, A_ub=A, b_ub=b, bounds=bornes, method="highs")
        if res.status != 0:
            return None
        v = res.x
        return v[-1], v[:self.nR], v[self.nR:self.nR + self.nS]

    def epuisees(self, demandes):
        """
        Ressources vraiment épuisées pour ces débits : on refait le plan le plus économe (juste sous ces débits) ;
        une ressource encore à son maximum est un goulot (le plan « max » utilise tout, il ne le dit pas).
        """
        sol = self.resoudre({o: v * (1 - 1e-5) for o, v in demandes.items()}, {}, mode="min")
        if sol is None:
            return set()
        return {o for k, o in enumerate(self.noms_s) if sol[2][k] >= self.plafonds[k] * 0.999 - 1e-6}

    def utilise(self, produit):
        """Ressources de base dont ce produit a besoin (sa chaîne la plus économe)."""
        if not hasattr(self, "_utilise"):
            self._utilise = {}
        if produit not in self._utilise:
            sol = self.resoudre({produit: 1.0}, {}, mode="min")
            self._utilise[produit] = {self.noms_s[k]: sol[2][k] for k in range(self.nS) if sol and sol[2][k] > 1e-9}
        return self._utilise[produit]

    def principales(self, epuisees, produit, n=3):
        """Les n ressources épuisées qui pèsent le plus sur ce produit : part du maximum utilisée par unité."""
        besoin = self.utilise(produit)
        score = {o: besoin[o] / max(self.ressources[o][0], 1e-9) for o in epuisees if o in besoin}
        return [o for o, _ in sorted(score.items(), key=lambda e: -e[1])[:n]]

    def ressources_saturees(self, s):
        return {o for k, o in enumerate(self.noms_s) if s[k] >= self.plafonds[k] * 0.999 - 1e-6}


# ====================================================================== Calculs
def remplissage(pb, finals):
    """Partage pondéré (remplissage progressif). Renvoie {produit: (débit, ressources limitantes)}."""
    resultat = {}
    actifs = dict(finals)
    figes = {}
    for _ in range(200):
        if not actifs:
            break
        sol = pb.resoudre(figes, actifs)
        if sol is None:
            break
        niveau = sol[0]
        demandes = dict(figes)
        demandes.update({q: niveau * wq for q, wq in actifs.items()})
        limitantes = pb.epuisees(demandes)
        bloques = []
        for p, w in actifs.items():
            fixes = dict(figes)
            # (légèrement sous le niveau : sinon l'arrondi du solveur rend le test impossible)
            fixes.update({q: niveau * wq * (1 - 1e-6) for q, wq in actifs.items() if q != p})
            test = pb.resoudre(fixes, {p: w})
            # p ne figure pas dans « fixes » : son débit est w × t ; bloqué s'il ne dépasse pas le niveau commun.
            if test is None or test[0] <= niveau * (1 + 1e-4) + 1e-9:
                bloques.append(p)
        if not bloques:                       # sécurité numérique
            bloques = list(actifs)
        for p in bloques:
            figes[p] = niveau * actifs[p] * (1 - 1e-6)
            resultat[p] = (figes[p], pb.principales(limitantes, p))
            del actifs[p]
    return resultat


def chaine(pb, produit, debit):
    sol = pb.resoudre({produit: debit}, {}, mode="min")
    if sol is None:
        return None
    _, x, s = sol
    etapes = [(pb.recettes[j], x[j]) for j in range(pb.nR) if x[j] > 1e-7]
    # Ordre de A à Z : une recette vient après celles qui fabriquent ses ingrédients (boucles : 10 passes au plus).
    niveau_objet = defaultdict(int)
    for _ in range(10):
        for r, _x in etapes:
            n = 1 + max([niveau_objet[o] for o in r.entrees] or [0])
            for o in r.sorties:
                if o not in r.entrees:
                    niveau_objet[o] = max(niveau_objet[o], n)
    etapes.sort(key=lambda e: (1 + max([niveau_objet[o] for o in e[0].entrees] or [0]), e[0].machine))
    bruts = {pb.noms_s[k]: s[k] for k in range(pb.nS) if s[k] > 1e-7}
    net = pb.M @ np.concatenate([x, s])
    surplus = {o: net[pb.idx[o]] - (debit if o == produit else 0) for o in pb.objets}
    surplus = {o: v for o, v in surplus.items() if v > 1e-5}
    return etapes, bruts, surplus


def machines_et_electricite(pb, x, s, mode, oc_foreuses=1.0):
    """Machines de production, extracteurs, électricité (MW) ; refroidissement en difficile à 100 %."""
    par_machine = defaultdict(float)
    for j, r in enumerate(pb.recettes):
        par_machine[r.machine] += x[j] / r.par_minute
    mw = sum(n * MACHINE_MW.get(m, 30) for m, n in par_machine.items())
    extracteurs = defaultdict(float)
    foreuse = mode.split("+")[0]
    for k, o in enumerate(pb.noms_s):
        quantite = s[k]
        if quantite <= 1e-6:
            continue
        if o in GISEMENTS:
            debits = sorted([FOREUSE[foreuse] * p * oc_foreuses for n, p in zip(GISEMENTS[o], PURETE) for _ in range(n)], reverse=True)
            for d in debits:
                if quantite <= 1e-6:
                    break
                extracteurs["Foreuse " + foreuse] += 1
                quantite -= d
        elif o == "Water":
            extracteurs["WaterPump"] += quantite / 120.0
        elif o in pb.monde.illimites:
            machine, debit, _ = pb.monde.illimites[o]
            extracteurs[machine] += quantite / debit
        elif o == "LiquidOil" or o == "NitrogenGas":
            extracteurs["Puits / extracteurs (" + o + ")"] += quantite / 120.0
    mw_extraction = 0.0
    for m, n in extracteurs.items():
        if m.startswith("Foreuse"):
            mw_extraction += n * FOREUSE_MW[foreuse] * oc_foreuses ** EXPOSANT
            if mode == "Mk3+modules":
                mw_extraction += n * 10.0
        elif m == "WaterPump":
            mw_extraction += n * 20.0
        elif m.startswith("Puits"):
            mw_extraction += n * 0.5 * (40.0 + 150.0 / PUITS_PAR_PRESSURISEUR)   # moyenne extracteur / satellites
        else:
            mw_extraction += n * MACHINE_MW.get(m, 15.0)
    return par_machine, extracteurs, mw, mw_extraction


def refroidissement(nb_machines, horloge, difficile=True):
    charge = horloge ** EXPOSANT
    chaleur = CHALEUR_PAR_CHARGE * (charge if difficile else max(charge - 1, 0))
    return nb_machines * max(AMBIANT + chaleur - SEUIL, 0.0)


# ====================================================================== Rapport
def fmt(v):
    if v is None:
        return "—"
    if abs(v) < 1e-9:
        return "0"
    if v >= 1e4:
        return "{:,.0f}".format(v).replace(",", " ")
    if v >= 100:
        return "%.0f" % v
    if v >= 10:
        return "%.1f" % v
    return "%.2f" % v


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--saved", help="dossier des relevés (défaut : SatisfactoryModLoader-master/Saved)")
    ap.add_argument("--poids", default=os.path.join(ICI, "pf_poids.txt"))
    ap.add_argument("--sortie", default=os.path.join(SML, "Saved", "ProjetFusion_equilibrage.md"))
    ap.add_argument("--classiques", action="store_true", help="recettes classiques seulement (sans alternatives)")
    ap.add_argument("--oc-foreuses", type=float, default=100.0, help="horloge des foreuses en %% (défaut 100)")
    ap.add_argument("--eau", type=float, default=EAU_PAR_MINUTE, help="eau comptée en m³/min (défaut %d, ≈ 830 extracteurs)" % EAU_PAR_MINUTE)
    ap.add_argument("--collecteurs", type=int, default=COLLECTEURS_PAR_GAZ, help="collecteurs comptés par gaz (défaut %d)" % COLLECTEURS_PAR_GAZ)
    ap.add_argument("--chaines", nargs=2, metavar=("PHASE", "MODE"), help='chaînes A→Z pour cette phase et ce mode (défaut : "Phase 4" "Mk3+modules")')
    args = ap.parse_args()
    oc = args.oc_foreuses / 100.0
    monde = Monde(args)
    finals = dict(monde.poids)
    L = []
    w = L.append

    w("# Projet Fusion — équilibrage de la carte\n")
    w("> Généré par `Outils/pf_equilibrage.py`. Recettes : %s. Foreuses à %d %%. Machines de production à 100 %%."
      % ("classiques seulement" if args.classiques else "classiques et alternatives (chaque produit compté une fois)", args.oc_foreuses))
    w("> **Lecture** : toutes les ressources de la carte sont partagées entre les produits finaux selon leur poids "
      "(`Outils/pf_poids.txt`). « Partagé » = débit obtenu quand tous les produits finaux sont fabriqués en même temps ; "
      "« seul » = débit si toute la carte ne servait qu'à ce produit. Les débits sont **par minute** (fluides en m³).")
    w("> Illimités dans le jeu, donc **plafonnés** pour le calcul (marqués †) : eau %s m³/min (option `--eau`), gaz du collecteur "
      "(air, gaz toxique, gaz riche en hélium) %d collecteurs par gaz (option `--collecteurs`). Un produit marqué † irait plus loin avec "
      "plus d'eau ou de collecteurs (seulement plus de machines et d'électricité). Matière photonique excitée : illimitée (∞)." % (fmt(args.eau), args.collecteurs))
    w("> Refroidissement en mode **difficile** : une machine à 100 % monte à 65 °C (sous le seuil de 100 °C) : il n'en faut qu'avec l'overclock (section 4).\n")

    # ------------------------------------------------------------ 1. Ressources
    w("## 1. Ressources de base de la carte (max par minute, phase 4)\n")
    w("| Ressource | Gisements (impur / normal / pur) | " + " | ".join(MODES) + " |")
    w("|---|---|" + "---|" * len(MODES))
    dispo_modes = {m: monde.ressources(9, m, oc) for m in MODES}
    toutes = sorted(set().union(*[set(d) for d in dispo_modes.values() if d]), key=lambda o: (o not in GISEMENTS, o))
    for o in toutes:
        cases = []
        for m in MODES:
            d = dispo_modes[m]
            v = d.get(o) if d else None
            cases.append("∞" if v and v[1] == "illimite" else (fmt(v[0]) + (" †" if v[1] == "plafond" else "") if v else "—"))
        gis = "%d / %d / %d" % GISEMENTS[o] if o in GISEMENTS else ("puits %d / %d / %d" % PUITS[o] if o in PUITS else "")
        w("| %s (`%s`) | %s | %s |" % (monde.nom(o), o, gis, " | ".join(cases)))
    w("\nMk3 + modules : la foreuse Mk3 avec le module de foreuse du mod donne en plus %d %% de sous-produit (%s)."
      % (round(monde.ratio_sous_produit * 100), ", ".join("%s → %s" % (monde.nom(a), monde.nom(b)) for a, b in monde.sous_produits.items())))
    if monde.modifs:
        w("\nRecettes du jeu modifiées par le mod (prises en compte) : " + "; ".join(
            "%s : %s → %s %s" % (n, monde.nom(a) if a else "+", fmt(q), monde.nom(b)) for n, a, b, q in monde.modifs) + ".")

    # ------------------------------------------------------------ Calculs par phase et par mode
    resultats = {}
    for phase, palier in PHASES:
        recettes = monde.recettes_dispo(palier)
        for mode in MODES:
            ressources = monde.ressources(palier, mode, oc)
            if ressources is None:
                continue
            pb = Probleme(monde, recettes, ressources)
            seuls, limites_seuls = {}, {}
            for p in finals:
                sol = pb.resoudre({}, {p: 1.0})
                seuls[p] = sol[0] if sol else 0.0
                limites_seuls[p] = pb.principales(pb.epuisees({p: sol[0]}), p, n=99) if sol else []
            possibles = {p: wgt for p, wgt in finals.items() if seuls[p] > 1e-6}
            partage = remplissage(pb, possibles)
            demandes = {p: v for p, (v, _) in partage.items() if v > 1e-9}
            plan = pb.resoudre(demandes, {}, mode="min")
            if plan is None:                         # tolérance numérique : on relâche un peu
                plan = pb.resoudre({p: v * 0.999 for p, v in demandes.items()}, {}, mode="min")
            par_machine, extracteurs, mw, mw_ext = machines_et_electricite(pb, plan[1], plan[2], mode, oc)
            resultats[(phase, mode)] = dict(pb=pb, seuls=seuls, limites_seuls=limites_seuls, partage=partage,
                                            plan=plan, par_machine=par_machine, extracteurs=extracteurs, mw=mw, mw_ext=mw_ext)
            print("%s / %s : %d produits finaux, %.0f MW" % (phase, mode, len(demandes), mw + mw_ext), file=sys.stderr)

    # ------------------------------------------------------------ 2. Résumé
    w("\n## 2. Résumé par phase de l'ascenseur et par foreuse\n")
    w("| Phase (paliers) | Foreuse | Produits finaux possibles | Machines de production | Extracteurs | Électricité demandée (MW) | Refroidissement difficile à 100 % | Ressources épuisées (goulots) |")
    w("|---|---|---|---|---|---|---|---|")
    for phase, palier in PHASES:
        for mode in MODES:
            r = resultats.get((phase, mode))
            if not r:
                w("| %s (≤ %d) | %s | foreuse pas encore débloquée | | | | | |" % (phase, palier, mode))
                continue
            nb_prod = sum(1 for v, _ in r["partage"].values() if v > 1e-9)
            machines = sum(math.ceil(n - 1e-9) for n in r["par_machine"].values())
            extr = sum(math.ceil(n - 1e-9) for n in r["extracteurs"].values())
            compte = defaultdict(int)
            for v, lim in r["partage"].values():
                for o in lim:
                    compte[o] += 1
            goulots = ["%s (%d)" % (monde.nom(o) + (" †" if r["pb"].ressources[o][1] == "plafond" else ""), n)
                       for o, n in sorted(compte.items(), key=lambda e: -e[1]) if r["pb"].ressources[o][1] != "illimite"]
            foreuses = sum(n for m, n in r["extracteurs"].items() if m.startswith("Foreuse"))
            froid = refroidissement(foreuses, oc, True)
            w("| %s (≤ %d) | %s | %d / %d | %s | %s | %s | %s °C | %s |" % (
                phase, palier, mode, nb_prod, len(finals), fmt(machines), fmt(extr), fmt(r["mw"] + r["mw_ext"]),
                fmt(froid), ", ".join(goulots) or "—"))

    # ------------------------------------------------------------ 3. Production par phase
    w("\n## 3. Produits finaux par phase (par minute, partagé ; « seul » entre parenthèses)\n")
    for phase, palier in PHASES:
        modes = [m for m in MODES if (phase, m) in resultats]
        if not modes:
            continue
        w("### %s (paliers ≤ %d)\n" % (phase, palier))
        w("| Produit final | Poids | " + " | ".join(modes) + " | Limité par (%s) |" % modes[-1])
        w("|---|---|" + "---|" * len(modes) + "---|")
        for p in sorted(finals, key=lambda q: (-finals[q], monde.nom(q))):
            cases = []
            for m in modes:
                r = resultats[(phase, m)]
                v = r["partage"].get(p, (0.0, []))[0]
                seul = r["seuls"][p]
                genres = {r["pb"].ressources[o][1] for o in r["limites_seuls"][p]}
                if seul <= 1e-6:
                    cases.append("—")
                else:
                    cases.append("%s (%s%s%s)" % (fmt(v), fmt(seul), " ∞" if "illimite" in genres else "", " †" if "plafond" in genres else ""))
            r = resultats[(phase, modes[-1])]
            lim = r["partage"].get(p, (0, []))[1]
            lim = [monde.nom(o) + {"illimite": " ∞", "plafond": " †"}.get(r["pb"].ressources[o][1], "") for o in lim]
            w("| %s (`%s`) | %g | %s | %s |" % (monde.nom(p), p, finals[p], " | ".join(cases), ", ".join(lim) or ("non disponible" if r["seuls"][p] <= 1e-6 else "—")))
        w("")

    # ------------------------------------------------------------ 4. Overclock et refroidissement
    phase_c, mode_c = args.chaines if args.chaines else ("Phase 4", "Mk3+modules")
    r = resultats.get((phase_c, mode_c))
    if r:
        total = sum(r["par_machine"].values())
        w("\n## 4. Overclock des machines de production (%s, %s) : électricité et refroidissement\n" % (phase_c, mode_c))
        w("Même production qu'en section 3, avec toutes les machines de production réglées à la même horloge.\n")
        w("| Horloge | Machines | Électricité production (MW) | Refroidissement difficile (°C) | ≈ radiateurs (MW) | Refroidissement facile (°C) |")
        w("|---|---|---|---|---|---|")
        for h in (1.0, 1.5, 2.0, 2.5, 3.0, 4.0):
            n = total / h
            mw = r["mw"] * h ** (EXPOSANT - 1)
            froid = refroidissement(n, h, True)
            w("| %d %% | %s | %s | %s | %s (%s) | %s |" % (h * 100, fmt(math.ceil(n)), fmt(mw), fmt(froid), fmt(math.ceil(froid / RADIATEUR_C)),
                                                        fmt(math.ceil(froid / RADIATEUR_C) * RADIATEUR_MW), fmt(refroidissement(n, h, False))))
        w("\nRadiateur = %d °C pour %d MW. Au-delà de 250 %%, il faut les 6 éclats de « Thermodynamique avancée »." % (RADIATEUR_C, RADIATEUR_MW))

        # ------------------------------------------------------------ 5. Chaînes A → Z
        w("\n## 5. Chaînes de production de A à Z (%s, %s, au débit partagé)\n" % (phase_c, mode_c))
        pb = r["pb"]
        for p in sorted(finals, key=lambda q: (-finals[q], monde.nom(q))):
            debit = r["partage"].get(p, (0.0, set()))[0]
            if debit <= 1e-9:
                continue
            c = chaine(pb, p, debit)
            if not c:
                continue
            etapes, bruts, surplus = c
            w("### %s — %s /min\n" % (monde.nom(p), fmt(debit)))
            w("| Recette | Machine | Machines | Cycles /min | Entrées /min | Sorties /min |")
            w("|---|---|---|---|---|---|")
            for rec, x in etapes:
                entrees = ", ".join("%s %s" % (fmt(n * x), monde.nom(o)) for o, n in rec.entrees.items())
                sorties = ", ".join("%s %s" % (fmt(n * x), monde.nom(o)) for o, n in rec.sorties.items())
                w("| %s | %s | %s | %s | %s | %s |" % (monde.libelle(rec), MACHINE_FR.get(rec.machine, rec.machine),
                                                     fmt(x / rec.par_minute), fmt(x), entrees, sorties))
            w("\nRessources de base : " + ", ".join("%s %s" % (fmt(v), monde.nom(o)) for o, v in sorted(bruts.items(), key=lambda e: -e[1])) + ".")
            if surplus:
                w(" Sous-produits en trop : " + ", ".join("%s %s" % (fmt(v), monde.nom(o)) for o, v in surplus.items()) + ".")
            w("")

        # ------------------------------------------------------------ 6. Alertes
        w("\n## 6. Points à surveiller (%s, %s)\n" % (phase_c, mode_c))
        s_plan = r["plan"][2]
        inutiles = [o for k, o in enumerate(pb.noms_s) if s_plan[k] < 0.01 * pb.plafonds[k] and pb.ressources[o][1] != "illimite"]
        if inutiles:
            w("- Ressources presque pas utilisées (< 1 % du maximum) : " + ", ".join(monde.nom(o) for o in inutiles) + ".")
        x_plan = r["plan"][1]
        produits = set()
        for j, rec in enumerate(pb.recettes):
            if x_plan[j] > 1e-7:
                produits.update(rec.sorties)
        objets_mod = sorted(o for o in set(monde.noms_mod) - produits
                            if o not in pb.ressources and any(o in rec.sorties for rec in monde.recettes.values()))
        if objets_mod:
            w("- Objets du mod jamais fabriqués dans le plan partagé (aucun produit final n'en a besoin, ou une meilleure "
              "recette existe) : " + ", ".join(monde.nom(o) for o in objets_mod) + ".")
        recettes_mod = sorted(monde.libelle(rec) for j, rec in enumerate(pb.recettes) if rec.origine == "mod" and x_plan[j] > 1e-7)
        w("- Recettes du mod utilisées par le plan partagé : " + (", ".join(recettes_mod) or "aucune") + ".")
        non_dispo = [monde.nom(p) for p in finals if r["seuls"][p] <= 1e-6]
        if non_dispo:
            w("- Produits finaux impossibles : " + ", ".join(non_dispo) + ".")
        w("- Le partage remonte d'abord les produits les plus en retard (par rapport à leur poids). Avec plus de ressources, "
          "un produit déjà bien servi peut donc baisser au profit d'un produit plus pauvre : c'est voulu.")

    with open(args.sortie, "w", encoding="utf-8") as f:
        f.write("\n".join(L) + "\n")
    print("Rapport écrit : " + args.sortie, file=sys.stderr)


if __name__ == "__main__":
    main()
