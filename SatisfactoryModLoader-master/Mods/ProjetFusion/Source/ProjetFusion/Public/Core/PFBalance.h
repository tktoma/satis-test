#pragma once

#include "CoreMinimal.h"

DECLARE_LOG_CATEGORY_EXTERN(LogProjetFusion, Log, All);

/**
 * Toutes les valeurs d'équilibrage du mod, au même endroit.
 * Modifie ces chiffres pour rééquilibrer sans toucher à la logique.
 */
namespace PFBalance
{
	/** Version distribuée aux joueurs : passer à true coupe les commandes de test par défaut (réglage « Commandes de test » de la partie). */
	constexpr bool bPublicVersion = false;

	// ---------------------------------------------------------------- Chaleur
	/** Température ambiante (°C). */
	constexpr float AmbientTemp = 25.f;
	/**
	 * °C ajoutés par unité de charge thermique (charge = consommation / consommation de base ≈ vitesse^1,32).
	 * Facile (2026-12-10, tktoma) : seule la partie au-dessus de 100 % chauffe → 40 × (charge − 1).
	 * Difficile (« réaliste ») : toute la charge chauffe, même sans éclat de puissance → 40 × charge.
	 */
	constexpr float HeatPerLoad_Easy = 40.f;
	constexpr float HeatPerLoad_Realistic = 40.f;
	/** Extrême (2026-12-24, demande de tktoma) : comme « difficile », moitié plus chaud. À 100 % : 85 °C, donc pas de froid obligatoire
	 *  avant le palier 3 ; sans froid, on ne dépasse pas 118 % (difficile : 161 %, facile : 222 %). */
	constexpr float HeatPerLoad_Extreme = 60.f;
	/** Centrales : l'eau que le générateur au charbon ou nucléaire boit déjà dans le jeu emporte cette part de sa chaleur. */
	constexpr float GeneratorWaterRelief = 0.5f;
	/** Centrale nucléaire : deux fois plus de chaleur au départ (donc comme une machine normale une fois son eau comptée). */
	constexpr float NuclearHeatFactor = 2.f;
	/**
	 * Inertie thermique des machines : constante de temps (secondes) pour un petit écart.
	 * Plus l'écart avec la cible est grand, plus ça va vite : Tau = ThermalTimeConstant / (1 + écart / ThermalGapScale).
	 * Ex. : écart 5 °C -> ~7 s ; écart 60 °C -> ~2,5 s.
	 */
	constexpr float ThermalTimeConstant = 8.f;
	constexpr float ThermalGapScale = 25.f;
	/** Au-dessus : le rendement baisse progressivement (la machine garde sa vitesse et consomme tout). */
	constexpr float PenaltyStartTemp = 100.f;
	/** À ce seuil : arrêt de sécurité. */
	constexpr float ShutdownTemp = 150.f;
	/** Redémarrage automatique une fois redescendu sous ce seuil. */
	constexpr float RestartTemp = 110.f;
	/**
	 * Rendement juste avant l'arrêt (0,1 = 10 %). Entre PenaltyStartTemp et ShutdownTemp, la machine tourne à la vitesse
	 * réglée et consomme tous ses ingrédients, mais seule cette part de sa production sort (2026-12-10, tktoma :
	 * « plus punitif », 100 % → 10 %). Ex. : 2 fer → 2 tiges ; à 125 °C (rendement 55 %) : 2 fer → 1,1 tige.
	 */
	constexpr float MinSpeedBeforeShutdown = 0.1f;
	/** Fréquence de mise à jour de la chaleur et des réseaux thermiques (secondes). */
	constexpr float HeatUpdateInterval = 0.5f;

	// ---------------------------------------------------------- Refroidissement
	/** Thermostat (2026-12-24, tktoma) : radiateurs et refroidisseurs ne donnent que le froid qui garde les machines sous cette
	 *  température (20 °C sous la perte de rendement), plus ce que les réservoirs peuvent stocker. Une centrale à fusion prend tout. */
	constexpr float ThermostatTarget = 80.f;
	/** Électricité gardée par un appareil au repos (part de sa consommation). Son fluide, lui, ne coule plus du tout. */
	constexpr float ThermostatIdlePower = 0.1f;
	/** Radiateur : °C retirés à 100 % de réglage (partagés entre les machines de son réseau thermique). */
	constexpr float RadiatorCooling = 30.f;
	/** Consommation (MW à 100 %). Imposées par le code, quelle que soit la valeur du Blueprint.
	 *  Radiateur : simple mais gourmand (2 °C/MW) ; refroidisseur à l'eau + tour : 20 MW pour 40 °C. */
	constexpr float RadiatorPowerMW = 15.f;
	constexpr float FluidCoolerPowerMW = 10.f;
	/** Ventilateur du radiateur (2026-12-14) : degrés par seconde à 100 % (×0 à ×2,5 selon le curseur), à l'arrêt sans courant.
	 *  Montée et descente progressives : fraction de l'écart rattrapée par seconde. */
	constexpr float RadiatorFanDegPerSec = 360.f;
	constexpr float RadiatorFanSpinUp = 0.8f;
	constexpr float RadiatorFanSpinDown = 0.35f;
	/** Refroidisseur à fluide : la capacité dépend du fluide (voir les valeurs ci-dessous). */
	constexpr float Cooling_Water = 40.f;
	constexpr float Cooling_Ice = 70.f;
	constexpr float Cooling_DryIce = 90.f;
	constexpr float Cooling_HeavyWater = 110.f;
	constexpr float Cooling_Ammonia = 140.f;        // 2026-12-22 : boucle presque fermée (2 % de perte), moins froide que l'azote liquide
	constexpr float Cooling_LiquidNitrogen = 160.f;
	/** Matière photonique excitée du convertisseur (palier « Hautes énergies », 2026-12-11). */
	constexpr float Cooling_Photonique = 250.f;

	/** Turbine à vapeur : MW produits à 100 %. */
	constexpr float SteamTurbinePowerMW = 30.f;

	// ---------------------------------------------------------- Power Shards
	/**
	 * Après « Thermodynamique avancée », chacun des 3 emplacements d'overclock accepte ce nombre de shards.
	 * 3 emplacements × 2 = 6 shards à +50 % = 400 % max.
	 */
	constexpr int32 UpgradedShardsPerSlot = 2;

	// ----------------------------------------------------- Module de foreuse
	/** Sous-produit = production de base × Ratio × overclock^Exposant. */
	constexpr float ByproductRatio = 0.10f;
	constexpr float ByproductExponent = 1.44f;
	/** Rayon de recherche de la foreuse Mk3 à laquelle le module se rattache (cm). */
	constexpr float DrillModuleLinkRadius = 1500.f;
	/** Consommation ajoutée à la foreuse par module rattaché (le module n'a pas de prise électrique). */
	constexpr float DrillModulePowerMW = 10.f;
	/** Accroche du module sur la foreuse Mk3 : côté (-1 = gauche/-Y, +1 = droite/+Y), demi-largeur du module (cm), décalage (cm, repère de la foreuse). */
	constexpr float DrillModuleAttachSide = -1.f;
	inline const FVector DrillModuleAttachOffset(0.f, 0.f, 0.f);
	/** 17/12 (tktoma : jour entre le module et la foreuse) : face -Y du corps, mesurée sur les maillages du jeu sous 5,6 m
	 *  (foreuses Mk1-Mk3 et foreuse laser : -481 ; pompe à pétrole et extracteur laser : -607), et demi-profondeur du module
	 *  (son caisson fait ±250, sa dalle ±280 : la dalle passe 25 cm sous le bord de la foreuse, le caisson est à 5 cm). */
	constexpr float DrillModuleMinerFaceY = -481.f;
	constexpr float DrillModulePumpFaceY = -607.f;
	constexpr float DrillModuleBackHalf = 255.f;
	/** Au-delà de cette part du stock de la foreuse, le surplus part par le module. */
	constexpr float DrillOverflowThreshold = 0.75f;

	// ------------------------------------------------------- Sites de collecte
	/** Rayon autour d'un pilier de gaz toxique ou d'une source d'hélium (cm). */
	constexpr float GasSiteRadius = 3000.f;
	/** Demi-épaisseur des boîtes de collision des câbles thermiques (cm) : un peu plus large que le câble Mk3 (r 11,5) pour viser facilement. */
	constexpr float CableCollisionHalfSize = 16.f;
	/**
	 * Région du jeu riche en hélium (idée de tktoma, 2026-12-10) : un collecteur posé n'importe où dedans collecte le gaz
	 * hélium. Reconnue par ce mot dans le nom de la région de la carte (volumes AFGVolumeMapArea ; voir /pf_zone).
	 */
	inline const TCHAR* HeliumAreaKeyword = TEXT("Swamp");
	/** Portée du scanner d'objets pour la zone d'hélium (cm) : toute la carte (~10 km), la barre se remplit en approchant. */
	constexpr float HeliumScanRange = 1000000.f;


	// ----------------------------------------------------------------- Fusion
	/** Option C (2026-12-09) : machine de fin de partie exigeante mais très rentable (3 centrales nucléaires). */
	constexpr float FusionPowerMW = 7500.f;
	/** Durée d'allumage du plasma (secondes). */
	constexpr float FusionIgnitionTime = 60.f;
	/** Consommation pendant l'allumage (MW). */
	constexpr float FusionIgnitionPowerMW = 1500.f;
	/** Hélium consommé à pleine puissance (m³/min), pour refroidir les aimants. */
	constexpr float FusionHeliumPerMinute = 20.f; // 2026-12-11 : 30 → 20 (fusion meilleure, tktoma)
	/** Énergie d'une pastille (MJ) : 900 000 MJ à 7 500 MW = 1 pastille toutes les 2 minutes (2026-12-11 : 450 000 → 900 000). */
	constexpr float FusionPelletEnergyMJ = 900000.f;
	/** Pastille D-³He (2026-12-24, tktoma) : 2 fois plus d'énergie, donc 1 pastille toutes les 4 minutes, et aimants usés 2 fois moins vite. */
	constexpr float FusionDHe3EnergyMJ = 1800000.f;
	constexpr float FusionDHe3WearFactor = 0.5f;
	/**
	 * Nucléaire classique un peu affaibli (2026-12-11, tktoma : « nerf un peu tout en le gardant fort ») :
	 * énergie de la barre d'uranium du jeu × ce facteur (750 000 → 600 000 MJ, la barre dure 4 min au lieu de 5).
	 */
	constexpr float UraniumRodEnergyFactor = 0.8f;
	/**
	 * Chaleur des aimants (°C, difficulté « réaliste » ; « facile » = × 25/40) tant que le plasma est allumé ou
	 * en allumage. Cryogénie par le réseau thermique : il faut au moins Chaleur - 75 °C de refroidissement libre
	 * pour lancer l'allumage (réaliste : 325 °C = 3 refroidisseurs à azote liquide ; facile : 175 °C = 2).
	 * Au-dessus de 150 °C : extinction brutale (« quench ») et un aimant détruit.
	 */
	constexpr float FusionHeat = 400.f;
	/** Durée de vie d'un aimant supraconducteur en marche (minutes) : 1 aimant toutes les 10 min. */
	constexpr float FusionMagnetLifeMinutes = 10.f;
	/** Aimants en réserve dans la centrale (pris sur les tapis). */
	constexpr int32 FusionMagnetStock = 5;
	/** Entre 100 et 150 °C, les aimants s'usent jusqu'à ce facteur plus vite. */
	constexpr float FusionOverheatWearFactor = 3.f;
	/** Aimants détruits par un quench (surchauffe plasma allumé). */
	constexpr int32 FusionQuenchMagnetLoss = 1;

	// ---------------------------------------------------------- Cheminée
	/** Débit maximal de dégazage (m³/min). */
	constexpr float GasVentFlowPerMinute = 600.f;

	// --------------------------------------------------------- Câbles thermiques
	/** Débit maximal de chaque niveau de câble (°C de refroidissement transportés). */
	constexpr float CableCapacityMk1 = 100.f;
	constexpr float CableCapacityMk2 = 250.f;
	constexpr float CableCapacityMk3 = 600.f;
	// ------------------------------------------------------------- Tuyau Mk3
	/**
	 * Débit maximal du tuyau Mk3 du mod (m³/min ; jeu : Mk1 300, Mk2 600). Imposé par le code sur le Blueprint.
	 * Pour les extracteurs de pétrole à 400 % (6 Power Shards) : nœud pur 120 x 2 x 4 = 960 m³/min.
	 * Pompes, vannes et jonctions du jeu suivent le débit des tuyaux branchés : pas besoin de pompe Mk3.
	 */
	constexpr float PipeMk3FlowPerMinute = 1200.f;

	/** Convoyeur magnétique (2026-12-21) : un joueur qui monte dessus prend MagBeltDamage points de dégâts et est projeté
	 *  sur le côté (MagBeltPushSide cm/s) et vers le haut (MagBeltPushUp cm/s), au plus une fois toutes les
	 *  MagBeltHitInterval s. « Dessus » : à moins de MagBeltHalfWidth cm de l'axe du tapis. Arcs électriques visibles à
	 *  moins de MagBeltArcRange cm (MagBeltArcs à la fois, déplacés toutes les MagBeltArcPeriod s). */
	constexpr float MagBeltDamage = 20.f;
	constexpr double MagBeltHitInterval = 0.8;
	constexpr float MagBeltPushSide = 900.f;
	constexpr float MagBeltPushUp = 550.f;
	constexpr float MagBeltHalfWidth = 75.f;
	constexpr float MagBeltArcRange = 2500.f;
	constexpr int32 MagBeltArcs = 8;
	constexpr float MagBeltArcPeriod = 0.15f;

	/** Inertie de la charge des câbles (secondes), plus rapide quand l'écart est grand. */
	constexpr float CableTimeConstant = 3.f;
	constexpr float CableGapScale = 0.5f;
	/** Un câble en surcharge se rebranche quand sa charge redescend à ce niveau (0,5 = 50 %). */
	constexpr float CableReconnectCharge = 0.5f;
	/** Deux bouts de câble à moins de cette distance (cm), sur un même support, sont reliés. */
	constexpr float CableEndMergeDistance = 50.f;
	/** Hauteur du port ajouté sur le côté des machines du jeu (cm au-dessus du bas de la machine). */
	constexpr float AutoPortHeight = 150.f;

	// ---------------------------------------------------------- Train Mk2 (décidé le 2026-12-11, fait le 23/12)
	/** Vitesse de la locomotive Mk2 : le double du jeu (120 km/h). Les wagons du jeu l'acceptent aussi. */
	constexpr float TrainMk2MaxSpeedKmH = 240.f;
	constexpr int32 WagonMk2Slots = 64;                // 2026-12-24 (tktoma) : deux fois le wagon du jeu (32)
	constexpr int32 WagonMk2FluidMultiplier = 24;      // par cuve, en piles de 50 m³ : 4 cuves de 1 200 m³ (jeu : une seule de 2 400 m³)
	constexpr float WagonMk2MaxPayloadKg = 140000.f;   // 2026-12-25 (tktoma) : 30 t à vide + 140 t = 170 t plein (jeu : 30 + 70 = 100 t)
	constexpr int32 PlatformMk2Slots = 96;             // stock du quai de fret Mk2 (jeu : 48) : un wagon Mk2 plein (64) doit y tenir
	constexpr int32 PlatformMk2FluidMultiplier = 32;   // par cuve : 4 cuves de 1 600 m³ (jeu : une seule de 3 200 m³)
	constexpr float TrainMk2SpeedFactor = 2.f;      // courbes de traction et de frein étirées d'autant
	constexpr float TrainMk2TractionFactor = 2.f;
	constexpr float TrainMk2BrakeFactor = 2.5f;     // il faut s'arrêter depuis une vitesse double
	constexpr float TrainMk2IdleMW = 60.f;          // jeu : 25
	constexpr float TrainMk2MaxMW = 250.f;          // jeu : 110
	/** Gare Mk2 : ses quais chargent et déchargent tant de fois plus vite (13,5 s au lieu de 27 s). */
	constexpr float StationMk2LoadSpeed = 2.f;

	// ---------------------------------------------------------- Consommation électrique
	/**
	 * Consommation (MW à 100 %) de chaque bâtiment du mod, imposée par le code au chargement
	 * (la valeur du Blueprint est ignorée). Nom = AssetName du bâtiment (Build_<Nom>).
	 * Renvoie -1 pour un bâtiment sans consommation imposée (générateurs, supports, câbles...).
	 */
	inline float GetBuildingPowerMW(const FString& AssetName)
	{
		static const TMap<FString, float> Table = {
			{ TEXT("Radiateur"), RadiatorPowerMW },
			{ TEXT("Refroidisseur"), FluidCoolerPowerMW },
			{ TEXT("TourRefroidissement"), 10.f },
			{ TEXT("TurbineVapeur"), 0.f },        // produit de l'électricité (SteamTurbinePowerMW)
			{ TEXT("CollecteurGaz"), 15.f },
			{ TEXT("MachineTri"), 30.f },
			{ TEXT("Electrolyseur"), 40.f },
			{ TEXT("ModuleForeuse"), 0.f },     // ses 10 MW passent par la foreuse (DrillModulePowerMW)
			{ TEXT("ChambreIrradiation"), 50.f },
			{ TEXT("Cheminee"), 5.f },          // s'arrête sans électricité
			{ TEXT("PiegeMagnetique"), 500.f },  // permanent ; coupure avec de l'antimatière = explosion
			{ TEXT("GareMk2"), 100.f },          // gare et quais du jeu : 50 MW
			{ TEXT("QuaiFretMk2"), 100.f },
			{ TEXT("QuaiFluideMk2"), 100.f },
			{ TEXT("ModuleForeuseMk2"), 0.f },  // leur électricité passe par la foreuse
			{ TEXT("ModuleForeuseMk3"), 0.f },
			{ TEXT("ModuleExtracteurMk1"), 0.f },
			{ TEXT("ModuleExtracteurMk2"), 0.f },
		};
		const float* Found = Table.Find(AssetName);
		return Found ? *Found : -1.f;
	}

	// ---------------------------------------------------------- Cases de fluide
	/**
	 * Taille des cases de fluide de chaque bâtiment du mod, imposée par le code au chargement comme la
	 * consommation (la valeur du Blueprint est ignorée) : multiplicateur de 50 m³ (1 = 50 m³, 2 = 100 m³).
	 * Règle des recettes : quantité par cycle <= taille de la case (sinon la machine ne démarre jamais),
	 * idéalement <= moitié (2 cycles de réserve). Vérifié au démarrage, voir le log « Recettes du mod ».
	 * Renvoie -1 pour garder la valeur du Blueprint.
	 */
	inline int32 GetBuildingFluidMultiplier(const FString& AssetName)
	{
		static const TMap<FString, int32> Table = {
			{ TEXT("Refroidisseur"), 1 },
			{ TEXT("TourRefroidissement"), 1 },
			{ TEXT("TurbineVapeur"), 1 },
			{ TEXT("CollecteurGaz"), 1 },
			{ TEXT("MachineTri"), 2 },          // 40 m³ d'eau par cycle pour l'eau lourde
			{ TEXT("Electrolyseur"), 1 },
			{ TEXT("Cheminee"), 1 },
			{ TEXT("ModuleForeuse"), 1 },
			{ TEXT("ModuleForeuseMk2"), 1 },
			{ TEXT("ModuleForeuseMk3"), 1 },
			{ TEXT("CatapulteOrbitale"), 12 },  // 300 m³ d'hélium-3 par mission
			{ TEXT("ChambreIrradiation"), 1 },
		};
		const int32* Found = Table.Find(AssetName);
		return Found ? *Found : -1;
	}

	// ---------------------------------------------------------- Énergie et radioactivité des objets
	/**
	 * Énergie des carburants du mod (MJ par m³ ; le jeu stocke l'énergie par unité, 1 m³ = 1000 unités).
	 * Repères du jeu : carburant 750, turbocarburant 2 000, carburant de fusée 3 600.
	 */
	constexpr float MethaneEnergyMJPerM3 = 600.f;
	constexpr float CarburantOxygeneEnergyMJPerM3 = 1000.f;
	/**
	 * Radioactivité (2026-12-10, point 6 accepté par tktoma). Repères du jeu : minerai d'uranium 15,
	 * cellule d'uranium 0,5, uranium non fissile 0,75, déchets d'uranium 10, déchets de plutonium 200.
	 */
	constexpr float Radio_UraniumEnrichi = 20.f;
	constexpr float Radio_Thorium = 5.f;
	constexpr float Radio_CelluleThorium = 1.5f;
	constexpr float Radio_BidonTritium = 30.f;
	/** Vitrifié : 5 fois moins que les déchets d'uranium qu'il contient. */
	constexpr float Radio_VerreNucleaire = 4.f;
	/** Déchets irradiés par la chambre (2026-12-11) : plus actifs que les déchets d'uranium (10). */
	constexpr float Radio_DechetsIrradies = 30.f;
	/** Part des radiations d'un fluide qui traverse la paroi d'un tuyau ou d'un réservoir (2026-12-25) : un tuyau de tritium plein vaut un tapis de minerai d'uranium bien chargé. */
	constexpr float PipeRadiationShare = 0.1f;
	/** Un tuyau qui contient du fluide radioactif rayonne au moins comme s'il était rempli à cette part. */
	constexpr float PipeRadiationMinFill = 0.5f;
	/** En dessous, un tuyau ou un réservoir radioactif peut être démonté : un réseau ne se vide jamais tout à fait. m³ et part de la contenance. */
	constexpr float RadioactiveResidueM3 = 1.f;
	constexpr float RadioactiveResidueShare = 0.05f;
	/** Trou noir nu (2026-12-11 soir) : bien plus que les déchets de plutonium (200). */
	constexpr float Radio_TrouNoir = 500.f;

	// ---------------------------------------------------------- Palier « Hautes énergies » (2026-12-11 soir)
	/** Batterie photonique : énergie (MJ), 4 fois la batterie du jeu (6 000). */
	constexpr float BatteriePhotoniqueMJ = 24000.f;

	// Équipements du joueur sur batterie (2026-12-24, choix de tktoma du 11/12) : batterie du jeu 6 000 MJ, photonique 24 000 MJ.
	constexpr float HoverBatteryMW = 100.f;            // hover du jeu hors réseau : 1 min par batterie, 4 min par photonique
	constexpr float HoverMk2MW = 200.f;                // hover Mk2, sur le réseau comme sur batterie : 30 s / 2 min
	constexpr float HoverMk2Speed = 1640.f;            // cm/s : 59 km/h (jeu 820), sprint x1,9 = 112 km/h
	constexpr float HoverMk2Acceleration = 2.f;        // fois l'accélération du hover du jeu : même temps pour atteindre la vitesse
	constexpr float JetPackOxyFuelWorth = 1.35f;       // bidon de carburant oxygéné par rapport à un bidon de carburant
	constexpr float ShieldMax = 200.f;                 // points de dégâts absorbés (un pionnier en a 100)
	constexpr float ShieldRechargeDelay = 5.f;         // s sans coup avant la recharge
	constexpr float ShieldRechargeRate = 25.f;         // points par seconde
	constexpr float ShieldMJPerPoint = 100.f;          // 60 points par batterie, 240 par photonique
	// Assaut d'une créature au corps à corps (25/12, tktoma) : arrêté net tant qu'il reste du champ, et la bête est repoussée si elle vit encore.
	constexpr float ShieldPushReach = 900.f;           // cm : au-delà, c'est un tir, pas un assaut
	constexpr float ShieldPushSpeed = 1100.f;          // cm/s, réduite de moitié pour les plus grosses
	constexpr float ShieldPushStun = 1.2f;             // s
	constexpr float ShieldRadiationShare = 1.f;        // part des radiations arrêtée par le champ, tant que la batterie tient (0,5 jusqu'au 25/12)
	// Coût continu, selon la jauge de radiations du jeu (25/12, tktoma) : de 20 MW au bord de la zone à 600 MW jauge pleine. Le jeu y fait
	// 0,2 à 20 points de dégâts par seconde ; une batterie (6 000 MJ) tient 10 s jauge pleine, une photonique (24 000 MJ) 40 s.
	constexpr float ShieldRadiationMinMW = 20.f;
	constexpr float ShieldRadiationMaxMW = 600.f;
	// Vitesses et turbo des véhicules (25/12, tktoma : « 25 % de la vitesse max » par vitesse, turbo de 3 s qui se recharge en 3 s).
	constexpr int32 VehicleGears = 4;                  // une par recherche
	constexpr float VehicleGearShare = 0.25f;          // part de la vitesse max du véhicule ajoutée par vitesse
	constexpr float VehicleTurboShare = 0.5f;          // ajoutée par le turbo, par-dessus la vitesse engagée
	constexpr float VehicleTurboPush = 1200.f;         // cm/s² : poussée des propulseurs, roues au sol
	constexpr float VehicleTurboSeconds = 3.f;         // jauge pleine
	constexpr float VehicleTurboRecharge = 3.f;        // s de vide à plein
	constexpr float VehicleTurboMinimum = 0.1f;        // part de la jauge qu'il faut pour repartir
	constexpr float VehicleTurboMW = 800.f;            // 3 s = 2 400 MJ : 10 turbos pleins par batterie photonique
	constexpr float LaserPistolDPS = 50.f;             // fusil du jeu, cartouches standard : 25
	constexpr float LaserPistolMJPerSecond = 500.f;    // 12 s par batterie, 48 s par photonique
	constexpr float LaserPistolRange = 15000.f;        // cm
	constexpr float LaserPistolHitInterval = 0.1f;     // s entre deux coups comptés
	// Pistolet laser comme outil (24/12, tktoma) : de près, il fauche les plantes, abat les arbres et casse les rochers.
	constexpr float LaserToolRange = 1500.f;           // cm
	constexpr float LaserToolPlantRadius = 130.f;      // cm autour du rayon
	constexpr float LaserToolTreeSeconds = 0.8f;       // rayon tenu sur un arbre
	constexpr float LaserToolRockSeconds = 1.5f;       // rayon tenu sur un rocher
	constexpr float LaserToolMineSeconds = 0.4f;       // rayon tenu sur un gisement, pour une prise (pioche du jeu : 1,2 s)
	/** Accumulateur : charge de neutrons à puissance fixe ; trou noir de Min à Min + Plage MW au fil du cycle. */
	/** Fenêtre d'ADA des messages du mod : durée d'affichage d'une ligne (s), selon sa longueur. */
	constexpr float CodexMinLineSeconds = 4.f;
	constexpr float CodexMaxLineSeconds = 12.f;
	/** Fenêtre d'ADA (17/12, tktoma : elle restait affichée) : fermée par le mod quand le dernier sous-titre est passé, + cette marge (s). */
	constexpr float CodexCloseMargin = 4.f;

	constexpr float AccuChargeNeutronsMW = 2000.f;
	constexpr float AccuTrouNoirMinMW = 5000.f;
	constexpr float AccuTrouNoirPlageMW = 15000.f;
	/** Matière exotique dans l'accélérateur : de Min à Min + Plage MW. */
	constexpr float ExotiqueMinMW = 1000.f;
	constexpr float ExotiquePlageMW = 1000.f;
	/** Trou noir nu : un joueur à moins de BlackHoleRadius cm (ou qui en porte un) est aspiré et téléporté. */
	constexpr float BlackHoleRadius = 500.f;
	/** Bâtiments (conteneur, machine) : pris en compte si leur pivot est à moins de BlackHoleRadius + cette marge (demi-taille, cm).
	 *  17/12 : les bâtiments du jeu n'ont pas de collision à eux (instances), le test de recouvrement ne les trouvait pas. */
	constexpr float BlackHoleBuildingReach = 400.f;
	constexpr float BlackHoleTickSeconds = 1.f;
	/** Pas de nouvelle téléportation pendant N secondes après la précédente. */
	constexpr float BlackHoleCooldown = 10.f;
	/** Probabilité d'être recraché HORS de la carte (chute sans fin : mort, inventaire perdu). tktoma : 10 à 20 %. */
	constexpr float BlackHoleOutsideChance = 0.15f;

	// ---- Nobélisques (2026-12-24)
	/** Trou noir : ouvert NobeliskHoleSeconds, aspire puis téléporte tout ce qui vit à moins de NobeliskHoleRadius cm. */
	constexpr float NobeliskHoleRadius = 1500.f;
	constexpr float NobeliskHoleSeconds = 1.6f;
	/** Créatures : recrachées entre ces deux distances (cm), sur le sol. Les joueurs suivent la règle du trou noir nu (toute la carte). */
	constexpr float NobeliskThrowMin = 15000.f;
	constexpr float NobeliskThrowMax = 40000.f;
	/** Neutrons : onde de NobeliskNeutronRadius cm (bombe atomique du jeu : 2 500), mortelle pour les créatures ; joueur : dégâts au centre. */
	constexpr float NobeliskNeutronRadius = 6000.f;
	constexpr float NobeliskWaveSeconds = 1.1f;
	constexpr float NobeliskNeutronDamage = 10000.f;
	constexpr float NobeliskNeutronPlayerDamage = 80.f;
	/** Radiations : même force que les retombées de la bombe atomique du jeu (10 000), mais 3 minutes au lieu de 30 secondes. */
	constexpr float NobeliskFalloutSeconds = 180.f;
	constexpr float NobeliskFalloutDecay = 10000.f;

	// ---------------------------------------------------------- Paliers 10 et 11 (2026-12-12)
	/** Plasma quark-gluon et neutronium dans l'accumulateur (puissance fixe, MW). */
	constexpr float AccuPlasmaQGMW = 10000.f;
	constexpr float AccuNeutroniumMW = 8000.f;
	/** Accélérateur : de Min à Min + Plage MW. */
	constexpr float MonopoleMinMW = 4000.f;
	constexpr float MonopolePlageMW = 4000.f;
	constexpr float EtrangeMinMW = 3000.f;
	constexpr float EtrangePlageMW = 3000.f;

	// ---------------------------------------------------------- Bâtiments des paliers 10 et 11 (2026-12-12)
	/** Foreuse et extracteur laser : débit à 100 % = nombre de sorties × débit d'une sortie (tapis Mk6, tuyau Mk3). */
	constexpr float LaserBeltRate = 1200.f;
	constexpr float LaserPipeRate = 1200.f;
	/** Sorties avec le plus gros module (la sienne comprise) : foreuse + module Mk3, extracteur + module Mk2. Bout du curseur : 4 800 /min et 3 600 m³/min. */
	constexpr int32 LaserDrillMaxOutputs = 4;
	constexpr int32 LaserPumpMaxOutputs = 3;
	/** Débit « charge 1 » sur un gisement normal (×0,5 impur, ×2 pur) : objets/min et m³/min. */
	constexpr float LaserDrillRefRate = 480.f;
	constexpr float LaserPumpRefRate = 240.f;
	/** Électricité : LaserBaseMW × charge^LaserPowerExponent (charge = débit / débit de référence du gisement). */
	constexpr float LaserBaseMW = 25.f;
	constexpr float LaserPowerExponent = 2.5f;
	/** Électricité ajoutée par module à la foreuse (le module Mk1 garde DrillModulePowerMW). */
	constexpr float DrillModuleMk2PowerMW = 100.f;
	constexpr float DrillModuleMk3PowerMW = 250.f;
	constexpr float ExtractorModuleMk1PowerMW = 100.f;
	constexpr float ExtractorModuleMk2PowerMW = 250.f;
	/** Réserve de fluide d'un module d'extracteur (m³). */
	constexpr float ExtractorModuleBufferM3 = 400.f;
	/** Piège magnétique : capacité (antimatières). */
	constexpr int32 MagneticTrapCapacity = 50;
	/** Remarque d'ADA quand un accumulateur est réglé sur l'antimatière sans piège : pas plus souvent que ça (s). */
	constexpr float TrapJokeCooldown = 60.f;
	/** Secondes sans courant tolérées avant l'explosion (évite un faux départ au chargement). */
	constexpr float MagneticTrapGraceSeconds = 2.f;
	/** Piège = module de l'accumulateur (2026-12-16, tktoma) : place du piège dans le repère de l'accumulateur (cm, yaw en degrés).
	 *  Nez du piège (-X local) vers la face -Y de l'accumulateur, décalé de 5,45 m pour laisser libre la prise de l'accumulateur.
	 *  16/12 14:11 (tktoma : « qu'il ne dépasse pas de l'accumulateur, qu'il rentre dans son côté ») : piège de 6,5 m de large
	 *  (x 63..783, dans la largeur de l'accumulateur, sa prise à x 0 libre), paroi du piège contre celle de l'accumulateur
	 *  (y -750) ; clearance du piège à -295 en X local → elle s'arrête à y -805, celle de l'accumulateur à -800.
	 *  La liaison (maillage SM_PiegeMagnetique_Liaison) est dessinée pour cette place. */
	inline const FVector TrapAttachOffset(423.f, -1100.f, 0.f);
	constexpr float TrapAttachYaw = -90.f;
	/** Écart toléré entre le piège et sa place pour le rattacher à un accumulateur (cm). */
	constexpr float TrapLinkTolerance = 50.f;
	/** Contrôle de l'antimatière (conteneurs, répartiteurs, inventaires, tapis non magnétiques) toutes les N secondes. */
	constexpr float AntimatterScanInterval = 2.f;
	/** Après une explosion, pas d'autre explosion pendant N secondes (temps de réapparaître et de réparer). */
	constexpr float AntimatterExplosionCooldown = 60.f;
	/** Antimatière : électricité variable dans l'accumulateur. */
	constexpr float AntimatiereMinMW = 5000.f;
	constexpr float AntimatierePlageMW = 15000.f;
	/** Catapulte orbitale : monte de Min à Min + Plage MW jusqu'au tir, puis retombe à Min (APFOrbitalCatapult::AimPowerCurve). */
	constexpr float CatapultMinMW = 2000.f;
	constexpr float CatapultPlageMW = 28000.f;
	/** Capsule orbitale : retombe à cette distance (cm) d'un gisement tiré au hasard. */
	constexpr float CapsuleLandingOffsetMin = 3000.f;
	constexpr float CapsuleLandingOffsetMax = 8000.f;
	/** 25/12 (tktoma) : jamais à moins de 100 m du tir, et seulement après ce temps passé en orbite (s). */
	constexpr float CapsuleMinDistance = 10000.f;
	constexpr float CapsuleFlightSeconds = 600.f;

	// ---------------------------------------------------------- Phase 6 « L'Arche » (prototype, 2026-12-11)
	/** Dernier palier ouvert par la phase de l'Arche (paliers 10 et 11 du mod). */
	constexpr int32 ArcheLastTier = 11;
	/** Coût de la phase (pièces à livrer par l'ascenseur spatial). */
	constexpr int32 ArcheCoque = 250;   // 400 jusqu'au 24/12 (tktoma : moins de coques)
	constexpr int32 ArchePropulseur = 100;
	constexpr int32 ArcheMoteur = 50;
	constexpr int32 ArcheCoeur = 50;

	// ---------------------------------------------------------- Recherches du M.A.M. « thermique » (2026-12-11)
	/** Dissipation I à IV : chaleur produite en moins par niveau (4 niveaux → -20 %). */
	constexpr float ResearchHeatReductionStep = 0.05f;
	/** Seuil thermique I à IV : part de charge qui ne chauffe pas, par niveau (4 niveaux → 20 %). */
	constexpr float ResearchLoadThresholdStep = 0.05f;
	/** Machine amplifiée par un Somersloop : chaleur × ce facteur. */
	constexpr float SomersloopHeatFactor = 1.5f;

	// ------------------------------------------------- Réservoir de froid et alerte (2026-12-11)
	/** Réservoir de froid : réserve en °C·s (60 °C pendant 5 minutes). */
	constexpr float ColdReservoirCapacity = 18000.f;
	/** Réservoir de froid : débit maximal de charge et de décharge (°C, comme un refroidisseur). Deux radiateurs. */
	constexpr float ColdReservoirMaxRate = 60.f;
	/**
	 * Réservoir de froid (2026-12-14, idée de tktoma) : il garde tout le froid dont les machines n'ont pas besoin pour rester
	 * sous cette température (5 °C sous PenaltyStartTemp, donc sans perte de rendement), et ne rend du froid que pour les y ramener.
	 * Les centrales à fusion du réseau, elles, reçoivent toujours tout leur refroidissement.
	 */
	constexpr float ColdReservoirMachineTarget = PenaltyStartTemp - 5.f;
	/**
	 * Le réservoir ne fait jamais passer le débit du réseau au-delà de cette part du plus petit câble du réseau
	 * (sinon il le met en surcharge : le câble est coupé, la machine perd tout son froid, puis il se rebranche, etc.).
	 * Si les refroidisseurs seuls dépassent déjà, le réservoir n'aggrave rien.
	 */
	constexpr float ColdReservoirCableMargin = 0.9f;
	/** Alerte de surchauffe dans le chat : au plus une toutes les N secondes. */
	constexpr float OverheatAlertInterval = 30.f;

	// ---------------------------------------------------------- Effet visuel des câbles thermiques (2026-12-11)
	/** Matériau ajouté par-dessus les câbles (overlay) : paramètres « Couleur » (vecteur) et « Intensite » (scalaire). */
	/** Effet des câbles (2026-12-14, tktoma : « plus discret ») : intensité maximale du reflet bleu (froid qui circule),
	 *  de l'orange (au-delà de 80 % de charge) et du rouge (surcharge). Avant : 1 partout. */
	constexpr float CableEffectColdMax = 0.f;   // 2026-12-14 23:12 : « encore beaucoup trop bleu » -> plus de reflet en marche normale
	constexpr float CableEffectWarningMax = 0.45f;
	constexpr float CableEffectOverload = 0.7f;
	/** Manchons des supports de câble (2026-12-14) : un manchon en caoutchouc à la taille du plus gros câble posé
	 *  sur le support (Mk1 r 7, Mk2 r 9,5, Mk3 r 11,5), dans le collier du support (ouverture r 13,5). */
	inline const TCHAR* CableSleeveMeshPaths[3] = {
		TEXT("/ProjetFusion/Buildings/SupportCable/mesh/SM_ManchonCableMk1.SM_ManchonCableMk1"),
		TEXT("/ProjetFusion/Buildings/SupportCable/mesh/SM_ManchonCableMk2.SM_ManchonCableMk2"),
		TEXT("/ProjetFusion/Buildings/SupportCable/mesh/SM_ManchonCableMk3.SM_ManchonCableMk3") };
	inline const TCHAR* CableEffectMaterialPath = TEXT("/ProjetFusion/Materials/M_PFEffetCable.M_PFEffetCable");

	// ---------------------------------------------------------- Dangers du marais
	/** Dégâts du gaz du marais toutes les SwampTickSeconds (0 = désactivé). Santé du joueur : 100. Le masque les arrête, et son filtre s'use
	 *  d'autant (jeu : 240 points par filtre, donc 4 minutes de marais ; décidé le 24/12). */
	constexpr float SwampGasDamage = 2.f;
	constexpr float SwampTickSeconds = 2.f;
	/** Sans protection, le gaz fait autant de fois plus mal (25/12, tktoma : « le marais est pas toxique ») : 5 points par seconde, mort en 20 s.
	 *  Le gaz des piliers du jeu fait 10 points par seconde. Avec un masque, rien ne change : 1 point par seconde sur le filtre. */
	constexpr float SwampNoMaskFactor = 5.f;
	/** Fuites de gaz (2026-12-24, tktoma : « fuites de gaz près des sources d'hélium ») : LeaksPerZone dans chaque case de 400 m du marais,
	 *  LeaksPerVent autour de chaque évent d'hélium. Jet : LeakDamage points tous les quarts de seconde, à moins de LeakRadius cm. */
	constexpr int32 LeaksPerZone = 5;
	constexpr int32 LeaksPerVent = 4;
	constexpr float LeakRadius = 380.f;
	constexpr float LeakHeight = 900.f;
	constexpr float LeakDamage = 3.f;
	constexpr float LeakRumbleSeconds = 2.2f;
	constexpr float LeakJetSeconds = 5.f;

	// ---------------------------------------------------------- Puits AWESOME
	/** Points par objet solide du mod (les fluides ne vont pas au puits). 0 = pas de points. */
	/** Emplacements de Somersloop par machine du mod (24/12, tktoma). -1 : réglage du Blueprint. 0 : pas de Somersloop. */
	inline int32 GetBuildingSomersloops(const FString& AssetName)
	{
		static const TMap<FString, int32> Table = {
			{ TEXT("Accumulateur"), 4 },
			{ TEXT("Electrolyseur"), 2 }, { TEXT("MachineTri"), 2 }, { TEXT("ChambreIrradiation"), 2 },
			{ TEXT("Refroidisseur"), 0 }, { TEXT("TourRefroidissement"), 0 }, { TEXT("TurbineVapeur"), 0 }, { TEXT("CollecteurGaz"), 0 }, { TEXT("CatapulteOrbitale"), 0 },
		};
		const int32* Found = Table.Find(AssetName);
		return Found ? *Found : -1;
	}

	/** Points du puits AWESOME. Règle unique (24/12, tktoma) : minerais bruts × un taux qui double presque à chaque étape, puis 300 par
	 *  brut au palier 9 et 500 aux paliers 10 et 11 (objets du jeu : 110 à 620). Calculés par l'outil d'équilibrage. */
	inline int32 GetSinkPoints(const FString& ItemName)
	{
		static const TMap<FString, int32> Table = {
			{ TEXT("Laitier"), 2 },
			{ TEXT("BoueRouge"), 2 },
			{ TEXT("Glace"), 3 },
			{ TEXT("GlaceCarbonique"), 15 },
			{ TEXT("Lithium"), 8 },
			{ TEXT("TerresRares"), 12 },
			{ TEXT("Bore"), 38 },
			{ TEXT("Thorium"), 110 },
			{ TEXT("UraniumEnrichi"), 120 },
			{ TEXT("AimantPermanent"), 450 },
			{ TEXT("AimantSupra"), 44000 },
			{ TEXT("PastilleFusion"), 45000 },
			// Produits transformés (2026-12-10). Le verre nucléaire est bien payé : récompense pour traiter les déchets.
			{ TEXT("CarbonateLithium"), 100 },
			{ TEXT("LingotLithium"), 320 },
			{ TEXT("OxydeTerresRares"), 50 },
			{ TEXT("LingotNeodyme"), 72 },
			{ TEXT("CarbureBore"), 220 },
			{ TEXT("CelluleThorium"), 990 },
			{ TEXT("Gypse"), 6 },
			{ TEXT("VerreNucleaire"), 2000 },
			// Câbles thermiques (2026-12-11). Les déchets irradiés n'ont pas de points (comme les déchets du jeu).
			{ TEXT("TigeCuivre"), 8 },
			{ TEXT("Graphite"), 20 },
			{ TEXT("NitrureBore"), 150 },
			{ TEXT("StabilisateurPlasma"), 800000 },
			{ TEXT("LaineRoche"), 12 },
			// Hautes énergies (2026-12-11 soir). Le trou noir nu n'a pas de points (à encapsuler).
			{ TEXT("MatiereExotique"), 23000 },
			{ TEXT("ChargeNeutrons"), 32000 },
			{ TEXT("CapsuleTrouNoir"), 990000 },
			{ TEXT("TrouNoirEncapsule"), 1100000 },
			{ TEXT("EmetteurLaser"), 60000 },
			{ TEXT("BatteriePhotonique"), 15000 },
			// Paliers 10 et 11 (2026-12-12). Antimatière et charge de propulsion : refusées (instables).
			{ TEXT("BlocCompresse"), 400 },
			{ TEXT("Neutronium"), 1500000 },
			{ TEXT("PlaqueNeutronium"), 420000 },
			{ TEXT("Monopole"), 1700000 },
			{ TEXT("BobineMonopolaire"), 1900000 },
			{ TEXT("MatiereEtrange"), 770000 },
			{ TEXT("BlindageEtrange"), 3200000 },
			{ TEXT("ProcesseurQuarks"), 1300000 },
			{ TEXT("StabilisateurChamp"), 6800000 },
			{ TEXT("Iridium"), 62000 },
			{ TEXT("PoussiereEtoile"), 120000 },
			{ TEXT("AlliageIrNeutronium"), 800000 },
			{ TEXT("CristalStellaire"), 690000 },
			{ TEXT("PastilleDHe3"), 87000 },
			{ TEXT("CapsuleOrbitale"), 24000000 },
			{ TEXT("SondeExtraction"), 3800000 },
			{ TEXT("CapsuleRessources"), 11500000 },
			{ TEXT("CapsuleDisque"), 11800000 },
			{ TEXT("CapsuleCassee"), 900000 },
			{ TEXT("Balise"), 12000 },
			// Pièces communes et pièces de l'Arche (2026-12-24)
			{ TEXT("ElectrodeGraphite"), 13 },
			{ TEXT("PlaqueComposite"), 920 },
			{ TEXT("BobineAimants"), 1000 },
			{ TEXT("ArcheCoque"), 33000000 },
			{ TEXT("ArchePropulseur"), 30000000 },
			{ TEXT("ArcheMoteur"), 36000000 },
			{ TEXT("ArcheCoeur"), 4400000 },
			// Fluides conditionnés (seule façon de mettre un fluide du mod au puits).
			{ TEXT("BidonCarburantOxygene"), 160 },
			{ TEXT("BidonOxygene"), 30 },
			{ TEXT("BidonArgon"), 60 },
			{ TEXT("BidonMethane"), 30 },
			{ TEXT("BidonHelium"), 80 },
			{ TEXT("BidonDeuterium"), 150 },
			{ TEXT("BidonTritium"), 400 },
			{ TEXT("BidonAzoteLiquide"), 40 },
			{ TEXT("BidonEauLourde"), 60 },
		};
		const int32* Found = Table.Find(ItemName);
		return Found ? *Found : 0;
	}
}
