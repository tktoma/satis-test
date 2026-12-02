#include "Content/PFContentBase.h"
#include "FGCategory.h"

void UPFRecipeBase::PFSet(const FText& Name, const TArray<FItemAmount>& Ingredients, const TArray<FItemAmount>& Products, float Duration, const TArray<TSoftClassPtr<UObject>>& ProducedIn)
{
	if (!Name.IsEmpty())
	{
		mDisplayNameOverride = true;
		mDisplayName = Name;
	}
	mIngredients = Ingredients;
	mProduct = Products;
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
	mCost = Cost;
	mTimeToComplete = TimeToComplete;
	mMenuPriority = 100.f;

	mUnlocks.Reset();
	if (Recipes.Num() > 0)
	{
		UPFUnlockRecipe* Unlock = NewObject<UPFUnlockRecipe>(this);
		Unlock->PFSetRecipes(Recipes);
		mUnlocks.Add(Unlock);
	}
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
	if (Category) { mCategory = Category; }
	mSubCategories.Reset();
	if (SubCategory) { mSubCategories.Add(SubCategory); }
}
