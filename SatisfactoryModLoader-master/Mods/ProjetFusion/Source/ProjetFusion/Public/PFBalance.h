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
	/**
	 * Inertie thermique des machines : constante de temps (secondes) pour un petit écart.
	 * Plus l'écart avec la cible est grand, plus ça va vite : Tau = ThermalTimeConstant / (1 + écart / ThermalGapScale).
	 * Ex. : écart 5 °C -> ~7 s ; écart 60 °C -> ~2,5 s.
	 */
	constexpr float ThermalTimeConstant = 8.f;
	constexpr float ThermalGapScale = 25.f;
	/** Au-dessus : la vitesse baisse progressivement. */
	constexpr float PenaltyStartTemp = 100.f;
	/** À ce seuil : arrêt de sécurité. */
	constexpr float ShutdownTemp = 150.f;
	/** Redémarrage automatique une fois redescendu sous ce seuil. */
	constexpr float RestartTemp = 110.f;
	/** Vitesse minimale juste avant l'arrêt (0,5 = 50 %). */
	constexpr float MinSpeedBeforeShutdown = 0.5f;
	/** Fréquence de mise à jour de la chaleur et des réseaux thermiques (secondes). */
	constexpr float HeatUpdateInterval = 0.5f;

	// ---------------------------------------------------------- Refroidissement
	/** Radiateur : °C retirés à 100 % de réglage (partagés entre les machines de son réseau thermique). */
	constexpr float RadiatorCooling = 30.f;
	/** Consommation (MW à 100 %). Imposées par le code, quelle que soit la valeur du Blueprint.
	 *  Radiateur : simple mais gourmand (2 °C/MW) ; refroidisseur à l'eau + tour : 20 MW pour 40 °C. */
	constexpr float RadiatorPowerMW = 15.f;
	constexpr float FluidCoolerPowerMW = 10.f;
	/** Refroidisseur à fluide : la capacité dépend du fluide (voir les valeurs ci-dessous). */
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
	/** Consommation ajoutée à la foreuse par module rattaché (le module n'a pas de prise électrique). */
	constexpr float DrillModulePowerMW = 10.f;
	/** Accroche du module sur la foreuse Mk3 : côté (-1 = gauche/-Y, +1 = droite/+Y), demi-largeur du module (cm), décalage (cm, repère de la foreuse). */
	constexpr float DrillModuleAttachSide = -1.f;
	constexpr float DrillModuleHalfSize = 200.f;
	inline const FVector DrillModuleAttachOffset(0.f, 0.f, 0.f);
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
	/** Hélium consommé à pleine puissance (m³/min), pour refroidir les aimants. */
	constexpr float FusionHeliumPerMinute = 30.f;

	// ---------------------------------------------------------- Cheminée
	/** Débit maximal de dégazage (m³/min). */
	constexpr float GasVentFlowPerMinute = 600.f;

	// --------------------------------------------------------- Câbles thermiques
	/** Débit maximal de chaque niveau de câble (°C de refroidissement transportés). */
	constexpr float CableCapacityMk1 = 100.f;
	constexpr float CableCapacityMk2 = 250.f;
	constexpr float CableCapacityMk3 = 600.f;
	/** Inertie de la charge des câbles (secondes), plus rapide quand l'écart est grand. */
	constexpr float CableTimeConstant = 3.f;
	constexpr float CableGapScale = 0.5f;
	/** Un câble en surcharge se rebranche quand sa charge redescend à ce niveau (0,5 = 50 %). */
	constexpr float CableReconnectCharge = 0.5f;
	/** Deux bouts de câble à moins de cette distance (cm), sur un même support, sont reliés. */
	constexpr float CableEndMergeDistance = 50.f;
	/** Hauteur du port ajouté sur le côté des machines du jeu (cm au-dessus du bas de la machine). */
	constexpr float AutoPortHeight = 150.f;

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
			{ TEXT("ChambreIrradiation"), 1 },
		};
		const int32* Found = Table.Find(AssetName);
		return Found ? *Found : -1;
	}

	// ---------------------------------------------------------- Puits AWESOME
	/** Points par objet solide du mod (les fluides ne vont pas au puits). 0 = pas de points. */
	inline int32 GetSinkPoints(const FString& ItemName)
	{
		static const TMap<FString, int32> Table = {
			{ TEXT("Laitier"), 2 },
			{ TEXT("BoueRouge"), 2 },
			{ TEXT("Glace"), 3 },
			{ TEXT("GlaceCarbonique"), 8 },
			{ TEXT("Lithium"), 8 },
			{ TEXT("TerresRares"), 12 },
			{ TEXT("Bore"), 20 },
			{ TEXT("Thorium"), 40 },
			{ TEXT("UraniumEnrichi"), 120 },
			{ TEXT("AimantPermanent"), 300 },
			{ TEXT("AimantSupra"), 4000 },
			{ TEXT("PastilleFusion"), 6000 },
		};
		const int32* Found = Table.Find(ItemName);
		return Found ? *Found : 0;
	}
}
