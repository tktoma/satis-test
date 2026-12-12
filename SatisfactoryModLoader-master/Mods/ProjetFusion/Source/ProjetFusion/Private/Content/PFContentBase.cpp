#include "Content/PFContentBase.h"
#include "FGCategory.h"
#include "FGSchematicCategory.h"
#include "Engine/Texture2D.h"

namespace
{
	/** Retire les entrées sans objet (objet du jeu introuvable) : une recette avec un objet nul ferait planter l'interface. */
	TArray<FItemAmount> PFValidAmounts(const TArray<FItemAmount>& In)
	{
		TArray<FItemAmount> Out;
		for (const FItemAmount& Amount : In)
		{
			if (Amount.ItemClass && Amount.Amount > 0) { Out.Add(Amount); }
		}
		return Out;
	}
}

void UPFRecipeBase::PFSet(const FText& Name, const TArray<FItemAmount>& Ingredients, const TArray<FItemAmount>& Products, float Duration, const TArray<TSoftClassPtr<UObject>>& ProducedIn)
{
	if (!Name.IsEmpty())
	{
		mDisplayNameOverride = true;
		mDisplayName = Name;
	}
	mIngredients = PFValidAmounts(Ingredients);
	mProduct = PFValidAmounts(Products);
	mManufactoringDuration = Duration;
	mManualManufacturingMultiplier = 1.f;
	mProducedIn = ProducedIn;
}

void UPFSchematicBase::PFSet(const FText& Name, const FText& Desc, int32 TechTier, const TArray<FItemAmount>& Cost, const TArray<TSubclassOf<UFGRecipe>>& Recipes, float TimeToComplete)
{
	mType = ESchematicType::EST_Milestone;
	mDisplayName = Name;
	mDescription = Desc;
	mTechTier = TechTier;
	mCost = PFValidAmounts(Cost);
	mTimeToComplete = TimeToComplete;
	mMenuPriority = 100.f;

	TArray<TSubclassOf<UFGRecipe>> ValidRecipes;
	for (const TSubclassOf<UFGRecipe>& Recipe : Recipes)
	{
		if (!Recipe) { continue; }
		// Bâtiment dont le Blueprint n'existe pas encore : on ne débloque pas sa recette
		// (l'entrée du menu de construction mènerait à un bâtiment vide).
		bool bMissingBuilding = false;
		for (const FItemAmount& Product : Recipe.GetDefaultObject()->GetProducts())
		{
			if (Product.ItemClass && Product.ItemClass->IsChildOf(UFGBuildingDescriptor::StaticClass())
				&& !UFGBuildingDescriptor::GetBuildableClass(TSubclassOf<UFGBuildingDescriptor>(Product.ItemClass.Get())))
			{
				bMissingBuilding = true;
			}
		}
		if (!bMissingBuilding) { ValidRecipes.Add(Recipe); }
	}

	mUnlocks.Reset();
	if (ValidRecipes.Num() > 0)
	{
		UPFUnlockRecipe* Unlock = NewObject<UPFUnlockRecipe>(this);
		PFKeepAlive(Unlock);
		Unlock->PFSetRecipes(ValidRecipes);
		mUnlocks.Add(Unlock);
	}
}

void UPFSchematicBase::PFSetResearch(const FText& Name, const FText& Desc, const TArray<FItemAmount>& Cost, float TimeToComplete, UTexture2D* Icon)
{
	mType = ESchematicType::EST_MAM;
	mDisplayName = Name;
	mDescription = Desc;
	mTechTier = 0;
	mCost = PFValidAmounts(Cost);
	mTimeToComplete = TimeToComplete;
	mMenuPriority = 100.f;
	mUnlocks.Reset();
	UPFUnlockInfo* Info = NewObject<UPFUnlockInfo>(this);
	PFKeepAlive(Info); // sans ça, le ramasse-miettes le détruit : crash de SML au chargement d'une partie (2026-12-12)
	Info->PFSet(Name, Desc, Icon);
	PFKeepAlive(Icon);
	mUnlocks.Add(Info);
	if (Icon)
	{
		mSchematicIcon.SetResourceObject(Icon);
		mSmallSchematicIcon = Icon;
	}
}

void UPFSchematicBase::PFSetLook(TSubclassOf<UFGSchematicCategory> Category, const UFGSchematic* IconSource, UTexture2D* CustomIcon)
{
	PFKeepAlive(Category);
	PFKeepAlive(CustomIcon);
	if (Category) { mSchematicCategory = Category; }

	if (CustomIcon)
	{
		mSmallSchematicIcon = CustomIcon;
		mSchematicIcon.SetResourceObject(CustomIcon);
		mSchematicIcon.ImageSize = FVector2D(256.f, 256.f);
		return;
	}

	// Champs protégés d'un autre objet : copie par réflexion.
	if (IconSource)
	{
		for (const TCHAR* PropName : { TEXT("mSchematicIcon"), TEXT("mSmallSchematicIcon") })
		{
			if (FProperty* Prop = UFGSchematic::StaticClass()->FindPropertyByName(PropName))
			{
				Prop->CopyCompleteValue_InContainer(this, IconSource);
			}
		}
	}
}

void UPFSchematicBase::PFSetDependencies(const TArray<TSubclassOf<UFGSchematic>>& Required)
{
	mSchematicDependencies.Reset();
	PFAddDependency(this, Required);
}

void UPFSchematicBase::PFAddDependency(UFGSchematic* Schematic, const TArray<TSubclassOf<UFGSchematic>>& Required)
{
	TArray<TSubclassOf<UFGSchematic>> Valid;
	for (const TSubclassOf<UFGSchematic>& Class : Required) { if (Class) { Valid.Add(Class); } }
	if (!Schematic || Valid.Num() == 0) { return; }
	UPFSchematicPurchasedDependency* Dependency = NewObject<UPFSchematicPurchasedDependency>(Schematic);
	PFKeepAlive(Dependency);
	Dependency->PFSetSchematics(Valid);
	// Champ protégé d'un autre objet : pointeur de membre pris depuis la classe dérivée.
	(Schematic->*(&UPFSchematicBase::mSchematicDependencies)).Add(Dependency);
}

void UPFSchematicBase::PFAddUnlockedRecipes(UFGSchematic* Schematic, const TArray<TSubclassOf<UFGRecipe>>& Recipes)
{
	TArray<TSubclassOf<UFGRecipe>> Valid;
	for (const TSubclassOf<UFGRecipe>& Recipe : Recipes) { if (Recipe) { Valid.Add(Recipe); } }
	if (!Schematic || Valid.Num() == 0) { return; }
	UPFUnlockRecipe* Unlock = NewObject<UPFUnlockRecipe>(Schematic);
	PFKeepAlive(Unlock);
	Unlock->PFSetRecipes(Valid);
	(Schematic->*(&UPFSchematicBase::mUnlocks)).Add(Unlock);
}

TArray<TSubclassOf<UFGRecipe>> UPFSchematicBase::PFGetModRecipes(TSubclassOf<UFGSchematic> Schematic)
{
	TArray<TSubclassOf<UFGRecipe>> Out;
	if (!Schematic) { return Out; }
	for (UFGUnlock* Unlock : UFGSchematic::GetUnlocks(Schematic))
	{
		if (const UPFUnlockRecipe* Recipes = Cast<UPFUnlockRecipe>(Unlock))
		{
			Out.Append(Recipes->GetRecipesToUnlock());
		}
	}
	return Out;
}

void UPFBuildingDescBase::PFSetup(const FString& InAssetName, const FText& Name, const FText& Desc, const FString& InSubCategoryPath)
{
	AssetName = InAssetName;
	SubCategoryPath = InSubCategoryPath;
	mUseDisplayNameAndDescription = true;
	mDisplayName = Name;
	mDescription = Desc;
	mForm = EResourceForm::RF_INVALID;
	mStackSize = EStackSize::SS_ONE;
}

void UPFBuildingDescBase::PFSetCategories(TSubclassOf<UFGCategory> Category, TSubclassOf<UFGCategory> SubCategory)
{
	PFKeepAlive(Category);
	PFKeepAlive(SubCategory);
	if (Category) { mCategory = Category; }
	mSubCategories.Reset();
	if (SubCategory) { mSubCategories.Add(SubCategory); }
}

// ============================================================ Catégories d'objets
#define LOCTEXT_NAMESPACE "ProjetFusion"
UPFItemCategory_ProjetFusion::UPFItemCategory_ProjetFusion()
{
	mDisplayName = LOCTEXT("Cat_PF", "Projet Fusion");
	mMenuPriority = 50.f;
}
UPFItemCategory_Refroidissement::UPFItemCategory_Refroidissement()
{
	mDisplayName = LOCTEXT("Cat_Refroid", "Refroidissement");
	mMenuPriority = 49.f;
}
#undef LOCTEXT_NAMESPACE
