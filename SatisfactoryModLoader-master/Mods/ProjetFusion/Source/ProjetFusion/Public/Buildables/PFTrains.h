#pragma once

#include "CoreMinimal.h"

class AFGBuildableTrainPlatform;
class AFGLocomotive;

/**
 * Train Mk2 (2026-12-23, décidé le 11/12 avec tktoma : « plus rapide, plus d'électricité » et « gare 2 fois plus d'entrées / sorties »).
 *  - Locomotive Mk2 (BP_LocomotiveMk2, enfant de BP_Locomotive) : 240 km/h, 60 à 250 MW, traction et freins plus forts ;
 *  - les wagons du jeu acceptent 240 km/h (un train garde la vitesse de son véhicule le plus lent : avec une locomotive du jeu, rien ne change) ;
 *  - quais Mk2 (enfants des quais du jeu) : 2 entrées et 2 sorties de plus, dans le Blueprint ;
 *  - Gare Mk2 (enfant de Build_TrainStation) : tous les quais de la gare chargent et déchargent 2 fois plus vite.
 */
class PROJETFUSION_API FPFTrains
{
public:
	static const TCHAR* const LocomotiveClassPath;

	static void InstallHooks();

	/** Gare ou quai du mod, d'après le nom de sa classe (« GareMk2 », « QuaiFretMk2 », « QuaiFluideMk2 »). */
	static bool IsTrainBuilding(const FString& AssetName);
	static bool IsStationMk2(const AActor* Actor);
	static bool IsLocomotiveMk2(const AActor* Actor);

	/** Électricité de la locomotive Mk2 (modèle de la classe ou locomotive posée). */
	static void ApplyPower(AFGLocomotive* Locomotive);

	/** Vrai si le quai est dans une gare Mk2 : on suit les quais collés les uns aux autres, des deux côtés, jusqu'à une gare. */
	static bool IsUnderStationMk2(const AFGBuildableTrainPlatform* Platform);
};
