#pragma once

#include "CoreMinimal.h"

DECLARE_LOG_CATEGORY_EXTERN(LogProjetFusion, Log, All);

/**
 * Toutes les valeurs d'équilibrage du mod, au même endroit.
 * Modifie ces chiffres pour rééquilibrer sans toucher à la logique.
 */
namespace PFBalance
{
	// ---------------------------------------------------------------- Chaleur
	/** Température ambiante (°C). */
	constexpr float AmbientTemp = 25.f;
	/** °C ajoutés par unité de charge thermique (charge 1 = machine à 100 %). */
	constexpr float HeatPerLoad_Easy = 25.f;
	constexpr float HeatPerLoad_Realistic = 40.f;
	/** Constante de temps de l'inertie thermique (secondes). */
	constexpr float ThermalTimeConstant = 30.f;
	/** Au-dessus : la vitesse baisse progressivement. */
	constexpr float PenaltyStartTemp = 100.f;
	/** À ce seuil : arrêt de sécurité. */
	constexpr float ShutdownTemp = 150.f;
	/** Redémarrage automatique une fois redescendu sous ce seuil. */
	constexpr float RestartTemp = 110.f;
	/** Vitesse minimale juste avant l'arrêt (0,5 = 50 %). */
	constexpr float MinSpeedBeforeShutdown = 0.5f;
	/** Fréquence de mise à jour de la chaleur (secondes). */
	constexpr float HeatUpdateInterval = 1.f;

	// ---------------------------------------------------------- Refroidissement
	/** Radiateur : °C retirés à 100 % de réglage, et rayon d'action (cm). */
	constexpr float RadiatorCooling = 30.f;
	constexpr float RadiatorRadius = 800.f;
	/** Refroidisseur à fluide : rayon d'action (cm). La capacité dépend du fluide (voir recettes). */
	constexpr float FluidCoolerRadius = 1200.f;
	constexpr float Cooling_Water = 40.f;
	constexpr float Cooling_Ice = 70.f;
	constexpr float Cooling_DryIce = 90.f;
	constexpr float Cooling_HeavyWater = 110.f;
	constexpr float Cooling_LiquidNitrogen = 160.f;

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
	/** Au-delà de cette part du stock de la foreuse, le surplus part par le module. */
	constexpr float DrillOverflowThreshold = 0.75f;

	// ------------------------------------------------------- Sites de collecte
	/** Rayon autour d'un pilier de gaz toxique ou d'une source d'hélium (cm). */
	constexpr float GasSiteRadius = 3000.f;

	// ------------------------------------------------------------ Irradiation
	/** Distance maximale à une centrale nucléaire en marche (cm). */
	constexpr float IrradiationRadius = 5000.f;

	// ----------------------------------------------------------------- Fusion
	constexpr float FusionPowerMW = 2500.f;
	/** Durée d'allumage du plasma (secondes). */
	constexpr float FusionIgnitionTime = 60.f;
	/** Consommation pendant l'allumage (MW). */
	constexpr float FusionIgnitionPowerMW = 1500.f;

	// ---------------------------------------------------------- Cheminée
	/** Débit maximal de dégazage (m³/min). */
	constexpr float GasVentFlowPerMinute = 600.f;
}
