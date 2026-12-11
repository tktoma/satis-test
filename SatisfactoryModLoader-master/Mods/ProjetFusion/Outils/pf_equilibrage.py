#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Projet Fusion — outil d'équilibrage de la carte, version 2 (Claude, 2026-12-10).

Questions posées :
  - Avec les ressources de la carte, partagées entre les produits finaux selon un poids (pf_poids.txt),
    combien de chaque produit final par minute, avec quelles machines, quelle électricité (produite ET
    demandée), quel refroidissement, à chaque phase de l'ascenseur spatial et pour chaque foreuse ?
  - Combien de temps et de ressources pour finir chaque phase (jalons + livraison de l'ascenseur), avec le mod
    et sans le mod (la progression est-elle plus dure, et de combien) ?
  - Critères de tktoma : aucune recette inutile ; chaque produit transformé fabricable à au moins 5 à 20 /min.

Tout dépend d'un PROFIL de joueur (pf_profils.txt) : recettes (classiques, toutes, ou une liste d'alternatives),
horloge des foreuses (« max » = autant d'éclats que possible : 3 par machine, 6 avec « Thermodynamique avancée »),
part de la carte exploitée, limaces ramassées (= éclats), somersloops, chaleur facile / difficile, déchets
nucléaires stockés ou traités, conversions de minerais.

Méthode (programmation linéaire, scipy / HiGHS) :
  1. Ressources de base par minute : gisements de la 1.0 (wiki) + lithium et terres rares du mod, débit des
     foreuses × horloge, plafonné par le meilleur tapis (2 tapis avec le module de foreuse du mod, qui a une
     2e sortie) ; pétrole plafonné par le tuyau (Mk3 du mod, 1 200 m³/min, avec « Thermodynamique avancée »). Eau, gaz du collecteur : illimités dans le jeu, plafonnés ici (†).
  2. Électricité : un « objet » en MW. Chaque machine et chaque extracteur en consomme (× horloge^1,32, plus les
     radiateurs pour sa chaleur) ; les centrales (charbon, carburant, nucléaire, géothermie, turbine à vapeur et
     centrale à fusion du mod) en produisent en brûlant des produits. Production ≥ consommation.
     Avant les centrales (paliers 0 à 2), l'électricité vient de la biomasse à la main : non comptée.
  3. Partage par « remplissage progressif » : tous les produits finaux montent ensemble selon leur poids ; quand
     une ressource est épuisée, ceux qui en ont besoin s'arrêtent, les autres continuent.
  4. Plan final au plus économe (ressources rares, puis machines), chaînes de A à Z par produit final.

Entrées : Saved/ProjetFusion_recettes.txt, ProjetFusion_jeu.txt (pf_recettes.py, pf_jeu.py),
          Saved/ProjetFusion_batiments_jeu.txt (pf_batiments_jeu.py, facultatif : sinon valeurs par défaut),
          PFContent.cpp, PFItems.cpp, PFBalance.h (le mod), Outils/pf_poids.txt, pf_profils.txt, pf_alternatives.txt.
Sorties : Saved/ProjetFusion_equilibrage_<profil>.md (rapport) et Saved/ProjetFusion_equilibrage.json (page).

Utilisation : python3 pf_equilibrage.py [--profils tktoma,optimiseur] [--saved DOSSIER] [--rapide]
Besoin : Python 3 + numpy + scipy.
"""
import argparse
import configparser
import json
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
}
GISEMENTS_MOD = {"Lithium": (0, 3, 0), "TerresRares": (0, 0, 1)}    # 3 normaux, 1 pur
PURETE = (0.5, 1.0, 2.0)
FOREUSE = {"Mk1": 60.0, "Mk2": 120.0, "Mk3": 240.0}            # gisement normal, 100 % (remplacé par le relevé)
FOREUSE_MW = {"Mk1": 5.0, "Mk2": 15.0, "Mk3": 45.0}
MODES = ["Mk1", "Mk2", "Mk3", "Mk3+modules"]
TAPIS = [60, 120, 270, 480, 780, 1200]                        # Mk1 → Mk6 (objets/min)
TUYAUX = [300, 600]                                           # Mk1, Mk2 (m³/min)
# Pétrole : extracteur 120 m³/min sur normal, 40 MW ; puits : satellites 60 m³/min sur normal, pressuriseur 150 MW.
PETROLE_NOEUDS = (10, 12, 8)
PUITS = {"LiquidOil": (8, 6, 4), "NitrogenGas": (2, 7, 36)}
SATELLITES_PAR_PUITS = 7.5
GEYSERS = (9, 13, 9)                                          # géothermie : 100 / 200 / 400 MW en moyenne
GEO_MW = (100.0, 200.0, 400.0)
# Limaces de puissance (wiki 1.0) : 596 bleues (1 éclat), 389 jaunes (2), 257 violettes (5) = 2 659 éclats.
ECLATS_CARTE = 596 * 1 + 389 * 2 + 257 * 5
SOMERSLOOPS_CARTE = 106
# Phases de l'ascenseur spatial → palier maximal (wiki : phase 1 → paliers 3-4, 2 → 5-6, 3 → 7-8, 4 → 9).
PHASES = [("Début", 2), ("Phase 1", 4), ("Phase 2", 6), ("Phase 3", 8), ("Phase 4", 9)]
# Livraison qui termine chaque étape (Project Assembly, wiki 1.0).
LIVRAISONS = {
    "Début": {"SpaceElevatorPart_1": 50},
    "Phase 1": {"SpaceElevatorPart_1": 1000, "SpaceElevatorPart_2": 1000, "SpaceElevatorPart_3": 100},
    "Phase 2": {"SpaceElevatorPart_2": 2500, "SpaceElevatorPart_4": 500, "SpaceElevatorPart_5": 100},
    "Phase 3": {"SpaceElevatorPart_7": 500, "SpaceElevatorPart_6": 500, "SpaceElevatorPart_8": 250, "SpaceElevatorPart_9": 100},
    "Phase 4": {"SpaceElevatorPart_9": 1000, "SpaceElevatorPart_10": 1000, "SpaceElevatorPart_12": 256, "SpaceElevatorPart_11": 200},
}
# Ramassé à la main (mycélium pour le tissu des filtres, feuilles, bois) : peu, mais pas zéro (marqué ✋).
CUEILLETTE = {"Mycelia": 30.0, "Leaves": 60.0, "Wood": 30.0}
PLAFOND_ILLIMITE = 1000000.0                                  # matière photonique excitée (vraiment illimitée)
EAU_PAR_MINUTE = 1000000.0                                    # eau comptée (≈ 8 300 extracteurs : quasi illimitée) — option --eau
COLLECTEURS_PAR_GAZ = 200                                     # collecteurs comptés par gaz (le marais est grand) — option --collecteurs
# Électricité des machines du jeu (MW à 100 %) — remplacée par le relevé pf_batiments_jeu.py s'il existe.
MACHINE_MW = {"Smelter": 4, "Constructor": 4, "Assembler": 15, "Foundry": 16, "Manufacturer": 55,
              "Refinery": 30, "Blender": 75, "Packager": 10, "ParticleAccelerator": 500, "Converter": 250,
              "QuantumEncoder": 1000}
SOMERSLOOP_PLACES = {"Smelter": 1, "Constructor": 1, "Assembler": 2, "Foundry": 2, "Refinery": 2, "Manufacturer": 4,
                     "Blender": 4, "ParticleAccelerator": 4, "Converter": 2, "QuantumEncoder": 4}
# Centrales : MW, eau (m³/min), carburants (objet → MJ par unité ; fluides : par m³).
CENTRALES = {
    "GeneratorCoal": dict(mw=75.0, eau=45.0, carburants={"Coal": 300, "CompactedCoal": 630, "PetroleumCoke": 180}),
    "GeneratorFuel": dict(mw=250.0, eau=0.0, carburants={"LiquidFuel": 750, "LiquidTurboFuel": 2000, "RocketFuel": 3600,
                                                          "IonizedFuel": 5000, "LiquidBiofuel": 750}),
    "GeneratorNuclear": dict(mw=2500.0, eau=240.0, carburants={"NuclearFuelRod": 750000, "PlutoniumFuelRod": 1500000,
                                                                "FicsoniumFuelRod": 150000}),
}
DECHETS = {"NuclearFuelRod": ("NuclearWaste", 50), "PlutoniumFuelRod": ("PlutoniumWaste", 10)}
MACHINE_FR = {"Smelter": "fonderie simple", "Foundry": "fonderie", "Constructor": "constructeur",
              "Assembler": "assembleuse", "Manufacturer": "façonneuse", "Refinery": "raffinerie",
              "Blender": "mélangeur", "Packager": "conditionneur", "ParticleAccelerator": "accélérateur de particules",
              "Converter": "convertisseur", "QuantumEncoder": "encodeur quantique", "MachineTri": "machine de tri",
              "Electrolyseur": "électrolyseur", "ChambreIrradiation": "chambre d'irradiation",
              "CollecteurGaz": "collecteur de gaz", "GeneratorNuclear": "centrale nucléaire", "GeneratorCoal": "centrale à charbon",
              "GeneratorFuel": "générateur à carburant", "TurbineVapeur": "turbine à vapeur", "CentraleFusion": "centrale à fusion",
              "WaterPump": "extracteur d'eau", "OilPump": "extracteur de pétrole", "Fracking": "puits (pressuriseur)"}
DUMP_MACHINES = {"Fonderie simple": "Smelter", "Fonderie": "Foundry", "Constructeur": "Constructor",
                 "Assembleuse": "Assembler", "Façonneuse": "Manufacturer", "Raffinerie": "Refinery",
                 "Mélangeur": "Blender", "Conditionneur": "Packager", "Accélérateur de particules": "ParticleAccelerator",
                 "Convertisseur": "Converter", "Encodeur quantique": "QuantumEncoder"}
BLUEPRINTS = {"Build_SmelterMk1": "Smelter", "Build_FoundryMk1": "Foundry", "Build_ConstructorMk1": "Constructor",
              "Build_AssemblerMk1": "Assembler", "Build_ManufacturerMk1": "Manufacturer", "Build_OilRefinery": "Refinery",
              "Build_Blender": "Blender", "Build_Packager": "Packager", "Build_HadronCollider": "ParticleAccelerator",
              "Build_Converter": "Converter", "Build_QuantumEncoder": "QuantumEncoder", "Build_MinerMk1": "Mk1",
              "Build_MinerMk2": "Mk2", "Build_MinerMk3": "Mk3", "Build_GeneratorCoal": "GeneratorCoal",
              "Build_GeneratorFuel": "GeneratorFuel", "Build_GeneratorNuclear": "GeneratorNuclear",
              "Build_WaterPump": "WaterPump", "Build_OilPump": "OilPump", "Build_FrackingSmasher": "Fracking"}
# Recettes de bâtiments du jeu → machine (pour savoir à quel palier elle arrive).
BATIMENTS = {"Recipe_SmelterBasicMk1": "Smelter", "Recipe_SmelterMk1": "Foundry", "Recipe_ConstructorMk1": "Constructor",
             "Recipe_AssemblerMk1": "Assembler", "Recipe_ManufacturerMk1": "Manufacturer", "Recipe_OilRefinery": "Refinery",
             "Recipe_Blender": "Blender", "Recipe_Packager": "Packager", "Recipe_HadronCollider": "ParticleAccelerator",
             "Recipe_Converter": "Converter", "Recipe_QuantumEncoder": "QuantumEncoder", "Recipe_MinerMk1": "Mk1",
             "Recipe_MinerMk2": "Mk2", "Recipe_MinerMk3": "Mk3", "Recipe_WaterPump": "WaterPump", "Recipe_OilPump": "OilPump",
             "Recipe_FrackingExtractor": "Fracking", "Recipe_GeneratorNuclear": "GeneratorNuclear",
             "Recipe_GeneratorCoal": "GeneratorCoal", "Recipe_GeneratorFuel": "GeneratorFuel",
             "Recipe_GeneratorGeoThermal": "GeneratorGeoThermal", "Recipe_Pipeline": "Tuyau1", "Recipe_PipelineMK2": "Tuyau2",
             "Recipe_HazmatSuit": "Hazmat"}
for _i in range(1, 7):
    BATIMENTS["Recipe_ConveyorBeltMk%d" % _i] = "Tapis%d" % _i

# Chaleur (PFBalance) : facile 40 × (charge − 1), difficile 40 × charge ; charge = horloge^1,3219 ; seuil 100 °C.
CHALEUR_PAR_CHARGE = 40.0
AMBIANT, SEUIL = 25.0, 100.0
EXPOSANT = math.log2(2.5)
RADIATEUR_C, RADIATEUR_MW = 30.0, 15.0
ELEC = "Electricite"
VARIABLES = {"ParticleAccelerator", "Converter", "QuantumEncoder"}   # électricité selon la recette
SLOOP = "Somersloop"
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
    "DissolvedSilica": "Silice dissoute", "Electricite": "Électricité (MW)", "Somersloop": "Somersloop",
    "CrystalShard": "Éclat de puissance", "LiquidBiofuel": "Biocarburant liquide", "HydrogenGas": "Hydrogène", "NaturalGas": "Gaz naturel",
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
        self.conversion = False                     # conversion de minerais (convertisseur)
        self.mw = None                              # électricité propre à la recette (machines à consommation variable)
        self.somersloop = False                     # variante amplifiée (production × 2, électricité × 4)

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
            r = Recette(nom, affiche, DUMP_MACHINES[machine], nombre(duree.split()[0]),
                        lire_quantites(entrees), lire_quantites(sorties), "Alternate" in nom, "jeu")
            r.conversion = dossier.startswith("Converter/ResourceConversion")
            recettes[nom] = r
    return recettes


def lire_couts_batiments(chemin):
    """Recettes de construction du jeu (pistolet de construction) : {Recipe_X: {objet: quantité}}."""
    couts = {}
    with open(chemin, encoding="utf-8") as f:
        for ligne in f.readlines()[2:]:
            champs = [c.strip() for c in ligne.split(" | ")]
            if len(champs) >= 7 and champs[3] == "BuildGun":
                couts[champs[1]] = lire_quantites(champs[5])
    return couts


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
        cout = lire_quantites(champs[5]) if champs[5] not in ("", "-") else {}
        schemas[cle] = dict(type=type_, palier=palier, deps=dependances, recettes=recettes, cout=cout)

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

    paliers, alternatives, autres = {}, set(), set()
    for cle in schemas:
        p = palier_effectif(cle)
        if p is None:
            continue
        for r in schemas[cle]["recettes"]:
            paliers[r] = min(paliers.get(r, 99), p)
            (alternatives if schemas[cle]["type"] == "EST_ALTERNATE" else autres).add(r)
    alternatives -= autres                       # débloquée aussi par un jalon ou le M.A.M. : pas une « vraie » alternative
    machines = {BATIMENTS[r]: p for r, p in paliers.items() if r in BATIMENTS}
    jalons = [(cle, s["palier"], s["cout"]) for cle, s in schemas.items() if s["type"] == "EST_MILESTONE" and s["cout"]]
    return paliers, machines, alternatives, jalons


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
                                 "Blender": "Blender", "Packager": "Packager",
                                 "Accelerator": "ParticleAccelerator", "Converter": "Converter",
                                 "QuantumEncoder": "QuantumEncoder"}.get(fonction, fonction)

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

    paliers, machines, jalons = {}, {}, []
    for m in re.finditer(r"CDO<UPFSchematic_(\w+)>\(\)->PFSet\(", contenu_cpp):
        args = decouper_arguments(bloc_parentheses(contenu_cpp, m.end() - 1))
        palier = int(args[2])
        jalons.append(("PF " + m.group(1), palier, quantites(args[3])))
        for classe in re.findall(r"UPF(Recipe|Build)_(\w+)::StaticClass", args[4]):
            if classe[0] == "Recipe":
                paliers["PF_" + classe[1]] = min(paliers.get("PF_" + classe[1], 99), palier)
            else:
                machines[classe[1]] = min(machines.get(classe[1], 99), palier)
    for jalon, liste in re.findall(r"PFAddUnlockedRecipes\(S_(\d)_\d, \{(.*?)\}\);", contenu_cpp, re.S):
        for nom in re.findall(r"UPFRecipe_(\w+)::StaticClass", liste):
            paliers["PF_" + nom] = min(paliers.get("PF_" + nom, 99), int(jalon))

    # Électricité variable copiée d'une recette du jeu (accélérateur…) : recette du mod → recette du jeu
    variables_mw = {"PF_" + nom: ref for nom, ref in
                    re.findall(r'CopyVariablePower\(CDO<UPFRecipe_(\w+)>\(\), TEXT\("[^"]*/(Recipe_\w+)"\)\)', contenu_cpp)}

    # Électricité variable fixée par le mod (accumulateur, matière exotique) : moyenne = constante + plage / 2
    def valeur(expr):
        m = re.search(r"PFBalance::(\w+)", expr)
        if m:
            return float(re.search(m.group(1) + r" = ([\d.]+)f", balance_h).group(1))
        return float(expr.rstrip("f"))
    mw_directes = {"PF_" + nom: valeur(c) + valeur(f) / 2.0 for nom, c, f in
                   re.findall(r"CDO<UPFRecipe_(\w+)>\(\)->PFSetVariablePower\(([\w:.]+),\s*([\w:.]+)\);", contenu_cpp)}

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
    exposant = float(re.search(r"ByproductExponent = ([\d.]+)f", balance_h).group(1))
    tuyau_mk3 = float(re.search(r"PipeMk3FlowPerMinute = ([\d.]+)f", balance_h).group(1))
    module_mw = float(re.search(r"DrillModulePowerMW = ([\d.]+)f", balance_h).group(1))
    turbine_mw = float(re.search(r"SteamTurbinePowerMW = ([\d.]+)f", balance_h).group(1))
    fusion = {cle: float(re.search(cle + r" = ([\d.]+)f", balance_h).group(1))
              for cle in ("FusionPowerMW", "FusionHeliumPerMinute", "FusionPelletEnergyMJ", "FusionMagnetLifeMinutes")}
    batiments = {nom: quantites(cout) for nom, cout in
                 re.findall(r"\{ CDO<UPFDescB_(\w+)>\(\), CDO<UPFBuild_\w+>\(\), \{(.*?)\} \}", contenu_cpp)}
    m = re.search(r"UraniumRodEnergyFactor = ([\d.]+)f", balance_h)
    fusion["UraniumRodEnergyFactor"] = float(m.group(1)) if m else 1.0
    energie = {"Methane": float(re.search(r"MethaneEnergyMJPerM3 = ([\d.]+)f", balance_h).group(1)),
               "CarburantOxygene": float(re.search(r"CarburantOxygeneEnergyMJPerM3 = ([\d.]+)f", balance_h).group(1))}
    return dict(recettes=recettes, paliers=paliers, machines=machines, modifs=modifs, sous_produits=sous_produits,
                ratio=ratio, exposant=exposant, module_mw=module_mw, turbine_mw=turbine_mw, fusion=fusion,
                energie=energie, puissances=puissances, noms=noms, jalons=jalons, tuyau_mk3=tuyau_mk3,
                variables_mw=variables_mw, mw_directes=mw_directes, batiments=batiments)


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




# ====================================================================== Profils, relevé des bâtiments
PROFIL_DEFAUT = dict(description="", recettes="classiques", foreuses="max", machines="100", carte="100", limaces="100",
                     somersloops="0", chaleur="difficile", dechets="stocker", conversions="non")


class Profil:
    def __init__(self, nom, valeurs):
        v = dict(PROFIL_DEFAUT)
        v.update(valeurs)
        self.nom = nom
        self.description = v["description"]
        self.recettes = v["recettes"].strip()
        self.foreuses = v["foreuses"].strip()
        self.machines = float(v["machines"]) / 100.0
        self.carte = float(v["carte"]) / 100.0
        self.limaces = float(v["limaces"]) / 100.0
        self.somersloops = min(int(float(v["somersloops"])), SOMERSLOOPS_CARTE)
        self.difficile = v["chaleur"].strip().lower().startswith("diff")
        self.traiter_dechets = v["dechets"].strip().lower().startswith("trait")
        self.conversions = v["conversions"].strip().lower() in ("oui", "yes", "1", "true")
        self.alternatives = None                      # None = toutes ; set() = aucune ; ensemble = liste
        if self.recettes == "classiques":
            self.alternatives = set()
        elif self.recettes.startswith("fichier:"):
            chemin = os.path.join(ICI, self.recettes.split(":", 1)[1].strip())
            with open(chemin, encoding="utf-8") as f:
                self.alternatives = {l.split("#")[0].strip() for l in f if l.split("#")[0].strip()}

    def resume(self):
        return ("recettes : %s ; foreuses : %s ; machines : %d %% ; carte exploitée : %d %% ; limaces ramassées : %d %% ; "
                "somersloops : %d ; chaleur : %s ; déchets nucléaires : %s ; conversions de minerais : %s"
                % (self.recettes, self.foreuses, self.machines * 100, self.carte * 100, self.limaces * 100, self.somersloops,
                   "difficile" if self.difficile else "facile", "traités" if self.traiter_dechets else "stockés",
                   "oui" if self.conversions else "non"))


def lire_profils(chemin):
    cp = configparser.ConfigParser(inline_comment_prefixes=(";", "#"), interpolation=None)
    cp.read(chemin, encoding="utf-8")
    return {nom: Profil(nom, dict(cp[nom])) for nom in cp.sections()}


def lire_batiments_jeu(chemin):
    """Relevé facultatif de pf_batiments_jeu.py : remplace les valeurs par défaut quand il existe."""
    infos = dict(batiments={}, carburants={}, variables={})
    if not os.path.exists(chemin):
        return None
    section = 0
    with open(chemin, encoding="utf-8") as f:
        for ligne in f:
            ligne = ligne.rstrip("\n")
            if ligne.startswith("=== "):
                section = int(ligne[4])
                continue
            champs = [c.strip() for c in ligne.split(" | ")]
            if section == 1 and len(champs) >= 3 and champs[0].startswith("Build_"):
                valeurs = {}
                for paire in champs[2].split(";"):
                    if "=" in paire:
                        cle, val = paire.split("=", 1)
                        valeurs[cle.strip()] = val.strip()
                infos["batiments"][champs[0]] = valeurs
            elif section == 2 and len(champs) >= 4 and champs[0] not in ("nom",):
                infos["carburants"][champs[0]] = champs[1:]
            elif section == 3 and len(champs) >= 3 and champs[0].startswith("Recipe_"):
                infos["variables"][champs[0]] = (float(champs[1]), float(champs[2]))
    return infos


def appliquer_batiments_jeu(infos, journal):
    """Met à jour les constantes avec les vraies valeurs du jeu (journal : ce qui a changé)."""
    if not infos:
        journal.append("relevé des bâtiments absent : valeurs par défaut (lancer Outils/pf_batiments_jeu.py dans l'éditeur)")
        return {}
    for bp, cle in BLUEPRINTS.items():
        v = infos["batiments"].get(bp)
        if not v:
            continue
        try:
            if cle in MACHINE_MW and "mw" in v and not (cle in VARIABLES and float(v["mw"]) == 0):
                MACHINE_MW[cle] = float(v["mw"])
            if cle in SOMERSLOOP_PLACES and "somersloops" in v:
                SOMERSLOOP_PLACES[cle] = int(float(v["somersloops"]))
            if cle in FOREUSE and "cycle_s" in v and "objets_par_cycle" in v and float(v["cycle_s"]) > 0:
                FOREUSE[cle] = 60.0 / float(v["cycle_s"]) * float(v["objets_par_cycle"])
                FOREUSE_MW[cle] = float(v.get("mw", FOREUSE_MW[cle]))
            if cle in CENTRALES and "production_mw" in v:
                CENTRALES[cle]["mw"] = float(v["production_mw"])
                CENTRALES[cle]["eau"] = float(v.get("eau_par_mw", 0)) * CENTRALES[cle]["mw"] * 60.0 / 1000.0
        except ValueError:
            pass
    journal.append("relevé des bâtiments du jeu utilisé (pf_batiments_jeu.py)")
    return {r: c + f / 2.0 for r, (c, f) in infos["variables"].items()}      # électricité moyenne des recettes variables


def charge(horloge):
    return horloge ** EXPOSANT


def besoin_froid(horloge, difficile):
    """°C à retirer à une machine pour rester sous 100 °C."""
    chaleur = CHALEUR_PAR_CHARGE * (charge(horloge) if difficile else max(charge(horloge) - 1.0, 0.0))
    return max(AMBIANT + chaleur - SEUIL, 0.0)


def eclats_pour(horloge):
    return max(math.ceil((horloge - 1.0) / 0.5 - 1e-9), 0)


# ====================================================================== Monde (le jeu, avec ou sans le mod)
class Donnees:
    """Fichiers lus une seule fois."""

    def __init__(self, args):
        saved = args.saved or os.path.join(SML, "Saved")
        src = os.path.join(MOD, "Source", "ProjetFusion")
        self.journal = []
        self.variables = appliquer_batiments_jeu(lire_batiments_jeu(os.path.join(saved, "ProjetFusion_batiments_jeu.txt")), self.journal)
        self.recettes_jeu = lire_recettes_jeu(os.path.join(saved, "ProjetFusion_recettes.txt"))
        self.couts_jeu = lire_couts_batiments(os.path.join(saved, "ProjetFusion_recettes.txt"))
        self.paliers_jeu, self.machines_jeu, self.alternatives_jeu, self.jalons_jeu = lire_schemas(os.path.join(saved, "ProjetFusion_jeu.txt"))
        lire = lambda chemin: open(chemin, encoding="utf-8-sig").read()
        self.mod = lire_mod(lire(os.path.join(src, "Private", "Content", "PFContent.cpp")),
                            lire(os.path.join(src, "Private", "Content", "PFItems.cpp")),
                            lire(os.path.join(src, "Public", "PFBalance.h")))
        self.poids = lire_poids(args.poids)


class Monde:
    def __init__(self, donnees, profil, args, avec_mod=True):
        import copy
        self.profil, self.args, self.avec_mod = profil, args, avec_mod
        mod = donnees.mod
        self.recettes = copy.deepcopy(donnees.recettes_jeu)
        self.palier_machine = dict(donnees.machines_jeu)
        self.jalons = list(donnees.jalons_jeu)
        self.noms = dict(NOMS_FR)
        self.noms.update(mod["noms"])
        self.noms_mod = set(mod["noms"]) if avec_mod else set()
        self.gisements = dict(GISEMENTS)
        self.illimites = {}                    # objet → (machine, débit par machine, palier, MW par machine)
        self.sous_produits, self.ratio_sp, self.exposant_sp, self.module_mw = {}, 0.0, 1.0, 0.0
        self.tuyau_mk3 = mod["tuyau_mk3"] if avec_mod else 0.0
        # Coûts de construction des bâtiments (jeu, modifiés par le mod, + bâtiments du mod)
        self.cout_batiment = {}
        for recette, machine in BATIMENTS.items():
            if recette in donnees.couts_jeu and not machine.startswith(("Tapis", "Tuyau", "Hazmat")):
                cout = dict(donnees.couts_jeu[recette])
                if avec_mod:
                    for nom, ancien, nouveau, n in mod["modifs"]:
                        if nom == recette:
                            cout.pop(ancien, None)
                            cout[nouveau] = cout.get(nouveau, 0) + n
                self.cout_batiment[machine] = cout
        if avec_mod:
            self.cout_batiment.update(mod["batiments"])
        for r in self.recettes.values():
            r.palier = donnees.paliers_jeu.get(r.nom)
            r.alternative = r.nom in donnees.alternatives_jeu       # seulement les disques durs
            if r.nom in donnees.variables and r.machine in VARIABLES:
                r.mw = donnees.variables[r.nom]
        self.modifs = []
        if avec_mod:
            self.gisements.update(GISEMENTS_MOD)
            for nom, ancien, nouveau, n in mod["modifs"]:
                r = self.recettes.get(nom)
                if not r:
                    continue
                if ancien and ancien in r.entrees:
                    del r.entrees[ancien]
                r.entrees[nouveau] = r.entrees.get(nouveau, 0) + n
                self.modifs.append((nom, ancien, nouveau, n))
            for r in copy.deepcopy(mod["recettes"]).values():
                r.palier = mod["paliers"].get(r.nom)
                if r.machine in VARIABLES and mod["variables_mw"].get(r.nom) in donnees.variables:
                    r.mw = donnees.variables[mod["variables_mw"][r.nom]]
                if r.nom in mod["mw_directes"]:
                    r.mw = mod["mw_directes"][r.nom]
                if r.machine in ("Refroidisseur", "TourRefroidissement", "Packager", "Cheminee"):
                    continue
                if r.machine == "CollecteurGaz":
                    for objet, n in r.sorties.items():
                        self.illimites[objet] = ("CollecteurGaz", n * r.par_minute, mod["machines"].get("CollecteurGaz", 99),
                                                 mod["puissances"].get("CollecteurGaz", 15.0))
                    continue
                if r.machine == "TurbineVapeur":          # centrale : produit de l'électricité
                    r.sorties[ELEC] = mod["turbine_mw"] / r.par_minute
                    r.origine = "centrale"
                self.recettes[r.nom] = r
            self.palier_machine.update(mod["machines"])
            for machine, mw in mod["puissances"].items():
                MACHINE_MW.setdefault(machine, mw)
            self.jalons += mod["jalons"]
            self.sous_produits, self.ratio_sp = mod["sous_produits"], mod["ratio"]
            self.exposant_sp, self.module_mw = mod["exposant"], mod["module_mw"]
        # Recettes sans ingrédient (matière photonique excitée) : sources illimitées
        for nom in list(self.recettes):
            r = self.recettes[nom]
            if not r.entrees and r.origine != "centrale":
                for objet, n in r.sorties.items():
                    palier = max(r.palier or 0, self.palier_machine.get(r.machine, 0))
                    self.illimites[objet] = (r.machine, n * r.par_minute, palier, r.mw or MACHINE_MW.get(r.machine, 30))
                del self.recettes[nom]
        self._centrales(mod)
        self.poids = dict(donnees.poids)

    def _centrales(self, mod):
        """Les centrales sont des « recettes » d'une minute : carburant (+ eau) → électricité (+ déchets)."""
        for machine, c in CENTRALES.items():
            carburants = dict(c["carburants"])
            if machine == "GeneratorFuel" and self.avec_mod:
                carburants.update(mod["energie"])
            for carburant, mj in carburants.items():
                if self.avec_mod and carburant == "NuclearFuelRod":
                    mj *= mod["fusion"]["UraniumRodEnergyFactor"]     # barre d'uranium affaiblie par le mod
                par_minute = c["mw"] * 60.0 / mj
                entrees = {carburant: par_minute}
                if c["eau"]:
                    entrees["Water"] = c["eau"]
                sorties = {ELEC: c["mw"]}
                if carburant in DECHETS:
                    dechet, n = DECHETS[carburant]
                    sorties[dechet] = n * par_minute
                r = Recette("Centrale_%s_%s" % (machine, carburant), "%s (%s)" % (MACHINE_FR[machine], self.nom(carburant)),
                            machine, 60.0, entrees, sorties, False, "centrale")
                r.palier = self.palier_machine.get(machine, 99)
                self.recettes[r.nom] = r
        if self.avec_mod:
            f = mod["fusion"]
            pastilles = f["FusionPowerMW"] * 60.0 / f["FusionPelletEnergyMJ"]
            r = Recette("Centrale_Fusion", "centrale à fusion (pastilles, hélium, aimants)", "CentraleFusion", 60.0,
                        {"PastilleFusion": pastilles, "Helium": f["FusionHeliumPerMinute"], "AimantSupra": 1.0 / f["FusionMagnetLifeMinutes"]},
                        {ELEC: f["FusionPowerMW"]}, False, "centrale")
            r.palier = self.palier_machine.get("CentraleFusion", 9)
            self.recettes[r.nom] = r

    def nom(self, objet):
        return self.noms.get(objet, objet)

    def libelle(self, r):
        """Nom lisible d'une recette (les noms anglais du relevé du jeu sont parfois faux)."""
        if r.origine == "centrale":
            return r.affiche
        if r.origine == "mod":
            nom = r.affiche if r.affiche != r.nom[3:] else self.nom(next(iter(r.sorties), ""))
        else:
            principal = next(iter(r.sorties), "")
            nom = ("Alt. %s (%s)" % (r.nom.replace("Recipe_Alternate_", "").replace("Recipe_", ""), self.nom(principal))
                   if r.alternative else self.nom(principal))
        return nom + (" ×2 (somersloops)" if r.somersloop else "")

    # ------------------------------------------------------------ chaleur, éclats et horloges
    def froid(self, horloge):
        """°C à retirer à une machine (0 sans le mod : le jeu de base ne chauffe pas)."""
        return besoin_froid(horloge, self.profil.difficile) if self.avec_mod else 0.0

    def horloge_max(self, palier):
        """Horloge maximale utile : 250 % (3 éclats), 400 % avec « Thermodynamique avancée » (6 éclats) ; avant les
        radiateurs (« Thermodynamique », palier 5), seulement ce qui ne dépasse pas 100 °C sans refroidissement."""
        if not self.avec_mod:
            return 2.5
        if palier < self.palier_machine.get("Radiateur", 5):
            return max(h for h in (1.0, 1.5, 2.0, 2.5) if self.froid(h) <= 0)
        return 4.0 if palier >= self.palier_machine.get("CableThermiqueMk3", 7) else 2.5

    def horloge_machines(self, palier):
        return min(self.profil.machines, self.horloge_max(palier))

    def horloge_foreuses(self, palier):
        """(horloge, éclats par extracteur, éclats disponibles) selon le profil et ce que la phase permet."""
        maximum = self.horloge_max(palier)
        budget = ECLATS_CARTE * self.profil.limaces
        voulu = maximum if self.profil.foreuses == "max" else min(float(self.profil.foreuses) / 100.0, maximum)
        nb = sum(sum(g) for g in self.gisements.values()) * self.profil.carte + sum(PETROLE_NOEUDS) * self.profil.carte
        if self.palier_machine.get("Fracking", 99) <= palier:          # un jeu d'éclats par pressuriseur (pas par tête)
            nb += sum(sum(c) for c in PUITS.values()) * self.profil.carte / SATELLITES_PAR_PUITS
        par_extracteur = min((voulu - 1.0) / 0.5, budget / max(nb, 1.0))
        return 1.0 + 0.5 * max(par_extracteur, 0.0), max(par_extracteur, 0.0), budget

    def ressources(self, palier, mode):
        """{clé: dict(objet, plafond, genre, mw par unité, couplage)} ; None si la foreuse n'est pas débloquée."""
        p = self.profil
        foreuse = mode.split("+")[0]
        if self.palier_machine.get(foreuse, 0) > palier:
            return None
        if mode == "Mk3+modules" and (not self.avec_mod or self.palier_machine.get("ModuleForeuse", 99) > palier):
            return None
        horloge, _, _ = self.horloge_foreuses(palier)
        froid_mw = self.froid(horloge) / RADIATEUR_C * RADIATEUR_MW
        tapis = max([v for i, v in enumerate(TAPIS) if self.palier_machine.get("Tapis%d" % (i + 1), 0) <= palier] or [60])
        if mode == "Mk3+modules":
            tapis *= 2                                                # 2e sortie du module de foreuse
        tuyau = max([v for i, v in enumerate(TUYAUX) if self.palier_machine.get("Tuyau%d" % (i + 1), 0) <= palier] or [300])
        if self.avec_mod and self.palier_machine.get("TuyauMk3", 99) <= palier:
            tuyau = max(tuyau, self.tuyau_mk3)                         # tuyau Mk3 du mod (Thermodynamique avancée)
        dispo = {}
        for objet, comptes in self.gisements.items():
            if objet == "OreUranium" and self.palier_machine.get("Hazmat", 0) > palier:
                continue                                              # combinaison anti-radiations (7-3)
            debit = mw = 0.0
            for n, pur in zip(comptes, PURETE):
                debit += n * p.carte * min(FOREUSE[foreuse] * pur * horloge, tapis)
                mw += n * p.carte * (FOREUSE_MW[foreuse] * charge(horloge) + froid_mw + (self.module_mw if mode == "Mk3+modules" else 0))
            if debit > 0:
                dispo[objet] = dict(objet=objet, plafond=debit, genre="carte", mw=mw / debit, couplage=None)
        if self.palier_machine.get("OilPump", 99) <= palier:
            debit = sum(n * p.carte * min(120.0 * pur * horloge, tuyau) for n, pur in zip(PETROLE_NOEUDS, PURETE))
            mw = sum(n * p.carte * (40.0 * charge(horloge) + froid_mw) for n in PETROLE_NOEUDS)
            dispo["LiquidOil"] = dict(objet="LiquidOil", plafond=debit, genre="carte", mw=mw / debit, couplage=None)
        if self.palier_machine.get("Fracking", 99) <= palier:
            for objet, comptes in PUITS.items():
                debit = sum(n * p.carte * min(60.0 * pur * horloge, tuyau) for n, pur in zip(comptes, PURETE))
                # Éclats, électricité et chaleur : sur le pressuriseur (1 pour ~7,5 têtes), pas sur chaque tête.
                mw = sum(comptes) * p.carte / SATELLITES_PAR_PUITS * (150.0 * charge(horloge) + froid_mw)
                cle = objet if objet not in dispo else objet + ":puits"
                dispo[cle] = dict(objet=objet, plafond=debit, genre="carte", mw=mw / debit, couplage=None)
        if self.palier_machine.get("WaterPump", 99) <= palier:
            dispo["Water"] = dict(objet="Water", plafond=self.args.eau, genre="plafond", mw=20.0 / 120.0, couplage=None)
        for objet, (machine, debit, pal, mw) in self.illimites.items():
            if pal <= palier:
                if machine == "CollecteurGaz":
                    dispo[objet] = dict(objet=objet, plafond=self.args.collecteurs * debit, genre="plafond", mw=mw / debit, couplage=None)
                else:
                    dispo[objet] = dict(objet=objet, plafond=PLAFOND_ILLIMITE, genre="illimite", mw=mw / debit, couplage=None)
        if self.palier_machine.get("GeneratorGeoThermal", 99) <= palier:
            geo = sum(n * p.carte * m for n, m in zip(GEYSERS, GEO_MW))
            dispo["Geothermie"] = dict(objet=ELEC, plafond=geo, genre="carte", mw=0.0, couplage=None)
        if mode == "Mk3+modules":
            facteur = self.ratio_sp * horloge ** (self.exposant_sp - 1.0)
            for source, objet in self.sous_produits.items():
                if source in dispo and dispo[source]["genre"] == "carte":
                    dispo["sp:%s>%s" % (source, objet)] = dict(objet=objet, plafond=dispo[source]["plafond"] * facteur,
                                                              genre="sous-produit", mw=0.0, couplage=(source, facteur))
        for objet, debit in CUEILLETTE.items():
            dispo[objet] = dict(objet=objet, plafond=debit, genre="main", mw=0.0, couplage=None)
        if p.somersloops > 0:
            dispo[SLOOP] = dict(objet=SLOOP, plafond=float(p.somersloops), genre="stock", mw=0.0, couplage=None)
        return dispo

    def recettes_dispo(self, palier):
        sortie = []
        for r in self.recettes.values():
            if r.palier is None or r.palier > palier or self.palier_machine.get(r.machine, 0) > palier:
                continue
            if r.alternative and r.origine == "jeu" and self.profil.alternatives is not None \
                    and r.nom.replace("Recipe_Alternate_", "") not in self.profil.alternatives:
                continue                                              # les alternatives du mod viennent des jalons : toujours là
            if r.conversion and not self.profil.conversions:
                continue
            sortie.append(r)
        return sortie

    def electricite_active(self, recettes, ressources):
        return any(r.origine == "centrale" for r in recettes) or "Geothermie" in ressources


# ====================================================================== Programme linéaire
class Probleme:
    """x = cycles/min de chaque recette ; s = ressources extraites /min. Électricité = objet « Electricite » (MW)."""

    def __init__(self, monde, recettes, ressources, palier):
        self.monde, self.ressources, self.palier = monde, ressources, palier
        p = monde.profil
        self.horloge = monde.horloge_machines(palier)
        self.elec = monde.electricite_active(recettes, ressources)
        liste = list(recettes)
        if p.somersloops > 0:
            import copy
            for r in recettes:
                places = SOMERSLOOP_PLACES.get(r.machine, 0)
                if places and r.origine != "centrale":
                    v = copy.copy(r)
                    v.nom, v.somersloop = r.nom + "#x2", True
                    v.sorties = {o: 2 * n for o, n in r.sorties.items()}
                    v.entrees = dict(r.entrees)
                    v.entrees[SLOOP] = places / (self.horloge * r.par_minute)
                    liste.append(v)
        self.recettes = liste
        objets = {ELEC} if self.elec else set()
        for r in liste:
            objets.update(r.entrees)
            objets.update(r.sorties)
        objets.update(d["objet"] for d in ressources.values())
        objets.update(monde.poids)
        if not self.elec:
            objets.discard(ELEC)
        self.objets = sorted(objets)
        self.idx = {o: i for i, o in enumerate(self.objets)}
        self.cles_s = sorted(ressources)
        nR, nS = len(liste), len(self.cles_s)
        self.nR, self.nS = nR, nS
        self.M = np.zeros((len(self.objets), nR + nS))
        froid = monde.froid(self.horloge) / RADIATEUR_C * RADIATEUR_MW      # MW de radiateurs par machine
        self.mw_recette = np.zeros(nR)
        for j, r in enumerate(liste):
            for o, n in r.sorties.items():
                if o in self.idx:
                    self.M[self.idx[o], j] += n
            for o, n in r.entrees.items():
                self.M[self.idx[o], j] -= n
            if r.origine != "centrale":
                base = r.mw if r.mw is not None else MACHINE_MW.get(r.machine, 30.0)
                par_cycle = (base * charge(self.horloge) * (4.0 if r.somersloop else 1.0) + froid) / (self.horloge * r.par_minute)
                self.mw_recette[j] = par_cycle
                if self.elec:
                    self.M[self.idx[ELEC], j] -= par_cycle
        for k, cle in enumerate(self.cles_s):
            d = ressources[cle]
            self.M[self.idx[d["objet"]], nR + k] += 1.0
            if self.elec and d["mw"]:
                self.M[self.idx[ELEC], nR + k] -= d["mw"]
        self.plafonds = np.array([ressources[c]["plafond"] for c in self.cles_s])
        # Lignes en plus : sous-produits liés à l'extraction, déchets nucléaires à traiter.
        lignes = []
        for k, cle in enumerate(self.cles_s):
            couplage = ressources[cle]["couplage"]
            if couplage:
                ligne = np.zeros(nR + nS)
                ligne[nR + k] = 1.0
                ligne[nR + self.cles_s.index(couplage[0])] = -couplage[1]
                lignes.append(ligne)
        self.extra = np.array(lignes) if lignes else np.zeros((0, nR + nS))
        self.dechets = [o for o in ("NuclearWaste", "PlutoniumWaste", "DechetsIrradies") if p.traiter_dechets and o in self.idx]
        self.cout_x = np.array([(MACHINE_MW.get(r.machine, 30.0) + 1.0) / r.par_minute for r in liste])
        self.cout_s = np.array([1000.0 / max(ressources[c]["plafond"], 1e-9) for c in self.cles_s])
        self._utilise = {}

    def resoudre(self, fixes, croissants, mode="max", borne_t=1e7):
        """
        fixes : {objet: débit demandé} ; croissants : {objet: poids} (débit = poids × t).
        "max" : maximise t ; "min" : t = 0, plan le plus économe. Renvoie (t, x, s) ou None si impossible.
        """
        if any(o not in self.idx for o, w in croissants.items() if w > 0):
            return None                                           # objet que rien ne fabrique ici
        demande = np.zeros(len(self.objets))
        croissance = np.zeros(len(self.objets))
        for o, v in fixes.items():
            if o in self.idx:
                demande[self.idx[o]] += v
        for o, w in croissants.items():
            if o in self.idx:
                croissance[self.idx[o]] += w
        A = [np.hstack([-self.M, croissance[:, None]])]
        b = [-demande]
        if len(self.extra):
            A.append(np.hstack([self.extra, np.zeros((len(self.extra), 1))]))
            b.append(np.zeros(len(self.extra)))
        for o in self.dechets:                                   # pas d'excédent : tout est traité
            A.append(np.concatenate([self.M[self.idx[o]], [-croissance[self.idx[o]]]])[None, :])
            b.append(np.array([demande[self.idx[o]]]))
        A, b = np.vstack(A), np.concatenate(b)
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
        """Ressources encore au maximum dans le plan le plus économe juste sous ces débits = goulots."""
        sol = self.resoudre({o: v * (1 - 1e-5) for o, v in demandes.items()}, {}, mode="min")
        if sol is None:
            return set()
        return {c for k, c in enumerate(self.cles_s) if sol[2][k] >= self.plafonds[k] * 0.999 - 1e-6}

    def utilise(self, produit):
        if produit not in self._utilise:
            sol = self.resoudre({produit: 1.0}, {}, mode="min")
            self._utilise[produit] = {self.cles_s[k]: sol[2][k] for k in range(self.nS) if sol and sol[2][k] > 1e-9}
        return self._utilise[produit]

    def principales(self, epuisees, produit, n=3):
        besoin = self.utilise(produit)
        score = {c: besoin[c] / max(self.ressources[c]["plafond"], 1e-9) for c in epuisees if c in besoin}
        return [c for c, _ in sorted(score.items(), key=lambda e: -e[1])[:n]]

    def nom_ressource(self, cle):
        d = self.ressources[cle]
        if cle == "Geothermie":
            return "Géothermie"
        nom = self.monde.nom(d["objet"])
        if d["genre"] == "sous-produit":
            nom += " (module)"
        return nom + {"illimite": " ∞", "plafond": " †", "main": " ✋"}.get(d["genre"], "")


# ====================================================================== Calculs
def remplissage(pb, finals):
    """Partage pondéré (remplissage progressif). Renvoie {produit: (débit, ressources limitantes)}."""
    resultat, actifs, figes = {}, dict(finals), {}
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
            fixes.update({q: niveau * wq * (1 - 1e-6) for q, wq in actifs.items() if q != p})
            test = pb.resoudre(fixes, {p: w})
            # p n'est pas dans « fixes » : son débit est w × t ; bloqué s'il ne dépasse pas le niveau commun.
            if test is None or test[0] <= niveau * (1 + 1e-4) + 1e-9:
                bloques.append(p)
        if not bloques:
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
    niveau_objet = defaultdict(int)
    for _ in range(10):
        for r, _x in etapes:
            n = 1 + max([niveau_objet[o] for o in r.entrees] or [0])
            for o in r.sorties:
                if o not in r.entrees:
                    niveau_objet[o] = max(niveau_objet[o], n)
    etapes.sort(key=lambda e: (1 + max([niveau_objet[o] for o in e[0].entrees] or [0]), e[0].machine))
    bruts = {pb.cles_s[k]: s[k] for k in range(pb.nS) if s[k] > 1e-7}
    net = pb.M @ np.concatenate([x, s])
    surplus = {o: net[pb.idx[o]] - (debit if o == produit else 0) for o in pb.objets if o not in (ELEC, SLOOP)}
    return etapes, bruts, {o: v for o, v in surplus.items() if v > 1e-5}


def bilan(pb, x, s):
    """Machines, centrales, extracteurs, électricité, refroidissement, éclats d'un plan."""
    monde, p = pb.monde, pb.monde.profil
    machines, centrales, mw_centrales = defaultdict(float), defaultdict(float), defaultdict(float)
    mw_machines = 0.0
    for j, r in enumerate(pb.recettes):
        if x[j] <= 1e-9:
            continue
        if r.origine == "centrale":
            nb = x[j] / r.par_minute
            centrales[r.machine] += nb
            mw_centrales[r.machine] += r.sorties.get(ELEC, 0) * x[j]
        else:
            machines[r.machine] += x[j] / (pb.horloge * r.par_minute)
            mw_machines += pb.mw_recette[j] * x[j]
    horloge, eclats_par, budget = monde.horloge_foreuses(pb.palier)
    extracteurs = defaultdict(float)
    mw_extraction = 0.0
    for k, cle in enumerate(pb.cles_s):
        d = pb.ressources[cle]
        if s[k] <= 1e-9:
            continue
        mw_extraction += d["mw"] * s[k]
        if cle == "Geothermie":
            mw_centrales["Géothermie"] += s[k]
        elif d["genre"] == "carte" and d["objet"] in monde.gisements:
            extracteurs["foreuses"] += s[k] / (d["plafond"] / max(sum(monde.gisements[d["objet"]]) * p.carte, 1e-9))
        elif cle == "LiquidOil":
            extracteurs["pétrole et puits"] += s[k] / max(d["plafond"] / (sum(PETROLE_NOEUDS) * p.carte), 1e-9)
        elif cle in ("NitrogenGas", "LiquidOil:puits"):
            pressuriseurs = sum(PUITS[d["objet"]]) * p.carte / SATELLITES_PAR_PUITS
            extracteurs["pétrole et puits"] += s[k] / max(d["plafond"] / pressuriseurs, 1e-9)
        elif d["objet"] == "Water":
            extracteurs["eau"] += s[k] / 120.0
        elif d["objet"] in monde.illimites:
            extracteurs[MACHINE_FR.get(monde.illimites[d["objet"]][0], "collecteurs")] += s[k] / monde.illimites[d["objet"]][1]
    nb_machines = sum(machines.values())
    nb_extr_chauds = extracteurs["foreuses"] + extracteurs["pétrole et puits"]
    froid = nb_machines * monde.froid(pb.horloge) + nb_extr_chauds * monde.froid(horloge)
    eclats = nb_extr_chauds * eclats_par + nb_machines * eclats_pour(pb.horloge)
    return dict(machines=machines, centrales=centrales, mw_centrales=mw_centrales, mw_machines=mw_machines,
                mw_extraction=mw_extraction, extracteurs=extracteurs, froid=froid, eclats=eclats, eclats_budget=budget,
                horloge_foreuses=horloge, elec=pb.elec)


def cout_construction(monde, b, mode):
    """Bâtiments d'un plan (bilan) et leurs matériaux : machines, centrales, extracteurs, radiateurs (tuyaux et tapis non comptés)."""
    objets, nb = defaultdict(float), [0.0]

    def ajouter(machine, n):
        cout = monde.cout_batiment.get(machine)
        if not cout or n <= 1e-9:
            return
        nb[0] += n
        for o, q in cout.items():
            objets[o] += q * n

    for machine, n in b["machines"].items():
        ajouter(machine, n)
    for machine, n in b["centrales"].items():
        ajouter(machine, n)
    ext = b["extracteurs"]
    ajouter(mode.split("+")[0], ext.get("foreuses", 0.0))
    if mode == "Mk3+modules":
        ajouter("ModuleForeuse", ext.get("foreuses", 0.0))
    ajouter("OilPump", ext.get("pétrole et puits", 0.0))
    ajouter("WaterPump", ext.get("eau", 0.0))
    ajouter("CollecteurGaz", ext.get(MACHINE_FR["CollecteurGaz"], 0.0))
    if monde.avec_mod:
        ajouter("Radiateur", b["froid"] / RADIATEUR_C)
    return dict(objets), nb[0]


def lot_phase(monde, phase, palier, palier_avant):
    """Ce qu'il faut fabriquer pendant une étape : jalons des paliers débloqués + livraison de l'ascenseur."""
    lot = defaultdict(float)
    for _nom, pal, cout in monde.jalons:
        if palier_avant < pal <= palier:
            for o, n in cout.items():
                lot[o] += n
    for o, n in LIVRAISONS[phase].items():
        lot[o] += n
    return dict(lot)


def meilleur_mode(monde, palier, standard=True):
    for mode in (["Mk3", "Mk2", "Mk1"] if standard else ["Mk3+modules", "Mk3", "Mk2", "Mk1"]):
        if monde.ressources(palier, mode) is not None:
            return mode
    return "Mk1"


def objets_transformes(pb):
    return sorted({o for r in pb.recettes if r.origine != "centrale" for o in r.sorties}
                  - set(GISEMENTS) - set(GISEMENTS_MOD) - {ELEC, SLOOP, "Water", "LiquidOil", "NitrogenGas"})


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


def duree(minutes):
    if minutes is None:
        return "impossible"
    if minutes < 1:
        return "%.0f s" % (minutes * 60)
    if minutes < 10:
        return "%.1f min" % minutes
    if minutes < 60:
        return "%.0f min" % minutes
    return "%d h %02d" % (minutes // 60, minutes % 60)


# ====================================================================== Un profil complet
def analyser(donnees, profil, args, utilisees):
    """Calcule tout pour un profil ; renvoie (lignes du rapport, données pour la page)."""
    utilisees_profil = set()
    monde = Monde(donnees, profil, args, avec_mod=True)
    sans_mod = Monde(donnees, profil, args, avec_mod=False)
    finals = {p: w for p, w in monde.poids.items()}
    L = []
    w = L.append
    page = dict(profil=profil.nom, description=profil.description, parametres=profil.resume(), scenarios=[], temps=[], criteres={})

    w("# Projet Fusion — équilibrage de la carte : profil « %s »\n" % profil.nom)
    if profil.description:
        w("> %s\n" % profil.description)
    w("> Généré par `Outils/pf_equilibrage.py` (version 2). Paramètres : %s." % profil.resume())
    w("> Eau comptée : %s m³/min ; gaz du collecteur : %d collecteurs par gaz (illimités dans le jeu, plafonnés ici : marqués †). "
      "Matière photonique : illimitée (∞)." % (fmt(args.eau), args.collecteurs))
    w("> Électricité : chaque machine, extracteur et radiateur consomme ; les centrales produisent en brûlant des produits "
      "(production ≥ consommation). Paliers 0 à 2 : biomasse à la main, non comptée.")
    for j in donnees.journal:
        w("> Note : %s." % j)
    w("")

    # ------------------------------------------------------------ calcul des scénarios
    resultats = {}
    for phase, palier in PHASES:
        recettes = monde.recettes_dispo(palier)
        for mode in MODES:
            ressources = monde.ressources(palier, mode)
            if ressources is None:
                continue
            pb = Probleme(monde, recettes, ressources, palier)
            seuls, lim_seuls = {}, {}
            for p in finals:
                sol = pb.resoudre({}, {p: 1.0})
                seuls[p] = sol[0] if sol else 0.0
                lim_seuls[p] = pb.principales(pb.epuisees({p: sol[0]}), p, n=99) if sol and sol[0] > 1e-6 else []
            possibles = {p: wgt for p, wgt in finals.items() if seuls[p] > 1e-6}
            partage = remplissage(pb, possibles) if not args.rapide or mode == meilleur_mode(monde, palier, False) else {}
            demandes = {p: v for p, (v, _) in partage.items() if v > 1e-9}
            plan = pb.resoudre(demandes, {}, mode="min") or pb.resoudre({p: v * 0.999 for p, v in demandes.items()}, {}, mode="min")
            if plan is None:
                continue
            for j, r in enumerate(pb.recettes):
                if plan[1][j] > 1e-7:
                    utilisees_profil.add(r.nom.split("#")[0])
            b = bilan(pb, plan[1], plan[2])
            resultats[(phase, mode)] = dict(pb=pb, seuls=seuls, lim_seuls=lim_seuls, partage=partage, plan=plan, bilan=b)
            print("  %s / %s / %s : %d produits finaux, %.0f MW demandés" % (profil.nom, phase, mode, len(demandes),
                                                                         b["mw_machines"] + b["mw_extraction"]), file=sys.stderr)

    # ------------------------------------------------------------ 1. Ressources
    w("## 1. Ressources de base (max par minute, phase 4) et extracteurs\n")
    horloge, eclats_par, budget = monde.horloge_foreuses(9)
    w("Foreuses et extracteurs à **%d %%** (%.1f éclats chacun en moyenne ; éclats de la carte : %s ; 6 éclats par machine "
      "après « Thermodynamique avancée », 3 avant)." % (horloge * 100, eclats_par, fmt(budget)))
    w("\n| Ressource | Gisements (impur / normal / pur) | " + " | ".join(MODES) + " |")
    w("|---|---|" + "---|" * len(MODES))
    dispo = {m: monde.ressources(9, m) for m in MODES}
    cles = sorted(set().union(*[set(d) for d in dispo.values() if d]), key=lambda c: (c.startswith("sp:"), c))
    for c in cles:
        cases = []
        for m in MODES:
            d = dispo[m].get(c) if dispo[m] else None
            cases.append("—" if not d else ("∞" if d["genre"] == "illimite" else fmt(d["plafond"]) + (" †" if d["genre"] == "plafond" else "")))
        objet = c.split(">")[-1] if c.startswith("sp:") else (dispo["Mk3"] or {}).get(c, {"objet": c})["objet"] if c != "Geothermie" else ELEC
        nom = ("Sous-produit : " + monde.nom(objet) + " (de " + monde.nom(c[3:].split(">")[0]) + ")") if c.startswith("sp:") else \
            ("Géothermie (MW)" if c == "Geothermie" else monde.nom(objet))
        gis = monde.gisements.get(c)
        w("| %s | %s | %s |" % (nom, "%d / %d / %d" % gis if gis else "", " | ".join(cases)))

    # ------------------------------------------------------------ 2. Résumé
    w("\n## 2. Résumé par phase et par foreuse\n")
    w("| Phase | Foreuse | Produits finaux | Machines | Extracteurs | Électricité demandée (MW) | Centrales (MW produits) | Refroidissement (°C) | Éclats utilisés / dispo | Goulots |")
    w("|---|---|---|---|---|---|---|---|---|---|")
    for phase, palier in PHASES:
        for mode in MODES:
            r = resultats.get((phase, mode))
            if not r:
                continue
            b = r["bilan"]
            compte = defaultdict(int)
            for v, lim in r["partage"].values():
                for c in lim:
                    compte[c] += 1
            goulots = ", ".join("%s (%d)" % (r["pb"].nom_ressource(c), n) for c, n in sorted(compte.items(), key=lambda e: -e[1])[:6])
            cent = ", ".join("%s %s" % (fmt(mw), MACHINE_FR.get(m, m)) for m, mw in sorted(b["mw_centrales"].items(), key=lambda e: -e[1]))
            w("| %s (≤ %d) | %s | %d / %d | %s | %s | %s | %s | %s (%s radiateurs) | %s / %s | %s |" % (
                phase, palier, mode, sum(1 for v, _ in r["partage"].values() if v > 1e-9), len(finals),
                fmt(sum(math.ceil(n - 1e-9) for n in b["machines"].values())), fmt(sum(b["extracteurs"].values())),
                fmt(b["mw_machines"] + b["mw_extraction"]) if b["elec"] else "biomasse",
                cent or "—", fmt(b["froid"]), fmt(math.ceil(b["froid"] / RADIATEUR_C)), fmt(b["eclats"]), fmt(b["eclats_budget"]), goulots or "—"))
            page["scenarios"].append(dict(phase=phase, palier=palier, mode=mode, resume=dict(
                machines=sum(b["machines"].values()), extracteurs=sum(b["extracteurs"].values()),
                mw=b["mw_machines"] + b["mw_extraction"] if b["elec"] else None, centrales={MACHINE_FR.get(m, m): v for m, v in b["mw_centrales"].items()},
                froid=b["froid"], eclats=b["eclats"], eclats_budget=b["eclats_budget"], horloge_foreuses=b["horloge_foreuses"],
                goulots=[r["pb"].nom_ressource(c) for c, _ in sorted(compte.items(), key=lambda e: -e[1])[:6]]), produits=[], chaines={}))

    # ------------------------------------------------------------ 3. Produits finaux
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
                genres = {r["pb"].ressources[c]["genre"] for c in r["lim_seuls"][p]}
                cases.append("—" if seul <= 1e-6 else "%s (%s%s%s)" % (fmt(v), fmt(seul), " ∞" if "illimite" in genres else "", " †" if "plafond" in genres else ""))
                scen = next(s for s in page["scenarios"] if s["phase"] == phase and s["mode"] == m)
                scen["produits"].append(dict(id=p, nom=monde.nom(p), poids=finals[p], partage=v, seul=seul,
                                             limites=[r["pb"].nom_ressource(c) for c in r["partage"].get(p, (0, []))[1]]))
            r = resultats[(phase, modes[-1])]
            lim = ", ".join(r["pb"].nom_ressource(c) for c in r["partage"].get(p, (0, []))[1])
            w("| %s (`%s`) | %g | %s | %s |" % (monde.nom(p), p, finals[p], " | ".join(cases), lim or ("non disponible" if r["seuls"][p] <= 1e-6 else "—")))
        w("")

    # ------------------------------------------------------------ 4. Temps et coût de chaque étape (mod / sans mod)
    w("\n## 4. Temps et ressources pour finir chaque étape — avec et sans le mod\n")
    w("Étape = jalons des paliers qu'elle débloque (jeu + mod) + livraison de l'ascenseur qui la termine. Temps = toute la "
      "production du profil consacrée à cette étape (temps minimal : il faut d'abord construire l'usine). "
      "Ressources = total de ressources de base consommées (minerais, pétrole ; ni l'eau ni les gaz des collecteurs). Recherches du M.A.M. non comptées.\n")
    w("Construire l'usine = bâtiments du plan de l'étape (machines, centrales, extracteurs, radiateurs ; sans tuyaux ni tapis) "
      "et temps pour en fabriquer les matériaux avec cette même usine.\n")
    w("| Étape | Foreuse | Temps avec le mod | Temps sans le mod | Ressources de base avec / sans le mod | Ce qui coûte le plus en plus | Bâtiments avec / sans | Construire l'usine avec / sans |")
    w("|---|---|---|---|---|---|---|---|")
    palier_avant = -1
    for phase, palier in PHASES:
        mode = meilleur_mode(monde, palier)
        lignes = {}
        for nom_monde, m in (("mod", monde), ("vanilla", sans_mod)):
            lot = lot_phase(m, phase, palier, palier_avant)
            ressources = m.ressources(palier, mode)
            pb = Probleme(m, m.recettes_dispo(palier), ressources, palier)
            sol = pb.resoudre({}, lot)
            echelle = sol[0] * 0.98 if sol and sol[0] > 1e-12 else 0.0
            plan = pb.resoudre({o: n * echelle for o, n in lot.items()}, {}, mode="min") if echelle else None
            total = {}
            if plan:
                for k, c in enumerate(pb.cles_s):
                    if pb.ressources[c]["genre"] == "carte" and c != "Geothermie" and plan[2][k] > 1e-6:
                        total[pb.ressources[c]["objet"]] = total.get(pb.ressources[c]["objet"], 0) + plan[2][k] / echelle
                if nom_monde == "mod":
                    for j, r in enumerate(pb.recettes):
                        if plan[1][j] > 1e-7:
                            utilisees_profil.add(r.nom.split("#")[0])
            nb_bat, t_bat = None, None
            if sol and sol[0] > 1e-12:
                objets_c, nb_bat = cout_construction(m, bilan(pb, sol[1], sol[2]), mode)
                # Objets que rien ne fabrique ici (foreuse portative de l'établi…) : non comptés.
                fabriques = {o for r in pb.recettes for o in r.sorties}
                objets_c = {o: n for o, n in objets_c.items() if o in fabriques}
                sol_c = pb.resoudre({}, objets_c) if objets_c else None
                t_bat = 1.0 / sol_c[0] if sol_c and sol_c[0] > 1e-12 else None
            lignes[nom_monde] = (1.0 / sol[0] if sol and sol[0] > 1e-12 else None, total, lot, nb_bat, t_bat)
        t_mod, tot_mod, lot_mod, nb_mod, tb_mod = lignes["mod"]
        t_van, tot_van, _, nb_van, tb_van = lignes["vanilla"]
        somme_mod, somme_van = sum(tot_mod.values()), sum(tot_van.values())
        ecarts = sorted(((tot_mod.get(o, 0) - tot_van.get(o, 0), o) for o in set(tot_mod) | set(tot_van)), reverse=True)[:3]
        plus = ", ".join("+%s %s" % (fmt(d), monde.nom(o)) for d, o in ecarts if d > 1e-6) or "—"
        ratio = (" (%+.0f %%)" % ((somme_mod / somme_van - 1) * 100)) if somme_van > 0 and somme_mod > 0 else ""
        w("| %s (paliers %d-%d + livraison) | %s | %s | %s | %s / %s%s | %s | %s / %s | %s / %s |" % (
            phase, palier_avant + 1, palier, mode, duree(t_mod), duree(t_van), fmt(somme_mod), fmt(somme_van), ratio, plus,
            fmt(nb_mod), fmt(nb_van), duree(tb_mod), duree(tb_van)))
        page["temps"].append(dict(phase=phase, mode=mode, minutes_mod=t_mod, minutes_vanilla=t_van, ressources_mod=somme_mod,
                                  ressources_vanilla=somme_van, plus=plus, batiments_mod=nb_mod, batiments_vanilla=nb_van,
                                  construction_mod=tb_mod, construction_vanilla=tb_van,
                                  lot={monde.nom(o): n for o, n in sorted(lot_mod.items(), key=lambda e: -e[1])}))
        palier_avant = palier

    # ------------------------------------------------------------ 5. Critères de tktoma
    w("\n## 5. Critères : chaque produit transformé à au moins 5 à 20 /min\n")
    w("Pour chaque produit transformé (fabriqué par une recette), débit maximal **seul** dès l'étape où il devient possible "
      "(meilleure foreuse standard). ✅ ≥ 20 /min · ⚠️ 5 à 20 · ❌ < 5. Le tableau liste les produits du mod et ceux sous 20 /min.\n")
    w("| Produit | Mod ? | Première étape | Max seul /min | Note | Limité par |")
    w("|---|---|---|---|---|---|")
    vus = set()
    criteres = []
    for phase, palier in PHASES:
        mode = meilleur_mode(monde, palier)
        pb = Probleme(monde, monde.recettes_dispo(palier), monde.ressources(palier, mode), palier)
        for o in objets_transformes(pb):
            if o in vus:
                continue
            sol = pb.resoudre({}, {o: 1.0})
            if not sol or sol[0] <= 1e-6:
                continue
            vus.add(o)
            v = sol[0]
            lim = [pb.nom_ressource(c) for c in pb.principales(pb.epuisees({o: v}), o)]
            note = "✅" if v >= 20 else ("⚠️" if v >= 5 else "❌")
            criteres.append(dict(id=o, nom=monde.nom(o), mod=o in monde.noms_mod, phase=phase, max=v, note=note, limites=lim))
    for c in sorted(criteres, key=lambda c: (not c["mod"], c["max"])):
        if c["mod"] or c["max"] < 20:
            w("| %s | %s | %s | %s | %s | %s |" % (c["nom"], "oui" if c["mod"] else "", c["phase"], fmt(c["max"]), c["note"], ", ".join(c["limites"])))
    w("\nRésultat : %d produits transformés ; %d ✅, %d ⚠️, %d ❌." % (len(criteres), sum(c["note"] == "✅" for c in criteres),
                                                                  sum(c["note"] == "⚠️" for c in criteres), sum(c["note"] == "❌" for c in criteres)))
    page["criteres"]["produits"] = criteres

    pos_5b = len(L)                                   # « apport des recettes » : calculé à la fin (après les chaînes)

    # ------------------------------------------------------------ 6. Overclock des machines
    phase_c, mode_c = args.chaines if args.chaines else ("Phase 4", meilleur_mode(monde, 9, False))
    r = resultats.get((phase_c, mode_c))
    if r:
        b = r["bilan"]
        total = sum(b["machines"].values())
        w("\n## 6. Overclock des machines de production (%s, %s)\n" % (phase_c, mode_c))
        w("Même production qu'en section 3, machines de production toutes à la même horloge (les extracteurs ne changent pas).\n")
        w("| Horloge | Machines | Électricité machines (MW) | Refroidissement difficile (°C) | Facile (°C) | ≈ radiateurs difficile (MW) | Éclats demandés |")
        w("|---|---|---|---|---|---|---|")
        base_mw = sum(MACHINE_MW.get(m, 30.0) * n * pb_h for m, n in b["machines"].items() for pb_h in [profil.machines]) / max(charge(profil.machines), 1e-9)
        for h in (1.0, 1.5, 2.0, 2.5, 3.0, 4.0):
            n = total * profil.machines / h
            froid_d = n * besoin_froid(h, True)
            w("| %d %% | %s | %s | %s | %s | %s (%s) | %s |" % (h * 100, fmt(math.ceil(n)), fmt(base_mw / profil.machines * h ** (EXPOSANT - 1)),
                                                              fmt(froid_d), fmt(n * besoin_froid(h, False)), fmt(math.ceil(froid_d / RADIATEUR_C)),
                                                              fmt(math.ceil(froid_d / RADIATEUR_C) * RADIATEUR_MW), fmt(n * eclats_pour(h))))

        # ------------------------------------------------------------ 7. Chaînes A → Z
        w("\n## 7. Chaînes de production de A à Z (%s, %s, au débit partagé)\n" % (phase_c, mode_c))
        pb = r["pb"]
        for p in sorted(finals, key=lambda q: (-finals[q], monde.nom(q))):
            debit = r["partage"].get(p, (0.0, []))[0]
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
                w("| %s | %s | %s | %s | %s | %s |" % (monde.libelle(rec), MACHINE_FR.get(rec.machine, rec.machine),
                                                     fmt(x / (rec.par_minute * (1 if rec.origine == "centrale" else pb.horloge))), fmt(x),
                                                     ", ".join("%s %s" % (fmt(n * x), monde.nom(o)) for o, n in rec.entrees.items() if o != SLOOP),
                                                     ", ".join("%s %s" % (fmt(n * x), monde.nom(o)) for o, n in rec.sorties.items())))
            w("\nRessources de base : " + ", ".join("%s %s" % (fmt(v), pb.nom_ressource(c)) for c, v in sorted(bruts.items(), key=lambda e: -e[1])) + ".")
            if surplus:
                w(" Sous-produits en trop : " + ", ".join("%s %s" % (fmt(v), monde.nom(o)) for o, v in surplus.items()) + ".")
            w("")

    # ------------------------------------------------------------ chaînes pour la page (meilleure foreuse de chaque étape)
    for phase, palier in PHASES:
        mode = meilleur_mode(monde, palier, False)
        r = resultats.get((phase, mode))
        if not r:
            continue
        scen = next(s for s in page["scenarios"] if s["phase"] == phase and s["mode"] == mode)
        for p in finals:
            debit = r["partage"].get(p, (0.0, []))[0]
            c = chaine(r["pb"], p, debit) if debit > 1e-9 else None
            if not c:
                continue
            etapes, bruts, surplus = c
            utilisees_profil.update(rec.nom.split("#")[0] for rec, _x in etapes)
            scen["chaines"][p] = dict(
                etapes=[dict(recette=monde.libelle(rec), machine=MACHINE_FR.get(rec.machine, rec.machine),
                             machines=x / (rec.par_minute * (1 if rec.origine == "centrale" else r["pb"].horloge)),
                             entrees=[[monde.nom(o), n * x] for o, n in rec.entrees.items() if o != SLOOP],
                             sorties=[[monde.nom(o), n * x] for o, n in rec.sorties.items()]) for rec, x in etapes],
                bruts=[[r["pb"].nom_ressource(c), v] for c, v in sorted(bruts.items(), key=lambda e: -e[1])],
                surplus=[[monde.nom(o), v] for o, v in surplus.items()])

    # ------------------------------------------------------------ 5 b. Apport de chaque recette du mod
    L5b = []
    w5 = L5b.append
    w5("\n### Recettes du mod : apportent-elles quelque chose ?\n")
    w5("Pour chaque recette du mod : débit maximal **seul** de ses produits avec et sans elle (étape où elle arrive, et phase 4). "
      "« Gain » = ce qu'elle ajoute à la capacité ; « choisie » = utilisée par un plan au plus économe de ce profil "
      "(partage, étapes, chaînes). Une recette sans gain ni choix est **inutile** pour ce profil.\n")
    w5("| Recette | Machine | Étape | Produit | Max avec | Max sans | Gain | Choisie | Verdict |")
    w5("|---|---|---|---|---|---|---|---|---|")
    cache = {}
    apports = []
    for r0 in sorted((r for r in monde.recettes.values() if r.origine == "mod"), key=lambda r: (r.palier or 99, monde.libelle(r))):
        if r0.palier is None or r0.nom == "PF_VaporisationAzote" or set(r0.sorties) & {"Glace", "GlaceCarbonique"}:
            continue                                  # recettes du refroidissement : hors calcul (radiateurs)
        meilleur_gain, ligne = -1.0, None
        for phase, palier in PHASES:
            if palier < r0.palier or (palier != 9 and palier != next(pl for ph, pl in PHASES if pl >= r0.palier)):
                continue
            mode = meilleur_mode(monde, palier, False)            # avec le module : sous-produits (laitier, boue rouge…)
            if palier not in cache:
                cache[palier] = (monde.recettes_dispo(palier), monde.ressources(palier, mode))
            recettes, ressources = cache[palier]
            if r0 not in recettes:
                continue
            avec = Probleme(monde, recettes, ressources, palier)
            sans = Probleme(monde, [x for x in recettes if x is not r0], ressources, palier)
            for o in r0.sorties:
                if o in ("Water", ELEC):
                    continue
                a = avec.resoudre({}, {o: 1.0})
                b_ = sans.resoudre({}, {o: 1.0})
                va, vb = (a[0] if a else 0.0), (b_[0] if b_ else 0.0)
                gain = (va - vb) / max(vb, 1e-9) if vb > 1e-9 else (float("inf") if va > 1e-9 else 0.0)
                if gain > meilleur_gain:
                    meilleur_gain, ligne = gain, (phase, o, va, vb)
        if ligne is None:
            continue
        phase, o, va, vb = ligne
        choisie = r0.nom in utilisees_profil
        verdict = "utile" if (meilleur_gain > 0.005 or choisie) else "**inutile**"
        apports.append(dict(recette=monde.libelle(r0), phase=phase, produit=monde.nom(o), avec=va, sans=vb,
                            gain=None if math.isinf(meilleur_gain) else meilleur_gain, choisie=choisie, verdict=verdict.strip("*")))
        w5("| %s | %s | %s | %s | %s | %s | %s | %s | %s |" % (
            monde.libelle(r0), MACHINE_FR.get(r0.machine, r0.machine), phase, monde.nom(o), fmt(va), fmt(vb),
            "seule source" if math.isinf(meilleur_gain) else "%+.0f %%" % (meilleur_gain * 100), "oui" if choisie else "non", verdict))
    page["criteres"]["recettes"] = apports
    L[pos_5b:pos_5b] = L5b

    # ------------------------------------------------------------ 8. Points à surveiller
    w("\n## 8. Points à surveiller\n")
    tri = donnees.mod["recettes"].get("PF_TriHelium")
    ep = donnees.mod["recettes"].get("PF_EpurationMethane")
    e_meth = donnees.mod["energie"]["Methane"]
    if tri and ep and "MethaneBrut" in tri.sorties:
        brut = 60.0 * tri.sorties["MethaneBrut"] / tri.entrees["GazHelium"]
        k = brut / ep.entrees["MethaneBrut"]
        meth = k * ep.sorties.get("Methane", 0.0)
        limites = {o: k * n for o, n in ep.entrees.items() if o != "MethaneBrut"}
        w("- Méthane du marais : 1 collecteur (15 MW) → 60 m³ de gaz riche en hélium → %s m³ de méthane brut (tri, 18 MW) → "
          "épuration avec %s → %s m³ de méthane ≈ %s MW dans un générateur à carburant. Plus d'énergie gratuite : "
          "≈ %s MW par unité de ressource limitée par minute (carburant du pétrole : ≈ 8)." % (
              fmt(brut), " + ".join("%s %s" % (fmt(n), monde.nom(o)) for o, n in limites.items()), fmt(meth),
              fmt(meth * e_meth / 60.0), fmt(meth * e_meth / 60.0 / max(sum(limites.values()), 1e-9))))
    else:
        w("- Méthane du marais : 1 collecteur (%s MW) → 60 m³ de gaz riche en hélium → 42 m³ de méthane (machine de tri, 18 MW) → "
          "≈ %s MW dans un générateur à carburant. **Énergie gratuite et sans limite** tant qu'on pose des collecteurs." % (
              fmt(15), fmt(42.0 * e_meth / 60.0)))
    w("- Oxygène : eau → eau lourde → électrolyse ; avec l'eau illimitée, l'oxygène (acier, carburants) l'est aussi.")
    w("- Logistique (distances, trains, drones) non comptée : un gisement unique (terres rares) est plus dur en jeu que dans l'outil.")
    w("- Le partage relève d'abord les produits les plus en retard : avec plus de ressources, un produit déjà bien servi peut baisser.")
    utilisees.update(utilisees_profil)
    return L, page, monde


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--saved", help="dossier des relevés (défaut : SatisfactoryModLoader-master/Saved)")
    ap.add_argument("--sortie", help="dossier des rapports (défaut : le dossier des relevés)")
    ap.add_argument("--poids", default=os.path.join(ICI, "pf_poids.txt"))
    ap.add_argument("--profils-fichier", default=os.path.join(ICI, "pf_profils.txt"))
    ap.add_argument("--profils", help="profils à calculer, séparés par des virgules (défaut : tous)")
    ap.add_argument("--eau", type=float, default=EAU_PAR_MINUTE, help="eau comptée en m³/min (défaut %d)" % EAU_PAR_MINUTE)
    ap.add_argument("--collecteurs", type=int, default=COLLECTEURS_PAR_GAZ, help="collecteurs comptés par gaz (défaut %d)" % COLLECTEURS_PAR_GAZ)
    ap.add_argument("--chaines", nargs=2, metavar=("PHASE", "MODE"), help='chaînes A→Z du rapport (défaut : "Phase 4" et la meilleure foreuse)')
    ap.add_argument("--rapide", action="store_true", help="partage seulement pour la meilleure foreuse de chaque phase")
    args = ap.parse_args()
    saved = args.saved or os.path.join(SML, "Saved")
    sortie = args.sortie or saved
    donnees = Donnees(args)
    profils = lire_profils(args.profils_fichier)
    choisis = args.profils.split(",") if args.profils else list(profils)
    pages, utilisees, monde = [], set(), None
    for nom in choisis:
        print("Profil %s" % nom, file=sys.stderr)
        lignes, page, monde = analyser(donnees, profils[nom], args, utilisees)
        chemin = os.path.join(sortie, "ProjetFusion_equilibrage_%s.md" % nom)
        with open(chemin, "w", encoding="utf-8") as f:
            f.write("\n".join(lignes) + "\n")
        pages.append(page)
        print("Rapport écrit : " + chemin, file=sys.stderr)
    # Recettes du mod jamais utilisées, tous profils confondus
    froid = {"Glace", "GlaceCarbonique"}                     # consommables des refroidisseurs (hors calcul)
    inutiles = sorted(monde.libelle(r) for r in monde.recettes.values() if r.origine == "mod" and r.nom not in utilisees
                      and not (set(r.sorties) & froid) and r.nom != "PF_VaporisationAzote")
    modifiees = sorted(n for n, *_ in monde.modifs if n not in utilisees)
    with open(os.path.join(sortie, "ProjetFusion_equilibrage_recettes.md"), "w", encoding="utf-8") as f:
        f.write("# Recettes du mod jamais choisies (profils : %s)\n\n" % ", ".join(choisis))
        f.write("Une recette « jamais choisie » n'apparaît dans aucun plan au plus économe (partage, étapes, chaînes) : "
                "une autre recette fait toujours mieux, ou son produit ne sert à rien.\n\n")
        f.write("".join("- %s\n" % n for n in inutiles) or "- aucune\n")
        f.write("\nHors calcul (servent au refroidissement, que l'outil compte en radiateurs) : glace, glace carbonique, "
                "vaporisation de l'azote.\n")
        if modifiees:
            f.write("\nRecettes du jeu modifiées par le mod et jamais choisies : " + ", ".join(modifiees) + "\n")
    def arrondir(v):
        if isinstance(v, float):
            return 0.0 if abs(v) < 1e-9 or math.isinf(v) or math.isnan(v) else float("%.4g" % v)
        if isinstance(v, dict):
            return {k: arrondir(x) for k, x in v.items()}
        if isinstance(v, (list, tuple)):
            return [arrondir(x) for x in v]
        return v
    texte = json.dumps(arrondir(dict(profils=pages, recettes_inutiles=inutiles)), ensure_ascii=False, separators=(",", ":"))
    with open(os.path.join(sortie, "ProjetFusion_equilibrage.json"), "w", encoding="utf-8") as f:
        f.write(texte)
    # Page interactive : modèle Outils/pf_equilibrage_page.html + les données (s'ouvre dans un navigateur, sans internet
    # à part les polices).
    modele = os.path.join(ICI, "pf_equilibrage_page.html")
    if os.path.exists(modele):
        with open(modele, encoding="utf-8") as f:
            page_html = f.read().replace("/*DONNEES*/", texte.replace("</", "<\\/"))
        with open(os.path.join(sortie, "ProjetFusion_equilibrage.html"), "w", encoding="utf-8") as f:
            f.write(page_html)
    print("Recettes jamais choisies : %d ; page : ProjetFusion_equilibrage.html" % len(inutiles), file=sys.stderr)


if __name__ == "__main__":
    main()
