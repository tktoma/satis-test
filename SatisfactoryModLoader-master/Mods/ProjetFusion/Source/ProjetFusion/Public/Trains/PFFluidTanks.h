#pragma once

#include "CoreMinimal.h"

class AActor;
class AFGBuildableTrainPlatformCargo;
class AFGFreightWagon;
class UClass;
class UFGInventoryComponent;

/**
 * Quatre cuves séparées dans le wagon Mk2 et dans le quai à fluide Mk2 (2026-12-25, tktoma : « que l'on puisse y mettre 4 fluides différents »).
 * Le jeu ne connaît qu'une case de fluide, la première de l'inventaire : ici il y en a quatre, une par cuve.
 *
 *  - Entrée n du quai → cuve n ; cuve n → sortie n. Une cuve sans tuyau est partagée entre les tuyaux branchés : avec un seul tuyau, les quatre
 *    cuves reçoivent le même fluide, donc la même contenance qu'avant. Un tuyau branché mais vide réserve sa cuve.
 *  - Quai ↔ wagon : cuve n ↔ cuve n. Avec un quai ou un wagon du jeu (une seule cuve), le fluide va d'abord dans les cuves qui en ont déjà.
 *  - Ancienne sauvegarde : ce qui dépasse de la première cuve est réparti dans les autres, rien n'est perdu.
 */
struct PROJETFUSION_API FPFFluidTanks
{
	static constexpr int32 Num = 4;

	struct FTank
	{
		UClass* Fluid = nullptr;
		int32 Amount = 0;          // litres
	};
	/** Les cuves d'un wagon ou d'un quai ; une seule pour ceux du jeu. */
	struct FView
	{
		int32 Count = 0;
		int32 Capacity = 0;        // litres, par cuve
		FTank Tanks[Num];
		int32 Total() const;
		bool IsEmpty() const { return Total() == 0; }
	};

	static void InstallHooks();

	/** Wagon Mk2 qui transporte un fluide, ou quai à fluide Mk2. */
	static bool HasTanks(const AActor* Holder);
	static bool IsPlatformMk2(const AActor* Actor);
	static FView Read(const AActor* Holder);
	/** Quai : le tuyau d'entrée ou de sortie de cette cuve est branché. */
	static bool IsPiped(const AFGBuildableTrainPlatformCargo* Platform, int32 Tank, bool bInput);
	/** Vide une cuve (hôte seulement). Refusé si le contenu est radioactif. */
	static void Flush(AActor* Holder, int32 Tank);

private:
	friend struct FPFTankWagonHook;
	friend struct FPFTankPlatformHook;
	/** Quatre cases à la bonne taille, et le trop-plein de la première réparti. */
	static void Prepare(UFGInventoryComponent* Inventory, int32 Capacity);
};
