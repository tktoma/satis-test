#include "Content/PFContent.h"
#include "PFContentData.h"
#include "Content/PFCodex.h"
#include "Content/PFIconLibrary.h"
#include "Content/PFResearch.h"
#include "Equipment/PFEquipment.h"
#include "Equipment/PFNobelisks.h"
#include "Buildables/FGBuildableGeneratorFuel.h"
#include "Engine/DataTable.h"
#include "FGResourceSinkSettings.h"
#include "UObject/UObjectHash.h"

bool FPFContent::bApplied = false;
TMap<FString, FPFByproduct> FPFContent::DrillByproducts;
TMap<UClass*, UClass*> FPFContent::ConveyorLooks;
TArray<TSubclassOf<UFGSchematic>> FPFContent::SchematicsWithModRecipes;

UDataTable* FPFContent::GetSinkPointsTable()
{
	static UDataTable* Table = nullptr;
	if (Table) { return Table; }

	// Structure des lignes : FResourceSinkPointsData (trouvée par son nom, elle n'est pas exportée par le jeu).
	UScriptStruct* RowStruct = FindObject<UScriptStruct>(nullptr, TEXT("/Script/FactoryGame.ResourceSinkPointsData"));
	if (!RowStruct)
	{
		UE_LOG(LogProjetFusion, Warning, TEXT("Puits AWESOME : structure ResourceSinkPointsData introuvable, pas de points pour le mod"));
		return nullptr;
	}
	Table = NewObject<UDataTable>(GetTransientPackage(), TEXT("PF_SinkPoints"));
	Table->RowStruct = RowStruct;
	PFKeepAlive(Table);

	int32 Count = 0;
	for (UClass* Base : { UPFItemBase::StaticClass(), UPFResourceBase::StaticClass() })
	{
		TArray<UClass*> Classes;
		GetDerivedClasses(Base, Classes);
		for (UClass* Class : Classes)
		{
			if (Class->HasAnyClassFlags(CLASS_Abstract)) { continue; }
			FString Name = Class->GetName();
			Name.RemoveFromStart(TEXT("PFDesc_"));
			const int32 Points = PFBalance::GetSinkPoints(Name);
			if (Points <= 0) { continue; }
			FResourceSinkPointsData Row;
			Row.ItemClass = Class;
			Row.Points = Points;
			Table->AddRow(FName(*Name), Row);
			++Count;
		}
	}
	UE_LOG(LogProjetFusion, Display, TEXT("Puits AWESOME : %d objet(s) du mod avec des points"), Count);
	return Table;
}

namespace
{
	/** Accès au tableau protégé des carburants d'un générateur. */
	struct FFuelGenAccess : public AFGBuildableGeneratorFuel
	{
		static TArray<TSoftClassPtr<UFGItemDescriptor>>& DefaultFuels(AFGBuildableGeneratorFuel* Gen)
		{
			return Gen->*(&FFuelGenAccess::mDefaultFuelClasses);
		}
	};
}

FString FPFContent::BuildPath(const FString& AssetName)
{
	return FString::Printf(TEXT("/ProjetFusion/Buildings/%s/Build_%s.Build_%s_C"), *AssetName, *AssetName, *AssetName);
}

// ===================================================================== Apply
void FPFContent::Apply()
{
	if (bApplied) { return; }
	bApplied = true;
	UE_LOG(LogProjetFusion, Display, TEXT("Projet Fusion : application des données"));

	// L'ordre compte : les objets d'abord, puis les recettes, puis les jalons qui les débloquent.
	PFData::LoadGameObjects();
	PFData::ApplyRecipes();
	PFData::ApplyGameRecipes();
	PFData::ApplyBuildings();
	PFData::ApplyVehicles();
	PFData::ApplyMilestones();
	PFData::ApplyLooks();
	PFData::ApplyFuelsAndByproducts();
	PFData::ApplyEquipment();

	PFData::CheckRecipeCapacities();
	UPFResearchTree::PFBuild();
	UPFResearchTree_Energies::PFBuild();
	UPFResearchTree_Materiaux::PFBuild();
	UPFResearchTree_Vehicules::PFBuild();
	PFCodex::CreateMessages();
	PFIconLibrary::Build();
	UE_LOG(LogProjetFusion, Display, TEXT("Projet Fusion : données appliquées"));
}

void PFData::ApplyFuelsAndByproducts()
{
	using namespace PFPaths;

	// ------------------------- Méthane et carburant oxygéné acceptés par le générateur à carburant
	if (UClass* FuelGenClass = TSoftClassPtr<AFGBuildableGeneratorFuel>(FSoftObjectPath(FuelGenerator())).LoadSynchronous())
	{
		PFKeepAlive(FuelGenClass);
		if (AFGBuildableGeneratorFuel* FuelGen = Cast<AFGBuildableGeneratorFuel>(FuelGenClass->GetDefaultObject()))
		{
			FFuelGenAccess::DefaultFuels(FuelGen).AddUnique(TSoftClassPtr<UFGItemDescriptor>(Methane.Get()));
			FFuelGenAccess::DefaultFuels(FuelGen).AddUnique(TSoftClassPtr<UFGItemDescriptor>(CarbOxy.Get()));
		}
	}

	// --------------------------------------------- Sous-produits du module de foreuse
	TMap<FString, FPFByproduct>& Byproducts = FPFContent::DrillByproducts;
	auto AddByproduct = [&Byproducts](TSubclassOf<UFGItemDescriptor> Resource, TSubclassOf<UFGItemDescriptor> Item, bool bGas)
	{
		if (Resource && Item) { Byproducts.Add(Resource->GetPathName(), FPFByproduct{ Item, bGas }); }
	};
	AddByproduct(OreIron, Laitier, false);
	AddByproduct(OreCopper, OreGold, false);
	AddByproduct(Stone, CO2, true);
	AddByproduct(Coal, MethaneBrut, true); // 2026-12-11 : grisou = méthane brut
	AddByproduct(OreGold, RawQuartz, false);
	AddByproduct(RawQuartz, Silica, false);
	AddByproduct(Sulfur, GazToxique, true);
	AddByproduct(OreBauxite, BoueRouge, false);
	AddByproduct(OreUranium, Helium, true);
	AddByproduct(Lithium, Bore, false);
	AddByproduct(TerresRares, Thorium, false);
	// SAM : aucun sous-produit.
}

void PFData::ApplyEquipment()
{
	// ------------------------------------- Équipements sur batterie (2026-12-24) : objets, recettes de l'atelier d'équipement
	{
		const auto GameHover = LoadItem(TEXT("/Game/FactoryGame/Resource/Equipment/HoverPack/BP_EquipmentDescriptorHoverPack.BP_EquipmentDescriptorHoverPack_C"));
		PFEquipment::Apply(GameHover ? UFGItemDescriptor::GetCategory(GameHover) : TSubclassOf<UFGCategory>());
		const TArray<TSoftClassPtr<UObject>> M_Workshop = { In(TEXT("/Game/FactoryGame/Buildable/-Shared/WorkBench/BP_WorkshopComponent.BP_WorkshopComponent_C")) };
		const auto Supra = TSubclassOf<UFGItemDescriptor>(UPFDesc_AimantSupra::StaticClass());
		const auto Laser = TSubclassOf<UFGItemDescriptor>(UPFDesc_EmetteurLaser::StaticClass());
		const auto Photonic = TSubclassOf<UFGItemDescriptor>(UPFDesc_BatteriePhotonique::StaticClass());
		const FText NoTitle;
		CDO<UPFRecipe_HoverMk2>()->PFSet(NoTitle, { Amt(GameHover, 1), Amt(TurboMotor, 8), Amt(Supra, 10), Amt(Photonic, 2) }, { Amt(UPFDesc_HoverMk2::StaticClass(), 1) }, 60.f, M_Workshop);
		const auto GameBlades = LoadItem(TEXT("/Game/FactoryGame/Resource/Equipment/JumpingStilts/BP_EquipmentDescriptorJumpingStilts.BP_EquipmentDescriptorJumpingStilts_C"));
		CDO<UPFRecipe_LamesMk2>()->PFSet(NoTitle, { Amt(GameBlades, 1), Amt(TurboMotor, 2), Amt(Supra, 4), Amt(Photonic, 1) }, { Amt(UPFDesc_LamesMk2::StaticClass(), 1) }, 60.f, M_Workshop);
		CDO<UPFRecipe_Bouclier>()->PFSet(NoTitle, { Amt(Supra, 8), Amt(ComputerSuper, 2), Amt(Battery, 20), Amt(AluminumCasing, 40) }, { Amt(UPFDesc_Bouclier::StaticClass(), 1) }, 60.f, M_Workshop);
		CDO<UPFRecipe_PistoletLaser>()->PFSet(NoTitle, { Amt(Laser, 2), Amt(Photonic, 2), Amt(HSConnector, 20), Amt(RadioControl, 2) }, { Amt(UPFDesc_PistoletLaser::StaticClass(), 1) }, 60.f, M_Workshop);

		// Nobélisques (2026-12-24) : à l'atelier ou à la façonneuse, comme celles du jeu. Recette du trou noir fixée le 11/12.
		const TArray<TSoftClassPtr<UObject>> M_Nobelisk = { M_Workshop[0], In(TEXT("/Game/FactoryGame/Buildable/Factory/ManufacturerMk1/Build_ManufacturerMk1.Build_ManufacturerMk1_C")) };
		const auto Nobelisk = LoadItem(TEXT("/Game/FactoryGame/Resource/Parts/NobeliskExplosive/Desc_NobeliskExplosive.Desc_NobeliskExplosive_C"));
		const auto NobeliskNuke = LoadItem(TEXT("/Game/FactoryGame/Equipment/NobeliskDetonator/Ammo/Desc_NobeliskNuke.Desc_NobeliskNuke_C"));
		PFNobelisks::Apply();
		CDO<UPFRecipe_NobeliskTrouNoir>()->PFSet(NoTitle, { Amt(TrouNoirEncapsule, 1), Amt(MatiereExotique, 2), Amt(Nobelisk, 5) }, { Amt(UPFDesc_NobeliskTrouNoir::StaticClass(), 5) }, 120.f, M_Nobelisk);
		CDO<UPFRecipe_NobeliskNeutrons>()->PFSet(NoTitle, { Amt(ChargeNeutrons, 4), Amt(NobeliskNuke, 1), Amt(AluminumCasing, 10) }, { Amt(UPFDesc_NobeliskNeutrons::StaticClass(), 1) }, 120.f, M_Nobelisk);
	}
}

FPFByproduct FPFContent::GetDrillByproduct(TSubclassOf<UFGResourceDescriptor> Resource)
{
	if (!Resource) { return FPFByproduct(); }
	const FPFByproduct* Found = DrillByproducts.Find(Resource->GetPathName());
	return Found ? *Found : FPFByproduct();
}
