#pragma once

#include "CoreMinimal.h"
#include "Templates/SubclassOf.h"

class AFGBuildableFactory;
class UFGItemDescriptor;
class UFGResourceDescriptor;

// Étapes qui remplissent les listes de FPFContent (voir Private/Content/PFContentData.h).
namespace PFData
{
	void ApplyMilestones();
	void ApplyLooks();
	void ApplyFuelsAndByproducts();
	/** Emplacements de Somersloop et cases de fluide d'une machine du mod (PFBalance). */
	void ApplyMachineSettings(AFGBuildableFactory* Machine, const FString& AssetName);
	/** La même chose sur une machine posée ou chargée, avant son BeginPlay. */
	void ApplyPlacedMachineSettings(AFGBuildableFactory* Machine);
}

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

	/**
	 * Donne aux objets solides du mod le numéro d'affichage sur tapis d'un objet du jeu qui leur ressemble.
	 * Le rendu des tapis ne connaît que les objets du jeu : nos objets avaient le numéro -1 → plantage
	 * (« Array index out of bounds: -1 » dans AFGConveyorItemSubsystem). À appeler régulièrement
	 * sur le thread de jeu (le jeu peut renuméroter en changeant de partie).
	 */
	static void EnsureConveyorItemIndices();

	/** Fait connaître les objets solides du mod au rendu des tapis du jeu (appelé au chargement du module, jeu seulement). */
	static void InstallHooks();

	/** Table de points du puits AWESOME pour les objets solides du mod (créée en C++, gardée en vie). */
	static class UDataTable* GetSinkPointsTable();

	/**
	 * Jalons dont le mod a ajouté des recettes (les siens et ceux du jeu : 8-2, 8-5). Une partie où le jalon
	 * était déjà acheté avant l'ajout reçoit ces recettes au chargement (voir APFHeatSubsystem::ApplyModUnlocks).
	 */
	static const TArray<TSubclassOf<class UFGSchematic>>& GetSchematicsWithModRecipes() { return SchematicsWithModRecipes; }

private:
	friend void PFData::ApplyMilestones();
	friend void PFData::ApplyLooks();
	friend void PFData::ApplyFuelsAndByproducts();

	static TArray<TSubclassOf<class UFGSchematic>> SchematicsWithModRecipes;
	/** Objet du mod -> objet du jeu dont il emprunte l'apparence sur les tapis. */
	static TMap<UClass*, UClass*> ConveyorLooks;
	static bool bApplied;
	static TMap<FString, FPFByproduct> DrillByproducts;
};
