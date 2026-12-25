#pragma once

#include "CoreMinimal.h"
#include "FGRecipe.h"
#include "FGSchematic.h"
#include "Unlocks/FGUnlockRecipe.h"
#include "Resources/FGBuildingDescriptor.h"
#include "Resources/FGVehicleDescriptor.h"
#include "FGItemCategory.h"
#include "AvailabilityDependencies/FGSchematicPurchasedDependency.h"
#include "AvailabilityDependencies/FGActorsBuiltDependency.h"
#include "AvailabilityDependencies/FGGamePhaseReachedDependency.h"
#include "Unlocks/FGUnlockInfoOnly.h"
#include "FGQuickSwitchGroup.h" // type complet pour TSubclassOf<UFGQuickSwitchGroup> (erreur C2027, 2026-12-11)
#include "PFContentBase.generated.h"

class UFGCategory;

/**
 * Garde un objet en mémoire pour toute la partie.
 * Indispensable pour tout objet créé ou chargé à l'exécution et rangé dans un CDO natif :
 * ces CDO ne sont pas parcourus par le ramasse-miettes, l'objet serait donc libéré
 * alors qu'il est encore utilisé (plantage EXCEPTION_ACCESS_VIOLATION dans l'interface).
 */
inline void PFKeepAlive(UObject* Object)
{
	if (Object && !Object->IsRooted()) { Object->AddToRoot(); }
}
class UFGSchematicCategory;
class UTexture2D;
class UFGQuickSwitchGroup;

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

	/** Catégorie dans le menu des machines (sinon celle du produit : un produit sans catégorie cache la recette). */
	void PFSetCategory(TSubclassOf<UFGItemCategory> Category) { mOverriddenCategory = Category; }
	void PFSetMenuPriority(float Priority) { mManufacturingMenuPriority = Priority; }
	/** Électricité variable (accélérateur de particules, convertisseur, encodeur) : constante + facteur selon le cycle. */
	void PFSetVariablePower(float Constant, float Factor) { mVariablePowerConsumptionConstant = Constant; mVariablePowerConsumptionFactor = Factor; }
	/** Bâtiments qui fabriquent cette recette (pour vérifier la capacité de leurs cases). */
	const TArray<TSoftClassPtr<UObject>>& PFGetProducedIn() const { return mProducedIn; }

	/** Ingrédients modifiables de n'importe quelle recette, du jeu comprise (champ protégé de la classe du jeu). */
	static TArray<FItemAmount>& PFIngredientsOf(UFGRecipe* Recipe) { return Recipe->*(&UPFRecipeBase::mIngredients); }
};

/** Catégorie des objets du mod (le menu des machines n'affiche pas les recettes dont le produit n'a pas de catégorie). */
UCLASS()
class PROJETFUSION_API UPFItemCategory_ProjetFusion : public UFGItemCategory
{
	GENERATED_BODY()
public:
	UPFItemCategory_ProjetFusion();
};

/** Catégorie des recettes du refroidisseur à fluide. */
UCLASS()
class PROJETFUSION_API UPFItemCategory_Refroidissement : public UFGItemCategory
{
	GENERATED_BODY()
public:
	UPFItemCategory_Refroidissement();
};

/** Débloque une liste de recettes (la classe du jeu est abstraite et sans setter hors éditeur). */
UCLASS(EditInlineNew, DefaultToInstanced)
class PROJETFUSION_API UPFUnlockRecipe : public UFGUnlockRecipe
{
	GENERATED_BODY()
public:
	/** Déblocage de recettes pour un jalon : de la classe Blueprint du jeu (BP_UnlockRecipe), sinon de cette classe.
	 *  2026-12-12 : le HUB lit les récompenses par des fonctions écrites en Blueprint dans BP_UnlockRecipe ; avec la
	 *  classe C++ seule, la liste des récompenses restait vide et le coût ne s'affichait pas avant la 1re sélection. */
	static UFGUnlockRecipe* PFCreate(UObject* Outer, const TArray<TSubclassOf<UFGRecipe>>& Recipes);
};

/** Prérequis « jalon(s) acheté(s) » (la classe du jeu est abstraite et sans setter hors éditeur). */
UCLASS(EditInlineNew, DefaultToInstanced)
class PROJETFUSION_API UPFSchematicPurchasedDependency : public UFGSchematicPurchasedDependency
{
	GENERATED_BODY()
public:
	void PFSetSchematics(const TArray<TSubclassOf<UFGSchematic>>& Schematics) { mSchematics = Schematics; mRequireAllSchematicsToBePurchased = true; }
};

/** Prérequis « bâtiment construit » (2026-12-11, messages du codex) : la classe du jeu est abstraite et sans setter. */
UCLASS(EditInlineNew, DefaultToInstanced)
class PROJETFUSION_API UPFActorsBuiltDependency : public UFGActorsBuiltDependency
{
	GENERATED_BODY()
public:
	void PFSetActor(TSubclassOf<AActor> Actor, int32 Count = 1)
	{
		mActorsBuiltCount.Add(Actor, Count);
		mType = EActorBuiltDependencyType::ABT_BuiltTotal;
		mIsPlayerSpecific = false;
	}
};

/** Prérequis « phase de l'ascenseur livrée » (2026-12-24, messages d'ADA des phases 5 et 6) : cette phase-là seulement. */
UCLASS(EditInlineNew, DefaultToInstanced)
class PROJETFUSION_API UPFGamePhaseDependency : public UFGGamePhaseReachedDependency
{
	GENERATED_BODY()
public:
	void PFSetPhase(EGamePhase Phase)
	{
		mGamePhase = Phase;
		mOnlyAllowInSelectedPhase = true;
	}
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

	/** Jalons à acheter avant celui-ci (remplace les prérequis du jalon du mod). */
	void PFSetDependencies(const TArray<TSubclassOf<UFGSchematic>>& Required);

	/** Ajoute un prérequis « jalons achetés » à n'importe quel jalon, du jeu compris (le HUB l'affiche verrouillé). */
	static void PFAddDependency(UFGSchematic* Schematic, const TArray<TSubclassOf<UFGSchematic>>& Required);
	/** Ajoute des recettes aux déblocages de n'importe quel jalon, du jeu compris. */
	static void PFAddUnlockedRecipes(UFGSchematic* Schematic, const TArray<TSubclassOf<UFGRecipe>>& Recipes);
	/** Recette sans produit (lancement de capsule, 25/12) : le HUB la montrait en « N/A ». Elle s'affiche avec ce nom et cette icône, et
	 *  APFHeatSubsystem la donne à l'achat du jalon. */
	void PFAddRecipeWithoutProduct(TSubclassOf<UFGRecipe> Recipe, const FText& Name, const FText& Desc, UTexture2D* Icon);
	/** Recettes débloquées par les déblocages ajoutés par le mod (UPFUnlockRecipe) d'un jalon. */
	static TArray<TSubclassOf<UFGRecipe>> PFGetModRecipes(TSubclassOf<UFGSchematic> Schematic);

	/** Recherche du M.A.M. (2026-12-11) : pas de recette, un déblocage « information » qui décrit l'effet. */
	void PFSetResearch(const FText& Name, const FText& Desc, const TArray<FItemAmount>& Cost, float TimeToComplete, UTexture2D* Icon);
	/** Recherche du M.A.M. qui débloque des recettes (2026-12-24, équipements). */
	void PFSetResearchRecipes(const FText& Name, const FText& Desc, const TArray<FItemAmount>& Cost, float TimeToComplete, UTexture2D* Icon, const TArray<TSubclassOf<UFGRecipe>>& Recipes);
};

/** Déblocage sans effet propre, qui affiche un nom et une description (recherches du M.A.M.). */
UCLASS(EditInlineNew)
class PROJETFUSION_API UPFUnlockInfo : public UFGUnlockInfoOnly
{
	GENERATED_BODY()
public:
	void PFSet(const FText& Name, const FText& Desc, UTexture2D* Icon)
	{
		mUnlockName = Name;
		mUnlockDescription = Desc;
		mUnlockIconBig = Icon;
		mUnlockIconSmall = Icon;
	}

	/** Même idée que UPFUnlockRecipe::PFCreate, avec BP_UnlockInfoOnly. */
	static UFGUnlockInfoOnly* PFCreate(UObject* Outer, const FText& Name, const FText& Desc, UTexture2D* Icon, UTexture2D* Category = nullptr);
};

/** Descripteur de véhicule (2026-12-23, locomotive Mk2). Le jeu affiche le nom et la description du véhicule lui-même. */
UCLASS(Abstract)
class PROJETFUSION_API UPFVehicleDescBase : public UFGVehicleDescriptor
{
	GENERATED_BODY()
public:
	/** Icône T_<AssetName>. */
	FString AssetName;

	void PFSetup(const FString& InAssetName, const FText& Name, const FText& Desc);
	/** Véhicule construit ; reçoit le nom et la description du descripteur. */
	void PFSetVehicle(UClass* VehicleClass);
	/** Catégorie, rang (+0,5) et changement rapide du véhicule du jeu à côté duquel il se range ; son icône à défaut. */
	void PFPlaceNextTo(TSubclassOf<UFGItemDescriptor> GameDescriptor, TSubclassOf<UFGCategory> Category, TSubclassOf<UFGCategory> SubCategory);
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
	/** Lie le Blueprint et lui donne notre nom et notre description : le jeu affiche ceux du bâtiment, jamais ceux du descripteur. */
	void PFSetBuildable(TSubclassOf<AFGBuildable> Buildable);
	void PFSetCategories(TSubclassOf<UFGCategory> Category, TSubclassOf<UFGCategory> SubCategory);
	/** Place dans la sous-catégorie du menu de construction (plus petit = plus à gauche). */
	void PFSetMenuPriority(float Priority) { mMenuPriority = Priority; }
	/** Groupe de changement rapide du pistolet de construction (ex. : tuyaux Mk1 / Mk2 / Mk3). */
	void PFSetQuickSwitchGroup(TSubclassOf<UFGQuickSwitchGroup> Group) { PFKeepAlive(Group); mQuickSwitchGroup = Group; }
};
