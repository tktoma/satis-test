#include "Content/PFContent.h"
#include "Content/PFItems.h"
#include "Content/PFRecipes.h"
#include "PFBalance.h"
#include "FGResourceSinkSettings.h"
#include "Engine/DataTable.h"
#include "Buildables/PFBuildables.h"
#include "FGCategory.h"
#include "Buildables/FGBuildable.h"
#include "Buildables/FGBuildableGeneratorFuel.h"
#include "Engine/Texture2D.h"
#include "UObject/UObjectHash.h"

#define LOCTEXT_NAMESPACE "ProjetFusion"

bool FPFContent::bApplied = false;
TMap<FString, FPFByproduct> FPFContent::DrillByproducts;
TMap<UClass*, UClass*> FPFContent::ConveyorLooks;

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

void FPFContent::EnsureConveyorItemIndices()
{
	for (const TPair<UClass*, UClass*>& Look : ConveyorLooks)
	{
		UFGItemDescriptor* Mine = Look.Key ? Look.Key->GetDefaultObject<UFGItemDescriptor>() : nullptr;
		const UFGItemDescriptor* Ref = Look.Value ? Look.Value->GetDefaultObject<UFGItemDescriptor>() : nullptr;
		if (Mine && Ref && Ref->mItemIndex != INDEX_NONE && Mine->mItemIndex != Ref->mItemIndex)
		{
			Mine->mItemIndex = Ref->mItemIndex;
		}
	}
}

// ============================================================ Chemins du jeu
namespace PFPaths
{
	static const TCHAR* Raw = TEXT("/Game/FactoryGame/Resource/RawResources/");
	static const TCHAR* Parts = TEXT("/Game/FactoryGame/Resource/Parts/");
	static const TCHAR* Factory = TEXT("/Game/FactoryGame/Buildable/Factory/");
	static const TCHAR* BuildMenu = TEXT("/Game/FactoryGame/Interface/UI/InGame/BuildMenu/BuildCategories/");

	/** Ex. Asset(Raw, "Water", "Desc_Water") -> /Game/.../Water/Desc_Water.Desc_Water_C */
	static FString Asset(const TCHAR* Root, const FString& Folder, const FString& Name)
	{
		return FString::Printf(TEXT("%s%s/%s.%s_C"), Root, *Folder, *Name, *Name);
	}
	static FString RawRes(const FString& Folder, const FString& Name) { return Asset(Raw, Folder, Name); }
	static FString Part(const FString& Name) { return Asset(Parts, Name, TEXT("Desc_") + Name); }
	static FString Building(const FString& Folder, const FString& Name) { return Asset(Factory, Folder, Name); }

	static const FString BuildGun = TEXT("/Game/FactoryGame/Equipment/BuildGun/BP_BuildGun.BP_BuildGun_C");
	static FString Smelter() { return Building(TEXT("SmelterMk1"), TEXT("Build_SmelterMk1")); }
	static FString Foundry() { return Building(TEXT("FoundryMk1"), TEXT("Build_FoundryMk1")); }
	static FString Constructor() { return Building(TEXT("ConstructorMk1"), TEXT("Build_ConstructorMk1")); }
	static FString Assembler() { return Building(TEXT("AssemblerMk1"), TEXT("Build_AssemblerMk1")); }
	static FString Manufacturer() { return Building(TEXT("ManufacturerMk1"), TEXT("Build_ManufacturerMk1")); }
	static FString Refinery() { return Building(TEXT("OilRefinery"), TEXT("Build_OilRefinery")); }
	static FString Blender() { return Building(TEXT("Blender"), TEXT("Build_Blender")); }
	static FString FuelGenerator() { return Building(TEXT("GeneratorFuel"), TEXT("Build_GeneratorFuel")); }
}

// ================================================================ Utilitaires
namespace
{
	TSubclassOf<UFGItemDescriptor> LoadItem(const FString& Path)
	{
		UClass* Class = TSoftClassPtr<UFGItemDescriptor>(FSoftObjectPath(Path)).LoadSynchronous();
		if (!Class)
		{
			UE_LOG(LogProjetFusion, Error, TEXT("Objet du jeu introuvable : %s"), *Path);
		}
		PFKeepAlive(Class);
		return Class;
	}

	/** Quantité : pour un liquide ou un gaz, Amount est en m³ (converti en unités du jeu, x1000). */
	FItemAmount Amt(TSubclassOf<UFGItemDescriptor> Item, float Amount)
	{
		if (!Item) { return FItemAmount(); }
		const EResourceForm Form = UFGItemDescriptor::GetForm(Item);
		const bool bFluid = Form == EResourceForm::RF_LIQUID || Form == EResourceForm::RF_GAS;
		return FItemAmount(Item, FMath::RoundToInt(bFluid ? Amount * 1000.f : Amount));
	}

	TSoftClassPtr<UObject> In(const FString& Path) { return TSoftClassPtr<UObject>(FSoftObjectPath(Path)); }

	UTexture2D* LoadIcon(const FString& Name)
	{
		const FString Path = FString::Printf(TEXT("/ProjetFusion/Icons/T_%s.T_%s"), *Name, *Name);
		UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		PFKeepAlive(Texture);
		return Texture;
	}

	template<typename T> T* CDO() { return GetMutableDefault<T>(); }
	template<typename T> TSubclassOf<UFGItemDescriptor> I() { return T::StaticClass(); }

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

// ================================================== Descripteurs de bâtiments
namespace PFCat
{
	static FString Production() { return FString(PFPaths::BuildMenu) + TEXT("BC_Production.BC_Production_C"); }
	static FString Power() { return FString(PFPaths::BuildMenu) + TEXT("BC_Power.BC_Power_C"); }
	static FString Organisation() { return FString(PFPaths::BuildMenu) + TEXT("BC_Organization.BC_Organization_C"); }
	static FString Manufacturers() { return FString(PFPaths::BuildMenu) + TEXT("Sub_Production/SC_Manufacturers.SC_Manufacturers_C"); }
	static FString Miners() { return FString(PFPaths::BuildMenu) + TEXT("Sub_Production/SC_Miners.SC_Miners_C"); }
	static FString Generators() { return FString(PFPaths::BuildMenu) + TEXT("Sub_Power/SC_Generators.SC_Generators_C"); }
	static FString Storage() { return FString(PFPaths::BuildMenu) + TEXT("Sub_Organisation/SC_Storage.SC_Storage_C"); }
	static FString Logistics() { return FString(PFPaths::BuildMenu) + TEXT("BC_Logistics.BC_Logistics_C"); }
	static FString Pipes() { return FString(PFPaths::BuildMenu) + TEXT("Sub_Transport/SC_Pipes.SC_Pipes_C"); }
	static FString PipeSupports() { return FString(PFPaths::BuildMenu) + TEXT("Sub_Transport/SC_PipeSupport.SC_PipeSupport_C"); }
}

UPFDescB_Radiateur::UPFDescB_Radiateur() { PFSetup(TEXT("Radiateur"), LOCTEXT("B_Radiateur", "Radiateur"), LOCTEXT("B_Radiateur_D", "Refroidit les machines reliées par câble thermique, contre de l'électricité. Puissance réglable avec le curseur."), PFCat::Manufacturers()); }
UPFDescB_Refroidisseur::UPFDescB_Refroidisseur() { PFSetup(TEXT("Refroidisseur"), LOCTEXT("B_Refroidisseur", "Refroidisseur à fluide"), LOCTEXT("B_Refroidisseur_D", "Refroidit les machines reliées par câble thermique, avec un fluide. Plus le fluide est froid, plus il refroidit."), PFCat::Manufacturers()); }
UPFDescB_TourRefroidissement::UPFDescB_TourRefroidissement() { PFSetup(TEXT("TourRefroidissement"), LOCTEXT("B_Tour", "Tour de refroidissement"), LOCTEXT("B_Tour_D", "Ramène l'eau chaude à froid, sans perte d'eau."), PFCat::Manufacturers()); }
UPFDescB_TurbineVapeur::UPFDescB_TurbineVapeur() { PFSetup(TEXT("TurbineVapeur"), LOCTEXT("B_Turbine", "Turbine à vapeur"), LOCTEXT("B_Turbine_D", "Récupère l'énergie de l'eau chaude : produit de l'électricité, mais ne rend que la moitié de l'eau."), PFCat::Generators()); }
UPFDescB_CollecteurGaz::UPFDescB_CollecteurGaz() { PFSetup(TEXT("CollecteurGaz"), LOCTEXT("B_Collecteur", "Collecteur de gaz"), LOCTEXT("B_Collecteur_D", "Aspire l'air ambiant. Près d'un pilier de gaz toxique ou d'une source d'hélium, il capte aussi ces gaz."), PFCat::Manufacturers()); }
UPFDescB_Cheminee::UPFDescB_Cheminee() { PFSetup(TEXT("Cheminee"), LOCTEXT("B_Cheminee", "Cheminée de dégazage"), LOCTEXT("B_Cheminee_D", "Relâche n'importe quel gaz dans la nature (600 m³/min). Refuse les liquides."), PFCat::Manufacturers()); }
UPFDescB_MachineTri::UPFDescB_MachineTri() { PFSetup(TEXT("MachineTri"), LOCTEXT("B_Tri", "Machine de tri"), LOCTEXT("B_Tri_D", "Sépare les gaz et l'eau lourde. Sert aussi de centrifugeuse pour enrichir l'uranium."), PFCat::Manufacturers()); }
UPFDescB_Electrolyseur::UPFDescB_Electrolyseur() { PFSetup(TEXT("Electrolyseur"), LOCTEXT("B_Electro", "Électrolyseur"), LOCTEXT("B_Electro_D", "Extrait le deutérium de l'eau lourde."), PFCat::Manufacturers()); }
UPFDescB_ModuleForeuse::UPFDescB_ModuleForeuse() { PFSetup(TEXT("ModuleForeuse"), LOCTEXT("B_Module", "Module de foreuse Mk3"), LOCTEXT("B_Module_D", "À placer près d'une foreuse Mk3. Ajoute une 2e sortie (surplus de minerai + sous-produit) et un port de gaz."), PFCat::Miners()); }
UPFDescB_ChambreIrradiation::UPFDescB_ChambreIrradiation() { PFSetup(TEXT("ChambreIrradiation"), LOCTEXT("B_Irr", "Chambre d'irradiation"), LOCTEXT("B_Irr_D", "Irradie le lithium avec des déchets nucléaires pour produire du tritium. Les déchets sont rendus intacts."), PFCat::Manufacturers()); }
UPFDescB_CentraleFusion::UPFDescB_CentraleFusion() { PFSetup(TEXT("CentraleFusion"), LOCTEXT("B_Fusion", "Centrale à fusion"), LOCTEXT("B_Fusion_D", "2 500 MW. Brûle des pastilles D-T, refroidit ses aimants à l'hélium. Allumage : 60 s à 1 500 MW."), PFCat::Generators()); }


// Réseau thermique
UPFDescB_CableThermiqueMk1::UPFDescB_CableThermiqueMk1() { PFSetup(TEXT("CableThermiqueMk1"), LOCTEXT("B_CabMk1", "Câble thermique Mk1"), LOCTEXT("B_CabMk1_D", "Transporte la chaleur des machines vers les refroidisseurs. Débit max : 100 °C. Au-delà : surcharge, le câble se coupe."), PFCat::Pipes()); }
UPFDescB_CableThermiqueMk2::UPFDescB_CableThermiqueMk2() { PFSetup(TEXT("CableThermiqueMk2"), LOCTEXT("B_CabMk2", "Câble thermique Mk2"), LOCTEXT("B_CabMk2_D", "Transporte la chaleur des machines vers les refroidisseurs. Débit max : 250 °C. Au-delà : surcharge, le câble se coupe."), PFCat::Pipes()); }
UPFDescB_CableThermiqueMk3::UPFDescB_CableThermiqueMk3() { PFSetup(TEXT("CableThermiqueMk3"), LOCTEXT("B_CabMk3", "Câble thermique Mk3"), LOCTEXT("B_CabMk3_D", "Transporte la chaleur des machines vers les refroidisseurs. Débit max : 600 °C. Au-delà : surcharge, le câble se coupe."), PFCat::Pipes()); }
UPFDescB_SupportCable::UPFDescB_SupportCable() { PFSetup(TEXT("SupportCable"), LOCTEXT("B_SupCab", "Support de câble thermique"), LOCTEXT("B_SupCab_D", "Support au sol pour câble thermique."), PFCat::PipeSupports()); }
UPFDescB_SupportCableMural::UPFDescB_SupportCableMural() { PFSetup(TEXT("SupportCableMural"), LOCTEXT("B_SupCabM", "Support mural de câble thermique"), LOCTEXT("B_SupCabM_D", "Support à fixer au mur pour câble thermique."), PFCat::PipeSupports()); }
UPFDescB_SupportCablePlafond::UPFDescB_SupportCablePlafond() { PFSetup(TEXT("SupportCablePlafond"), LOCTEXT("B_SupCabP", "Support de plafond de câble thermique"), LOCTEXT("B_SupCabP_D", "Support à fixer au plafond pour câble thermique."), PFCat::PipeSupports()); }
UPFDescB_FusionneurThermique::UPFDescB_FusionneurThermique() { PFSetup(TEXT("FusionneurThermique"), LOCTEXT("B_FusTh", "Jonction thermique"), LOCTEXT("B_FusTh_D", "Relie jusqu'à 4 câbles thermiques. La chaleur circule librement entre tous les câbles branchés."), PFCat::Pipes()); }

// ============================================================ Cases de fluide
namespace PFFluid
{
	FProperty* FluidDefaultProp() { static FProperty* Prop = FindFProperty<FProperty>(AFGBuildableFactory::StaticClass(), TEXT("mFluidStackSizeDefault")); return Prop; }
	FIntProperty* FluidMultiplierProp() { static FIntProperty* Prop = FindFProperty<FIntProperty>(AFGBuildableFactory::StaticClass(), TEXT("mFluidStackSizeMultiplier")); return Prop; }

	/** Case de fluide = 50 m³ x Multiplier. */
	void SetFactoryFluidStack(AFGBuildableFactory* Factory, int32 Multiplier)
	{
		if (!Factory) { return; }
		if (FProperty* Prop = FluidDefaultProp()) { *Prop->ContainerPtrToValuePtr<uint8>(Factory) = static_cast<uint8>(EStackSize::SS_FLUID); }
		if (FIntProperty* Prop = FluidMultiplierProp()) { Prop->SetPropertyValue_InContainer(Factory, Multiplier); }
	}

	/** Capacité d'une case de fluide de la machine, en unités du jeu (1 m³ = 1000). */
	int32 GetFactoryFluidCapacity(const AFGBuildableFactory* Factory)
	{
		const FProperty* DefaultProp = FluidDefaultProp();
		const FIntProperty* MultProp = FluidMultiplierProp();
		const EStackSize Size = DefaultProp ? static_cast<EStackSize>(*DefaultProp->ContainerPtrToValuePtr<uint8>(Factory)) : EStackSize::SS_FLUID;
		const int32 Multiplier = MultProp ? FMath::Max(1, MultProp->GetPropertyValue_InContainer(Factory)) : 1;
		return PFStackSizeValue(Size) * Multiplier;
	}

	/**
	 * Vérifie que chaque recette du mod tient dans les cases des machines qui la fabriquent :
	 * quantité par cycle > case -> la machine ne démarre jamais (avertissement) ;
	 * > moitié de la case -> moins de 2 cycles de réserve (simple information).
	 */
	void CheckRecipeCapacities()
	{
		TArray<UClass*> Classes;
		GetDerivedClasses(UPFRecipeBase::StaticClass(), Classes);
		int32 Problems = 0;
		for (UClass* Class : Classes)
		{
			if (Class->HasAnyClassFlags(CLASS_Abstract)) { continue; }
			const UPFRecipeBase* Recipe = Class->GetDefaultObject<UPFRecipeBase>();
			for (const TSoftClassPtr<UObject>& ProducerPtr : Recipe->PFGetProducedIn())
			{
				UClass* Producer = ProducerPtr.LoadSynchronous();
				if (!Producer || !Producer->IsChildOf(AFGBuildableFactory::StaticClass())) { continue; }
				const int32 FluidCapacity = GetFactoryFluidCapacity(Producer->GetDefaultObject<AFGBuildableFactory>());

				auto Check = [&](const TArray<FItemAmount>& Amounts, const TCHAR* Side)
				{
					for (const FItemAmount& Amount : Amounts)
					{
						if (!Amount.ItemClass) { continue; }
						const EResourceForm Form = UFGItemDescriptor::GetForm(Amount.ItemClass);
						const bool bFluid = Form == EResourceForm::RF_LIQUID || Form == EResourceForm::RF_GAS;
						const int32 Capacity = bFluid ? FluidCapacity : UFGItemDescriptor::GetStackSize(Amount.ItemClass);
						if (Capacity <= 0) { continue; }
						const float Shown = bFluid ? Amount.Amount / 1000.f : Amount.Amount;
						const float ShownCapacity = bFluid ? Capacity / 1000.f : Capacity;
						if (Amount.Amount > Capacity)
						{
							++Problems;
							UE_LOG(LogProjetFusion, Warning, TEXT("Recette %s (%s) : %s %.1f par cycle > case de %.0f -> la machine ne démarrera jamais"),
								*Class->GetName(), *Producer->GetName(), Side, Shown, ShownCapacity);
						}
						else if (Amount.Amount * 2 > Capacity)
						{
							UE_LOG(LogProjetFusion, Log, TEXT("Recette %s (%s) : %s %.1f par cycle, case de %.0f (moins de 2 cycles de réserve)"),
								*Class->GetName(), *Producer->GetName(), Side, Shown, ShownCapacity);
						}
					}
				};
				Check(Recipe->GetIngredients(), TEXT("entrée"));
				Check(Recipe->GetProducts(), TEXT("sortie"));
			}
		}
		UE_LOG(LogProjetFusion, Display, TEXT("Recettes du mod : %d dépassement(s) de capacité des machines"), Problems);
	}
}

// ===================================================================== Apply
void FPFContent::Apply()
{
	if (bApplied) { return; }
	bApplied = true;
	UE_LOG(LogProjetFusion, Display, TEXT("Projet Fusion : application des données"));

	using namespace PFPaths;

	// ---------------------------------------------------- Objets du jeu utilisés
	const auto Water = LoadItem(RawRes(TEXT("Water"), TEXT("Desc_Water")));
	const auto Nitrogen = LoadItem(RawRes(TEXT("NitrogenGas"), TEXT("Desc_NitrogenGas")));
	const auto OreIron = LoadItem(RawRes(TEXT("OreIron"), TEXT("Desc_OreIron")));
	const auto OreCopper = LoadItem(RawRes(TEXT("OreCopper"), TEXT("Desc_OreCopper")));
	const auto OreGold = LoadItem(RawRes(TEXT("OreGold"), TEXT("Desc_OreGold")));
	const auto Stone = LoadItem(RawRes(TEXT("Stone"), TEXT("Desc_Stone")));
	const auto Coal = LoadItem(RawRes(TEXT("Coal"), TEXT("Desc_Coal")));
	const auto RawQuartz = LoadItem(RawRes(TEXT("RawQuartz"), TEXT("Desc_RawQuartz")));
	const auto Sulfur = LoadItem(RawRes(TEXT("Sulfur"), TEXT("Desc_Sulfur")));
	const auto OreBauxite = LoadItem(RawRes(TEXT("OreBauxite"), TEXT("Desc_OreBauxite")));
	const auto OreUranium = LoadItem(RawRes(TEXT("OreUranium"), TEXT("Desc_OreUranium")));

	const auto SulfuricAcid = LoadItem(Part(TEXT("SulfuricAcid")));
	const auto IronIngot = LoadItem(Part(TEXT("IronIngot")));
	const auto SteelIngot = LoadItem(Part(TEXT("SteelIngot")));
	const auto Rotor = LoadItem(Part(TEXT("Rotor")));
	const auto Stator = LoadItem(Part(TEXT("Stator")));
	const auto Motor = LoadItem(Part(TEXT("Motor")));
	const auto Wire = LoadItem(Part(TEXT("Wire")));
	const auto Cable = LoadItem(Part(TEXT("Cable")));
	const auto CopperSheet = LoadItem(Part(TEXT("CopperSheet")));
	const auto Plastic = LoadItem(Part(TEXT("Plastic")));
	const auto Rubber = LoadItem(Part(TEXT("Rubber")));
	const auto Computer = LoadItem(Part(TEXT("Computer")));
	const auto ComputerSuper = LoadItem(Part(TEXT("ComputerSuper")));
	const auto AluminumCasing = LoadItem(Part(TEXT("AluminumCasing")));
	const auto AluminumPlate = LoadItem(Part(TEXT("AluminumPlate")));
	const auto HeatSink = LoadItem(Asset(Parts, TEXT("AluminumPlateReinforced"), TEXT("Desc_AluminumPlateReinforced")));
	const auto CoolingSystem = LoadItem(Part(TEXT("CoolingSystem")));
	const auto Battery = LoadItem(Part(TEXT("Battery")));
	const auto HeavyFrame = LoadItem(Part(TEXT("ModularFrameHeavy")));
	const auto FusedFrame = LoadItem(Part(TEXT("ModularFrameFused")));
	const auto ControlRod = LoadItem(Part(TEXT("ElectromagneticControlRod")));
	const auto NuclearWaste = LoadItem(Part(TEXT("NuclearWaste")));
	const auto SteelBeam = LoadItem(Part(TEXT("SteelPlate")));
	const auto SteelPipe = LoadItem(Part(TEXT("SteelPipe")));
	const auto EncasedBeam = LoadItem(Part(TEXT("SteelPlateReinforced")));
	const auto FuelRod = LoadItem(Part(TEXT("NuclearFuelRod")));
	const auto Concrete = LoadItem(Part(TEXT("Cement")));
	const auto Silica = LoadItem(Part(TEXT("Silica")));

	// ---------------------------------------------------------- Objets du mod
	const auto Lithium = I<UPFDesc_Lithium>();
	const auto TerresRares = I<UPFDesc_TerresRares>();
	const auto Laitier = I<UPFDesc_Laitier>();
	const auto BoueRouge = I<UPFDesc_BoueRouge>();
	const auto Bore = I<UPFDesc_Bore>();
	const auto Thorium = I<UPFDesc_Thorium>();
	const auto Glace = I<UPFDesc_Glace>();
	const auto GlaceCarbo = I<UPFDesc_GlaceCarbonique>();
	const auto Aimant = I<UPFDesc_AimantPermanent>();
	const auto AimantSupra = I<UPFDesc_AimantSupra>();
	const auto Pastille = I<UPFDesc_PastilleFusion>();
	const auto UraniumEnrichi = I<UPFDesc_UraniumEnrichi>();
	const auto EauLourde = I<UPFDesc_EauLourde>();
	const auto AzoteLiquide = I<UPFDesc_AzoteLiquide>();
	const auto EauChaude = I<UPFDesc_EauChaude>();
	const auto Air = I<UPFDesc_AirAmbiant>();
	const auto Oxygene = I<UPFDesc_Oxygene>();
	const auto Argon = I<UPFDesc_Argon>();
	const auto GazToxique = I<UPFDesc_GazToxique>();
	const auto Deuterium = I<UPFDesc_Deuterium>();
	const auto Tritium = I<UPFDesc_Tritium>();
	const auto Helium = I<UPFDesc_Helium>();
	const auto GazHelium = I<UPFDesc_GazHelium>();
	const auto CO2 = I<UPFDesc_CO2>();
	const auto Methane = I<UPFDesc_Methane>();
	const auto UF6 = I<UPFDesc_UF6>();

	// --------------------------------------------------------------- Machines
	const TArray<TSoftClassPtr<UObject>> M_Collecteur = { In(BuildPath(TEXT("CollecteurGaz"))) };
	const TArray<TSoftClassPtr<UObject>> M_Tri = { In(BuildPath(TEXT("MachineTri"))) };
	const TArray<TSoftClassPtr<UObject>> M_Electro = { In(BuildPath(TEXT("Electrolyseur"))) };
	const TArray<TSoftClassPtr<UObject>> M_Tour = { In(BuildPath(TEXT("TourRefroidissement"))) };
	const TArray<TSoftClassPtr<UObject>> M_Turbine = { In(BuildPath(TEXT("TurbineVapeur"))) };
	const TArray<TSoftClassPtr<UObject>> M_Refroid = { In(BuildPath(TEXT("Refroidisseur"))) };
	const TArray<TSoftClassPtr<UObject>> M_Irr = { In(BuildPath(TEXT("ChambreIrradiation"))) };
	const TArray<TSoftClassPtr<UObject>> M_Smelter = { In(Smelter()) };
	const TArray<TSoftClassPtr<UObject>> M_Foundry = { In(Foundry()) };
	const TArray<TSoftClassPtr<UObject>> M_Constructor = { In(Constructor()) };
	const TArray<TSoftClassPtr<UObject>> M_Assembler = { In(Assembler()) };
	const TArray<TSoftClassPtr<UObject>> M_Manufacturer = { In(Manufacturer()) };
	const TArray<TSoftClassPtr<UObject>> M_Refinery = { In(Refinery()) };
	const TArray<TSoftClassPtr<UObject>> M_Blender = { In(Blender()) };
	const TArray<TSoftClassPtr<UObject>> M_BuildGun = { In(BuildGun) };
	const FText NoName = FText::GetEmpty();

	// ========================================================== Recettes
	// Collecteur (cycle 6 s)
	CDO<UPFRecipe_AirAmbiant>()->PFSet(LOCTEXT("R_Air", "Air ambiant"), {}, { Amt(Air, 12) }, 6.f, M_Collecteur);
	CDO<UPFRecipe_GazToxique>()->PFSet(LOCTEXT("R_Tox", "Captage de gaz toxique"), {}, { Amt(GazToxique, 6) }, 6.f, M_Collecteur);
	CDO<UPFRecipe_GazToxique>()->bRequiresToxicSite = true;
	CDO<UPFRecipe_GazHelium>()->PFSet(LOCTEXT("R_GazHe", "Captage de gaz riche en hélium"), {}, { Amt(GazHelium, 6) }, 6.f, M_Collecteur);
	CDO<UPFRecipe_GazHelium>()->bRequiresHeliumSite = true;

	// Machine de tri
	CDO<UPFRecipe_TriAir>()->PFSet(LOCTEXT("R_TriAir", "Séparation de l'air"), { Amt(Air, 10) }, { Amt(Nitrogen, 7.8f), Amt(Oxygene, 2.1f), Amt(Argon, 0.1f) }, 6.f, M_Tri);
	// Même débit qu'avant (240 m³/min d'eau -> 3 m³/min d'eau lourde), mais 40 m³ par cycle au lieu de 240 :
	// 240 m³ ne tenaient dans aucune case de fluide (50 m³, 100 m³ pour la machine de tri), la machine ne démarrait jamais.
	CDO<UPFRecipe_TriEauLourde>()->PFSet(LOCTEXT("R_TriEL", "Séparation de l'eau lourde"), { Amt(Water, 40) }, { Amt(EauLourde, 0.5f) }, 10.f, M_Tri);
	CDO<UPFRecipe_TriHelium>()->PFSet(LOCTEXT("R_TriHe", "Séparation de l'hélium"), { Amt(GazHelium, 10) }, { Amt(Helium, 3), Amt(Methane, 7) }, 6.f, M_Tri);
	CDO<UPFRecipe_TriUF6>()->PFSet(LOCTEXT("R_TriUF6", "Centrifugation de l'UF6"), { Amt(UF6, 10) }, { Amt(UraniumEnrichi, 2) }, 12.f, M_Tri);

	// Raffinerie du jeu (ancien convertisseur)
	CDO<UPFRecipe_LiquefactionAzote>()->PFSet(LOCTEXT("R_LiqN", "Liquéfaction de l'azote"), { Amt(Nitrogen, 10) }, { Amt(AzoteLiquide, 5) }, 6.f, M_Refinery);
	CDO<UPFRecipe_VaporisationAzote>()->PFSet(LOCTEXT("R_VapN", "Vaporisation de l'azote"), { Amt(AzoteLiquide, 5) }, { Amt(Nitrogen, 10) }, 4.f, M_Refinery);
	CDO<UPFRecipe_UF6>()->PFSet(LOCTEXT("R_UF6", "Hexafluorure d'uranium"), { Amt(OreUranium, 5), Amt(SulfuricAcid, 2) }, { Amt(UF6, 5) }, 6.f, M_Refinery);

	// Mélangeur du jeu (ancien laveur), électrolyse, tour, turbine
	CDO<UPFRecipe_Laveur>()->PFSet(LOCTEXT("R_Laveur", "Lavage du gaz toxique"), { Amt(GazToxique, 6), Amt(Water, 2) }, { Amt(SulfuricAcid, 2) }, 6.f, M_Blender);
	CDO<UPFRecipe_Electrolyse>()->PFSet(LOCTEXT("R_Electro", "Électrolyse de l'eau lourde"), { Amt(EauLourde, 2) }, { Amt(Deuterium, 2), Amt(Oxygene, 1) }, 6.f, M_Electro);
	CDO<UPFRecipe_Glace>()->PFSet(LOCTEXT("R_Glace", "Glace"), { Amt(Water, 4) }, { Amt(Glace, 4) }, 4.f, M_Refinery); // raffinerie du jeu (plus de congélateur)
	CDO<UPFRecipe_GlaceCarbonique>()->PFSet(LOCTEXT("R_GlaceC", "Glace carbonique"), { Amt(CO2, 6) }, { Amt(GlaceCarbo, 3) }, 4.f, M_Refinery); // raffinerie du jeu (plus de congélateur)
	CDO<UPFRecipe_TourRefroidissement>()->PFSet(LOCTEXT("R_Tour", "Refroidissement de l'eau"), { Amt(EauChaude, 10) }, { Amt(Water, 10) }, 6.f, M_Tour); // aucune perte (décision tktoma)
	CDO<UPFRecipe_TurbineVapeur>()->PFSet(LOCTEXT("R_Turbine", "Détente de la vapeur"), { Amt(EauChaude, 10) }, { Amt(Water, 5) }, 6.f, M_Turbine); // perd la moitié de l'eau : la tour (10 → 10) reste utile pour recycler

	// Refroidisseur à fluide (capacité en °C retirés aux machines proches)
	CDO<UPFRecipe_Refroid_Eau>()->PFSet(LOCTEXT("R_RfEau", "Refroidissement à l'eau"), { Amt(Water, 6) }, { Amt(EauChaude, 6) }, 6.f, M_Refroid);
	CDO<UPFRecipe_Refroid_Eau>()->CoolingCapacity = PFBalance::Cooling_Water;
	CDO<UPFRecipe_Refroid_Glace>()->PFSet(LOCTEXT("R_RfGlace", "Refroidissement à la glace"), { Amt(Glace, 3) }, { Amt(Water, 3) }, 6.f, M_Refroid);
	CDO<UPFRecipe_Refroid_Glace>()->CoolingCapacity = PFBalance::Cooling_Ice;
	CDO<UPFRecipe_Refroid_GlaceCarbonique>()->PFSet(LOCTEXT("R_RfGC", "Refroidissement à la glace carbonique"), { Amt(GlaceCarbo, 2) }, { Amt(CO2, 4) }, 6.f, M_Refroid);
	CDO<UPFRecipe_Refroid_GlaceCarbonique>()->CoolingCapacity = PFBalance::Cooling_DryIce;
	CDO<UPFRecipe_Refroid_EauLourde>()->PFSet(LOCTEXT("R_RfEL", "Refroidissement à l'eau lourde"), { Amt(EauLourde, 2) }, { Amt(EauLourde, 1.9f) }, 6.f, M_Refroid);
	CDO<UPFRecipe_Refroid_EauLourde>()->CoolingCapacity = PFBalance::Cooling_HeavyWater;
	CDO<UPFRecipe_Refroid_Azote>()->PFSet(LOCTEXT("R_RfN", "Refroidissement à l'azote liquide"), { Amt(AzoteLiquide, 2) }, { Amt(Nitrogen, 4) }, 6.f, M_Refroid);
	CDO<UPFRecipe_Refroid_Azote>()->CoolingCapacity = PFBalance::Cooling_LiquidNitrogen;

	// Fusion
	// Les déchets nucléaires servent de source de neutrons : rendus 1 pour 1 (idée de tktoma, 2026-12-09 ; remplace la zone « centrale à 50 m »).
	CDO<UPFRecipe_Tritium>()->PFSet(LOCTEXT("R_Tritium", "Tritium"), { Amt(Lithium, 5), Amt(NuclearWaste, 5) }, { Amt(Tritium, 1), Amt(NuclearWaste, 5) }, 12.f, M_Irr);
	CDO<UPFRecipe_AimantPermanent>()->PFSet(NoName, { Amt(TerresRares, 5), Amt(SteelIngot, 2) }, { Amt(Aimant, 2) }, 12.f, M_Assembler);
	CDO<UPFRecipe_AimantSupra>()->PFSet(NoName, { Amt(Aimant, 4), Amt(HeatSink, 1), Amt(Cable, 20), Amt(CoolingSystem, 2) }, { Amt(AimantSupra, 1) }, 30.f, M_Manufacturer);
	CDO<UPFRecipe_PastilleFusion>()->PFSet(NoName, { Amt(Deuterium, 2), Amt(Tritium, 2), Amt(Bore, 1) }, { Amt(Pastille, 1) }, 12.f, M_Blender);

	// Sous-produits et recettes alternatives
	CDO<UPFRecipe_FerRecupere>()->PFSet(LOCTEXT("R_FerRec", "Fer récupéré"), { Amt(Laitier, 4) }, { Amt(IronIngot, 1) }, 4.f, M_Smelter);
	CDO<UPFRecipe_FerMagnetique>()->PFSet(LOCTEXT("R_FerMag", "Fer récupéré magnétique"), { Amt(Laitier, 4), Amt(Aimant, 1) }, { Amt(IronIngot, 3) }, 4.f, M_Foundry);
	CDO<UPFRecipe_BetonLaitier>()->PFSet(LOCTEXT("R_BetonL", "Béton de laitier"), { Amt(Laitier, 3) }, { Amt(Concrete, 1) }, 4.f, M_Constructor);
	CDO<UPFRecipe_TerresRaresSecours>()->PFSet(LOCTEXT("R_TRSec", "Terres rares de boue rouge"), { Amt(BoueRouge, 10), Amt(Water, 5) }, { Amt(TerresRares, 1) }, 12.f, M_Refinery);
	CDO<UPFRecipe_AltBatterieLithium>()->PFSet(LOCTEXT("R_AltBat", "Alternative : batterie au lithium"), { Amt(Lithium, 3), Amt(AluminumCasing, 1), Amt(SulfuricAcid, 2) }, { Amt(Battery, 1) }, 3.f, M_Blender);
	CDO<UPFRecipe_AltAcierOxygene>()->PFSet(LOCTEXT("R_AltAcier", "Alternative : acier à l'oxygène"), { Amt(OreIron, 3), Amt(Oxygene, 2) }, { Amt(SteelIngot, 3) }, 4.f, M_Blender);
	CDO<UPFRecipe_AltPoutreArgon>()->PFSet(LOCTEXT("R_AltPoutre", "Alternative : poutre soudée à l'argon"), { Amt(SteelIngot, 4), Amt(Argon, 1) }, { Amt(SteelBeam, 2) }, 4.f, M_Blender);
	CDO<UPFRecipe_AltBarreControleBore>()->PFSet(LOCTEXT("R_AltBore", "Alternative : barre de contrôle au bore"), { Amt(Bore, 5), Amt(Stator, 2) }, { Amt(ControlRod, 2) }, 30.f, M_Assembler);
	CDO<UPFRecipe_AltPlastiqueMethane>()->PFSet(LOCTEXT("R_AltPlast", "Alternative : plastique au méthane"), { Amt(Methane, 3), Amt(Water, 1) }, { Amt(Plastic, 2) }, 6.f, M_Blender);
	CDO<UPFRecipe_AltBarreUranium>()->PFSet(LOCTEXT("R_AltBarreU", "Alternative : barre d'uranium enrichi"), { Amt(UraniumEnrichi, 25), Amt(EncasedBeam, 5), Amt(ControlRod, 3) }, { Amt(FuelRod, 1) }, 120.f, M_Manufacturer);
	CDO<UPFRecipe_AltBarreThorium>()->PFSet(LOCTEXT("R_AltBarreTh", "Alternative : barre au thorium"), { Amt(Thorium, 20), Amt(UraniumEnrichi, 10), Amt(EncasedBeam, 5), Amt(ControlRod, 3) }, { Amt(FuelRod, 1) }, 120.f, M_Manufacturer);

	// ========================================================== Bâtiments
	struct FBuildingDef { UPFBuildingDescBase* Desc; UPFRecipeBase* Recipe; TArray<FItemAmount> Cost; };
	const TArray<FBuildingDef> Buildings = {
		{ CDO<UPFDescB_Radiateur>(), CDO<UPFBuild_Radiateur>(), { Amt(CopperSheet, 8), Amt(Rotor, 4), Amt(Wire, 20) } },
		{ CDO<UPFDescB_Refroidisseur>(), CDO<UPFBuild_Refroidisseur>(), { Amt(SteelPipe, 10), Amt(Motor, 4), Amt(CopperSheet, 10) } },
		{ CDO<UPFDescB_TourRefroidissement>(), CDO<UPFBuild_TourRefroidissement>(), { Amt(Concrete, 30), Amt(SteelPipe, 10), Amt(Motor, 4) } },
		{ CDO<UPFDescB_TurbineVapeur>(), CDO<UPFBuild_TurbineVapeur>(), { Amt(HeavyFrame, 4), Amt(Motor, 8), Amt(Rotor, 20) } },
		{ CDO<UPFDescB_CollecteurGaz>(), CDO<UPFBuild_CollecteurGaz>(), { Amt(SteelPipe, 10), Amt(Motor, 5), Amt(Rubber, 10) } },
		{ CDO<UPFDescB_Cheminee>(), CDO<UPFBuild_Cheminee>(), { Amt(SteelPipe, 20), Amt(Concrete, 20) } },
		{ CDO<UPFDescB_MachineTri>(), CDO<UPFBuild_MachineTri>(), { Amt(HeavyFrame, 4), Amt(Computer, 10), Amt(AluminumCasing, 10) } },
		{ CDO<UPFDescB_Electrolyseur>(), CDO<UPFBuild_Electrolyseur>(), { Amt(HeavyFrame, 4), Amt(Computer, 10), Amt(Cable, 50) } },
		{ CDO<UPFDescB_ModuleForeuse>(), CDO<UPFBuild_ModuleForeuse>(), { Amt(HeavyFrame, 4), Amt(Motor, 8), Amt(Computer, 10) } },
		{ CDO<UPFDescB_ChambreIrradiation>(), CDO<UPFBuild_ChambreIrradiation>(), { Amt(HeavyFrame, 10), Amt(EncasedBeam, 20), Amt(ControlRod, 5) } },
		{ CDO<UPFDescB_CentraleFusion>(), CDO<UPFBuild_CentraleFusion>(), { Amt(FusedFrame, 20), Amt(ComputerSuper, 50), Amt(AimantSupra, 20), Amt(CoolingSystem, 50) } },
		// Réseau thermique (câbles : coût par mètre, comme les tuyaux)
		{ CDO<UPFDescB_CableThermiqueMk1>(), CDO<UPFBuild_CableThermiqueMk1>(), { Amt(CopperSheet, 1), Amt(Wire, 2) } },
		{ CDO<UPFDescB_CableThermiqueMk2>(), CDO<UPFBuild_CableThermiqueMk2>(), { Amt(CopperSheet, 1), Amt(Rubber, 1), Amt(Cable, 1) } },
		{ CDO<UPFDescB_CableThermiqueMk3>(), CDO<UPFBuild_CableThermiqueMk3>(), { Amt(AluminumPlate, 1), Amt(Rubber, 1), Amt(Cable, 2) } },
		{ CDO<UPFDescB_SupportCable>(), CDO<UPFBuild_SupportCable>(), { Amt(Concrete, 2), Amt(CopperSheet, 1) } },
		{ CDO<UPFDescB_SupportCableMural>(), CDO<UPFBuild_SupportCableMural>(), { Amt(CopperSheet, 2) } },
		{ CDO<UPFDescB_SupportCablePlafond>(), CDO<UPFBuild_SupportCablePlafond>(), { Amt(CopperSheet, 2) } },
		{ CDO<UPFDescB_FusionneurThermique>(), CDO<UPFBuild_FusionneurThermique>(), { Amt(CopperSheet, 4), Amt(Rotor, 1) } },
	};

	for (const FBuildingDef& Def : Buildings)
	{
		UPFBuildingDescBase* Desc = Def.Desc;
		UClass* BuildClass = TSoftClassPtr<AFGBuildable>(FSoftObjectPath(BuildPath(Desc->AssetName))).LoadSynchronous();
		if (BuildClass)
		{
			Desc->PFSetBuildable(BuildClass);
			// Consommation électrique imposée (équilibrage centralisé dans PFBalance).
			const float PowerMW = PFBalance::GetBuildingPowerMW(Desc->AssetName);
			if (PowerMW >= 0.f && BuildClass->IsChildOf(AFGBuildableFactory::StaticClass()))
			{
				PFSetFactoryPowerConsumption(BuildClass->GetDefaultObject<AFGBuildableFactory>(), PowerMW);
			}
			// Taille des cases de fluide imposée (même principe).
			const int32 FluidMultiplier = PFBalance::GetBuildingFluidMultiplier(Desc->AssetName);
			if (FluidMultiplier > 0 && BuildClass->IsChildOf(AFGBuildableFactory::StaticClass()))
			{
				PFFluid::SetFactoryFluidStack(BuildClass->GetDefaultObject<AFGBuildableFactory>(), FluidMultiplier);
			}
		}
		else
		{
			UE_LOG(LogProjetFusion, Warning, TEXT("Blueprint manquant : %s (le bâtiment ne sera pas constructible)"), *BuildPath(Desc->AssetName));
		}

		const bool bPower = Desc->SubCategoryPath.Contains(TEXT("Sub_Power"));
		const bool bStorage = Desc->SubCategoryPath.Contains(TEXT("Sub_Organisation"));
		const bool bLogistics = Desc->SubCategoryPath.Contains(TEXT("Sub_Transport"));
		const FString CatPath = bPower ? PFCat::Power() : (bStorage ? PFCat::Organisation() : (bLogistics ? PFCat::Logistics() : PFCat::Production()));
		UClass* Cat = TSoftClassPtr<UFGCategory>(FSoftObjectPath(CatPath)).LoadSynchronous();
		UClass* SubCat = TSoftClassPtr<UFGCategory>(FSoftObjectPath(Desc->SubCategoryPath)).LoadSynchronous();
		Desc->PFSetCategories(Cat, SubCat);

		if (UTexture2D* Icon = LoadIcon(Desc->AssetName))
		{
			UFGItemDescriptor::SetSmallIcon(Desc->GetClass(), Icon);
			UFGItemDescriptor::SetBigIcon(Desc->GetClass(), Icon);
		}

		Def.Recipe->PFSet(FText::GetEmpty(), Def.Cost, { FItemAmount(Desc->GetClass(), 1) }, 1.f, M_BuildGun);
	}

	// ============================================================ Jalons
	CDO<UPFSchematic_Thermodynamique>()->PFSet(
		LOCTEXT("S_Thermo", "Projet Fusion I : Thermodynamique"),
		LOCTEXT("S_Thermo_D", "Les machines chauffent quand on les pousse. Voici de quoi les refroidir : radiateurs, refroidisseurs et câbles thermiques."),
		5,
		{ Amt(Motor, 100), Amt(Plastic, 300), Amt(Rubber, 300) },
		{ UPFBuild_Radiateur::StaticClass(), UPFBuild_Refroidisseur::StaticClass(), UPFBuild_TourRefroidissement::StaticClass(),
		  UPFRecipe_Glace::StaticClass(), UPFRecipe_Refroid_Eau::StaticClass(), UPFRecipe_Refroid_Glace::StaticClass(),
		  UPFRecipe_TourRefroidissement::StaticClass(),
		  UPFBuild_CableThermiqueMk1::StaticClass(), UPFBuild_SupportCable::StaticClass(), UPFBuild_SupportCableMural::StaticClass(),
		  UPFBuild_SupportCablePlafond::StaticClass(), UPFBuild_FusionneurThermique::StaticClass() },
		300.f);

	CDO<UPFSchematic_Gaz>()->PFSet(
		LOCTEXT("S_Gaz", "Projet Fusion II : Gaz"),
		LOCTEXT("S_Gaz_D", "Collecte, tri, stockage et conversion des gaz. Module de foreuse et ses sous-produits."),
		7,
		{ Amt(Computer, 200), Amt(AluminumCasing, 500), Amt(HeavyFrame, 100) },
		{ UPFBuild_CableThermiqueMk2::StaticClass(), UPFBuild_TurbineVapeur::StaticClass(), UPFRecipe_TurbineVapeur::StaticClass(), UPFBuild_CollecteurGaz::StaticClass(), UPFBuild_Cheminee::StaticClass(),
		  UPFBuild_MachineTri::StaticClass(),
		  UPFBuild_Electrolyseur::StaticClass(), UPFBuild_ModuleForeuse::StaticClass(),
		  UPFRecipe_AirAmbiant::StaticClass(), UPFRecipe_GazToxique::StaticClass(), UPFRecipe_GazHelium::StaticClass(),
		  UPFRecipe_TriAir::StaticClass(), UPFRecipe_TriEauLourde::StaticClass(), UPFRecipe_TriHelium::StaticClass(), UPFRecipe_TriUF6::StaticClass(),
		  UPFRecipe_LiquefactionAzote::StaticClass(), UPFRecipe_VaporisationAzote::StaticClass(), UPFRecipe_UF6::StaticClass(),
		  UPFRecipe_Laveur::StaticClass(), UPFRecipe_Electrolyse::StaticClass(), UPFRecipe_GlaceCarbonique::StaticClass(),
		  UPFRecipe_Refroid_GlaceCarbonique::StaticClass(), UPFRecipe_Refroid_EauLourde::StaticClass(), UPFRecipe_Refroid_Azote::StaticClass(),
		  UPFRecipe_AimantPermanent::StaticClass(), UPFRecipe_FerRecupere::StaticClass(), UPFRecipe_FerMagnetique::StaticClass(),
		  UPFRecipe_BetonLaitier::StaticClass(), UPFRecipe_TerresRaresSecours::StaticClass(), UPFRecipe_AltBatterieLithium::StaticClass(),
		  UPFRecipe_AltAcierOxygene::StaticClass(), UPFRecipe_AltPoutreArgon::StaticClass(), UPFRecipe_AltBarreControleBore::StaticClass(),
		  UPFRecipe_AltPlastiqueMethane::StaticClass(), UPFRecipe_AltBarreUranium::StaticClass(), UPFRecipe_AltBarreThorium::StaticClass() },
		600.f);

	CDO<UPFSchematic_ThermoAvancee>()->PFSet(
		LOCTEXT("S_ThermoAv", "Projet Fusion : Thermodynamique avancée"),
		LOCTEXT("S_ThermoAv_D", "Chaque emplacement d'overclock accepte 2 Power Shards : 6 shards permettent 400 %. Câble thermique Mk3. Attention à la chaleur !"),
		7,
		{ Amt(HeatSink, 100), Amt(Computer, 50), Amt(CoolingSystem, 50) },
		{ UPFBuild_CableThermiqueMk3::StaticClass() },
		300.f);

	CDO<UPFSchematic_Fusion>()->PFSet(
		LOCTEXT("S_Fusion", "Projet Fusion III : Fusion"),
		LOCTEXT("S_Fusion_D", "Tritium, aimants supraconducteurs et centrale à fusion."),
		9,
		{ Amt(FusedFrame, 100), Amt(ComputerSuper, 100), Amt(CoolingSystem, 50) },
		{ UPFBuild_ChambreIrradiation::StaticClass(), UPFBuild_CentraleFusion::StaticClass(),
		  UPFRecipe_Tritium::StaticClass(), UPFRecipe_AimantSupra::StaticClass(), UPFRecipe_PastilleFusion::StaticClass() },
		900.f);

	// ------------------------------------------- Catégorie et icône des jalons
	{
		UClass* SchematicCategory = TSoftClassPtr<UObject>(FSoftObjectPath(TEXT("/Game/FactoryGame/Schematics/SchematicCategories/SC_Production.SC_Production_C"))).LoadSynchronous();
		UClass* IconSourceClass = TSoftClassPtr<UObject>(FSoftObjectPath(TEXT("/Game/FactoryGame/Schematics/Progression/Schematic_5-1.Schematic_5-1_C"))).LoadSynchronous();
		PFKeepAlive(SchematicCategory);
		PFKeepAlive(IconSourceClass);
		const UFGSchematic* IconSource = IconSourceClass ? Cast<UFGSchematic>(IconSourceClass->GetDefaultObject()) : nullptr;
		const TPair<UPFSchematicBase*, const TCHAR*> Looks[] = {
			{ CDO<UPFSchematic_Thermodynamique>(), TEXT("Schematic_Thermodynamique") },
			{ CDO<UPFSchematic_Gaz>(), TEXT("Schematic_Gaz") },
			{ CDO<UPFSchematic_ThermoAvancee>(), TEXT("Schematic_ThermoAvancee") },
			{ CDO<UPFSchematic_Fusion>(), TEXT("Schematic_Fusion") },
		};
		for (const TPair<UPFSchematicBase*, const TCHAR*>& Look : Looks)
		{
			Look.Key->PFSetLook(SchematicCategory, IconSource, LoadIcon(Look.Value));
		}
	}

	// ============================================================== Catégories
	// Le menu de recettes des machines range chaque recette dans la catégorie de son produit ;
	// une recette dont le produit n'a pas de catégorie n'y apparaît pas du tout.
	{
		for (UClass* Base : { UPFItemBase::StaticClass(), UPFResourceBase::StaticClass() })
		{
			TArray<UClass*> Classes;
			GetDerivedClasses(Base, Classes);
			for (UClass* Class : Classes)
			{
				if (Class->HasAnyClassFlags(CLASS_Abstract)) { continue; }
				if (UPFItemBase* Item = Cast<UPFItemBase>(Class->GetDefaultObject())) { Item->PFSetCategory(UPFItemCategory_ProjetFusion::StaticClass()); Item->PFResetStackSizeCache(); }
				else if (UPFResourceBase* Res = Cast<UPFResourceBase>(Class->GetDefaultObject())) { Res->PFSetCategory(UPFItemCategory_ProjetFusion::StaticClass()); Res->PFResetStackSizeCache(); }

				// Taille de pile : le cache est calculé à la création du CDO, avant que les réglages du jeu
				// soient chargés → 0, et aucune case n'accepte l'objet (raffinerie bloquée sur la glace).
				// PFResetStackSizeCache (juste au-dessus) fixe la valeur standard (200 pour SS_BIG, etc.) :
				// le recalcul par le jeu échoue pour nos objets (renvoyait -1).
				const int32 StackSize = UFGItemDescriptor::GetStackSize(Class);
				UE_LOG(LogProjetFusion, Log, TEXT("Taille de pile %s : %d"), *Class->GetName(), StackSize);
			}
		}
		TArray<UClass*> RecipeClasses;
		GetDerivedClasses(UPFRecipeBase::StaticClass(), RecipeClasses);
		for (UClass* Class : RecipeClasses)
		{
			UPFRecipeBase* Recipe = Class->HasAnyClassFlags(CLASS_Abstract) ? nullptr : Cast<UPFRecipeBase>(Class->GetDefaultObject());
			if (Recipe && Recipe->CoolingCapacity > 0.f)
			{
				Recipe->PFSetCategory(UPFItemCategory_Refroidissement::StaticClass());
				Recipe->PFSetMenuPriority(Recipe->CoolingCapacity); // du plus faible au plus fort
			}
		}
	}

	// ===================================================== Apparence sur les tapis
	// Les objets solides du mod empruntent le numéro d'affichage d'un objet du jeu (voir EnsureConveyorItemIndices).
	{
		const TPair<UClass*, FString> Looks[] = {
			{ UPFDesc_Glace::StaticClass(), PFPaths::Part(TEXT("QuartzCrystal")) },
			{ UPFDesc_GlaceCarbonique::StaticClass(), PFPaths::Part(TEXT("Silica")) },
			{ UPFDesc_Laitier::StaticClass(), PFPaths::RawRes(TEXT("Stone"), TEXT("Desc_Stone")) },
			{ UPFDesc_BoueRouge::StaticClass(), PFPaths::RawRes(TEXT("OreBauxite"), TEXT("Desc_OreBauxite")) },
			{ UPFDesc_Bore::StaticClass(), PFPaths::RawRes(TEXT("Sulfur"), TEXT("Desc_Sulfur")) },
			{ UPFDesc_Thorium::StaticClass(), PFPaths::RawRes(TEXT("OreUranium"), TEXT("Desc_OreUranium")) },
			{ UPFDesc_UraniumEnrichi::StaticClass(), PFPaths::RawRes(TEXT("OreUranium"), TEXT("Desc_OreUranium")) },
			{ UPFDesc_AimantPermanent::StaticClass(), PFPaths::Part(TEXT("Rotor")) },
			{ UPFDesc_AimantSupra::StaticClass(), PFPaths::Part(TEXT("Rotor")) },
			{ UPFDesc_PastilleFusion::StaticClass(), PFPaths::Part(TEXT("NuclearWaste")) },
			{ UPFDesc_Lithium::StaticClass(), PFPaths::RawRes(TEXT("RawQuartz"), TEXT("Desc_RawQuartz")) },
			{ UPFDesc_TerresRares::StaticClass(), PFPaths::RawRes(TEXT("OreGold"), TEXT("Desc_OreGold")) },
		};
		UClass* Fallback = TSoftClassPtr<UFGItemDescriptor>(FSoftObjectPath(PFPaths::RawRes(TEXT("OreIron"), TEXT("Desc_OreIron")))).LoadSynchronous();
		PFKeepAlive(Fallback);
		for (const TPair<UClass*, FString>& Look : Looks)
		{
			UClass* Ref = TSoftClassPtr<UFGItemDescriptor>(FSoftObjectPath(Look.Value)).LoadSynchronous();
			if (!Ref)
			{
				UE_LOG(LogProjetFusion, Warning, TEXT("Apparence tapis introuvable : %s (repli sur le minerai de fer)"), *Look.Value);
				Ref = Fallback;
			}
			PFKeepAlive(Ref);
			ConveyorLooks.Add(Look.Key, Ref);
		}
		// Tout autre objet solide du mod oublié ci-dessus : minerai de fer.
		for (UClass* Base : { UPFItemBase::StaticClass(), UPFResourceBase::StaticClass() })
		{
			TArray<UClass*> Classes;
			GetDerivedClasses(Base, Classes);
			for (UClass* Class : Classes)
			{
				if (Class->HasAnyClassFlags(CLASS_Abstract) || ConveyorLooks.Contains(Class)) { continue; }
				if (Class->GetDefaultObject<UFGItemDescriptor>()->Form() == EResourceForm::RF_SOLID && Fallback)
				{
					ConveyorLooks.Add(Class, Fallback);
				}
			}
		}
		EnsureConveyorItemIndices();
	}

	// ============================================================== Icônes
	TArray<UClass*> ItemClasses;
	GetDerivedClasses(UPFItemBase::StaticClass(), ItemClasses);
	for (UClass* Class : ItemClasses)
	{
		if (Class->HasAnyClassFlags(CLASS_Abstract)) { continue; }
		if (UTexture2D* Icon = LoadIcon(Class->GetDefaultObject<UPFItemBase>()->IconName))
		{
			UFGItemDescriptor::SetSmallIcon(Class, Icon);
			UFGItemDescriptor::SetBigIcon(Class, Icon);
		}
	}

	// ------------------------------------- Ressources : icône et apparence du gisement
	const UFGResourceDescriptor* IronLook = OreIron ? Cast<UFGResourceDescriptor>(OreIron->GetDefaultObject()) : nullptr;
	const UFGResourceDescriptor* BauxiteLook = OreBauxite ? Cast<UFGResourceDescriptor>(OreBauxite->GetDefaultObject()) : nullptr;
	CDO<UPFDesc_Lithium>()->PFCopyDepositLookFrom(IronLook);
	CDO<UPFDesc_TerresRares>()->PFCopyDepositLookFrom(BauxiteLook);
	for (UPFResourceBase* Res : TArray<UPFResourceBase*>{ CDO<UPFDesc_Lithium>(), CDO<UPFDesc_TerresRares>() })
	{
		if (UTexture2D* Icon = LoadIcon(Res->IconName))
		{
			UFGItemDescriptor::SetSmallIcon(Res->GetClass(), Icon);
			UFGItemDescriptor::SetBigIcon(Res->GetClass(), Icon);
		}
	}

	// ---------------------------------------- Méthane accepté par le générateur à carburant
	if (UClass* FuelGenClass = TSoftClassPtr<AFGBuildableGeneratorFuel>(FSoftObjectPath(FuelGenerator())).LoadSynchronous())
	{
		PFKeepAlive(FuelGenClass);
		if (AFGBuildableGeneratorFuel* FuelGen = Cast<AFGBuildableGeneratorFuel>(FuelGenClass->GetDefaultObject()))
		{
			FFuelGenAccess::DefaultFuels(FuelGen).AddUnique(TSoftClassPtr<UFGItemDescriptor>(Methane.Get()));
		}
	}

	// --------------------------------------------- Sous-produits du module de foreuse
	auto AddByproduct = [](TSubclassOf<UFGItemDescriptor> Resource, TSubclassOf<UFGItemDescriptor> Item, bool bGas)
	{
		if (Resource && Item) { DrillByproducts.Add(Resource->GetPathName(), FPFByproduct{ Item, bGas }); }
	};
	AddByproduct(OreIron, Laitier, false);
	AddByproduct(OreCopper, OreGold, false);
	AddByproduct(Stone, CO2, true);
	AddByproduct(Coal, Methane, true);
	AddByproduct(OreGold, RawQuartz, false);
	AddByproduct(RawQuartz, Silica, false);
	AddByproduct(Sulfur, GazToxique, true);
	AddByproduct(OreBauxite, BoueRouge, false);
	AddByproduct(OreUranium, Helium, true);
	AddByproduct(Lithium, Bore, false);
	AddByproduct(TerresRares, Thorium, false);
	// SAM : aucun sous-produit.

	PFFluid::CheckRecipeCapacities();
	UE_LOG(LogProjetFusion, Display, TEXT("Projet Fusion : données appliquées"));
}

FPFByproduct FPFContent::GetDrillByproduct(TSubclassOf<UFGResourceDescriptor> Resource)
{
	if (!Resource) { return FPFByproduct(); }
	const FPFByproduct* Found = DrillByproducts.Find(Resource->GetPathName());
	return Found ? *Found : FPFByproduct();
}

#undef LOCTEXT_NAMESPACE
