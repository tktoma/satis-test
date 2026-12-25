#include "Content/PFContentBase.h"
#include "FGCategory.h"
#include "FGVehicle.h"
#include "Buildables/FGBuildable.h"
#include "UObject/UnrealType.h"
#include "FGSchematicCategory.h"
#include "Engine/Texture2D.h"
#include "Core/PFBalance.h" // LogProjetFusion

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
		mUnlocks.Add(UPFUnlockRecipe::PFCreate(this, ValidRecipes));
	}
}

UFGUnlockRecipe* UPFUnlockRecipe::PFCreate(UObject* Outer, const TArray<TSubclassOf<UFGRecipe>>& Recipes)
{
	static UClass* GameClass = LoadClass<UFGUnlockRecipe>(nullptr, TEXT("/Game/FactoryGame/Unlocks/BP_UnlockRecipe.BP_UnlockRecipe_C"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	PFKeepAlive(GameClass);
	UFGUnlockRecipe* Unlock = GameClass ? NewObject<UFGUnlockRecipe>(Outer, GameClass) : NewObject<UPFUnlockRecipe>(Outer);
	PFKeepAlive(Unlock); // rangé dans un CDO natif : voir la leçon du 2026-12-12
	Unlock->*(&UPFUnlockRecipe::mRecipes) = Recipes; // champ protégé : pointeur de membre pris depuis la classe dérivée
	if (!GameClass) { UE_LOG(LogProjetFusion, Warning, TEXT("BP_UnlockRecipe introuvable : récompenses des jalons du mod invisibles dans le HUB")); }
	return Unlock;
}

UFGUnlockInfoOnly* UPFUnlockInfo::PFCreate(UObject* Outer, const FText& Name, const FText& Desc, UTexture2D* Icon, UTexture2D* Category)
{
	static UClass* GameClass = LoadClass<UFGUnlockInfoOnly>(nullptr, TEXT("/Game/FactoryGame/Unlocks/BP_UnlockInfoOnly.BP_UnlockInfoOnly_C"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	PFKeepAlive(GameClass);
	UFGUnlockInfoOnly* Info = GameClass ? NewObject<UFGUnlockInfoOnly>(Outer, GameClass) : NewObject<UPFUnlockInfo>(Outer);
	PFKeepAlive(Info);
	Info->*(&UPFUnlockInfo::mUnlockName) = Name;
	Info->*(&UPFUnlockInfo::mUnlockDescription) = Desc;
	Info->*(&UPFUnlockInfo::mUnlockIconBig) = Icon;
	Info->*(&UPFUnlockInfo::mUnlockIconSmall) = Icon;
	if (Category) { Info->*(&UPFUnlockInfo::mUnlockIconCategory) = Category; }
	return Info;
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
	// PFCreate garde l'objet en vie (sans ça, le ramasse-miettes le détruisait : crash de SML au chargement, 2026-12-12)
	UFGUnlockInfoOnly* Info = UPFUnlockInfo::PFCreate(this, Name, Desc, Icon);
	PFKeepAlive(Icon);
	mUnlocks.Add(Info);
	if (Icon)
	{
		mSchematicIcon.SetResourceObject(Icon);
		mSmallSchematicIcon = Icon;
	}
}

void UPFSchematicBase::PFSetResearchRecipes(const FText& Name, const FText& Desc, const TArray<FItemAmount>& Cost, float TimeToComplete, UTexture2D* Icon, const TArray<TSubclassOf<UFGRecipe>>& Recipes)
{
	PFSetResearch(Name, Desc, Cost, TimeToComplete, Icon);
	mUnlocks.Reset();
	mUnlocks.Add(UPFUnlockRecipe::PFCreate(this, Recipes));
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
	(Schematic->*(&UPFSchematicBase::mUnlocks)).Add(UPFUnlockRecipe::PFCreate(Schematic, Valid));
}

namespace
{
	/** Jalon -> recettes sans produit, données par le mod. */
	TMultiMap<const UClass*, TSubclassOf<UFGRecipe>>& ProductlessRecipes()
	{
		static TMultiMap<const UClass*, TSubclassOf<UFGRecipe>> Map;
		return Map;
	}
}

void UPFSchematicBase::PFAddRecipeWithoutProduct(TSubclassOf<UFGRecipe> Recipe, const FText& Name, const FText& Desc, UTexture2D* Icon)
{
	if (!Recipe) { return; }
	ProductlessRecipes().AddUnique(GetClass(), Recipe);
	UTexture2D* Category = LoadObject<UTexture2D>(nullptr, TEXT("/Game/FactoryGame/Buildable/Factory/TradingPost/UI/RecipeIcons/Recipe_Icon_Item.Recipe_Icon_Item"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	PFKeepAlive(Category);
	PFKeepAlive(Icon);
	mUnlocks.Add(UPFUnlockInfo::PFCreate(this, Name, Desc, Icon, Category));
}

TArray<TSubclassOf<UFGRecipe>> UPFSchematicBase::PFGetModRecipes(TSubclassOf<UFGSchematic> Schematic)
{
	TArray<TSubclassOf<UFGRecipe>> Out;
	if (!Schematic) { return Out; }
	for (UFGUnlock* Unlock : UFGSchematic::GetUnlocks(Schematic))
	{
		// Recettes du mod seulement (le déblocage est de la classe BP du jeu depuis le 2026-12-12 ; un jalon du jeu en a aussi).
		if (const UFGUnlockRecipe* Recipes = Cast<UFGUnlockRecipe>(Unlock))
		{
			for (const TSubclassOf<UFGRecipe>& Recipe : Recipes->GetRecipesToUnlock())
			{
				if (Recipe && Recipe->IsChildOf(UPFRecipeBase::StaticClass())) { Out.AddUnique(Recipe); }
			}
		}
	}
	TArray<TSubclassOf<UFGRecipe>> Productless;
	ProductlessRecipes().MultiFind(Schematic.Get(), Productless);
	Out.Append(Productless);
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

void UPFBuildingDescBase::PFSetBuildable(TSubclassOf<AFGBuildable> Buildable)
{
	PFKeepAlive(Buildable);
	mBuildableClass = Buildable;
	if (!Buildable) { return; }
	// 2026-12-25 : UFGBuildingDescriptor::GetItemNameInternal lit le nom du bâtiment, même avec mUseDisplayNameAndDescription. Les noms
	// tapés dans les Blueprints restaient donc en français dans toutes les langues.
	AFGBuildable* Building = Buildable->GetDefaultObject<AFGBuildable>();
	if (const FTextProperty* NameProp = FindFProperty<FTextProperty>(AFGBuildable::StaticClass(), TEXT("mDisplayName"))) { NameProp->SetPropertyValue_InContainer(Building, mDisplayName); }
	if (const FTextProperty* DescProp = FindFProperty<FTextProperty>(AFGBuildable::StaticClass(), TEXT("mDescription"))) { DescProp->SetPropertyValue_InContainer(Building, mDescription); }
}

void UPFBuildingDescBase::PFSetCategories(TSubclassOf<UFGCategory> Category, TSubclassOf<UFGCategory> SubCategory)
{
	PFKeepAlive(Category);
	PFKeepAlive(SubCategory);
	if (Category) { mCategory = Category; }
	mSubCategories.Reset();
	if (SubCategory) { mSubCategories.Add(SubCategory); }
}

// ============================================================ Véhicules
void UPFVehicleDescBase::PFSetup(const FString& InAssetName, const FText& Name, const FText& Desc)
{
	AssetName = InAssetName;
	mUseDisplayNameAndDescription = true;
	mDisplayName = Name;
	mDescription = Desc;
	mStackSize = EStackSize::SS_ONE;
}

void UPFVehicleDescBase::PFSetVehicle(UClass* VehicleClass)
{
	if (!VehicleClass || !VehicleClass->IsChildOf(AFGVehicle::StaticClass())) { return; }
	PFKeepAlive(VehicleClass);
	mVehicleClass = VehicleClass;
	AFGVehicle* Vehicle = VehicleClass->GetDefaultObject<AFGVehicle>();
	if (FTextProperty* NameProp = FindFProperty<FTextProperty>(AFGVehicle::StaticClass(), TEXT("mDisplayName"))) { NameProp->SetPropertyValue_InContainer(Vehicle, mDisplayName); }
	if (FTextProperty* DescProp = FindFProperty<FTextProperty>(AFGVehicle::StaticClass(), TEXT("mDescription"))) { DescProp->SetPropertyValue_InContainer(Vehicle, mDescription); }
}

void UPFVehicleDescBase::PFPlaceNextTo(TSubclassOf<UFGItemDescriptor> GameDescriptor, TSubclassOf<UFGCategory> Category, TSubclassOf<UFGCategory> SubCategory)
{
	PFKeepAlive(Category);
	PFKeepAlive(SubCategory);
	if (Category) { mCategory = Category; }
	mSubCategories.Reset();
	if (SubCategory) { mSubCategories.Add(SubCategory); }
	if (!GameDescriptor) { return; }
	mMenuPriority = UFGItemDescriptor::GetMenuPriority(GameDescriptor) + 0.5f;
	const TSubclassOf<UFGQuickSwitchGroup> Group = UFGItemDescriptor::GetQuickSwitchGroup(GameDescriptor);
	PFKeepAlive(Group);
	mQuickSwitchGroup = Group;
	if (!UFGItemDescriptor::GetSmallIcon(GetClass()))
	{
		UFGItemDescriptor::SetSmallIcon(GetClass(), UFGItemDescriptor::GetSmallIcon(GameDescriptor));
		UFGItemDescriptor::SetBigIcon(GetClass(), UFGItemDescriptor::GetBigIcon(GameDescriptor));
	}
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
