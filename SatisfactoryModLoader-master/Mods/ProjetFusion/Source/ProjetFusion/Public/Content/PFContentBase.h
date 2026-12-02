#pragma once

#include "CoreMinimal.h"
#include "FGRecipe.h"
#include "FGSchematic.h"
#include "Unlocks/FGUnlockRecipe.h"
#include "Resources/FGBuildingDescriptor.h"
#include "PFContentBase.generated.h"

class UFGCategory;
class UFGSchematicCategory;
class UTexture2D;

/** Recette du mod. Les données sont remplies au chargement par FPFContent::Apply(). */
UCLASS(Abstract)
class PROJETFUSION_API UPFRecipeBase : public UFGRecipe
{
	GENERATED_BODY()
public:
	void PFSet(const FText& Name, const TArray<FItemAmount>& Ingredients, const TArray<FItemAmount>& Products, float Duration, const TArray<TSoftClassPtr<UObject>>& ProducedIn);

	/** Capacité de refroidissement (°C) quand cette recette tourne dans un refroidisseur. 0 = pas une recette de refroidissement. */
	float CoolingCapacity = 0.f;
	/** La recette ne tourne que près d'un pilier de gaz toxique. */
	bool bRequiresToxicSite = false;
	/** La recette ne tourne que près d'une source d'hélium. */
	bool bRequiresHeliumSite = false;
};

/** Débloque une liste de recettes (la classe du jeu est abstraite et sans setter hors éditeur). */
UCLASS(EditInlineNew, DefaultToInstanced)
class PROJETFUSION_API UPFUnlockRecipe : public UFGUnlockRecipe
{
	GENERATED_BODY()
public:
	void PFSetRecipes(const TArray<TSubclassOf<UFGRecipe>>& Recipes) { mRecipes = Recipes; }
};

/** Jalon (milestone) du mod. */
UCLASS(Abstract)
class PROJETFUSION_API UPFSchematicBase : public UFGSchematic
{
	GENERATED_BODY()
public:
	void PFSet(const FText& Name, const FText& Desc, int32 TechTier, const TArray<FItemAmount>& Cost, const TArray<TSubclassOf<UFGRecipe>>& Recipes, float TimeToComplete);

	/** Catégorie et icône : l'icône est copiée d'un jalon du jeu, ou prise dans une texture du mod si elle existe. */
	void PFSetLook(TSubclassOf<UFGSchematicCategory> Category, const UFGSchematic* IconSource, UTexture2D* CustomIcon);
};

/** Descripteur de bâtiment. Le Blueprint du bâtiment (Build_X) est chargé au démarrage. */
UCLASS(Abstract)
class PROJETFUSION_API UPFBuildingDescBase : public UFGBuildingDescriptor
{
	GENERATED_BODY()
public:
	/** Nom du bâtiment : Build_<AssetName> dans /ProjetFusion/Buildings/<AssetName>/ et icône T_<AssetName>. */
	FString AssetName;
	/** Sous-catégorie du menu de construction (chemin complet de la classe). */
	FString SubCategoryPath;

	void PFSetup(const FString& InAssetName, const FText& Name, const FText& Desc, const FString& InSubCategoryPath);
	void PFSetBuildable(TSubclassOf<AFGBuildable> Buildable) { mBuildableClass = Buildable; }
	void PFSetCategories(TSubclassOf<UFGCategory> Category, TSubclassOf<UFGCategory> SubCategory);
};
