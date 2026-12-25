#pragma once

#include "CoreMinimal.h"

class AFGBuildableTrainPlatform;
class AFGFreightWagon;
class AFGLocomotive;

/**
 * Train Mk2 (2026-12-23, décidé le 11/12 avec tktoma : « plus rapide, plus d'électricité » et « gare 2 fois plus d'entrées / sorties »).
 *  - Locomotive Mk2 (BP_LocomotiveMk2, enfant de BP_Locomotive) : 240 km/h, 60 à 250 MW, traction et freins plus forts ;
 *  - les wagons du jeu acceptent 240 km/h (dans un train mélangé, la plus rapide des locomotives tournées dans le sens de la marche donne la vitesse, 25/12) ;
 *  - Wagon Mk2 (BP_WagonMk2, enfant de BP_FreightWagon, 2026-12-24) : deux fois l'inventaire du wagon du jeu (64 emplacements, ou 4 cuves de 1 200 m³, voir PFFluidTanks.h), 170 t plein ;
 *  - quais Mk2 (enfants des quais du jeu) : 2 entrées et 2 sorties de plus, dans le Blueprint ;
 *  - Gare Mk2 (enfant de Build_TrainStation) : tous les quais de la gare chargent et déchargent 2 fois plus vite.
 */
class PROJETFUSION_API FPFTrains
{
public:
	static const TCHAR* const LocomotiveClassPath;
	static const TCHAR* const WagonClassPath;

	static void InstallHooks();

	static bool IsStationMk2(const AActor* Actor);
	static bool IsLocomotiveMk2(const AActor* Actor);
	static bool IsWagonMk2(const AActor* Actor);

	/**
	 * Pieds de la gare et des quais Mk2 : le jeu cherche les points « foot_01 » à « foot_12 » dans le modèle pour poser les pieds sur le sol.
	 * Les nôtres n'en ont pas, et le jeu refusait la pose (« Surface is too uneven! »). On recopie ceux de la gare et des quais du jeu (25/12).
	 */
	static void ApplyFeet();

	/** Électricité de la locomotive Mk2 (modèle de la classe ou locomotive posée). */
	static void ApplyPower(AFGLocomotive* Locomotive);

	/** Inventaire du wagon Mk2 (modèle de la classe, ou wagon posé avant son BeginPlay). */
	static void ApplyWagon(AFGFreightWagon* Wagon);

	/** Stock des quais Mk2 : le double de ceux du jeu, sinon un wagon Mk2 plein n'y tiendrait pas en une fois (24/12). */
	static void ApplyPlatform(class AFGBuildableTrainPlatformCargo* Platform);

	/** Vrai si le quai est dans une gare Mk2 : on suit les quais collés les uns aux autres, des deux côtés, jusqu'à une gare. */
	static bool IsUnderStationMk2(const AFGBuildableTrainPlatform* Platform);
};
