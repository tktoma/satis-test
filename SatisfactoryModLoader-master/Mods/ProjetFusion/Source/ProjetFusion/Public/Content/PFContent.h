#pragma once

#include "CoreMinimal.h"
#include "Templates/SubclassOf.h"

class UFGItemDescriptor;
class UFGResourceDescriptor;

/** Sous-produit d'un minerai pour le module de foreuse. */
struct FPFByproduct
{
	TSubclassOf<UFGItemDescriptor> Item;
	bool bIsGas = false;
};

/**
 * Remplit toutes les données du mod (recettes, jalons, bâtiments, icônes)
 * et les branche sur les objets du jeu. Appelé une fois, avant l'enregistrement SML.
 */
struct PROJETFUSION_API FPFContent
{
	static void Apply();

	/** Sous-produit du module de foreuse pour une ressource donnée (Item nul = aucun). */
	static FPFByproduct GetDrillByproduct(TSubclassOf<UFGResourceDescriptor> Resource);

	/** Chemin d'une classe Blueprint de bâtiment du mod. */
	static FString BuildPath(const FString& AssetName);

private:
	static bool bApplied;
	static TMap<FString, FPFByproduct> DrillByproducts;
};
