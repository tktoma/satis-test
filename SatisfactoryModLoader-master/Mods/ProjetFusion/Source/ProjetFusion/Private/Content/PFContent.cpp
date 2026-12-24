#include "Content/PFContent.h"
#include "Content/PFArche.h"
#include "Content/PFItems.h"
#include "Content/PFCodex.h"
#include "Content/PFResearch.h"
#include "Equipment/PFEquipment.h"
#include "Equipment/PFNobelisks.h"
#include "Content/PFRecipes.h"
#include "PFBalance.h"
#include "FGConveyorChainSubsystem.h"
#include "FGResourceSinkSettings.h"
#include "Patching/NativeHookManager.h"
#include "Engine/DataTable.h"
#include "Buildables/PFBuildables.h"
#include "Buildables/PFTrains.h"
#include "FGLocomotive.h"
#include "FGFreightWagon.h"
#include "FGCategory.h"
#include "Buildables/FGBuildable.h"
#include "Buildables/FGBuildableGeneratorFuel.h"
#include "Buildables/FGBuildablePipeline.h"
#include "Buildables/FGBuildableResourceExtractor.h"
#include "Engine/Texture2D.h"
#include "Engine/StaticMesh.h"
#include "UObject/UObjectHash.h"

#define LOCTEXT_NAMESPACE "ProjetFusion"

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

/** Objets du mod qui ont leur propre maillage (/ProjetFusion/Items/SM_<IconName>), et ceux d'entre eux que le rendu
 *  des tapis du jeu n'a pas pris (ils empruntent alors le numéro d'affichage d'un objet du jeu). */
static TSet<UClass*> GPFOwnMeshItems;
static TSet<UClass*> GPFOwnMeshBorrowed;

/** Ajoute les objets solides du mod à la liste des objets qui peuvent passer sur un tapis. */
static void AddModConveyorItems(TArray<TSubclassOf<UFGItemDescriptor>>& Items)
{
	TArray<UClass*> Mine;
	for (UClass* Base : { UPFItemBase::StaticClass(), UPFResourceBase::StaticClass() })
	{
		TArray<UClass*> Classes;
		GetDerivedClasses(Base, Classes);
		for (UClass* Class : Classes)
		{
			if (Class->HasAnyClassFlags(CLASS_Abstract)) { continue; }
			if (Class->GetDefaultObject<UFGItemDescriptor>()->Form() == EResourceForm::RF_SOLID) { Mine.AddUnique(Class); }
		}
	}
	// Ordre fixe d'une partie à l'autre (la place dans la liste sert aussi de numéro d'objet en multijoueur).
	Mine.Sort([](const UClass& A, const UClass& B) { return A.GetName() < B.GetName(); });
	int32 Added = 0;
	for (UClass* Class : Mine)
	{
		const int32 Before = Items.Num();
		Items.AddUnique(TSubclassOf<UFGItemDescriptor>(Class));
		if (Items.Num() > Before) { ++Added; }
	}
	UE_LOG(LogProjetFusion, Display, TEXT("[Objets] liste des tapis du jeu : %d objet(s) du mod ajouté(s), %d en tout"), Added, Items.Num());
}

void FPFContent::InstallHooks()
{
	// Le jeu dresse cette liste avec le registre des assets, donc seulement les objets en Blueprint : les nôtres, écrits en C++,
	// n'y étaient jamais (tktoma, 2026-12-23 : nos objets avaient l'apparence d'un objet du jeu sur les tapis). Elle sert à l'affichage
	// (AFGConveyorItemSubsystem::InitializeConveyorItems) et aux numéros d'objets envoyés aux autres joueurs (BuildItemDescriptorRepArray).
	SUBSCRIBE_METHOD_AFTER(AFGConveyorChainSubsystem::GatherAllItemDescriptorsThatCanAppearOnConveyorBelts,
		[](UWorld* /*World*/, TArray<TSubclassOf<UFGItemDescriptor>>& OutItems) { AddModConveyorItems(OutItems); });
}

void FPFContent::EnsureConveyorItemIndices()
{
	int32 OwnShown = 0, OwnBorrowed = 0;
	for (const TPair<UClass*, UClass*>& Look : ConveyorLooks)
	{
		UFGItemDescriptor* Mine = Look.Key ? Look.Key->GetDefaultObject<UFGItemDescriptor>() : nullptr;
		const UFGItemDescriptor* Ref = Look.Value ? Look.Value->GetDefaultObject<UFGItemDescriptor>() : nullptr;
		if (!Mine || !Ref || Ref->mItemIndex == INDEX_NONE) { continue; }   // rendu des tapis pas encore prêt
		if (GPFOwnMeshItems.Contains(Look.Key))
		{
			// Notre maillage : si le jeu lui a donné un numéro d'affichage, on le garde ; sinon, apparence de l'objet du jeu.
			if (Mine->mItemIndex == INDEX_NONE)
			{
				Mine->mItemIndex = Ref->mItemIndex;
				GPFOwnMeshBorrowed.Add(Look.Key);
			}
			else if (Mine->mItemIndex != Ref->mItemIndex)
			{
				GPFOwnMeshBorrowed.Remove(Look.Key);   // le jeu lui a donné son numéro entre-temps
			}
			if (GPFOwnMeshBorrowed.Contains(Look.Key)) { ++OwnBorrowed; } else { ++OwnShown; }
			continue;
		}
		if (Mine->mItemIndex != Ref->mItemIndex)
		{
			Mine->mItemIndex = Ref->mItemIndex;
		}
	}
	static int32 LastShown = -1, LastBorrowed = -1;
	if (GPFOwnMeshItems.Num() > 0 && (OwnShown != LastShown || OwnBorrowed != LastBorrowed))
	{
		LastShown = OwnShown; LastBorrowed = OwnBorrowed;
		UE_LOG(LogProjetFusion, Display, TEXT("[Objets] Tapis : %d objet(s) du mod avec leur maillage, %d avec l'apparence d'un objet du jeu (le rendu des tapis ne les a pas pris)"),
			OwnShown, OwnBorrowed);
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
	static FString Packager() { return Building(TEXT("Packager"), TEXT("Build_Packager")); }
	static FString Accelerator() { return Building(TEXT("HadronCollider"), TEXT("Build_HadronCollider")); }
	static FString Converter() { return Building(TEXT("Converter"), TEXT("Build_Converter")); }
	static FString QuantumEncoder() { return Building(TEXT("QuantumEncoder"), TEXT("Build_QuantumEncoder")); }

	/** Classe du jeu sous /Game/FactoryGame/ (ex. "Recipes/Blender/Recipe_CoolingSystem"). */
	static FString Game(const FString& RelativePath)
	{
		FString Name;
		RelativePath.Split(TEXT("/"), nullptr, &Name, ESearchCase::IgnoreCase, ESearchDir::FromEnd);
		return FString::Printf(TEXT("/Game/FactoryGame/%s.%s_C"), *RelativePath, *Name);
	}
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

	/** CDO d'une classe du jeu (recette, jalon), chargée et gardée en mémoire (les modifications du CDO durent toute la partie). */
	template<typename T> T* LoadGameCDO(const FString& Path)
	{
		UClass* Class = TSoftClassPtr<T>(FSoftObjectPath(Path)).LoadSynchronous();
		if (!Class)
		{
			UE_LOG(LogProjetFusion, Error, TEXT("Classe du jeu introuvable : %s"), *Path);
			return nullptr;
		}
		PFKeepAlive(Class);
		return Class->GetDefaultObject<T>();
	}

	/**
	 * Recette du jeu modifiée : remplace l'ingrédient Old par New (même place dans la liste), ou ajoute New si Old est nul.
	 * Appelé une seule fois par lancement du jeu (FPFContent::bApplied).
	 */
	void PFChangeIngredient(UFGRecipe* Recipe, TSubclassOf<UFGItemDescriptor> Old, const FItemAmount& New)
	{
		if (!Recipe || !New.ItemClass) { return; }
		TArray<FItemAmount>& Ingredients = UPFRecipeBase::PFIngredientsOf(Recipe);
		if (Old)
		{
			for (FItemAmount& Ingredient : Ingredients)
			{
				if (Ingredient.ItemClass.Get() == Old.Get())
				{
					Ingredient = New;
					UE_LOG(LogProjetFusion, Display, TEXT("Recette du jeu %s : %s remplacé par %d %s"), *Recipe->GetClass()->GetName(), *Old->GetName(), New.Amount, *New.ItemClass->GetName());
					return;
				}
			}
			UE_LOG(LogProjetFusion, Warning, TEXT("Recette du jeu %s : ingrédient %s absent, %s ajouté à la place"), *Recipe->GetClass()->GetName(), *Old->GetName(), *New.ItemClass->GetName());
		}
		for (const FItemAmount& Ingredient : Ingredients)
		{
			if (Ingredient.ItemClass.Get() == New.ItemClass.Get()) { return; }
		}
		Ingredients.Add(New);
		UE_LOG(LogProjetFusion, Display, TEXT("Recette du jeu %s : %d %s ajouté"), *Recipe->GetClass()->GetName(), New.Amount, *New.ItemClass->GetName());
	}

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
	static FString Belts() { return FString(PFPaths::BuildMenu) + TEXT("Sub_Transport/SC_ConveyorBelts.SC_ConveyorBelts_C"); }
	static FString Vehicles() { return FString(PFPaths::BuildMenu) + TEXT("BC_Vehicles.BC_Vehicles_C"); }
	static FString Trains() { return FString(PFPaths::BuildMenu) + TEXT("Sub_Transport/SC_Trains.SC_Trains_C"); }
	static FString PipeSupports() { return FString(PFPaths::BuildMenu) + TEXT("Sub_Transport/SC_PipeSupport.SC_PipeSupport_C"); }
}

UPFDescB_Radiateur::UPFDescB_Radiateur() { PFSetup(TEXT("Radiateur"), LOCTEXT("B_Radiateur", "Radiateur"), LOCTEXT("B_Radiateur_D", "Refroidit les machines reliées par câble thermique, contre de l'électricité. Puissance réglable avec le curseur."), PFCat::Manufacturers()); }
UPFDescB_Accumulateur::UPFDescB_Accumulateur() { PFSetup(TEXT("Accumulateur"), LOCTEXT("B_Accu", "Accumulateur"), LOCTEXT("B_Accu_D", "Concentre une énergie colossale dans un volume minuscule : charges de neutrons et trous noirs. Consommation variable, jusqu'à 20 000 MW."), PFCat::Manufacturers()); }
UPFDescB_ReservoirFroid::UPFDescB_ReservoirFroid() { PFSetup(TEXT("ReservoirFroid"), LOCTEXT("B_ResFroid", "Réservoir de froid"), LOCTEXT("B_ResFroid_D", "Sur un réseau thermique : stocke le refroidissement en trop et le rend pendant les pics de chaleur (jusqu'à 60 °C, réserve de 5 minutes). Sans électricité."), PFCat::Storage()); }
UPFDescB_Refroidisseur::UPFDescB_Refroidisseur() { PFSetup(TEXT("Refroidisseur"), LOCTEXT("B_Refroidisseur", "Refroidisseur à fluide"), LOCTEXT("B_Refroidisseur_D", "Refroidit les machines reliées par câble thermique, avec un fluide. Plus le fluide est froid, plus il refroidit."), PFCat::Manufacturers()); }
UPFDescB_TourRefroidissement::UPFDescB_TourRefroidissement() { PFSetup(TEXT("TourRefroidissement"), LOCTEXT("B_Tour", "Tour de refroidissement"), LOCTEXT("B_Tour_D", "Ramène l'eau chaude à froid, sans perte d'eau."), PFCat::Manufacturers()); }
UPFDescB_TurbineVapeur::UPFDescB_TurbineVapeur() { PFSetup(TEXT("TurbineVapeur"), LOCTEXT("B_Turbine", "Turbine à vapeur"), LOCTEXT("B_Turbine_D", "Récupère l'énergie de l'eau chaude : produit de l'électricité, mais ne rend que la moitié de l'eau."), PFCat::Generators()); }
UPFDescB_CollecteurGaz::UPFDescB_CollecteurGaz() { PFSetup(TEXT("CollecteurGaz"), LOCTEXT("B_Collecteur", "Collecteur de gaz"), LOCTEXT("B_Collecteur_D", "Aspire l'air ambiant. Près d'un pilier de gaz toxique ou d'une source d'hélium, il capte aussi ces gaz."), PFCat::Manufacturers()); }
UPFDescB_Cheminee::UPFDescB_Cheminee() { PFSetup(TEXT("Cheminee"), LOCTEXT("B_Cheminee", "Cheminée de dégazage"), LOCTEXT("B_Cheminee_D", "Relâche n'importe quel gaz dans la nature (600 m³/min). Refuse les liquides."), PFCat::Manufacturers()); }
UPFDescB_MachineTri::UPFDescB_MachineTri() { PFSetup(TEXT("MachineTri"), LOCTEXT("B_Tri", "Machine de tri"), LOCTEXT("B_Tri_D", "Sépare les gaz et l'eau lourde. Sert aussi de centrifugeuse pour enrichir l'uranium."), PFCat::Manufacturers()); }
UPFDescB_Electrolyseur::UPFDescB_Electrolyseur() { PFSetup(TEXT("Electrolyseur"), LOCTEXT("B_Electro", "Électrolyseur"), LOCTEXT("B_Electro_D", "Décompose l'eau en hydrogène et oxygène, ou l'eau lourde en deutérium et oxygène."), PFCat::Manufacturers()); }
UPFDescB_ModuleForeuse::UPFDescB_ModuleForeuse() { PFSetup(TEXT("ModuleForeuse"), LOCTEXT("B_Module", "Module de foreuse Mk3"), LOCTEXT("B_Module_D", "À placer près d'une foreuse Mk3. Ajoute une 2e sortie (surplus de minerai + sous-produit) et un port de gaz."), PFCat::Miners()); }
UPFDescB_ChambreIrradiation::UPFDescB_ChambreIrradiation() { PFSetup(TEXT("ChambreIrradiation"), LOCTEXT("B_Irr", "Chambre d'irradiation"), LOCTEXT("B_Irr_D", "Irradie le lithium avec des déchets nucléaires pour produire du tritium. Les déchets ressortent irradiés."), PFCat::Manufacturers()); }
UPFDescB_CentraleFusion::UPFDescB_CentraleFusion() { PFSetup(TEXT("CentraleFusion"), LOCTEXT("B_Fusion", "Centrale à fusion"), LOCTEXT("B_Fusion_D", "7 500 MW. Brûle des pastilles D-T ou D-³He, refroidit ses aimants à l'hélium. Allumage : 60 s à 1 500 MW."), PFCat::Generators()); }


// Train Mk2 (décidé le 2026-12-11, fait le 23/12)
UPFDescV_LocomotiveMk2::UPFDescV_LocomotiveMk2() { PFSetup(TEXT("LocomotiveMk2"), LOCTEXT("V_LocomotiveMk2", "Locomotive électrique Mk2"), LOCTEXT("V_LocomotiveMk2_D", "Propulsion magnétique : 240 km/h, le double de la première locomotive, et une traction deux fois plus forte. De 60 à 250 MW. Les wagons du jeu suivent. Dans un train mixte, la locomotive la plus lente impose sa vitesse.")); }
UPFDescV_WagonMk2::UPFDescV_WagonMk2() { PFSetup(TEXT("WagonMk2"), LOCTEXT("V_WagonMk2", "Wagon de fret Mk2"), LOCTEXT("V_WagonMk2_D", "Conteneur caréné sur bogies magnétiques, dans la ligne de la locomotive Mk2. Transporte des objets ou un fluide, comme le wagon du jeu, mais deux fois plus : 64 emplacements ou 4 800 m³. Roule à 240 km/h derrière des locomotives Mk2.")); }
UPFDescB_GareMk2::UPFDescB_GareMk2() { PFSetup(TEXT("GareMk2"), LOCTEXT("B_GareMk2", "Gare Mk2"), LOCTEXT("B_GareMk2_D", "Tous les quais de cette gare, du jeu ou Mk2, chargent et déchargent les trains 2 fois plus vite. 100 MW."), PFCat::Trains()); }
UPFDescB_QuaiFretMk2::UPFDescB_QuaiFretMk2() { PFSetup(TEXT("QuaiFretMk2"), LOCTEXT("B_QuaiFretMk2", "Quai de fret Mk2"), LOCTEXT("B_QuaiFretMk2_D", "Charge et décharge les wagons de fret, avec 4 entrées et 4 sorties de tapis au lieu de 2. Chaque sortie peut être réservée à une ressource (dans la fenêtre du quai) ; sinon, ordre de l'inventaire. Stock doublé : 96 emplacements, de quoi vider un wagon Mk2 en une fois. 100 MW."), PFCat::Trains()); }
UPFDescB_QuaiFluideMk2::UPFDescB_QuaiFluideMk2() { PFSetup(TEXT("QuaiFluideMk2"), LOCTEXT("B_QuaiFluideMk2", "Quai à fluide Mk2"), LOCTEXT("B_QuaiFluideMk2_D", "Charge et décharge les liquides et les gaz, avec 4 entrées et 4 sorties de tuyau au lieu de 2. Stock doublé : 6 400 m³. 100 MW."), PFCat::Trains()); }

// Réseau thermique
UPFDescB_CableThermiqueMk1::UPFDescB_CableThermiqueMk1() { PFSetup(TEXT("CableThermiqueMk1"), LOCTEXT("B_CabMk1", "Câble thermique Mk1"), LOCTEXT("B_CabMk1_D", "Transporte la chaleur des machines vers les refroidisseurs. Débit max : 100 °C. Au-delà : surcharge, le câble se coupe."), PFCat::Pipes()); }
UPFDescB_CableThermiqueMk2::UPFDescB_CableThermiqueMk2() { PFSetup(TEXT("CableThermiqueMk2"), LOCTEXT("B_CabMk2", "Câble thermique Mk2"), LOCTEXT("B_CabMk2_D", "Transporte la chaleur des machines vers les refroidisseurs. Débit max : 250 °C. Au-delà : surcharge, le câble se coupe."), PFCat::Pipes()); }
UPFDescB_CableThermiqueMk3::UPFDescB_CableThermiqueMk3() { PFSetup(TEXT("CableThermiqueMk3"), LOCTEXT("B_CabMk3", "Câble thermique Mk3"), LOCTEXT("B_CabMk3_D", "Transporte la chaleur des machines vers les refroidisseurs. Débit max : 600 °C. Au-delà : surcharge, le câble se coupe."), PFCat::Pipes()); }
// Tuyau Mk3 (2026-12-10, idée de tktoma : sortir le surplus des extracteurs de pétrole à 6 Power Shards)
UPFDescB_TuyauMk3SansIndicateur::UPFDescB_TuyauMk3SansIndicateur() { PFSetup(TEXT("TuyauMk3SansIndicateur"), LOCTEXT("B_TuyauMk3SI", "Tuyau Mk3 (sans indicateur)"), LOCTEXT("B_TuyauMk3SI_D", "Tuyau Mk3, 1 200 m³/min, sans l'indicateur de débit : plus discret."), PFCat::Pipes()); }
UPFDescB_ForeuseLaser::UPFDescB_ForeuseLaser() { PFSetup(TEXT("ForeuseLaser"), LOCTEXT("B_ForeuseLaser", "Foreuse laser"), LOCTEXT("B_ForeuseLaser_D", "Fore au laser, sans Power Shard : 1 200 objets/min par sortie (jusqu'à 4 800 avec un module Mk3), quel que soit le gisement. L'électricité et la chaleur montent très vite sur les gisements pauvres. Refuse l'uranium."), PFCat::Miners()); }
UPFDescB_ExtracteurLaser::UPFDescB_ExtracteurLaser() { PFSetup(TEXT("ExtracteurLaser"), LOCTEXT("B_ExtracteurLaser", "Extracteur de pétrole laser"), LOCTEXT("B_ExtracteurLaser_D", "Pompe au laser, sans Power Shard : 1 200 m³/min par sortie (jusqu'à 3 600 avec un module Mk2), quel que soit le gisement. Électricité et chaleur selon le gisement."), PFCat::Miners()); }
UPFDescB_ModuleForeuseMk2::UPFDescB_ModuleForeuseMk2() { PFSetup(TEXT("ModuleForeuseMk2"), LOCTEXT("B_ModuleForeuseMk2", "Module de foreuse Mk2"), LOCTEXT("B_ModuleForeuseMk2_D", "À fixer sur une foreuse laser : 2 sorties tapis de plus (surplus de minerai + sous-produit) et un port de gaz. +100 MW."), PFCat::Miners()); }
UPFDescB_ModuleForeuseMk3::UPFDescB_ModuleForeuseMk3() { PFSetup(TEXT("ModuleForeuseMk3"), LOCTEXT("B_ModuleForeuseMk3", "Module de foreuse Mk3 (laser)"), LOCTEXT("B_ModuleForeuseMk3_D", "À fixer sur une foreuse laser : 3 sorties tapis de plus (surplus de minerai + sous-produit) et un port de gaz. +250 MW."), PFCat::Miners()); }
UPFDescB_ModuleExtracteurMk1::UPFDescB_ModuleExtracteurMk1() { PFSetup(TEXT("ModuleExtracteurMk1"), LOCTEXT("B_ModuleExtracteurMk1", "Module d'extracteur Mk1"), LOCTEXT("B_ModuleExtracteurMk1_D", "À fixer sur un extracteur de pétrole laser : 1 sortie tuyau de plus. +100 MW."), PFCat::Miners()); }
UPFDescB_ModuleExtracteurMk2::UPFDescB_ModuleExtracteurMk2() { PFSetup(TEXT("ModuleExtracteurMk2"), LOCTEXT("B_ModuleExtracteurMk2", "Module d'extracteur Mk2"), LOCTEXT("B_ModuleExtracteurMk2_D", "À fixer sur un extracteur de pétrole laser : 2 sorties tuyau de plus. +250 MW."), PFCat::Miners()); }
UPFDescB_PiegeMagnetique::UPFDescB_PiegeMagnetique() { PFSetup(TEXT("PiegeMagnetique"), LOCTEXT("B_PiegeMagnetique", "Piège magnétique"), LOCTEXT("B_PiegeMagnetique_D", "Module de l'accumulateur : se pose contre un accumulateur et aspire son antimatière (jusqu'à 50). 500 MW en permanence. DANGER : une coupure de courant avec de l'antimatière dedans tue tous les pionniers."), PFCat::Manufacturers()); }
UPFDescB_ConvoyeurMagnetique::UPFDescB_ConvoyeurMagnetique() { PFSetup(TEXT("ConvoyeurMagnetique"), LOCTEXT("B_ConvoyeurMagnetique", "Convoyeur magnétique"), LOCTEXT("B_ConvoyeurMagnetique_D", "Seul tapis qui peut transporter l'antimatière (60 objets/min). Sur un tapis normal, dans un répartiteur ou un conteneur, l'antimatière explose."), PFCat::Belts()); }
UPFDescB_CatapulteOrbitale::UPFDescB_CatapulteOrbitale() { PFSetup(TEXT("CatapulteOrbitale"), LOCTEXT("B_CatapulteOrbitale", "Catapulte orbitale"), LOCTEXT("B_CatapulteOrbitale_D", "Lance des capsules (butin extraterrestre au hasard sur la carte) et des sondes d'extraction (iridium, poussière d'étoile, hélium-3). De 2 000 à 30 000 MW."), PFCat::Manufacturers()); }
UPFDescB_TuyauMk3::UPFDescB_TuyauMk3() { PFSetup(TEXT("TuyauMk3"), LOCTEXT("B_TuyauMk3", "Tuyau Mk3"), LOCTEXT("B_TuyauMk3_D", "Transporte les liquides et les gaz : jusqu'à 1 200 m³/min, le double du Mk2. Pour les extracteurs de pétrole poussés à 400 %. Les pompes et les vannes suivent le débit du tuyau."), PFCat::Pipes()); }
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
	const auto AluminumScrap = LoadItem(Part(TEXT("AluminumScrap")));
	const auto AluminumIngot = LoadItem(Part(TEXT("AluminumIngot")));
	const auto AluminaSolution = LoadItem(Asset(Parts, TEXT("Alumina"), TEXT("Desc_AluminaSolution")));
	const auto CompactedCoal = LoadItem(Part(TEXT("CompactedCoal")));
	const auto LiquidFuel = LoadItem(Asset(Parts, TEXT("Fuel"), TEXT("Desc_LiquidFuel")));
	const auto TurboFuel = LoadItem(Asset(Parts, TEXT("Turbofuel"), TEXT("Desc_LiquidTurboFuel")));
	const auto RocketFuel = LoadItem(Part(TEXT("RocketFuel")));
	const auto FluidCanister = LoadItem(Part(TEXT("FluidCanister")));
	const auto GasTank = LoadItem(Part(TEXT("GasTank")));
	const auto PlutoniumWaste = LoadItem(Asset(Parts, TEXT("NuclearWaste"), TEXT("Desc_PlutoniumWaste")));
	const auto SAMFluctuator = LoadItem(Part(TEXT("SAMFluctuator")));
	// Fin de partie du jeu (palier « Hautes énergies », 2026-12-11 soir)
	const auto SAMOre = LoadItem(RawRes(TEXT("SAM"), TEXT("Desc_SAM")));
	const auto DarkMatter = LoadItem(Part(TEXT("DarkMatter")));
	const auto DarkEnergy = LoadItem(Part(TEXT("DarkEnergy")));
	const auto QuantumEnergy = LoadItem(Part(TEXT("QuantumEnergy")));
	const auto Diamond = LoadItem(Part(TEXT("Diamond")));
	const auto TimeCrystal = LoadItem(Part(TEXT("TimeCrystal")));
	const auto FicsiteMesh = LoadItem(Part(TEXT("FicsiteMesh")));
	const auto QuantumOscillator = LoadItem(Part(TEXT("QuantumOscillator")));
	const auto TemporalProcessor = LoadItem(Part(TEXT("TemporalProcessor")));
	const auto SingularityCell = LoadItem(Part(TEXT("SingularityCell")));
	const auto SAMIngot = LoadItem(Part(TEXT("SAMIngot")));
	const auto PowerShard = LoadItem(Asset(TEXT("/Game/FactoryGame/Resource/Environment/"), TEXT("Crystal"), TEXT("Desc_CrystalShard")));
	const auto UraniumCell = LoadItem(Part(TEXT("UraniumCell")));
	const auto CopperIngot = LoadItem(Part(TEXT("CopperIngot")));
	const auto PetroleumCoke = LoadItem(Part(TEXT("PetroleumCoke")));
	const auto NonFissile = LoadItem(Asset(Parts, TEXT("Non-FissibleUranium"), TEXT("Desc_NonFissibleUranium")));
	const auto PlutoniumPellet = LoadItem(Part(TEXT("PlutoniumPellet")));
	const auto PolymerResin = LoadItem(Part(TEXT("PolymerResin")));
	const auto QuartzCrystal = LoadItem(Part(TEXT("QuartzCrystal")));
	const auto TurboMotor = LoadItem(Part(TEXT("MotorLightweight")));
	const auto RadioControl = LoadItem(Part(TEXT("ModularFrameLightweight")));
	const auto AILimiter = LoadItem(Part(TEXT("CircuitBoardHighSpeed")));
	const auto HSConnector = LoadItem(Part(TEXT("HighSpeedConnector")));
	const auto IronOre = LoadItem(RawRes(TEXT("OreIron"), TEXT("Desc_OreIron")));
	const auto IronPlate = LoadItem(Part(TEXT("IronPlate")));
	const auto ReinforcedPlate = LoadItem(Part(TEXT("IronPlateReinforced")));
	const auto CrystalOscillator = LoadItem(Part(TEXT("CrystalOscillator")));
	const auto GasFilter = LoadItem(Part(TEXT("Filter")));
	const auto HeavyOilResidue = LoadItem(Part(TEXT("HeavyOilResidue")));
	const auto NitricAcid = LoadItem(Part(TEXT("NitricAcid")));
	const auto IronRod = LoadItem(Part(TEXT("IronRod")));
	const auto HighSpeedWire = LoadItem(Part(TEXT("HighSpeedWire")));
	const auto ModularFrame = LoadItem(Part(TEXT("ModularFrame")));
	const auto PlutoniumCell = LoadItem(Part(TEXT("PlutoniumCell")));
	const auto PressureCube = LoadItem(Part(TEXT("PressureConversionCube")));
	const auto NuclearPasta = LoadItem(Asset(Parts, TEXT("SpaceElevatorParts"), TEXT("Desc_SpaceElevatorPart_9")));
	const auto Gunpowder = LoadItem(Asset(Parts, TEXT("GunPowder"), TEXT("Desc_Gunpowder")));
	const auto GunpowderMK2 = LoadItem(Asset(Parts, TEXT("GunPowder"), TEXT("Desc_GunpowderMK2")));
	const auto Cartridge = LoadItem(Part(TEXT("CartridgeStandard")));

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
	// Produits transformés (2026-12-10)
	const auto Carbonate = I<UPFDesc_CarbonateLithium>();
	const auto LingotLi = I<UPFDesc_LingotLithium>();
	const auto Oxyde = I<UPFDesc_OxydeTerresRares>();
	const auto Neodyme = I<UPFDesc_LingotNeodyme>();
	const auto CarbureBore = I<UPFDesc_CarbureBore>();
	const auto CelluleTh = I<UPFDesc_CelluleThorium>();
	const auto Gypse = I<UPFDesc_Gypse>();
	const auto Verre = I<UPFDesc_VerreNucleaire>();
	const auto Saumure = I<UPFDesc_SaumureLithium>();
	const auto SolutionTR = I<UPFDesc_SolutionTerresRares>();
	const auto AcideBorique = I<UPFDesc_AcideBorique>();
	const auto CarbOxy = I<UPFDesc_CarburantOxygene>();
	const auto Electrode = I<UPFDesc_ElectrodeGraphite>();
	const auto PlaqueComposite = I<UPFDesc_PlaqueComposite>();
	const auto BobineAimants = I<UPFDesc_BobineAimants>();
	// Équilibrage du 2026-12-11
	const auto MethaneBrut = I<UPFDesc_MethaneBrut>();
	const auto DechetsIrr = I<UPFDesc_DechetsIrradies>();
	const auto TigeCu = I<UPFDesc_TigeCuivre>();
	const auto Graphite = I<UPFDesc_Graphite>();
	const auto NitrureBore = I<UPFDesc_NitrureBore>();
	const auto Stabilisateur = I<UPFDesc_StabilisateurPlasma>();
	const auto BidonAzote = I<UPFDesc_BidonAzoteLiquide>();
	const auto LaineRoche = I<UPFDesc_LaineRoche>();
	const auto Hydrogene = I<UPFDesc_Hydrogene>();
	const auto Ammoniac = I<UPFDesc_Ammoniac>();
	const auto MatiereExotique = I<UPFDesc_MatiereExotique>();
	const auto ChargeNeutrons = I<UPFDesc_ChargeNeutrons>();
	const auto CapsuleTrouNoir = I<UPFDesc_CapsuleTrouNoir>();
	const auto TrouNoir = I<UPFDesc_TrouNoir>();
	const auto TrouNoirEncapsule = I<UPFDesc_TrouNoirEncapsule>();
	const auto EmetteurLaser = I<UPFDesc_EmetteurLaser>();
	const auto BatteriePhotonique = I<UPFDesc_BatteriePhotonique>();
	const auto Plasma = I<UPFDesc_Plasma>();
	const auto ArcheCoque = I<UPFDesc_ArcheCoque>();
	const auto CapsuleOrbitale = I<UPFDesc_CapsuleOrbitale>();
	const auto SondeExtraction = I<UPFDesc_SondeExtraction>();
	const auto ArchePropulseur = I<UPFDesc_ArchePropulseur>();
	const auto ArcheMoteur = I<UPFDesc_ArcheMoteur>();
	const auto ArcheCoeur = I<UPFDesc_ArcheCoeur>();
	const auto PlasmaQG = I<UPFDesc_PlasmaQG>();
	const auto BlocCompresse = I<UPFDesc_BlocCompresse>();
	const auto Neutronium = I<UPFDesc_Neutronium>();
	const auto PlaqueNeutronium = I<UPFDesc_PlaqueNeutronium>();
	const auto Monopole = I<UPFDesc_Monopole>();
	const auto BobineMonopolaire = I<UPFDesc_BobineMonopolaire>();
	const auto MatiereEtrange = I<UPFDesc_MatiereEtrange>();
	const auto BlindageEtrange = I<UPFDesc_BlindageEtrange>();
	const auto ProcesseurQuarks = I<UPFDesc_ProcesseurQuarks>();
	const auto StabilisateurChamp = I<UPFDesc_StabilisateurChamp>();
	const auto Iridium = I<UPFDesc_Iridium>();
	const auto PoussiereEtoile = I<UPFDesc_PoussiereEtoile>();
	const auto Helium3 = I<UPFDesc_Helium3>();
	const auto AlliageIrNeutronium = I<UPFDesc_AlliageIrNeutronium>();
	const auto CristalStellaire = I<UPFDesc_CristalStellaire>();
	const auto PastilleDHe3 = I<UPFDesc_PastilleDHe3>();
	const auto Antimatiere = I<UPFDesc_Antimatiere>();
	const auto ChargePropulsion = I<UPFDesc_ChargePropulsion>();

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
	// 2026-12-12 : pièces solides fabricables aussi à la main à l'établi, comme les pièces du jeu (pas les objets radioactifs ni le trou noir).
	const FString WorkBench = TEXT("/Game/FactoryGame/Buildable/-Shared/WorkBench/BP_WorkBenchComponent.BP_WorkBenchComponent_C");
	const TArray<TSoftClassPtr<UObject>> M_ConstructorH = { In(Constructor()), In(WorkBench) };
	const TArray<TSoftClassPtr<UObject>> M_AssemblerH = { In(Assembler()), In(WorkBench) };
	const TArray<TSoftClassPtr<UObject>> M_ManufacturerH = { In(Manufacturer()), In(WorkBench) };
	const TArray<TSoftClassPtr<UObject>> M_Refinery = { In(Refinery()) };
	const TArray<TSoftClassPtr<UObject>> M_Blender = { In(Blender()) };
	const TArray<TSoftClassPtr<UObject>> M_BuildGun = { In(BuildGun) };
	const TArray<TSoftClassPtr<UObject>> M_Packager = { In(Packager()) };
	const TArray<TSoftClassPtr<UObject>> M_Accelerator = { In(Accelerator()) };
	const TArray<TSoftClassPtr<UObject>> M_Accu = { In(BuildPath(TEXT("Accumulateur"))) };
	const TArray<TSoftClassPtr<UObject>> M_Catapulte = { In(BuildPath(TEXT("CatapulteOrbitale"))) };
	const TArray<TSoftClassPtr<UObject>> M_Converter = { In(Converter()) };
	const TArray<TSoftClassPtr<UObject>> M_Encoder = { In(QuantumEncoder()) };
	const FText NoName = FText::GetEmpty();

	// ========================================================== Recettes
	// Collecteur (cycle 6 s)
	CDO<UPFRecipe_AirAmbiant>()->PFSet(LOCTEXT("R_Air", "Air ambiant"), {}, { Amt(Air, 12) }, 6.f, M_Collecteur);
	CDO<UPFRecipe_GazToxique>()->PFSet(LOCTEXT("R_Tox", "Captage de gaz toxique"), {}, { Amt(GazToxique, 6) }, 6.f, M_Collecteur);
	CDO<UPFRecipe_GazToxique>()->bRequiresToxicSite = true;
	CDO<UPFRecipe_GazHelium>()->PFSet(LOCTEXT("R_GazHe", "Captage de gaz riche en hélium"), {}, { Amt(GazHelium, 6) }, 6.f, M_Collecteur);
	CDO<UPFRecipe_GazHelium>()->bRequiresHeliumSite = true;

	// Machine de tri
	CDO<UPFRecipe_TriAir>()->PFSet(LOCTEXT("R_TriAir", "Séparation de l'air"), { Amt(Air, 10) }, { Amt(Oxygene, 3), Amt(Argon, 0.2f) }, 6.f, M_Tri);
	// 2026-12-10 : plus d'azote (il vient des puits d'azote du jeu, jalon 8-2) ; plus d'argon (0,1 → 0,2).
	// Même débit qu'avant (240 m³/min d'eau -> 3 m³/min d'eau lourde), mais 40 m³ par cycle au lieu de 240 :
	// 240 m³ ne tenaient dans aucune case de fluide (50 m³, 100 m³ pour la machine de tri), la machine ne démarrait jamais.
	CDO<UPFRecipe_TriEauLourde>()->PFSet(LOCTEXT("R_TriEL", "Séparation de l'eau lourde"), { Amt(Water, 40) }, { Amt(EauLourde, 0.5f) }, 10.f, M_Tri);
	CDO<UPFRecipe_TriHelium>()->PFSet(LOCTEXT("R_TriHe", "Séparation de l'hélium"), { Amt(GazHelium, 10) }, { Amt(Helium, 3), Amt(MethaneBrut, 7) }, 6.f, M_Tri); // 2026-12-11 : méthane brut (à épurer)
	CDO<UPFRecipe_TriUF6>()->PFSet(LOCTEXT("R_TriUF6", "Centrifugation de l'UF6"), { Amt(UF6, 10) }, { Amt(UraniumEnrichi, 2) }, 12.f, M_Tri);

	// Raffinerie du jeu (ancien convertisseur)
	CDO<UPFRecipe_LiquefactionAzote>()->PFSet(LOCTEXT("R_LiqN", "Liquéfaction de l'azote"), { Amt(Nitrogen, 10) }, { Amt(AzoteLiquide, 5) }, 6.f, M_Refinery);
	CDO<UPFRecipe_VaporisationAzote>()->PFSet(LOCTEXT("R_VapN", "Vaporisation de l'azote"), { Amt(AzoteLiquide, 5) }, { Amt(Nitrogen, 10) }, 4.f, M_Refinery);
	CDO<UPFRecipe_UF6>()->PFSet(LOCTEXT("R_UF6", "Hexafluorure d'uranium"), { Amt(OreUranium, 5), Amt(SulfuricAcid, 2) }, { Amt(UF6, 5) }, 6.f, M_Refinery);

	// Mélangeur du jeu (ancien laveur), électrolyse, tour, turbine
	CDO<UPFRecipe_Laveur>()->PFSet(LOCTEXT("R_Laveur", "Lavage du gaz toxique"), { Amt(GazToxique, 6), Amt(Water, 3), Amt(Stone, 2) }, { Amt(SulfuricAcid, 1.5f), Amt(Gypse, 2) }, 6.f, M_Blender); // 2026-12-10 : calcaire → gypse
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
	CDO<UPFRecipe_Refroid_GlaceCarbonique>()->PFSet(LOCTEXT("R_RfGC", "Refroidissement à la glace carbonique"), { Amt(GlaceCarbo, 2) }, { Amt(CO2, 3.6f) }, 6.f, M_Refroid); // perte de 10 % (2026-12-10)
	CDO<UPFRecipe_Refroid_GlaceCarbonique>()->CoolingCapacity = PFBalance::Cooling_DryIce;
	CDO<UPFRecipe_Refroid_EauLourde>()->PFSet(LOCTEXT("R_RfEL", "Refroidissement à l'eau lourde"), { Amt(EauLourde, 2) }, { Amt(EauLourde, 1.9f) }, 6.f, M_Refroid);
	CDO<UPFRecipe_Refroid_EauLourde>()->CoolingCapacity = PFBalance::Cooling_HeavyWater;
	CDO<UPFRecipe_Refroid_Azote>()->PFSet(LOCTEXT("R_RfN", "Refroidissement à l'azote liquide"), { Amt(AzoteLiquide, 2) }, { Amt(Nitrogen, 3.6f) }, 6.f, M_Refroid); // perte de 10 % (2026-12-10)
	CDO<UPFRecipe_Refroid_Azote>()->CoolingCapacity = PFBalance::Cooling_LiquidNitrogen;
	// 2026-12-22 (revue des modèles, choix de tktoma) : 2e usage de l'ammoniac, son vrai rôle de réfrigérant.
	CDO<UPFRecipe_Refroid_Ammoniac>()->PFSet(LOCTEXT("R_RfNH3", "Refroidissement à l'ammoniac"), { Amt(Ammoniac, 2) }, { Amt(Ammoniac, 1.96f) }, 6.f, M_Refroid);
	CDO<UPFRecipe_Refroid_Ammoniac>()->CoolingCapacity = PFBalance::Cooling_Ammonia;

	// Fusion
	// Les déchets nucléaires servent de source de neutrons (idée de tktoma, 2026-12-09) ; depuis le 2026-12-11 ils ressortent
	// irradiés : ils ne donnent plus que la moitié du plutonium (avant : rendus intacts, l'alternative au plutonium faisait toujours mieux).
	CDO<UPFRecipe_Tritium>()->PFSet(LOCTEXT("R_Tritium", "Tritium"), { Amt(LingotLi, 3), Amt(NuclearWaste, 5) }, { Amt(Tritium, 1), Amt(DechetsIrr, 5) }, 12.f, M_Irr);
	CDO<UPFRecipe_PlutoniumIrradie>()->PFSet(LOCTEXT("R_PuIrr", "Plutonium de déchets irradiés"), { Amt(NonFissile, 50), Amt(DechetsIrr, 25) }, { Amt(PlutoniumPellet, 15) }, 60.f, M_Accelerator); // jeu : 100 + 25 déchets → 30 pastilles
	CDO<UPFRecipe_AimantPermanent>()->PFSet(NoName, { Amt(Neodyme, 3), Amt(Bore, 1) }, { Amt(Aimant, 2) }, 12.f, M_AssemblerH); // 2026-12-10 : chaîne des terres rares
	CDO<UPFRecipe_AimantSupra>()->PFSet(NoName, { Amt(Aimant, 4), Amt(HeatSink, 1), Amt(Cable, 20), Amt(CoolingSystem, 2) }, { Amt(AimantSupra, 1) }, 30.f, M_ManufacturerH);
	CDO<UPFRecipe_PastilleFusion>()->PFSet(NoName, { Amt(Deuterium, 2), Amt(Tritium, 2), Amt(Bore, 1) }, { Amt(Pastille, 1) }, 12.f, M_Blender);

	// Sous-produits et recettes alternatives
	CDO<UPFRecipe_FerRecupere>()->PFSet(LOCTEXT("R_FerRec", "Fer récupéré"), { Amt(Laitier, 4) }, { Amt(IronIngot, 1) }, 4.f, M_Smelter);
	CDO<UPFRecipe_FerMagnetique>()->PFSet(LOCTEXT("R_FerMag", "Fer récupéré magnétique"), { Amt(Laitier, 4), Amt(Aimant, 1) }, { Amt(IronIngot, 3) }, 4.f, M_Foundry);
	CDO<UPFRecipe_BetonLaitier>()->PFSet(LOCTEXT("R_BetonL", "Béton de laitier"), { Amt(Laitier, 3) }, { Amt(Concrete, 1) }, 4.f, M_ConstructorH);
	CDO<UPFRecipe_TerresRaresSecours>()->PFSet(LOCTEXT("R_TRSec", "Solution de terres rares de boue rouge"), { Amt(BoueRouge, 10), Amt(Water, 5) }, { Amt(SolutionTR, 2) }, 12.f, M_Refinery); // 2026-12-10 : entre dans la chaîne
	CDO<UPFRecipe_AltBatterieLithium>()->PFSet(LOCTEXT("R_AltBat", "Alternative : batterie au lithium"), { Amt(Carbonate, 2), Amt(AluminumCasing, 1), Amt(SulfuricAcid, 2) }, { Amt(Battery, 1) }, 3.f, M_Blender); // 2026-12-10 : carbonate
	CDO<UPFRecipe_AltAcierOxygene>()->PFSet(LOCTEXT("R_AltAcier", "Alternative : acier à l'oxygène"), { Amt(OreIron, 3), Amt(Oxygene, 2) }, { Amt(SteelIngot, 3) }, 4.f, M_Blender);
	CDO<UPFRecipe_AltPoutreArgon>()->PFSet(LOCTEXT("R_AltPoutre", "Alternative : poutre soudée à l'argon"), { Amt(SteelIngot, 4), Amt(Argon, 0.2f) }, { Amt(SteelBeam, 2) }, 4.f, M_Blender); // 2026-12-10 : 0,2 m³ d'argon (goulot)
	CDO<UPFRecipe_AltBarreControleBore>()->PFSet(LOCTEXT("R_AltBore", "Alternative : barre de contrôle au bore"), { Amt(CarbureBore, 2), Amt(Stator, 2) }, { Amt(ControlRod, 2) }, 30.f, M_Assembler); // 2026-12-10 : carbure de bore
	CDO<UPFRecipe_AltPlastiqueMethane>()->PFSet(LOCTEXT("R_AltPlast", "Alternative : plastique au méthane"), { Amt(Methane, 3), Amt(Water, 1) }, { Amt(Plastic, 2) }, 6.f, M_Blender);
	CDO<UPFRecipe_AltBarreUranium>()->PFSet(LOCTEXT("R_AltBarreU", "Alternative : barre d'uranium enrichi"), { Amt(UraniumEnrichi, 25), Amt(EncasedBeam, 5), Amt(ControlRod, 3) }, { Amt(FuelRod, 1) }, 120.f, M_Manufacturer);
	CDO<UPFRecipe_AltBarreThorium>()->PFSet(LOCTEXT("R_AltBarreTh", "Alternative : barre au thorium"), { Amt(CelluleTh, 20), Amt(UraniumEnrichi, 10), Amt(EncasedBeam, 5), Amt(ControlRod, 3) }, { Amt(FuelRod, 1) }, 120.f, M_Manufacturer); // 2026-12-10 : cellules au thorium

	// ------------------------------------------- Chimie des minerais rares (2026-12-10)
	CDO<UPFRecipe_SaumureLithium>()->PFSet(LOCTEXT("R_Saumure", "Saumure de lithium"), { Amt(Lithium, 6), Amt(SulfuricAcid, 4) }, { Amt(Saumure, 6), Amt(Bore, 1) }, 6.f, M_Refinery);
	CDO<UPFRecipe_CarbonateLithium>()->PFSet(LOCTEXT("R_Carbonate", "Carbonate de lithium"), { Amt(Saumure, 6), Amt(CO2, 3) }, { Amt(Carbonate, 4), Amt(Water, 3) }, 6.f, M_Blender);
	CDO<UPFRecipe_LingotLithium>()->PFSet(LOCTEXT("R_LingotLi", "Lingot de lithium"), { Amt(Carbonate, 3), Amt(Coal, 1) }, { Amt(LingotLi, 2) }, 4.f, M_Foundry);
	// Acide sulfurique (jalon 7-5) et pas acide nitrique (8-5) : sinon le palier 8 était impossible (B1).
	CDO<UPFRecipe_SolutionTerresRares>()->PFSet(LOCTEXT("R_SolTR", "Solution de terres rares"), { Amt(TerresRares, 6), Amt(SulfuricAcid, 2) }, { Amt(SolutionTR, 6), Amt(Thorium, 1) }, 6.f, M_Refinery);
	CDO<UPFRecipe_OxydeTerresRares>()->PFSet(LOCTEXT("R_OxyTR", "Oxyde de terres rares"), { Amt(SolutionTR, 6) }, { Amt(Oxyde, 3), Amt(Water, 4) }, 6.f, M_Refinery);
	CDO<UPFRecipe_LingotNeodyme>()->PFSet(LOCTEXT("R_Neodyme", "Lingot de néodyme"), { Amt(Oxyde, 2), Amt(IronIngot, 3) }, { Amt(Neodyme, 3) }, 4.f, M_Foundry);
	// Les fours à ciment rejettent du CO2 : vraie source de CO2 pour le carbonate.
	CDO<UPFRecipe_BetonCalcine>()->PFSet(LOCTEXT("R_BetonCalc", "Béton calciné"), { Amt(Stone, 12) }, { Amt(Concrete, 4), Amt(CO2, 6) }, 6.f, M_Refinery);
	// Charbon normal (B6) ; le charbon compacté (recherche M.A.M.) est l'alternative plus efficace.
	CDO<UPFRecipe_EauChaude>()->PFSet(LOCTEXT("R_EauChaude", "Eau chaude"), { Amt(Water, 10), Amt(Coal, 1) }, { Amt(EauChaude, 10) }, 4.f, M_Refinery);
	CDO<UPFRecipe_AltEauChaudeCompacte>()->PFSet(LOCTEXT("R_AltEauChaude", "Alternative : eau chaude au charbon compacté"), { Amt(Water, 20), Amt(CompactedCoal, 1) }, { Amt(EauChaude, 20) }, 4.f, M_Refinery);
	CDO<UPFRecipe_AltSaumureEauChaude>()->PFSet(LOCTEXT("R_AltSaumure", "Alternative : saumure de lithium à l'eau chaude"), { Amt(Lithium, 6), Amt(SulfuricAcid, 3), Amt(EauChaude, 3) }, { Amt(Saumure, 8), Amt(Bore, 1) }, 6.f, M_Blender);
	CDO<UPFRecipe_AltAlumineEauChaude>()->PFSet(LOCTEXT("R_AltAlumine", "Alternative : solution d'alumine à l'eau chaude"), { Amt(OreBauxite, 12), Amt(EauChaude, 12) }, { Amt(AluminaSolution, 12), Amt(Silica, 5) }, 4.f, M_Refinery);

	// ---------------------------------- Gaz : oxygène, méthane, gypse, eau lourde (2026-12-10)
	CDO<UPFRecipe_AltCaoutchoucMethane>()->PFSet(LOCTEXT("R_AltCaout", "Alternative : caoutchouc au méthane"), { Amt(Methane, 6), Amt(Stone, 2) }, { Amt(Rubber, 4), Amt(Water, 2) }, 6.f, M_Refinery);
	CDO<UPFRecipe_AltCarburantSynthese>()->PFSet(LOCTEXT("R_AltSynth", "Alternative : carburant de synthèse"), { Amt(Methane, 6), Amt(Oxygene, 3) }, { Amt(LiquidFuel, 5) }, 6.f, M_Blender); // 2026-12-11 : 4 → 5
	CDO<UPFRecipe_CarburantOxygene>()->PFSet(LOCTEXT("R_CarbOxy", "Carburant oxygéné"), { Amt(LiquidFuel, 4), Amt(Oxygene, 2) }, { Amt(CarbOxy, 5) }, 6.f, M_Blender);
	CDO<UPFRecipe_AltAluminiumOxycoupe>()->PFSet(LOCTEXT("R_AltAlu", "Alternative : lingot d'aluminium oxycoupé"), { Amt(AluminumScrap, 6), Amt(Silica, 3), Amt(Oxygene, 2) }, { Amt(AluminumIngot, 5) }, 4.f, M_Blender);
	CDO<UPFRecipe_AltTuyauOxycoupe>()->PFSet(LOCTEXT("R_AltTuyau", "Alternative : tuyau en acier oxycoupé"), { Amt(SteelIngot, 3), Amt(Oxygene, 1) }, { Amt(SteelPipe, 3) }, 6.f, M_Blender);
	CDO<UPFRecipe_AltBetonGypse>()->PFSet(LOCTEXT("R_AltGypse", "Alternative : béton au gypse"), { Amt(Stone, 6), Amt(Gypse, 2) }, { Amt(Concrete, 5) }, 6.f, M_Assembler);
	CDO<UPFRecipe_AltLingotLithiumMethane>()->PFSet(LOCTEXT("R_AltLiMeth", "Alternative : lingot de lithium au méthane"), { Amt(Carbonate, 3), Amt(Methane, 2) }, { Amt(LingotLi, 2), Amt(CO2, 1) }, 4.f, M_Blender);
	// Méthane du marais et du grisou (2026-12-11) : il fallait des ressources limitées, sinon énergie infinie (1 collecteur
	// de 15 MW -> 420 MW). Pour 250 MW : 9,4 silice + 12,5 calcaire /min (≈ 11 MW par unité ; carburant du pétrole ≈ 8).
	CDO<UPFRecipe_EpurationMethane>()->PFSet(LOCTEXT("R_Epuration", "Épuration du méthane"), { Amt(MethaneBrut, 10), Amt(Stone, 4) }, { Amt(Methane, 8), Amt(Gypse, 2) }, 6.f, M_Refinery); // 2026-12-12 : raffinerie (palier 5) au lieu du mélangeur (7-5) ; silice retirée (1 solide max)

	// ------------------------------------------------ Nucléaire avancé (2026-12-10)
	CDO<UPFRecipe_VitrificationUranium>()->PFSet(LOCTEXT("R_VitrU", "Vitrification des déchets d'uranium"), { Amt(NuclearWaste, 10), Amt(Silica, 15) }, { Amt(Verre, 2) }, 12.f, M_Foundry);
	// 2026-12-11 : remplace la vitrification des déchets de plutonium (jamais utile : vitrifier l'uranium directement coûte moins).
	CDO<UPFRecipe_VitrificationIrradies>()->PFSet(LOCTEXT("R_VitrIrr", "Vitrification des déchets irradiés"), { Amt(DechetsIrr, 10), Amt(Silica, 15) }, { Amt(Verre, 2) }, 12.f, M_Foundry);
	CDO<UPFRecipe_CelluleThorium>()->PFSet(LOCTEXT("R_CellTh", "Cellule de thorium encastrée"), { Amt(Thorium, 4), Amt(Concrete, 2) }, { Amt(CelluleTh, 1) }, 12.f, M_Assembler);
	CDO<UPFRecipe_AcideBorique>()->PFSet(LOCTEXT("R_AcBor", "Acide borique"), { Amt(Bore, 2), Amt(Water, 4) }, { Amt(AcideBorique, 4) }, 6.f, M_Refinery);
	CDO<UPFRecipe_CarbureBore>()->PFSet(LOCTEXT("R_CarbBore", "Carbure de bore"), { Amt(Bore, 3) }, { Amt(CarbureBore, 1) }, 6.f, M_ConstructorH);
	CDO<UPFRecipe_AltCelluleBoree>()->PFSet(LOCTEXT("R_AltCellB", "Alternative : cellule d'uranium borée"), { Amt(UraniumEnrichi, 2), Amt(Concrete, 3), Amt(AcideBorique, 6) }, { Amt(UraniumCell, 6) }, 12.f, M_Blender);

	// ------------------------------------------- Ajoutées à d'autres jalons (2026-12-10)
	CDO<UPFRecipe_AltCarburantFusee>()->PFSet(LOCTEXT("R_AltFusee", "Alternative : carburant de fusée à l'oxygène"), { Amt(TurboFuel, 6), Amt(Oxygene, 3) }, { Amt(RocketFuel, 10) }, 6.f, M_Blender);
	CDO<UPFRecipe_AltTritiumPlutonium>()->PFSet(LOCTEXT("R_AltTriPu", "Alternative : tritium au plutonium"), { Amt(LingotLi, 2), Amt(PlutoniumWaste, 1) }, { Amt(Tritium, 2) }, 12.f, M_Irr); // 2026-12-11 : déchets consommés (3 + 2 → 2 : jamais choisie)
	CDO<UPFRecipe_AltAimantSupraSAM>()->PFSet(LOCTEXT("R_AltSupraSAM", "Alternative : aimant supraconducteur au SAM"), { Amt(Aimant, 4), Amt(HeatSink, 1), Amt(SAMFluctuator, 2), Amt(CoolingSystem, 1) }, { Amt(AimantSupra, 1) }, 30.f, M_Manufacturer);

	// ------------------------------------------- Câbles thermiques (2026-12-11, tktoma)
	CDO<UPFRecipe_TigeCuivre>()->PFSet(LOCTEXT("R_TigeCu", "Tige de cuivre"), { Amt(CopperIngot, 1) }, { Amt(TigeCu, 1) }, 4.f, M_ConstructorH); // comme la tige de fer
	CDO<UPFRecipe_Graphite>()->PFSet(LOCTEXT("R_Graphite", "Graphite"), { Amt(PetroleumCoke, 4), Amt(Silica, 1) }, { Amt(Graphite, 2) }, 4.f, M_Foundry);
	CDO<UPFRecipe_NitrureBore>()->PFSet(LOCTEXT("R_Nitrure", "Nitrure de bore"), { Amt(Bore, 2), Amt(Nitrogen, 4) }, { Amt(NitrureBore, 2) }, 6.f, M_Refinery);
	// Autre usage du graphite, sinon il ne servirait qu'aux câbles (jeu : 5 tôles alclad + 3 tôles de cuivre).
	CDO<UPFRecipe_AltDissipateurGraphite>()->PFSet(LOCTEXT("R_AltDissGr", "Alternative : dissipateur au graphite"), { Amt(AluminumPlate, 4), Amt(Graphite, 2) }, { Amt(HeatSink, 1) }, 8.f, M_Assembler);

	// ------------------------------------------------ Versatilité (2026-12-24, demande de tktoma)
	// Le jeu réutilise ses pièces (6 recettes par objet), nos objets s'enchaînaient (2,6) : trois pièces communes et des alternatives.
	CDO<UPFRecipe_ElectrodeGraphite>()->PFSet(NoName, { Amt(Graphite, 3), Amt(TigeCu, 1) }, { Amt(Electrode, 2) }, 6.f, M_AssemblerH); // pièce réutilisée
	CDO<UPFRecipe_PlaqueComposite>()->PFSet(NoName, { Amt(CarbureBore, 1), Amt(AluminumPlate, 3) }, { Amt(PlaqueComposite, 2) }, 8.f, M_AssemblerH); // pièce réutilisée
	CDO<UPFRecipe_BobineAimants>()->PFSet(NoName, { Amt(Aimant, 2), Amt(TigeCu, 3) }, { Amt(BobineAimants, 2) }, 6.f, M_AssemblerH); // pièce réutilisée
	CDO<UPFRecipe_AltAcierArc>()->PFSet(LOCTEXT("R_AltAcierArc", "Alternative : acier au four à arc"), { Amt(OreIron, 6), Amt(Electrode, 1) }, { Amt(SteelIngot, 6) }, 6.f, M_Foundry); // jeu : 3 minerais + 3 charbon → 3
	CDO<UPFRecipe_AltFerHydrogene>()->PFSet(LOCTEXT("R_AltFerHydrogene", "Alternative : fer réduit à l'hydrogène"), { Amt(OreIron, 6), Amt(Hydrogene, 6) }, { Amt(IronIngot, 9), Amt(Water, 4) }, 6.f, M_Refinery); // 2e usage de l'hydrogène dès le palier 6
	CDO<UPFRecipe_AltStatorAimants>()->PFSet(LOCTEXT("R_AltStatorAimants", "Alternative : stator à aimants"), { Amt(SteelPipe, 4), Amt(BobineAimants, 1) }, { Amt(Stator, 3) }, 12.f, M_Assembler); // jeu : 3 tuyaux + 8 fils → 1
	CDO<UPFRecipe_AltRotorNeodyme>()->PFSet(LOCTEXT("R_AltRotorNeodyme", "Alternative : rotor au néodyme"), { Amt(IronRod, 8), Amt(Neodyme, 1) }, { Amt(Rotor, 2) }, 10.f, M_Assembler); // jeu : 5 tiges + 25 vis → 1 (15 s)
	CDO<UPFRecipe_AltCadreComposite>()->PFSet(LOCTEXT("R_AltCadreComposite", "Alternative : cadre lourd composite"), { Amt(ModularFrame, 4), Amt(PlaqueComposite, 5), Amt(SteelPipe, 20) }, { Amt(HeavyFrame, 1) }, 30.f, M_Manufacturer); // jeu : 5 cadres + 20 tuyaux + 5 poutres encastrées + 120 vis
	CDO<UPFRecipe_AltCarbureBoreArc>()->PFSet(LOCTEXT("R_AltCarbureBoreArc", "Alternative : carbure de bore au four à arc"), { Amt(AcideBorique, 6), Amt(Electrode, 1) }, { Amt(CarbureBore, 2) }, 6.f, M_Refinery); // 6 acide = 3 bore : 2 au lieu de 1
	CDO<UPFRecipe_AltAluminiumElectrolyse>()->PFSet(LOCTEXT("R_AltAluminiumElectrolyse", "Alternative : aluminium par électrolyse"), { Amt(AluminaSolution, 10), Amt(Electrode, 1) }, { Amt(AluminumIngot, 11), Amt(CO2, 2) }, 6.f, M_Refinery); // jeu : 4 alumine → 6 débris ; 6 débris + 5 silice → 4 lingots
	CDO<UPFRecipe_AltVerreBorosilicate>()->PFSet(LOCTEXT("R_AltVerreBorosilicate", "Alternative : verre nucléaire borosilicaté"), { Amt(NuclearWaste, 10), Amt(Silica, 10), Amt(AcideBorique, 4) }, { Amt(Verre, 3) }, 12.f, M_Blender); // le vrai verre nucléaire contient du bore
	CDO<UPFRecipe_AltPoutreVerre>()->PFSet(LOCTEXT("R_AltPoutreVerre", "Alternative : poutre encastrée au verre nucléaire"), { Amt(SteelBeam, 3), Amt(Verre, 1) }, { Amt(EncasedBeam, 2) }, 10.f, M_Assembler); // débouché du verre. Jeu : 3 poutres + 6 béton → 1
	CDO<UPFRecipe_AltRefroidissementCarbo>()->PFSet(LOCTEXT("R_AltRefroidissementCarbo", "Alternative : système de refroidissement à la glace carbonique"), { Amt(HeatSink, 2), Amt(GlaceCarbo, 6), Amt(Water, 5) }, { Amt(CoolingSystem, 1) }, 10.f, M_Blender); // sans puits d'azote
	CDO<UPFRecipe_AltDissipateurNitrure>()->PFSet(LOCTEXT("R_AltDissipateurNitrure", "Alternative : dissipateur au nitrure de bore"), { Amt(AluminumPlate, 4), Amt(NitrureBore, 1) }, { Amt(HeatSink, 2) }, 12.f, M_Assembler);
	CDO<UPFRecipe_AltTurbomoteurNeodyme>()->PFSet(LOCTEXT("R_AltTurbomoteurNeodyme", "Alternative : turbomoteur au néodyme"), { Amt(Motor, 4), Amt(RadioControl, 1), Amt(BobineAimants, 6), Amt(HeatSink, 4) }, { Amt(TurboMotor, 1) }, 32.f, M_Manufacturer); // jeu : 4 systèmes de refroidissement + 2 unités + 4 moteurs + 24 caoutchouc
	CDO<UPFRecipe_AltCellulePlutoniumThorium>()->PFSet(LOCTEXT("R_AltCellulePlutoniumThorium", "Alternative : cellule de plutonium au thorium"), { Amt(PlutoniumPellet, 1), Amt(CelluleTh, 1) }, { Amt(PlutoniumCell, 1) }, 12.f, M_Assembler); // jeu : 2 pastilles + 4 béton → 1
	CDO<UPFRecipe_AltDiamantGraphite>()->PFSet(LOCTEXT("R_AltDiamantGraphite", "Alternative : diamant de graphite"), { Amt(Graphite, 6) }, { Amt(Diamond, 2) }, 4.f, M_Accelerator); // jeu : 20 charbon → 1
	CDO<UPFRecipe_AltOscillateurThorium>()->PFSet(LOCTEXT("R_AltOscillateurThorium", "Alternative : oscillateur de superposition à horloge nucléaire"), { Amt(Thorium, 4), Amt(CrystalOscillator, 1), Amt(DarkMatter, 3), Amt(QuantumEnergy, 25) }, { Amt(QuantumOscillator, 1), Amt(DarkEnergy, 25) }, 12.f, M_Encoder); // jeu : 6 matière noire + 9 tôles Alclad
	CDO<UPFRecipe_AltProcesseurPhotonique>()->PFSet(LOCTEXT("R_AltProcesseurPhotonique", "Alternative : processeur temporel photonique"), { Amt(BatteriePhotonique, 2), Amt(ComputerSuper, 1), Amt(FicsiteMesh, 10), Amt(QuantumEnergy, 25) }, { Amt(TemporalProcessor, 1), Amt(DarkEnergy, 25) }, 20.f, M_Encoder); // jeu : 5 cristaux de temps + 1 + 15
	CDO<UPFRecipe_AltAimantSupraHelium>()->PFSet(LOCTEXT("R_AltAimantSupraHelium", "Alternative : aimant supraconducteur refroidi à l'hélium"), { Amt(Aimant, 4), Amt(HeatSink, 2), Amt(Helium, 15), Amt(AzoteLiquide, 5) }, { Amt(AimantSupra, 1) }, 30.f, M_Blender); // sans système de refroidissement
	CDO<UPFRecipe_AltChargeNeutronsTritium>()->PFSet(LOCTEXT("R_AltChargeNeutronsTritium", "Alternative : charge de neutrons au tritium"), { Amt(ControlRod, 1), Amt(EncasedBeam, 4), Amt(Tritium, 2) }, { Amt(ChargeNeutrons, 3) }, 20.f, M_Accu); // sans SAM ni plasma
	CDO<UPFRecipe_AltPateBlocs>()->PFSet(LOCTEXT("R_AltPateBlocs", "Alternative : pâte nucléaire de blocs compressés"), { Amt(BlocCompresse, 10), Amt(PressureCube, 1), Amt(AzoteLiquide, 10) }, { Amt(NuclearPasta, 1) }, 120.f, M_Accelerator); // jeu : 200 poudre de cuivre
	CDO<UPFRecipe_AltPlasmaHelium3>()->PFSet(LOCTEXT("R_AltPlasmaHelium3", "Alternative : plasma quark-gluon à l'hélium-3"), { Amt(Helium3, 4), Amt(ChargeNeutrons, 1) }, { Amt(PlasmaQG, 40) }, 30.f, M_Accu); // collisions de noyaux légers
	CDO<UPFRecipe_AltCapsuleIridium>()->PFSet(LOCTEXT("R_AltCapsuleIridium", "Alternative : capsule orbitale à bouclier d'iridium"), { Amt(Iridium, 20), Amt(BlindageEtrange, 1), Amt(ProcesseurQuarks, 1), Amt(PlaqueComposite, 40) }, { Amt(CapsuleOrbitale, 1) }, 90.f, M_Manufacturer); // sans neutronium
	CDO<UPFRecipe_AltExotiqueEtoile>()->PFSet(LOCTEXT("R_AltExotiqueEtoile", "Alternative : matière exotique de poussière d'étoile"), { Amt(PoussiereEtoile, 1), Amt(DarkMatter, 2) }, { Amt(MatiereExotique, 4) }, 30.f, M_Accelerator); // sans SAM
	CDO<UPFRecipe_AltEclatStellaire>()->PFSet(LOCTEXT("R_AltEclatStellaire", "Alternative : éclats de puissance stellaires"), { Amt(CristalStellaire, 1), Amt(QuartzCrystal, 12), Amt(QuantumEnergy, 12) }, { Amt(PowerShard, 10), Amt(DarkEnergy, 12) }, 12.f, M_Encoder); // usage du cristal stellaire avant l'Arche
	CDO<UPFRecipe_AltCartoucheBore>()->PFSet(LOCTEXT("R_AltCartoucheBore", "Alternative : cartouches perforantes au carbure de bore"), { Amt(CarbureBore, 1), Amt(GunpowderMK2, 2) }, { Amt(Cartridge, 50) }, 12.f, M_Assembler); // jeu : 3 tôles de cuivre + 2 poudre → 15
	CDO<UPFRecipe_AltPoudreAmmoniac>()->PFSet(LOCTEXT("R_AltPoudreAmmoniac", "Alternative : poudre sans fumée à l'ammoniac"), { Amt(Gunpowder, 2), Amt(Ammoniac, 1) }, { Amt(GunpowderMK2, 2) }, 6.f, M_Refinery); // jeu : 2 poudre noire + 1 résidu de pétrole → 1
	CDO<UPFRecipe_AltSoufreClaus>()->PFSet(LOCTEXT("R_AltSoufreClaus", "Alternative : soufre du gaz toxique (procédé Claus)"), { Amt(GazToxique, 6), Amt(Oxygene, 3) }, { Amt(Sulfur, 3), Amt(Water, 2) }, 6.f, M_Blender); // 2e débouché du gaz toxique
	CDO<UPFRecipe_AltPoutreTrempee>()->PFSet(LOCTEXT("R_AltPoutreTrempee", "Alternative : poutre trempée à la glace"), { Amt(SteelIngot, 4), Amt(Glace, 3) }, { Amt(SteelBeam, 2) }, 6.f, M_Assembler); // jeu : 4 lingots → 1
	CDO<UPFRecipe_AltHydrogeneReformage>()->PFSet(LOCTEXT("R_AltHydrogeneReformage", "Alternative : hydrogène par vaporeformage"), { Amt(MethaneBrut, 6), Amt(Water, 6) }, { Amt(Hydrogene, 15), Amt(CO2, 3) }, 6.f, M_Blender); // sans électrolyseur ; le méthane brut garde sa limite (marais, grisou)
	CDO<UPFRecipe_AltBlindageComposite>()->PFSet(LOCTEXT("R_AltBlindageComposite", "Alternative : blindage étrange composite"), { Amt(MatiereEtrange, 2), Amt(PlaqueComposite, 20) }, { Amt(BlindageEtrange, 1) }, 40.f, M_Assembler); // sans plaque de neutronium
	CDO<UPFRecipe_AltBatterieGraphite>()->PFSet(LOCTEXT("R_AltBatterieGraphite", "Alternative : batterie à électrode de graphite"), { Amt(Carbonate, 2), Amt(Electrode, 1), Amt(SulfuricAcid, 2) }, { Amt(Battery, 2) }, 6.f, M_Blender);
	CDO<UPFRecipe_AltUniteRadioAimants>()->PFSet(LOCTEXT("R_AltUniteRadioAimants", "Alternative : unité de radiocontrôle à bobines"), { Amt(AluminumCasing, 24), Amt(CrystalOscillator, 1), Amt(Computer, 1), Amt(BobineAimants, 2) }, { Amt(RadioControl, 2) }, 48.f, M_Manufacturer); // jeu : 32 boîtiers + 1 oscillateur + 2 ordinateurs (+ 4 aimants) → 2
	CDO<UPFRecipe_AltLimiteurNitrure>()->PFSet(LOCTEXT("R_AltLimiteurNitrure", "Alternative : limiteur d'IA au nitrure de bore"), { Amt(HighSpeedWire, 20), Amt(NitrureBore, 1) }, { Amt(AILimiter, 2) }, 12.f, M_Assembler); // jeu : 5 tôles de cuivre + 20 fils rapides → 1
	CDO<UPFRecipe_AltCarburantCatalyse>()->PFSet(LOCTEXT("R_AltCarburantCatalyse", "Alternative : carburant par craquage catalytique"), { Amt(HeavyOilResidue, 6), Amt(Oxyde, 1) }, { Amt(LiquidFuel, 9) }, 6.f, M_Refinery); // les terres rares sont le vrai catalyseur des raffineries
	CDO<UPFRecipe_AltChargeNeutronsTritium>()->PFSetVariablePower(PFBalance::AccuChargeNeutronsMW, 0.f);
	CDO<UPFRecipe_AltPlasmaHelium3>()->PFSetVariablePower(PFBalance::AccuPlasmaQGMW, 0.f);
	CDO<UPFRecipe_AltExotiqueEtoile>()->PFSetVariablePower(PFBalance::ExotiqueMinMW, PFBalance::ExotiquePlageMW);

	// ---------------------- Électricité variable (accélérateur) : copiée de la recette du jeu équivalente
	{
		const auto CopyVariablePower = [](UPFRecipeBase* Recipe, const TCHAR* GameRecipe)
		{
			const UFGRecipe* Ref = LoadGameCDO<UFGRecipe>(PFPaths::Game(GameRecipe));
			if (Recipe && Ref)
			{
				Recipe->PFSetVariablePower(Ref->GetPowerConsumptionConstant(), Ref->GetPowerConsumptionFactor());
			}
		};
		CopyVariablePower(CDO<UPFRecipe_PlutoniumIrradie>(), TEXT("Recipes/HadronCollider/Recipe_Plutonium"));
		CopyVariablePower(CDO<UPFRecipe_Plasma>(), TEXT("Recipes/Converter/Recipe_DarkEnergy")); // convertisseur (2026-12-11 soir)
		// Encodeur quantique et convertisseur : électricité variable selon la recette, copiée d'une recette du jeu proche.
		CopyVariablePower(CDO<UPFRecipe_EmetteurLaser>(), TEXT("Recipes/QuantumEncoder/Recipe_SyntheticPowerShard"));
		CopyVariablePower(CDO<UPFRecipe_BatteriePhotonique>(), TEXT("Recipes/QuantumEncoder/Recipe_SyntheticPowerShard"));
		CopyVariablePower(CDO<UPFRecipe_AltEclatExotique>(), TEXT("Recipes/QuantumEncoder/Recipe_SyntheticPowerShard"));
		CopyVariablePower(CDO<UPFRecipe_AltCristalTempsPlasma>(), TEXT("Recipes/Converter/Recipe_TimeCrystal"));
		// Versatilité (2026-12-24)
		CopyVariablePower(CDO<UPFRecipe_AltDiamantGraphite>(), TEXT("Recipes/HadronCollider/Recipe_Diamond"));
		CopyVariablePower(CDO<UPFRecipe_AltPateBlocs>(), TEXT("Recipes/SpaceElevatorParts/Recipe_SpaceElevatorPart_9"));
		CopyVariablePower(CDO<UPFRecipe_AltOscillateurThorium>(), TEXT("Recipes/QuantumEncoder/Recipe_SuperpositionOscillator"));
		CopyVariablePower(CDO<UPFRecipe_AltProcesseurPhotonique>(), TEXT("Recipes/QuantumEncoder/Recipe_TemporalProcessor"));
		CopyVariablePower(CDO<UPFRecipe_AltEclatStellaire>(), TEXT("Recipes/QuantumEncoder/Recipe_SyntheticPowerShard"));
		// Paliers 10 et 11 (2026-12-12)
		CopyVariablePower(CDO<UPFRecipe_ProcesseurQuarks>(), TEXT("Recipes/QuantumEncoder/Recipe_SyntheticPowerShard"));
		CopyVariablePower(CDO<UPFRecipe_ArcheCoeur>(), TEXT("Recipes/QuantumEncoder/Recipe_SyntheticPowerShard"));
		CopyVariablePower(CDO<UPFRecipe_CristalStellaire>(), TEXT("Recipes/Converter/Recipe_TimeCrystal"));
	}

	// ------------------------------------ Contenu du 2026-12-11 (tktoma : « fait le »)
	// Tige de cuivre → fil → câble
	CDO<UPFRecipe_AltFilEtire>()->PFSet(LOCTEXT("R_AltFil", "Alternative : fil étiré"), { Amt(TigeCu, 2) }, { Amt(Wire, 5) }, 6.f, M_Constructor); // jeu : 1 lingot → 2 fils
	CDO<UPFRecipe_AltCableTorsade>()->PFSet(LOCTEXT("R_AltCabTors", "Alternative : câble torsadé"), { Amt(TigeCu, 3), Amt(Rubber, 1) }, { Amt(Cable, 4) }, 8.f, M_Assembler);
	// Alternatives chiffrées (liste « encore à chiffrer » du plan de contenu)
	CDO<UPFRecipe_AltDissipateurArgon>()->PFSet(LOCTEXT("R_AltDissAr", "Alternative : dissipateur soudé à l'argon"), { Amt(AluminumPlate, 5), Amt(CopperSheet, 3), Amt(Argon, 1) }, { Amt(HeatSink, 2) }, 12.f, M_Blender);
	CDO<UPFRecipe_AltTurbomoteurSupra>()->PFSet(LOCTEXT("R_AltTurbo", "Alternative : turbomoteur supraconducteur"), { Amt(Motor, 4), Amt(RadioControl, 2), Amt(AimantSupra, 1) }, { Amt(TurboMotor, 1) }, 32.f, M_Manufacturer); // jeu : 4 systèmes de refroidissement + 2 unités + 4 moteurs + 24 caoutchouc
	CDO<UPFRecipe_AltSupercalculateurRefroidi>()->PFSet(LOCTEXT("R_AltSuper", "Alternative : supercalculateur refroidi"), { Amt(Computer, 3), Amt(AILimiter, 2), Amt(HSConnector, 3), Amt(BidonAzote, 2) }, { Amt(ComputerSuper, 1) }, 32.f, M_Manufacturer); // jeu : 4 ordinateurs + 2 + 3 + 28 plastique
	CDO<UPFRecipe_AltCadreHelium>()->PFSet(LOCTEXT("R_AltCadreHe", "Alternative : cadre fusionné à l'hélium"), { Amt(HeavyFrame, 1), Amt(AluminumCasing, 40), Amt(Helium, 15) }, { Amt(FusedFrame, 1) }, 40.f, M_Blender); // jeu : 50 boîtiers + 25 azote
	CDO<UPFRecipe_AltCableSupra>()->PFSet(LOCTEXT("R_AltCabSupra", "Alternative : câble supraconducteur"), { Amt(Wire, 6), Amt(Oxyde, 1) }, { Amt(Cable, 5) }, 6.f, M_Assembler); // terres rares = supraconducteur (jeu : 2 fils → 1)
	// Combustible au deutérium : fusion D-D, sans tritium (donc sans chambre ni déchets). 24/12 : elle ne coûtait que 13 % des minerais de la pastille
	// normale ; pris au lithium (deutérure de lithium, le vrai combustible sec), elle en coûte environ 40 %.
	CDO<UPFRecipe_AltPastilleDD>()->PFSet(LOCTEXT("R_AltDD", "Alternative : pastille deutérium-deutérium"), { Amt(Deuterium, 8), Amt(Bore, 3), Amt(LingotLi, 5) }, { Amt(Pastille, 1) }, 24.f, M_Blender);
	CDO<UPFRecipe_AltAlcladLithium>()->PFSet(LOCTEXT("R_AltAlLi", "Alternative : tôle en alliage aluminium-lithium"), { Amt(AluminumIngot, 3), Amt(LingotLi, 1) }, { Amt(AluminumPlate, 4) }, 6.f, M_Assembler); // jeu : 3 alu + 1 cuivre → 3
	CDO<UPFRecipe_AltAlumineBoue>()->PFSet(LOCTEXT("R_AltAlBoue", "Alternative : alumine de boue rouge"), { Amt(BoueRouge, 15), Amt(Water, 10) }, { Amt(AluminaSolution, 6), Amt(Silica, 2) }, 6.f, M_Refinery);
	CDO<UPFRecipe_AltPlastiqueCO2>()->PFSet(LOCTEXT("R_AltPlCO2", "Alternative : plastique au CO2"), { Amt(PolymerResin, 6), Amt(CO2, 3), Amt(Water, 2) }, { Amt(Plastic, 5) }, 6.f, M_Blender); // jeu : 6 résine + 2 eau → 2
	// Purification du quartz : verre borosilicaté (silice + bore), au lieu de refaire les alternatives du jeu.
	CDO<UPFRecipe_AltQuartzBorosilicate>()->PFSet(LOCTEXT("R_AltQuartz", "Alternative : cristal borosilicaté"), { Amt(Silica, 4), Amt(Bore, 1) }, { Amt(QuartzCrystal, 3) }, 6.f, M_Foundry);
	// Stabilisateur de plasma : pièce de la centrale à fusion.
	CDO<UPFRecipe_StabilisateurPlasma>()->PFSet(NoName, { Amt(AimantSupra, 2), Amt(NitrureBore, 4), Amt(FusedFrame, 2), Amt(ComputerSuper, 4) }, { Amt(Stabilisateur, 1) }, 60.f, M_ManufacturerH);

	// ------------------------------------ Sous-produits et minerais rares, suite (2026-12-11, idées 1 à 7 validées par tktoma)
	// Procédé Müller-Kühne : le gypse redevient acide sulfurique (et béton).
	CDO<UPFRecipe_MullerKuehne>()->PFSet(LOCTEXT("R_MullerK", "Procédé Müller-Kühne"), { Amt(Gypse, 4), Amt(Coal, 1), Amt(Water, 2) }, { Amt(SulfuricAcid, 2), Amt(Concrete, 2) }, 6.f, M_Blender);
	// La boue rouge est riche en oxyde de fer.
	CDO<UPFRecipe_FerBoueRouge>()->PFSet(LOCTEXT("R_FerBoue", "Fer de boue rouge"), { Amt(BoueRouge, 10), Amt(Coal, 2) }, { Amt(IronIngot, 4) }, 6.f, M_Foundry);
	CDO<UPFRecipe_LaineRoche>()->PFSet(LOCTEXT("R_Laine", "Laine de roche"), { Amt(Laitier, 5) }, { Amt(LaineRoche, 2) }, 4.f, M_ConstructorH);
	CDO<UPFRecipe_LaineRocheCalcaire>()->PFSet(LOCTEXT("R_LaineCalc", "Laine de roche au calcaire"), { Amt(Stone, 4), Amt(Coal, 1) }, { Amt(LaineRoche, 2) }, 4.f, M_Foundry); // 2026-12-12 : sans laitier (Gaz)
	// Filtre sans tissu (donc sans mycélium ramassé à la main). Jeu : 2 tissus + 4 charbon + 2 plaques de fer.
	CDO<UPFRecipe_AltFiltreLaine>()->PFSet(LOCTEXT("R_AltFiltre", "Alternative : filtre à la laine de roche"), { Amt(LaineRoche, 2), Amt(Coal, 4), Amt(IronPlate, 2) }, { Amt(GasFilter, 1) }, 8.f, M_Manufacturer);
	// Jeu (modifié par le mod) : 2 dissipateurs + 2 caoutchouc + 5 eau + 12 azote liquide.
	CDO<UPFRecipe_AltRefroidissementIsole>()->PFSet(LOCTEXT("R_AltRefrIso", "Alternative : système de refroidissement isolé"), { Amt(HeatSink, 2), Amt(LaineRoche, 2), Amt(Water, 5), Amt(AzoteLiquide, 6) }, { Amt(CoolingSystem, 1) }, 10.f, M_Blender);
	CDO<UPFRecipe_AltMoteurAimants>()->PFSet(LOCTEXT("R_AltMoteur", "Alternative : moteur à aimants permanents"), { Amt(Rotor, 2), Amt(Stator, 2), Amt(Aimant, 1) }, { Amt(Motor, 3) }, 12.f, M_Manufacturer); // jeu : 2 + 2 → 1
	// Niobate de lithium (vrais filtres radio). Jeu : 36 cristaux + 28 câbles + 5 plaques renforcées → 2 (120 s).
	CDO<UPFRecipe_AltOscillateurLithium>()->PFSet(LOCTEXT("R_AltOsc", "Alternative : oscillateur au niobate de lithium"), { Amt(QuartzCrystal, 18), Amt(Carbonate, 4), Amt(Cable, 20), Amt(ReinforcedPlate, 4) }, { Amt(CrystalOscillator, 2) }, 90.f, M_Manufacturer);
	CDO<UPFRecipe_AltFerOxygene>()->PFSet(LOCTEXT("R_AltFerO2", "Alternative : haut fourneau à l'oxygène"), { Amt(IronOre, 6), Amt(Oxygene, 3) }, { Amt(IronIngot, 9), Amt(CO2, 1) }, 6.f, M_Refinery);
	CDO<UPFRecipe_AltBoitierArgon>()->PFSet(LOCTEXT("R_AltBoitAr", "Alternative : boîtier soudé à l'argon"), { Amt(AluminumIngot, 6), Amt(Argon, 1) }, { Amt(AluminumCasing, 6) }, 4.f, M_Blender); // jeu : 3 → 2
	// Hydrogène et ammoniac (2026-12-11). Pas d'ammoniac carburant : l'hydrogène vient de l'électricité (pas de boucle d'énergie).
	CDO<UPFRecipe_ElectrolyseEau>()->PFSet(LOCTEXT("R_ElectroEau", "Électrolyse de l'eau"), { Amt(Water, 10) }, { Amt(Hydrogene, 10), Amt(Oxygene, 5) }, 6.f, M_Electro);
	CDO<UPFRecipe_SyntheseAmmoniac>()->PFSet(LOCTEXT("R_Ammoniac", "Synthèse de l'ammoniac (Haber-Bosch)"), { Amt(Hydrogene, 6), Amt(Nitrogen, 2) }, { Amt(Ammoniac, 4) }, 4.f, M_Blender);
	CDO<UPFRecipe_AltAcideOstwald>()->PFSet(LOCTEXT("R_AltOstwald", "Alternative : acide nitrique (procédé Ostwald)"), { Amt(Ammoniac, 4), Amt(Oxygene, 6) }, { Amt(NitricAcid, 4) }, 6.f, M_Blender);
	// Le résidu de pétrole lourd reste la limite (pétrole) : 2,25 carburants par résidu contre 2 pour le carburant dilué du jeu.
	CDO<UPFRecipe_AltCarburantHydrocraquage>()->PFSet(LOCTEXT("R_AltHydrocraq", "Alternative : carburant par hydrocraquage"), { Amt(HeavyOilResidue, 4), Amt(Hydrogene, 4) }, { Amt(LiquidFuel, 9) }, 6.f, M_Blender);

	// ------------------------------------ Palier « Hautes énergies » (2026-12-11 soir, idées de tktoma)
	// Matière exotique : SAM + cristaux de matière noire du jeu dans l'accélérateur (électricité variable).
	CDO<UPFRecipe_MatiereExotique>()->PFSet(NoName, { Amt(SAMOre, 10), Amt(DarkMatter, 2) }, { Amt(MatiereExotique, 1) }, 30.f, M_Accelerator);
	CDO<UPFRecipe_MatiereExotique>()->PFSetVariablePower(PFBalance::ExotiqueMinMW, PFBalance::ExotiquePlageMW);
	// Plasma (tktoma, 2026-12-11 soir : remplace les cellules d'uranium) : hydrogène ionisé par le SAM, dans le convertisseur.
	CDO<UPFRecipe_Plasma>()->PFSet(NoName, { Amt(SAMIngot, 1), Amt(Hydrogene, 20) }, { Amt(Plasma, 10) }, 6.f, M_Converter);
	// Charge de neutrons : plasma + pièces du jeu classique (barre de contrôle, poutres encastrées).
	CDO<UPFRecipe_ChargeNeutrons>()->PFSet(NoName, { Amt(ControlRod, 1), Amt(EncasedBeam, 4), Amt(Plasma, 10) }, { Amt(ChargeNeutrons, 2) }, 20.f, M_Accu);
	CDO<UPFRecipe_ChargeNeutrons>()->PFSetVariablePower(PFBalance::AccuChargeNeutronsMW, 0.f);
	CDO<UPFRecipe_CapsuleTrouNoir>()->PFSet(NoName, { Amt(AimantSupra, 2), Amt(Stabilisateur, 1), Amt(FicsiteMesh, 20), Amt(QuantumOscillator, 1) }, { Amt(CapsuleTrouNoir, 1) }, 60.f, M_ManufacturerH);
	// Trou noir : la matière exotique s'effondre ; une partie ressort (sous-produit).
	CDO<UPFRecipe_TrouNoir>()->PFSet(NoName, { Amt(MatiereExotique, 4) }, { Amt(TrouNoir, 1), Amt(MatiereExotique, 1) }, 120.f, M_Accu);
	CDO<UPFRecipe_TrouNoir>()->PFSetVariablePower(PFBalance::AccuTrouNoirMinMW, PFBalance::AccuTrouNoirPlageMW);
	CDO<UPFRecipe_TrouNoirEncapsule>()->PFSet(NoName, { Amt(CapsuleTrouNoir, 1), Amt(TrouNoir, 1) }, { Amt(TrouNoirEncapsule, 1) }, 10.f, M_Assembler);
	// Encodeur quantique du jeu : la matière photonique ressort en résidu de matière noire, comme ses recettes.
	CDO<UPFRecipe_EmetteurLaser>()->PFSet(NoName, { Amt(Diamond, 2), Amt(ChargeNeutrons, 1), Amt(FicsiteMesh, 5), Amt(QuantumEnergy, 20) }, { Amt(EmetteurLaser, 1), Amt(DarkEnergy, 20) }, 30.f, M_Encoder);
	CDO<UPFRecipe_BatteriePhotonique>()->PFSet(NoName, { Amt(Battery, 1), Amt(TimeCrystal, 1), Amt(QuantumEnergy, 20) }, { Amt(BatteriePhotonique, 1), Amt(DarkEnergy, 20) }, 12.f, M_Encoder);
	// Alternative : cellules de singularité d'un trou noir (jeu : pâte nucléaire + 20 matière noire + 100 plaques + 200 béton → 10).
	CDO<UPFRecipe_AltSingulariteTrouNoir>()->PFSet(LOCTEXT("R_AltSingTN", "Alternative : cellules de singularité d'un trou noir"), { Amt(TrouNoirEncapsule, 1), Amt(IronPlate, 100), Amt(Concrete, 200) }, { Amt(SingularityCell, 20) }, 60.f, M_Manufacturer);
	// Alternatives de fin de partie (tktoma, 2026-12-11 19:54)
	// Éclat synthétique (jeu : 2 cristaux de temps + 2 matière noire + 12 cristaux de quartz + 12 matière photonique → 1 + 12 résidu).
	CDO<UPFRecipe_AltEclatExotique>()->PFSet(LOCTEXT("R_AltEclatExo", "Alternative : éclat de puissance à la matière exotique"), { Amt(MatiereExotique, 1), Amt(DarkMatter, 2), Amt(QuartzCrystal, 12), Amt(QuantumEnergy, 12) }, { Amt(PowerShard, 1), Amt(DarkEnergy, 12) }, 12.f, M_Encoder);
	// Cristal de temps (jeu : 2 diamants → 1, 10 s, convertisseur). « Un peu plus dur » : moins de diamants, mais du plasma et plus lent.

	// ------------------------------------------------ Paliers 10 et 11 (2026-12-12, PLAN_CONTENU section 8)
	// Matière dégénérée (10-2)
	CDO<UPFRecipe_PlasmaQG>()->PFSet(NoName, { Amt(Plasma, 20), Amt(ChargeNeutrons, 1) }, { Amt(PlasmaQG, 10) }, 30.f, M_Accu);
	CDO<UPFRecipe_PlasmaQG>()->PFSetVariablePower(PFBalance::AccuPlasmaQGMW, 0.f);
	CDO<UPFRecipe_BlocCompresseFer>()->PFSet(LOCTEXT("R_BlocFer", "Bloc compressé de fer"), { Amt(OreIron, 100) }, { Amt(BlocCompresse, 1) }, 10.f, M_Constructor);
	CDO<UPFRecipe_BlocCompresseCuivre>()->PFSet(LOCTEXT("R_BlocCuivre", "Bloc compressé de cuivre"), { Amt(OreCopper, 100) }, { Amt(BlocCompresse, 1) }, 10.f, M_Constructor);
	CDO<UPFRecipe_BlocCompresseCalcaire>()->PFSet(LOCTEXT("R_BlocCalcaire", "Bloc compressé de calcaire"), { Amt(Stone, 100) }, { Amt(BlocCompresse, 1) }, 10.f, M_Constructor);
	CDO<UPFRecipe_BlocCompresseCharbon>()->PFSet(LOCTEXT("R_BlocCharbon", "Bloc compressé de charbon"), { Amt(Coal, 100) }, { Amt(BlocCompresse, 1) }, 10.f, M_Constructor);
	CDO<UPFRecipe_Neutronium>()->PFSet(NoName, { Amt(BlocCompresse, 25), Amt(SingularityCell, 1), Amt(PlasmaQG, 10) }, { Amt(Neutronium, 1) }, 60.f, M_Accu);
	CDO<UPFRecipe_Neutronium>()->PFSetVariablePower(PFBalance::AccuNeutroniumMW, 0.f);
	CDO<UPFRecipe_PlaqueNeutronium>()->PFSet(NoName, { Amt(Neutronium, 1), Amt(EncasedBeam, 10) }, { Amt(PlaqueNeutronium, 4) }, 30.f, M_AssemblerH);
	// Magnétisme extrême (10-3) ; processeur à quarks et stabilisateur de champ avancés ici (pas de bâtiment requis)
	CDO<UPFRecipe_Monopole>()->PFSet(NoName, { Amt(AimantSupra, 2), Amt(Neutronium, 1), Amt(PlasmaQG, 10) }, { Amt(Monopole, 1) }, 60.f, M_Accelerator);
	CDO<UPFRecipe_Monopole>()->PFSetVariablePower(PFBalance::MonopoleMinMW, PFBalance::MonopolePlageMW);
	CDO<UPFRecipe_BobineMonopolaire>()->PFSet(NoName, { Amt(Monopole, 1), Amt(AimantSupra, 2), Amt(FicsiteMesh, 10) }, { Amt(BobineMonopolaire, 1) }, 60.f, M_ManufacturerH);
	CDO<UPFRecipe_MatiereEtrange>()->PFSet(NoName, { Amt(Neutronium, 1), Amt(PlasmaQG, 10) }, { Amt(MatiereEtrange, 2) }, 60.f, M_Accelerator);
	CDO<UPFRecipe_MatiereEtrange>()->PFSetVariablePower(PFBalance::EtrangeMinMW, PFBalance::EtrangePlageMW);
	CDO<UPFRecipe_BlindageEtrange>()->PFSet(NoName, { Amt(MatiereEtrange, 2), Amt(PlaqueNeutronium, 4) }, { Amt(BlindageEtrange, 1) }, 40.f, M_AssemblerH);
	CDO<UPFRecipe_ProcesseurQuarks>()->PFSet(NoName, { Amt(MatiereEtrange, 1), Amt(TemporalProcessor, 2), Amt(QuantumEnergy, 10) }, { Amt(ProcesseurQuarks, 1), Amt(DarkEnergy, 10) }, 60.f, M_Encoder);
	CDO<UPFRecipe_StabilisateurChamp>()->PFSet(NoName, { Amt(BobineMonopolaire, 2), Amt(Stabilisateur, 1), Amt(TrouNoirEncapsule, 1) }, { Amt(StabilisateurChamp, 1) }, 90.f, M_Manufacturer);
	// Matériaux spatiaux (11-3) : iridium, poussière d'étoile et hélium-3 viendront des sondes (11-2)
	CDO<UPFRecipe_AlliageIrNeutronium>()->PFSet(NoName, { Amt(Iridium, 2), Amt(Neutronium, 1) }, { Amt(AlliageIrNeutronium, 2) }, 20.f, M_Foundry);
	CDO<UPFRecipe_CristalStellaire>()->PFSet(NoName, { Amt(PoussiereEtoile, 5), Amt(TimeCrystal, 1), Amt(PlasmaQG, 10) }, { Amt(CristalStellaire, 1) }, 30.f, M_Converter);
	CDO<UPFRecipe_PastilleDHe3>()->PFSet(NoName, { Amt(Deuterium, 2), Amt(Helium3, 2), Amt(Bore, 1) }, { Amt(PastilleDHe3, 1) }, 24.f, M_Blender);
	// Antimatière (10-4) : piège magnétique et convoyeur magnétique obligatoires (voir APFSpaceSubsystem)
	CDO<UPFRecipe_Antimatiere>()->PFSet(NoName, { Amt(PlasmaQG, 20), Amt(Monopole, 2) }, { Amt(Antimatiere, 1) }, 120.f, M_Accu);
	CDO<UPFRecipe_Antimatiere>()->PFSetVariablePower(PFBalance::AntimatiereMinMW, PFBalance::AntimatierePlageMW);
	CDO<UPFRecipe_ChargePropulsion>()->PFSet(NoName, { Amt(Antimatiere, 1), Amt(PlaqueNeutronium, 2), Amt(BobineMonopolaire, 1) }, { Amt(ChargePropulsion, 1) }, 60.f, M_Manufacturer);
	// Catapulte orbitale (11-1) et prospection spatiale (11-2)
	CDO<UPFRecipe_CapsuleOrbitale>()->PFSet(NoName, { Amt(PlaqueNeutronium, 10), Amt(BlindageEtrange, 2), Amt(ProcesseurQuarks, 1), Amt(FicsiteMesh, 50) }, { Amt(CapsuleOrbitale, 1) }, 120.f, M_Manufacturer);
	CDO<UPFRecipe_SondeExtraction>()->PFSet(NoName, { Amt(PlaqueNeutronium, 4), Amt(ProcesseurQuarks, 1), Amt(TurboMotor, 2), Amt(BatteriePhotonique, 10) }, { Amt(SondeExtraction, 1) }, 120.f, M_Manufacturer);
	CDO<UPFRecipe_LancementCapsule>()->PFSet(LOCTEXT("R_Lancement", "Lancement d'une capsule orbitale"), { Amt(CapsuleOrbitale, 1), Amt(ChargePropulsion, 1) }, {}, 60.f, M_Catapulte);
	CDO<UPFRecipe_MissionIridium>()->PFSet(LOCTEXT("R_MissionIr", "Mission : iridium"), { Amt(SondeExtraction, 1), Amt(ChargePropulsion, 2) }, { Amt(SondeExtraction, 1), Amt(Iridium, 200) }, 600.f, M_Catapulte);
	CDO<UPFRecipe_MissionPoussiere>()->PFSet(LOCTEXT("R_MissionPous", "Mission : poussière d'étoile"), { Amt(SondeExtraction, 1), Amt(ChargePropulsion, 2) }, { Amt(SondeExtraction, 1), Amt(PoussiereEtoile, 100) }, 600.f, M_Catapulte);
	CDO<UPFRecipe_MissionHelium3>()->PFSet(LOCTEXT("R_MissionHe3", "Mission : hélium-3"), { Amt(SondeExtraction, 1), Amt(ChargePropulsion, 2) }, { Amt(SondeExtraction, 1), Amt(Helium3, 300) }, 600.f, M_Catapulte);
	for (UPFRecipeBase* Launch : { (UPFRecipeBase*)CDO<UPFRecipe_LancementCapsule>(), (UPFRecipeBase*)CDO<UPFRecipe_MissionIridium>(), (UPFRecipeBase*)CDO<UPFRecipe_MissionPoussiere>(), (UPFRecipeBase*)CDO<UPFRecipe_MissionHelium3>() })
	{
		Launch->PFSetVariablePower(PFBalance::CatapultMinMW, PFBalance::CatapultPlageMW);
	}
	// L'Arche (11-4) : les 4 pièces à livrer par l'ascenseur (phase 6)
	CDO<UPFRecipe_ArcheCoque>()->PFSet(NoName, { Amt(AlliageIrNeutronium, 10), Amt(BlindageEtrange, 4), Amt(FusedFrame, 20), Amt(StabilisateurChamp, 1) }, { Amt(ArcheCoque, 1) }, 120.f, M_Manufacturer);
	CDO<UPFRecipe_ArchePropulseur>()->PFSet(NoName, { Amt(ChargePropulsion, 4), Amt(BobineMonopolaire, 2), Amt(CoolingSystem, 10), Amt(AlliageIrNeutronium, 2) }, { Amt(ArchePropulseur, 1) }, 120.f, M_Manufacturer);
	CDO<UPFRecipe_ArcheMoteur>()->PFSet(NoName, { Amt(TrouNoirEncapsule, 1), Amt(StabilisateurChamp, 4), Amt(Monopole, 4), Amt(MatiereExotique, 1) }, { Amt(ArcheMoteur, 1) }, 180.f, M_Manufacturer);
	CDO<UPFRecipe_ArcheCoeur>()->PFSet(NoName, { Amt(ProcesseurQuarks, 2), Amt(CristalStellaire, 2), Amt(TemporalProcessor, 1), Amt(QuantumEnergy, 20) }, { Amt(ArcheCoeur, 1), Amt(DarkEnergy, 20) }, 120.f, M_Encoder);
	CDO<UPFRecipe_AltCristalTempsPlasma>()->PFSet(LOCTEXT("R_AltCTPlasma", "Alternative : cristal de temps au plasma"), { Amt(Diamond, 5), Amt(Plasma, 20) }, { Amt(TimeCrystal, 3) }, 20.f, M_Converter);
	// Refroidisseur à la matière photonique excitée (le convertisseur la produit sans ingrédient).
	CDO<UPFRecipe_Refroid_Photonique>()->PFSet(LOCTEXT("R_RfPhoto", "Refroidissement à la matière photonique"), { Amt(QuantumEnergy, 4) }, { Amt(DarkEnergy, 4) }, 6.f, M_Refroid);
	CDO<UPFRecipe_Refroid_Photonique>()->CoolingCapacity = PFBalance::Cooling_Photonique;

	// ------------------------------------ Nucléaire classique un peu affaibli (2026-12-11)
	if (FuelRod)
	{
		float& RodEnergy = UPFItemBase::PFEnergyOf(FuelRod->GetDefaultObject<UFGItemDescriptor>());
		RodEnergy *= PFBalance::UraniumRodEnergyFactor;
		UE_LOG(LogProjetFusion, Display, TEXT("Barre d'uranium : %.0f MJ (x %.2f)"), RodEnergy, PFBalance::UraniumRodEnergyFactor);
	}

	// ------------------------------------ Conditionneur du jeu (2026-12-10, B5)
	// Comme le jeu : gaz = 4 m³ par bouteille de gaz (1 s) ; liquides = 2 m³ pour 2 bidons (2 s).
	{
		struct FPack { UPFRecipeBase* Pack; UPFRecipeBase* Unpack; TSubclassOf<UFGItemDescriptor> Fluid; TSubclassOf<UFGItemDescriptor> Packed; FText PackName; FText UnpackName; };
		const FPack Gases[] = {
			{ CDO<UPFRecipe_ConditionnerOxygene>(), CDO<UPFRecipe_DeconditionnerOxygene>(), Oxygene, I<UPFDesc_BidonOxygene>(), LOCTEXT("R_POx", "Oxygène conditionné"), LOCTEXT("R_UOx", "Déconditionnement de l'oxygène") },
			{ CDO<UPFRecipe_ConditionnerArgon>(), CDO<UPFRecipe_DeconditionnerArgon>(), Argon, I<UPFDesc_BidonArgon>(), LOCTEXT("R_PAr", "Argon conditionné"), LOCTEXT("R_UAr", "Déconditionnement de l'argon") },
			{ CDO<UPFRecipe_ConditionnerMethane>(), CDO<UPFRecipe_DeconditionnerMethane>(), Methane, I<UPFDesc_BidonMethane>(), LOCTEXT("R_PMe", "Méthane conditionné"), LOCTEXT("R_UMe", "Déconditionnement du méthane") },
			{ CDO<UPFRecipe_ConditionnerHelium>(), CDO<UPFRecipe_DeconditionnerHelium>(), Helium, I<UPFDesc_BidonHelium>(), LOCTEXT("R_PHe", "Hélium conditionné"), LOCTEXT("R_UHe", "Déconditionnement de l'hélium") },
			{ CDO<UPFRecipe_ConditionnerDeuterium>(), CDO<UPFRecipe_DeconditionnerDeuterium>(), Deuterium, I<UPFDesc_BidonDeuterium>(), LOCTEXT("R_PDe", "Deutérium conditionné"), LOCTEXT("R_UDe", "Déconditionnement du deutérium") },
			{ CDO<UPFRecipe_ConditionnerTritium>(), CDO<UPFRecipe_DeconditionnerTritium>(), Tritium, I<UPFDesc_BidonTritium>(), LOCTEXT("R_PTr", "Tritium conditionné"), LOCTEXT("R_UTr", "Déconditionnement du tritium") },
		};
		for (const FPack& P : Gases)
		{
			P.Pack->PFSet(P.PackName, { Amt(P.Fluid, 4), Amt(GasTank, 1) }, { Amt(P.Packed, 1) }, 1.f, M_Packager);
			P.Unpack->PFSet(P.UnpackName, { Amt(P.Packed, 1) }, { Amt(P.Fluid, 4), Amt(GasTank, 1) }, 1.f, M_Packager);
		}
		const FPack Liquids[] = {
			{ CDO<UPFRecipe_ConditionnerAzoteLiquide>(), CDO<UPFRecipe_DeconditionnerAzoteLiquide>(), AzoteLiquide, I<UPFDesc_BidonAzoteLiquide>(), LOCTEXT("R_PLN", "Azote liquide conditionné"), LOCTEXT("R_ULN", "Déconditionnement de l'azote liquide") },
			{ CDO<UPFRecipe_ConditionnerEauLourde>(), CDO<UPFRecipe_DeconditionnerEauLourde>(), EauLourde, I<UPFDesc_BidonEauLourde>(), LOCTEXT("R_PEL", "Eau lourde conditionnée"), LOCTEXT("R_UEL", "Déconditionnement de l'eau lourde") },
			{ CDO<UPFRecipe_ConditionnerCarburantOxygene>(), CDO<UPFRecipe_DeconditionnerCarburantOxygene>(), CarbOxy, I<UPFDesc_BidonCarburantOxygene>(), LOCTEXT("R_PCO", "Carburant oxygéné conditionné"), LOCTEXT("R_UCO", "Déconditionnement du carburant oxygéné") },
		};
		for (const FPack& P : Liquids)
		{
			P.Pack->PFSet(P.PackName, { Amt(P.Fluid, 2), Amt(FluidCanister, 2) }, { Amt(P.Packed, 2) }, 2.f, M_Packager);
			P.Unpack->PFSet(P.UnpackName, { Amt(P.Packed, 2) }, { Amt(P.Fluid, 2), Amt(FluidCanister, 2) }, 1.f, M_Packager);
		}
	}

	// =============================================== Recettes du jeu modifiées (2026-12-10)
	// Les ressources du mod passent d'abord par les machines du jeu ; ces recettes utilisent les produits transformés.
	{
		const auto Recipe = [](const TCHAR* RelativePath) { return LoadGameCDO<UFGRecipe>(PFPaths::Game(RelativePath)); };
		// Nucléaire : l'uranium doit être enrichi (même quantité de minerai au total : 1 enrichi = 5 minerais).
		PFChangeIngredient(Recipe(TEXT("Recipes/Assembler/Recipe_UraniumCell")), OreUranium, Amt(UraniumEnrichi, 2));
		PFChangeIngredient(Recipe(TEXT("Recipes/AlternateRecipes/Parts/Recipe_Alternate_UraniumCell_1")), OreUranium, Amt(UraniumEnrichi, 1));
		// Électronique : oxyde de terres rares.
		PFChangeIngredient(Recipe(TEXT("Recipes/Manufacturer/Recipe_HighSpeedConnector")), nullptr, Amt(Oxyde, 2));
		PFChangeIngredient(Recipe(TEXT("Recipes/AlternateRecipes/Parts/Recipe_Alternate_HighSpeedConnector")), nullptr, Amt(Oxyde, 3));
		// Unité de radiocontrôle : aimants permanents.
		PFChangeIngredient(Recipe(TEXT("Recipes/Manufacturer/Recipe_RadioControlUnit")), nullptr, Amt(Aimant, 4));
		PFChangeIngredient(Recipe(TEXT("Recipes/AlternateRecipes/Parts/Recipe_Alternate_RadioControlUnit_1")), nullptr, Amt(Aimant, 2));
		PFChangeIngredient(Recipe(TEXT("Recipes/AlternateRecipes/New_Update4/Recipe_Alternate_RadioControlSystem")), Rubber, Amt(Aimant, 6));
		// Batteries : carbonate de lithium.
		PFChangeIngredient(Recipe(TEXT("Recipes/Manufacturer/Recipe_Battery")), nullptr, Amt(Carbonate, 1));
		PFChangeIngredient(Recipe(TEXT("Recipes/AlternateRecipes/New_Update4/Recipe_Alternate_ClassicBattery")), Wire, Amt(Carbonate, 2));
		// Systèmes de refroidissement : azote liquide (12 m³ = 24 m³ d'azote liquéfié).
		PFChangeIngredient(Recipe(TEXT("Recipes/Blender/Recipe_CoolingSystem")), Nitrogen, Amt(AzoteLiquide, 12));
		PFChangeIngredient(Recipe(TEXT("Recipes/AlternateRecipes/New_Update4/Recipe_Alternate_CoolingDevice")), Nitrogen, Amt(AzoteLiquide, 12));
		// Machines du jeu (2026-12-11) : centrale nucléaire au carbure de bore, accélérateur aux aimants permanents.
		PFChangeIngredient(Recipe(TEXT("Recipes/Buildings/Recipe_GeneratorNuclear")), nullptr, Amt(CarbureBore, 20));
		PFChangeIngredient(Recipe(TEXT("Recipes/Buildings/Recipe_HadronCollider")), nullptr, Amt(Aimant, 20));
		// 2026-12-24 (versatilité) : foreuse Mk3 au néodyme (tuyaux d'acier remplacés), portail sur batteries photoniques (jalon 9-4 → « Hautes énergies »).
		PFChangeIngredient(Recipe(TEXT("Recipes/Buildings/Recipe_MinerMk3")), SteelPipe, Amt(Neodyme, 20));
		PFChangeIngredient(Recipe(TEXT("Recipes/Buildings/Recipe_Portal")), SAMFluctuator, Amt(BatteriePhotonique, 10));
		// Pièces de l'ascenseur spatial (2026-12-11) : le contenu du mod entre dans les livraisons.
		PFChangeIngredient(Recipe(TEXT("Recipes/SpaceElevatorParts/Recipe_SpaceElevatorPart_4")), nullptr, Amt(TigeCu, 10));     // moteur modulaire (phase 2 : avant les aimants) : bobinages
		PFChangeIngredient(Recipe(TEXT("Recipes/SpaceElevatorParts/Recipe_SpaceElevatorPart_6")), ControlRod, Amt(Aimant, 4));    // générateur de champ magnétique : 2 aimants par barre de contrôle remplacée
		PFChangeIngredient(Recipe(TEXT("Recipes/SpaceElevatorParts/Recipe_SpaceElevatorPart_9")), nullptr, Amt(AzoteLiquide, 10)); // pâte nucléaire : place fluide libre
		// Barre de ficsonium : étape obligatoire par les charges de neutrons (tktoma, 2026-12-11 soir). Jalon 9-5 → prérequis « Hautes énergies ».
		PFChangeIngredient(Recipe(TEXT("Recipes/HadronCollider/Recipe_FicsoniumFuelRod")), ControlRod, Amt(ChargeNeutrons, 2));
	}

	// ========================================================== Bâtiments
	struct FBuildingDef { UPFBuildingDescBase* Desc; UPFRecipeBase* Recipe; TArray<FItemAmount> Cost; };
	const TArray<FBuildingDef> Buildings = {
		// 2026-12-11 : tiges de cuivre (conduction) à la place des tôles de cuivre
		{ CDO<UPFDescB_Radiateur>(), CDO<UPFBuild_Radiateur>(), { Amt(TigeCu, 10), Amt(Rotor, 4), Amt(Wire, 20) } },
		{ CDO<UPFDescB_Refroidisseur>(), CDO<UPFBuild_Refroidisseur>(), { Amt(SteelPipe, 10), Amt(Motor, 4), Amt(TigeCu, 10) } },
		{ CDO<UPFDescB_Accumulateur>(), CDO<UPFBuild_Accumulateur>(), { Amt(FusedFrame, 20), Amt(AimantSupra, 20), Amt(TemporalProcessor, 10), Amt(CoolingSystem, 50) } }, // 2026-12-11 soir
		{ CDO<UPFDescB_ReservoirFroid>(), CDO<UPFBuild_ReservoirFroid>(), { Amt(HeavyFrame, 4), Amt(SteelPipe, 20), Amt(LaineRoche, 20), Amt(TigeCu, 10) } }, // 2026-12-11 : isolé à la laine de roche
		{ CDO<UPFDescB_TourRefroidissement>(), CDO<UPFBuild_TourRefroidissement>(), { Amt(Concrete, 30), Amt(SteelPipe, 10), Amt(Motor, 4) } },
		{ CDO<UPFDescB_TurbineVapeur>(), CDO<UPFBuild_TurbineVapeur>(), { Amt(HeavyFrame, 4), Amt(Motor, 8), Amt(Rotor, 10), Amt(LaineRoche, 10) } }, // 2026-12-11 : isolation
		{ CDO<UPFDescB_CollecteurGaz>(), CDO<UPFBuild_CollecteurGaz>(), { Amt(SteelPipe, 10), Amt(Motor, 5), Amt(Rubber, 10), Amt(GasFilter, 2) } }, // 2026-12-11 : filtres
		{ CDO<UPFDescB_Cheminee>(), CDO<UPFBuild_Cheminee>(), { Amt(SteelPipe, 20), Amt(Concrete, 20) } },
		{ CDO<UPFDescB_MachineTri>(), CDO<UPFBuild_MachineTri>(), { Amt(HeavyFrame, 4), Amt(Computer, 10), Amt(SteelPipe, 20) } }, // 2026-12-12 : tuyaux au lieu de boîtiers alu (Gaz au palier 6)
		{ CDO<UPFDescB_Electrolyseur>(), CDO<UPFBuild_Electrolyseur>(), { Amt(HeavyFrame, 4), Amt(Computer, 10), Amt(Cable, 30), Amt(Electrode, 10) } }, // 2026-12-24 : vraies électrodes
		{ CDO<UPFDescB_ModuleForeuse>(), CDO<UPFBuild_ModuleForeuse>(), { Amt(HeavyFrame, 4), Amt(Motor, 8), Amt(Computer, 10), Amt(PlaqueComposite, 10) } }, // 2026-12-24 : outils au carbure de bore
		{ CDO<UPFDescB_ChambreIrradiation>(), CDO<UPFBuild_ChambreIrradiation>(), { Amt(HeavyFrame, 10), Amt(EncasedBeam, 20), Amt(ControlRod, 5), Amt(PlaqueComposite, 20), Amt(Verre, 10) } }, // blindage : verre nucléaire et plaques composites
		{ CDO<UPFDescB_CentraleFusion>(), CDO<UPFBuild_CentraleFusion>(), { Amt(FusedFrame, 20), Amt(ComputerSuper, 30), Amt(Stabilisateur, 10), Amt(CoolingSystem, 50), Amt(PlaqueComposite, 100) } }, // stabilisateurs, et blindage composite (24/12)
		// Réseau thermique (câbles : coût par mètre, comme les tuyaux)
		// 2026-12-11 (tktoma) : Mk1 tiges de cuivre ; Mk2 + un conducteur (graphite) ; Mk3 + nitrure de bore
		{ CDO<UPFDescB_CableThermiqueMk1>(), CDO<UPFBuild_CableThermiqueMk1>(), { Amt(TigeCu, 2) } },
		{ CDO<UPFDescB_CableThermiqueMk2>(), CDO<UPFBuild_CableThermiqueMk2>(), { Amt(TigeCu, 2), Amt(Graphite, 1) } },
		{ CDO<UPFDescB_CableThermiqueMk3>(), CDO<UPFBuild_CableThermiqueMk3>(), { Amt(TigeCu, 2), Amt(Graphite, 1), Amt(NitrureBore, 1) } },
		{ CDO<UPFDescB_SupportCable>(), CDO<UPFBuild_SupportCable>(), { Amt(Concrete, 2), Amt(TigeCu, 1) } }, // déjà en béton
		// Tuyau Mk3 (coût par mètre ; jeu : Mk2 = 2 tôles de cuivre + 1 plastique)
		{ CDO<UPFDescB_TuyauMk3>(), CDO<UPFBuild_TuyauMk3>(), { Amt(AluminumPlate, 2), Amt(Plastic, 1) } },
		{ CDO<UPFDescB_TuyauMk3SansIndicateur>(), CDO<UPFBuild_TuyauMk3SansIndicateur>(), { Amt(AluminumPlate, 2), Amt(Plastic, 1) } },
		{ CDO<UPFDescB_SupportCableMural>(), CDO<UPFBuild_SupportCableMural>(), { Amt(TigeCu, 2), Amt(Concrete, 1) } },
		{ CDO<UPFDescB_SupportCablePlafond>(), CDO<UPFBuild_SupportCablePlafond>(), { Amt(TigeCu, 2), Amt(Concrete, 1) } },
		{ CDO<UPFDescB_FusionneurThermique>(), CDO<UPFBuild_FusionneurThermique>(), { Amt(TigeCu, 4), Amt(Rotor, 1), Amt(Concrete, 1) } },
		// Train Mk2 (PLAN_CONTENU section 9) : la locomotive, un véhicule, est plus bas
		{ CDO<UPFDescB_GareMk2>(), CDO<UPFBuild_GareMk2>(), { Amt(HeavyFrame, 20), Amt(Computer, 20), Amt(Concrete, 50), Amt(Aimant, 20) } },
		{ CDO<UPFDescB_QuaiFretMk2>(), CDO<UPFBuild_QuaiFretMk2>(), { Amt(HeavyFrame, 20), Amt(Computer, 20), Amt(Concrete, 50), Amt(Aimant, 20) } },
		{ CDO<UPFDescB_QuaiFluideMk2>(), CDO<UPFBuild_QuaiFluideMk2>(), { Amt(HeavyFrame, 20), Amt(Computer, 20), Amt(Concrete, 50), Amt(Aimant, 20) } },
		// Paliers 10 et 11 (2026-12-12, PLAN_CONTENU section 9)
		{ CDO<UPFDescB_ForeuseLaser>(), CDO<UPFBuild_ForeuseLaser>(), { Amt(TrouNoirEncapsule, 2), Amt(EmetteurLaser, 4), Amt(FusedFrame, 20), Amt(TemporalProcessor, 10), Amt(CoolingSystem, 50) } },
		{ CDO<UPFDescB_ExtracteurLaser>(), CDO<UPFBuild_ExtracteurLaser>(), { Amt(TrouNoirEncapsule, 1), Amt(EmetteurLaser, 2), Amt(FusedFrame, 10), Amt(TemporalProcessor, 5), Amt(CoolingSystem, 30) } },
		{ CDO<UPFDescB_ModuleForeuseMk2>(), CDO<UPFBuild_ModuleForeuseMk2>(), { Amt(EmetteurLaser, 1), Amt(FusedFrame, 10), Amt(ComputerSuper, 10), Amt(CoolingSystem, 20), Amt(PlaqueComposite, 20) } },
		{ CDO<UPFDescB_ModuleForeuseMk3>(), CDO<UPFBuild_ModuleForeuseMk3>(), { Amt(TrouNoirEncapsule, 1), Amt(EmetteurLaser, 2), Amt(FusedFrame, 20), Amt(TemporalProcessor, 10) } },
		{ CDO<UPFDescB_ModuleExtracteurMk1>(), CDO<UPFBuild_ModuleExtracteurMk1>(), { Amt(EmetteurLaser, 1), Amt(HeavyFrame, 10), Amt(ComputerSuper, 10) } },
		{ CDO<UPFDescB_ModuleExtracteurMk2>(), CDO<UPFBuild_ModuleExtracteurMk2>(), { Amt(TrouNoirEncapsule, 1), Amt(EmetteurLaser, 2), Amt(FusedFrame, 20) } },
		{ CDO<UPFDescB_PiegeMagnetique>(), CDO<UPFBuild_PiegeMagnetique>(), { Amt(BobineMonopolaire, 4), Amt(PlaqueNeutronium, 20), Amt(ComputerSuper, 10), Amt(MatiereExotique, 10) } }, // 24/12 : la matière exotique repousse l'antimatière
		{ CDO<UPFDescB_ConvoyeurMagnetique>(), CDO<UPFBuild_ConvoyeurMagnetique>(), { Amt(AimantSupra, 1), Amt(FicsiteMesh, 2) } }, // par mètre
		{ CDO<UPFDescB_CatapulteOrbitale>(), CDO<UPFBuild_CatapulteOrbitale>(), { Amt(PlaqueNeutronium, 50), Amt(BobineMonopolaire, 20), Amt(ProcesseurQuarks, 20), Amt(FusedFrame, 100), Amt(StabilisateurChamp, 10) } },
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
			// Somersloops : comme le jeu, la production double quand tous les emplacements sont pleins (0,25 chacun pour 4, 0,5 pour 2).
			const int32 Somersloops = PFBalance::GetBuildingSomersloops(Desc->AssetName);
			if (Somersloops >= 0 && BuildClass->IsChildOf(AFGBuildableFactory::StaticClass()))
			{
				AFGBuildableFactory* Machine = BuildClass->GetDefaultObject<AFGBuildableFactory>();
				const auto SetBool = [Machine](const TCHAR* Name, bool bValue) { if (const FBoolProperty* P = FindFProperty<FBoolProperty>(AFGBuildableFactory::StaticClass(), Name)) { P->SetPropertyValue_InContainer(Machine, bValue); } };
				SetBool(TEXT("mCanChangeProductionBoost"), Somersloops > 0);
				if (Somersloops > 0)
				{
					SetBool(TEXT("mOverrideProductionShardSlotSize"), true);
					if (const FIntProperty* P = FindFProperty<FIntProperty>(AFGBuildableFactory::StaticClass(), TEXT("mProductionShardSlotSize"))) { P->SetPropertyValue_InContainer(Machine, Somersloops); }
					if (const FFloatProperty* P = FindFProperty<FFloatProperty>(AFGBuildableFactory::StaticClass(), TEXT("mProductionShardBoostMultiplier"))) { P->SetPropertyValue_InContainer(Machine, 1.f / Somersloops); }
				}
			}
			// Tuyau Mk3 : débit imposé (le Blueprint, enfant du tuyau Mk2, garderait 600 m³/min).
			if (Desc->AssetName.StartsWith(TEXT("TuyauMk3")))
			{
				if (BuildClass->IsChildOf(AFGBuildablePipeline::StaticClass()))
				{
					AFGBuildablePipeline* Pipe = BuildClass->GetDefaultObject<AFGBuildablePipeline>();
					Pipe->mFlowLimit = PFBalance::PipeMk3FlowPerMinute / 60.f;
					// Nom affiché en visant le tuyau : celui du descripteur (le Blueprint hérite de « Pipeline Mk.2 »).
					if (FTextProperty* NameProp = FindFProperty<FTextProperty>(AFGBuildable::StaticClass(), TEXT("mDisplayName")))
					{
						NameProp->SetPropertyValue_InContainer(Pipe, UFGItemDescriptor::GetItemName(Desc->GetClass()));
					}
					if (FTextProperty* DescProp = FindFProperty<FTextProperty>(AFGBuildable::StaticClass(), TEXT("mDescription")))
					{
						DescProp->SetPropertyValue_InContainer(Pipe, UFGItemDescriptor::GetItemDescription(Desc->GetClass()));
					}
					UE_LOG(LogProjetFusion, Display, TEXT("%s : débit max %.0f m³/min"), *Desc->AssetName, Pipe->mFlowLimit * 60.f);
				}
				else
				{
					UE_LOG(LogProjetFusion, Error, TEXT("Tuyau Mk3 : %s n'est pas un tuyau (classe parente attendue : Build_PipelineMK2)"), *BuildClass->GetName());
				}
			}
			// Bâtiments enfants d'un Blueprint du jeu (2026-12-12) : nom du descripteur ; réglages des lasers.
			const bool bLaser = Desc->AssetName == TEXT("ForeuseLaser") || Desc->AssetName == TEXT("ExtracteurLaser");
			if (bLaser || Desc->AssetName == TEXT("ConvoyeurMagnetique") || FPFTrains::IsTrainBuilding(Desc->AssetName))
			{
				AFGBuildable* Child = BuildClass->GetDefaultObject<AFGBuildable>();
				if (FTextProperty* NameProp = FindFProperty<FTextProperty>(AFGBuildable::StaticClass(), TEXT("mDisplayName")))
				{
					NameProp->SetPropertyValue_InContainer(Child, UFGItemDescriptor::GetItemName(Desc->GetClass()));
				}
				if (FTextProperty* DescProp = FindFProperty<FTextProperty>(AFGBuildable::StaticClass(), TEXT("mDescription")))
				{
					DescProp->SetPropertyValue_InContainer(Child, UFGItemDescriptor::GetItemDescription(Desc->GetClass()));
				}
			}
			if (bLaser)
			{
				if (BuildClass->IsChildOf(AFGBuildableResourceExtractor::StaticClass()))
				{
					AFGBuildableFactory* Laser = BuildClass->GetDefaultObject<AFGBuildableFactory>();
					PFSetFactoryPowerConsumption(Laser, PFBalance::LaserBaseMW);
					if (FFloatProperty* Exponent = FindFProperty<FFloatProperty>(AFGBuildableFactory::StaticClass(), TEXT("mPowerConsumptionExponent")))
					{
						Exponent->SetPropertyValue_InContainer(Laser, PFBalance::LaserPowerExponent);
					}
					// Sans Power Shard ni Somersloop : le débit vient des sorties (APFSpaceSubsystem).
					if (FBoolProperty* Override = FindFProperty<FBoolProperty>(AFGBuildableFactory::StaticClass(), TEXT("mOverridePotentialShardSlots")))
					{
						Override->SetPropertyValue_InContainer(Laser, true);
					}
					if (FIntProperty* Slots = FindFProperty<FIntProperty>(AFGBuildableFactory::StaticClass(), TEXT("mPotentialShardSlots")))
					{
						Slots->SetPropertyValue_InContainer(Laser, 0);
					}
					if (FBoolProperty* Boost = FindFProperty<FBoolProperty>(AFGBuildableFactory::StaticClass(), TEXT("mCanChangeProductionBoost")))
					{
						Boost->SetPropertyValue_InContainer(Laser, false);
					}
					UE_LOG(LogProjetFusion, Display, TEXT("%s : laser, %.0f MW de base, exposant %.1f, sans Power Shard"), *Desc->AssetName, PFBalance::LaserBaseMW, PFBalance::LaserPowerExponent);
				}
				else
				{
					UE_LOG(LogProjetFusion, Error, TEXT("%s doit être enfant de Build_MinerMk3 (foreuse) ou Build_OilPump (extracteur)"), *Desc->AssetName);
				}
			}
		}
		else
		{
			UE_LOG(LogProjetFusion, Warning, TEXT("Blueprint manquant : %s (le bâtiment ne sera pas constructible)"), *BuildPath(Desc->AssetName));
		}

		const bool bPower = Desc->SubCategoryPath.Contains(TEXT("Sub_Power"));
		const bool bStorage = Desc->SubCategoryPath.Contains(TEXT("Sub_Organisation"));
		const bool bLogistics = Desc->SubCategoryPath.Contains(TEXT("Sub_Transport"));
		const bool bTrains = Desc->SubCategoryPath.Contains(TEXT("SC_Trains"));
		const FString CatPath = bTrains ? PFCat::Vehicles() : bPower ? PFCat::Power() : (bStorage ? PFCat::Organisation() : (bLogistics ? PFCat::Logistics() : PFCat::Production()));
		UClass* Cat = TSoftClassPtr<UFGCategory>(FSoftObjectPath(CatPath)).LoadSynchronous();
		UClass* SubCat = TSoftClassPtr<UFGCategory>(FSoftObjectPath(Desc->SubCategoryPath)).LoadSynchronous();
		Desc->PFSetCategories(Cat, SubCat);

		if (UTexture2D* Icon = LoadIcon(Desc->AssetName))
		{
			UFGItemDescriptor::SetSmallIcon(Desc->GetClass(), Icon);
			UFGItemDescriptor::SetBigIcon(Desc->GetClass(), Icon);
		}
		// Ordre dans le menu de construction (2026-12-14, demande de tktoma). Priorités du jeu relevées (PFExtract) :
		// tuyaux 0-5 (jonction 2, pompes 3-4, vanne 5), supports de tuyau 0-3, stockage 1-9 (tampon 8, tampon industriel 9),
		// fabrication 1-21 (puis convertisseur 100), générateurs 1-20, foreuses 3-5. Les blocs plus bas (tuyau Mk3,
		// foreuse et extracteur laser, convoyeur magnétique) se rangent eux-mêmes après leur bâtiment du jeu.
		{
			static const TMap<FString, float> MenuOrder = {
				{ TEXT("CableThermiqueMk1"), 10.f }, { TEXT("CableThermiqueMk2"), 11.f }, { TEXT("CableThermiqueMk3"), 12.f },
				{ TEXT("FusionneurThermique"), 13.f },
				{ TEXT("SupportCable"), 10.f }, { TEXT("SupportCableMural"), 11.f }, { TEXT("SupportCablePlafond"), 12.f },
				{ TEXT("ReservoirFroid"), 10.f },
				{ TEXT("Radiateur"), 30.f }, { TEXT("Refroidisseur"), 31.f }, { TEXT("TourRefroidissement"), 32.f },
				{ TEXT("CollecteurGaz"), 40.f }, { TEXT("MachineTri"), 41.f }, { TEXT("Electrolyseur"), 42.f }, { TEXT("Cheminee"), 43.f },
				{ TEXT("ChambreIrradiation"), 50.f }, { TEXT("Accumulateur"), 60.f }, { TEXT("PiegeMagnetique"), 61.f },
				{ TEXT("CatapulteOrbitale"), 62.f },
				{ TEXT("TurbineVapeur"), 8.5f }, { TEXT("CentraleFusion"), 9.f },
				{ TEXT("ModuleForeuse"), 5.6f }, { TEXT("ModuleForeuseMk2"), 5.7f }, { TEXT("ModuleForeuseMk3"), 5.8f },
				{ TEXT("ModuleExtracteurMk1"), 2.6f }, { TEXT("ModuleExtracteurMk2"), 2.7f },
			};
			if (const float* Priority = MenuOrder.Find(Desc->AssetName)) { Desc->PFSetMenuPriority(*Priority); }
		}
		// Tuyau Mk3 : rangé juste après le tuyau Mk2 du jeu (avec ou sans indicateur), avec son icône tant que T_TuyauMk3 n'existe pas.
		if (Desc->AssetName.StartsWith(TEXT("TuyauMk3")))
		{
			const bool bNoIndicator = Desc->AssetName == TEXT("TuyauMk3SansIndicateur");
			if (const TSubclassOf<UFGItemDescriptor> PipeMk2 = LoadItem(Building(TEXT("PipelineMk2"), bNoIndicator ? TEXT("Desc_PipelineMK2_NoIndicator") : TEXT("Desc_PipelineMK2"))))
			{
				Desc->PFSetMenuPriority(UFGItemDescriptor::GetMenuPriority(PipeMk2) + 0.5f);
				Desc->PFSetQuickSwitchGroup(UFGItemDescriptor::GetQuickSwitchGroup(PipeMk2));
				if (!UFGItemDescriptor::GetSmallIcon(Desc->GetClass()))
				{
					UFGItemDescriptor::SetSmallIcon(Desc->GetClass(), UFGItemDescriptor::GetSmallIcon(PipeMk2));
					UFGItemDescriptor::SetBigIcon(Desc->GetClass(), UFGItemDescriptor::GetBigIcon(PipeMk2));
				}
			}
		}

		// Enfants d'un bâtiment du jeu (2026-12-12) : rangés juste après lui, même groupe de changement rapide, son icône à défaut.
		{
			FString Folder, GameDesc;
			if (Desc->AssetName == TEXT("ForeuseLaser")) { Folder = TEXT("MinerMK3"); GameDesc = TEXT("Desc_MinerMk3"); }
			else if (Desc->AssetName == TEXT("ExtracteurLaser")) { Folder = TEXT("OilPump"); GameDesc = TEXT("Desc_OilPump"); }
			else if (Desc->AssetName == TEXT("ConvoyeurMagnetique")) { Folder = TEXT("ConveyorBeltMk1"); GameDesc = TEXT("Desc_ConveyorBeltMk1"); }
			else if (Desc->AssetName == TEXT("GareMk2")) { Folder = TEXT("Train/Station"); GameDesc = TEXT("Desc_TrainStation"); }
			else if (Desc->AssetName == TEXT("QuaiFretMk2")) { Folder = TEXT("Train/Station"); GameDesc = TEXT("Desc_TrainDockingStation"); }
			else if (Desc->AssetName == TEXT("QuaiFluideMk2")) { Folder = TEXT("Train/Station"); GameDesc = TEXT("Desc_TrainDockingStationLiquid"); }
			const TSubclassOf<UFGItemDescriptor> Parent = Folder.IsEmpty() ? nullptr : LoadItem(Building(Folder, GameDesc));
			if (Parent)
			{
				Desc->PFSetMenuPriority(UFGItemDescriptor::GetMenuPriority(Parent) + 0.5f);
				if (Desc->AssetName != TEXT("ConvoyeurMagnetique")) { Desc->PFSetQuickSwitchGroup(UFGItemDescriptor::GetQuickSwitchGroup(Parent)); }
				if (!UFGItemDescriptor::GetSmallIcon(Desc->GetClass()))
				{
					UFGItemDescriptor::SetSmallIcon(Desc->GetClass(), UFGItemDescriptor::GetSmallIcon(Parent));
					UFGItemDescriptor::SetBigIcon(Desc->GetClass(), UFGItemDescriptor::GetBigIcon(Parent));
				}
			}
		}

		Def.Recipe->PFSet(FText::GetEmpty(), Def.Cost, { FItemAmount(Desc->GetClass(), 1) }, 1.f, M_BuildGun);
	}

	// ============================================================ Véhicules : locomotive Mk2 (2026-12-23)
	{
		UPFDescV_LocomotiveMk2* Desc = CDO<UPFDescV_LocomotiveMk2>();
		UClass* VehicleClass = TSoftClassPtr<AFGVehicle>(FSoftObjectPath(FPFTrains::LocomotiveClassPath)).LoadSynchronous();
		if (VehicleClass && VehicleClass->IsChildOf(AFGLocomotive::StaticClass()))
		{
			Desc->PFSetVehicle(VehicleClass);
			FPFTrains::ApplyPower(VehicleClass->GetDefaultObject<AFGLocomotive>());
		}
		else
		{
			UE_LOG(LogProjetFusion, Warning, TEXT("Blueprint manquant : %s (lancer Outils/pf_trains.py dans l'éditeur ; la locomotive Mk2 ne sera pas constructible)"), FPFTrains::LocomotiveClassPath);
		}
		if (UTexture2D* Icon = LoadIcon(Desc->AssetName))
		{
			UFGItemDescriptor::SetSmallIcon(Desc->GetClass(), Icon);
			UFGItemDescriptor::SetBigIcon(Desc->GetClass(), Icon);
		}
		UClass* Cat = TSoftClassPtr<UFGCategory>(FSoftObjectPath(PFCat::Vehicles())).LoadSynchronous();
		UClass* SubCat = TSoftClassPtr<UFGCategory>(FSoftObjectPath(PFCat::Trains())).LoadSynchronous();
		Desc->PFPlaceNextTo(LoadItem(TEXT("/Game/FactoryGame/Buildable/Vehicle/Train/Locomotive/Desc_Locomotive.Desc_Locomotive_C")), Cat, SubCat);
		CDO<UPFBuild_LocomotiveMk2>()->PFSet(FText::GetEmpty(), { Amt(HeavyFrame, 10), Amt(Motor, 10), Amt(Computer, 10), Amt(Aimant, 20) },
			{ FItemAmount(Desc->GetClass(), 1) }, 1.f, M_BuildGun);

		// Wagon Mk2 (2026-12-24, tktoma : « wagons Mk2 dans le style de la locomotive, inventaire par 2 »)
		UPFDescV_WagonMk2* Wagon = CDO<UPFDescV_WagonMk2>();
		UClass* WagonClass = TSoftClassPtr<AFGVehicle>(FSoftObjectPath(FPFTrains::WagonClassPath)).LoadSynchronous();
		if (WagonClass && WagonClass->IsChildOf(AFGFreightWagon::StaticClass()))
		{
			Wagon->PFSetVehicle(WagonClass);
			FPFTrains::ApplyWagon(WagonClass->GetDefaultObject<AFGFreightWagon>());
		}
		else
		{
			UE_LOG(LogProjetFusion, Warning, TEXT("Blueprint manquant : %s (lancer Outils/pf_trains.py dans l'éditeur ; le wagon Mk2 ne sera pas constructible)"), FPFTrains::WagonClassPath);
		}
		if (UTexture2D* Icon = LoadIcon(Wagon->AssetName))
		{
			UFGItemDescriptor::SetSmallIcon(Wagon->GetClass(), Icon);
			UFGItemDescriptor::SetBigIcon(Wagon->GetClass(), Icon);
		}
		Wagon->PFPlaceNextTo(LoadItem(TEXT("/Game/FactoryGame/Buildable/Vehicle/Train/Wagon/Desc_FreightWagon.Desc_FreightWagon_C")), Cat, SubCat);
		CDO<UPFBuild_WagonMk2>()->PFSet(FText::GetEmpty(), { Amt(HeavyFrame, 5), Amt(AluminumCasing, 20), Amt(Aimant, 8) },
			{ FItemAmount(Wagon->GetClass(), 1) }, 1.f, M_BuildGun);
	}

	// ============================================================ Jalons
	// Palier 3 (2026-12-12, tktoma : « radiateur débloqué bien plus tôt, tier 3, + tige de cuivre ») :
	// le refroidissement de base arrive avec les premières machines ; tout se fabrique avec des pièces des paliers 0 à 2.
	CDO<UPFSchematic_Refroidissement>()->PFSet(
		LOCTEXT("S_Refroid", "Projet Fusion 0 : Refroidissement"),
		LOCTEXT("S_Refroid_D", "Les machines chauffent quand on les pousse. Premier remède : le radiateur, relié aux machines par des câbles thermiques Mk1 en tiges de cuivre."),
		3,
		{ Amt(Rotor, 100), Amt(ReinforcedPlate, 100), Amt(Wire, 500) },
		{ UPFBuild_Radiateur::StaticClass(), UPFRecipe_TigeCuivre::StaticClass(),
		  UPFBuild_CableThermiqueMk1::StaticClass(), UPFBuild_SupportCable::StaticClass(), UPFBuild_SupportCableMural::StaticClass(),
		  UPFBuild_SupportCablePlafond::StaticClass(), UPFBuild_FusionneurThermique::StaticClass() },
		180.f);

	CDO<UPFSchematic_Thermodynamique>()->PFSet(
		LOCTEXT("S_Thermo", "Projet Fusion I : Thermodynamique"),
		LOCTEXT("S_Thermo_D", "Refroidissement par fluide : refroidisseurs (eau, glace), tour de refroidissement, glace à la raffinerie. Ouvre l'arbre M.A.M. « Projet Fusion : thermique »."),
		5,
		{ Amt(Motor, 100), Amt(Plastic, 300), Amt(Rubber, 300) },
		{ UPFBuild_Refroidisseur::StaticClass(), UPFBuild_TourRefroidissement::StaticClass(),
		  UPFRecipe_Glace::StaticClass(), UPFRecipe_Refroid_Eau::StaticClass(), UPFRecipe_Refroid_Glace::StaticClass(),
		  UPFRecipe_TourRefroidissement::StaticClass(), UPFRecipe_AltFilEtire::StaticClass(), UPFRecipe_AltCableTorsade::StaticClass(), UPFRecipe_AltPoutreTrempee::StaticClass() },
		300.f);

	// 2026-12-24 (tktoma) : une recette se débloque avec les machines qui la fabriquent et celles qui l'utilisent. Une recette du jeu
	// donnée plus tôt par un jalon du mod (l'acide sulfurique, sans lequel « Chimie » ne servait à rien avant 7-5) passe par ici.
	const auto GameRecipe = [](const TCHAR* Path) { const UFGRecipe* Recipe = LoadGameCDO<UFGRecipe>(PFPaths::Game(Path)); return Recipe ? TSubclassOf<UFGRecipe>(Recipe->GetClass()) : TSubclassOf<UFGRecipe>(); };

	// Palier 7 (nouveau, 2026-12-10, B2) : prérequis du jalon 7-5 du jeu (batterie, unité de radiocontrôle,
	// supercalculateur ; 7-5 donne aussi 7-4-1, le connecteur haute vitesse), qui en dépendent désormais.
	CDO<UPFSchematic_Chimie>()->PFSet(
		LOCTEXT("S_Chimie", "Projet Fusion : Chimie des minerais rares"),
		LOCTEXT("S_Chimie_D", "Acide sulfurique, saumure de lithium, bore et terres rares à la raffinerie : néodyme, aimants permanents, bobines à aimants et plaques composites. Béton calciné et eau chaude. Le carbonate et les lingots de lithium arrivent avec le mélangeur, au jalon suivant. Ajoute le lithium et les terres rares au scanner de ressources. Indispensable au jalon « Développement du système de contrôle »."),
		7,
		{ Amt(AluminumCasing, 200), Amt(Computer, 100), Amt(HeavyFrame, 50) },
		{ GameRecipe(TEXT("Recipes/OilRefinery/Recipe_SulfuricAcid")), UPFRecipe_SaumureLithium::StaticClass(), UPFRecipe_SolutionTerresRares::StaticClass(),
		  UPFRecipe_OxydeTerresRares::StaticClass(), UPFRecipe_LingotNeodyme::StaticClass(), UPFRecipe_AimantPermanent::StaticClass(),
		  UPFRecipe_BobineAimants::StaticClass(), UPFRecipe_CarbureBore::StaticClass(), UPFRecipe_AcideBorique::StaticClass(),
		  UPFRecipe_PlaqueComposite::StaticClass(), UPFRecipe_BetonCalcine::StaticClass(), UPFRecipe_EauChaude::StaticClass(),
		  UPFRecipe_AltEauChaudeCompacte::StaticClass(), UPFRecipe_AltAlumineEauChaude::StaticClass(), UPFRecipe_AltCableSupra::StaticClass(),
		  UPFRecipe_AltQuartzBorosilicate::StaticClass(), UPFRecipe_AltMoteurAimants::StaticClass(), UPFRecipe_AltRotorNeodyme::StaticClass(),
		  UPFRecipe_AltStatorAimants::StaticClass(), UPFRecipe_AltCadreComposite::StaticClass(), UPFRecipe_AltCarbureBoreArc::StaticClass(),
		  UPFRecipe_AltAluminiumElectrolyse::StaticClass(), UPFRecipe_AltCarburantCatalyse::StaticClass(), UPFRecipe_AltDissipateurGraphite::StaticClass() },
		600.f);

	// 2026-12-24 : « Chimie » demande « Gaz ». Le jalon 7-5 (mélangeur) débloque alors toutes les recettes de mélangeur avec leurs gaz.
	CDO<UPFSchematic_Chimie>()->PFSetDependencies({ UPFSchematic_Gaz::StaticClass() });

	CDO<UPFSchematic_Gaz>()->PFSet(
		LOCTEXT("S_Gaz", "Projet Fusion II : Gaz"),
		LOCTEXT("S_Gaz_D", "Collecte, tri, stockage et conversion des gaz : oxygène, argon, hélium, méthane, hydrogène. Graphite et électrodes. Le gaz toxique se débloque au M.A.M. Le reste des recettes arrive avec les machines qui les fabriquent (mélangeur, puits d'azote, foreuse Mk3)."),
		6,
		{ Amt(Computer, 150), Amt(HeavyFrame, 100), Amt(Motor, 200) },
		{ UPFBuild_CableThermiqueMk2::StaticClass(), UPFBuild_TurbineVapeur::StaticClass(), UPFRecipe_TurbineVapeur::StaticClass(),
		  UPFBuild_CollecteurGaz::StaticClass(), UPFBuild_Cheminee::StaticClass(), UPFBuild_MachineTri::StaticClass(),
		  UPFBuild_ReservoirFroid::StaticClass(), UPFBuild_Electrolyseur::StaticClass(), UPFRecipe_AirAmbiant::StaticClass(),
		  UPFRecipe_GazHelium::StaticClass(), UPFRecipe_TriAir::StaticClass(), UPFRecipe_TriEauLourde::StaticClass(), UPFRecipe_TriHelium::StaticClass(),
		  UPFRecipe_Electrolyse::StaticClass(), UPFRecipe_ElectrolyseEau::StaticClass(), UPFRecipe_GlaceCarbonique::StaticClass(),
		  UPFRecipe_Refroid_GlaceCarbonique::StaticClass(), UPFRecipe_Refroid_EauLourde::StaticClass(), UPFRecipe_EpurationMethane::StaticClass(),
		  UPFRecipe_AltCaoutchoucMethane::StaticClass(), UPFRecipe_AltFerOxygene::StaticClass(), UPFRecipe_AltFerHydrogene::StaticClass(),
		  UPFRecipe_AltBetonGypse::StaticClass(), UPFRecipe_ConditionnerEauLourde::StaticClass(), UPFRecipe_DeconditionnerEauLourde::StaticClass(),
		  UPFRecipe_Graphite::StaticClass(), UPFRecipe_ElectrodeGraphite::StaticClass(), UPFRecipe_AltAcierArc::StaticClass(),
		  UPFRecipe_LaineRocheCalcaire::StaticClass(), UPFRecipe_AltFiltreLaine::StaticClass() },
		600.f);

	// Palier 8 (nouveau, 2026-12-10, B3) : demande « Gaz » (machine de tri), prérequis du jalon 8-1 du jeu
	// (la cellule d'uranium demande de l'uranium enrichi).
	CDO<UPFSchematic_NucleaireAvance>()->PFSet(
		LOCTEXT("S_Nucleaire", "Projet Fusion : Nucléaire avancé"),
		LOCTEXT("S_Nucleaire_D", "Enrichissement de l'uranium (UF6 et centrifugation), cellules au thorium et cellules borées. Les barres et la vitrification des déchets arrivent avec la centrale nucléaire. Indispensable au jalon « Énergie nucléaire »."),
		8,
		{ Amt(ComputerSuper, 50), Amt(HeavyFrame, 100), Amt(Concrete, 500) },
		{ UPFRecipe_UF6::StaticClass(), UPFRecipe_TriUF6::StaticClass(),
		  UPFRecipe_CelluleThorium::StaticClass(),
		  UPFRecipe_AltCelluleBoree::StaticClass() },
		600.f);
	CDO<UPFSchematic_NucleaireAvance>()->PFSetDependencies({ UPFSchematic_Gaz::StaticClass() });

	CDO<UPFSchematic_ThermoAvancee>()->PFSet(
		LOCTEXT("S_ThermoAv", "Projet Fusion : Thermodynamique avancée"),
		LOCTEXT("S_ThermoAv_D", "Chaque emplacement d'overclock accepte 2 Power Shards : 6 shards permettent 400 %. Câble thermique Mk3 et tuyau Mk3 (1 200 m³/min, pour les extracteurs de pétrole à 400 %). Attention à la chaleur !"),
		8, // 2026-12-12 : 7 → 8 (son coût et le câble Mk3 demandent l'azote du 8-2)
		{ Amt(HeatSink, 100), Amt(Computer, 50), Amt(CoolingSystem, 50) },
		{ UPFBuild_CableThermiqueMk3::StaticClass(), UPFRecipe_NitrureBore::StaticClass(), UPFBuild_TuyauMk3::StaticClass(), UPFBuild_TuyauMk3SansIndicateur::StaticClass(), UPFRecipe_AltSupercalculateurRefroidi::StaticClass(), UPFRecipe_AltRefroidissementIsole::StaticClass(), UPFRecipe_AltDissipateurNitrure::StaticClass(), UPFRecipe_AltLimiteurNitrure::StaticClass() },
		300.f);

	// Train Mk2 (décidé le 2026-12-11 ; oublié jusqu'au 23/12) : palier 8, les aimants permanents viennent de « Chimie ».
	{
		TArray<TSubclassOf<UFGRecipe>> Recipes = { UPFBuild_GareMk2::StaticClass(), UPFBuild_QuaiFretMk2::StaticClass(), UPFBuild_QuaiFluideMk2::StaticClass() };
		if (CDO<UPFDescV_WagonMk2>()->mVehicleClass) { Recipes.Insert(TSubclassOf<UFGRecipe>(UPFBuild_WagonMk2::StaticClass()), 0); }
		if (CDO<UPFDescV_LocomotiveMk2>()->mVehicleClass) { Recipes.Insert(TSubclassOf<UFGRecipe>(UPFBuild_LocomotiveMk2::StaticClass()), 0); }
		CDO<UPFSchematic_TransportRapide>()->PFSet(
			LOCTEXT("S_TransportRapide", "Projet Fusion : Transport rapide"),
			LOCTEXT("S_TransportRapide_D", "Le train Mk2 : une locomotive à propulsion magnétique à 240 km/h, un wagon qui transporte deux fois plus, des quais avec deux fois plus d'entrées et de sorties, et une gare qui charge les trains deux fois plus vite."),
			8,
			{ Amt(HeavyFrame, 100), Amt(Computer, 100), Amt(Aimant, 100) },
			Recipes,
			600.f);
		CDO<UPFSchematic_TransportRapide>()->PFSetDependencies({ UPFSchematic_Chimie::StaticClass() });
	}

	CDO<UPFSchematic_Fusion>()->PFSet(
		LOCTEXT("S_Fusion", "Projet Fusion III : Fusion"),
		LOCTEXT("S_Fusion_D", "Tritium, aimants supraconducteurs et centrale à fusion."),
		9,
		{ Amt(FusedFrame, 100), Amt(ComputerSuper, 100), Amt(CoolingSystem, 50) },
		{ UPFBuild_ChambreIrradiation::StaticClass(), UPFBuild_CentraleFusion::StaticClass(),
		  UPFRecipe_Tritium::StaticClass(), UPFRecipe_AimantSupra::StaticClass(), UPFRecipe_PastilleFusion::StaticClass(),
		  UPFRecipe_AltTritiumPlutonium::StaticClass(), UPFRecipe_AltAimantSupraSAM::StaticClass(),
		  UPFRecipe_PlutoniumIrradie::StaticClass(), UPFRecipe_VitrificationIrradies::StaticClass(),
		  UPFRecipe_StabilisateurPlasma::StaticClass(), UPFRecipe_AltTurbomoteurSupra::StaticClass(), UPFRecipe_AltPastilleDD::StaticClass(), UPFRecipe_AltAimantSupraHelium::StaticClass() },
		900.f);

	// Palier « Hautes énergies » (2026-12-11 soir) : après la fusion. Foreuse et extracteur laser, modules Mk2-Mk3 : étape suivante.
	CDO<UPFSchematic_HautesEnergies>()->PFSet(
		LOCTEXT("S_HautesEnergies", "Projet Fusion IV : Hautes énergies"),
		LOCTEXT("S_HautesEnergies_D", "Accumulateur, matière exotique, charges de neutrons et trous noirs. Émetteurs laser et batteries photoniques. Indispensable au jalon « Efficacité maximale » (barres de ficsonium)."),
		9,
		{ Amt(Stabilisateur, 50), Amt(QuantumOscillator, 100), Amt(FicsiteMesh, 500) },
		{ UPFBuild_Accumulateur::StaticClass(),
		  UPFRecipe_MatiereExotique::StaticClass(), UPFRecipe_Plasma::StaticClass(), UPFRecipe_ChargeNeutrons::StaticClass(), UPFRecipe_CapsuleTrouNoir::StaticClass(),
		  UPFRecipe_TrouNoir::StaticClass(), UPFRecipe_TrouNoirEncapsule::StaticClass(), UPFRecipe_EmetteurLaser::StaticClass(),
		  UPFRecipe_BatteriePhotonique::StaticClass(), UPFRecipe_AltSingulariteTrouNoir::StaticClass(), UPFRecipe_Refroid_Photonique::StaticClass(),
		  UPFRecipe_AltEclatExotique::StaticClass(), UPFRecipe_AltCristalTempsPlasma::StaticClass(),
		  UPFRecipe_AltChargeNeutronsTritium::StaticClass(), UPFRecipe_AltProcesseurPhotonique::StaticClass() },
		900.f);
	CDO<UPFSchematic_HautesEnergies>()->PFSetDependencies({ UPFSchematic_Fusion::StaticClass() });

	// Phase « L'Arche » créée tôt : une sauvegarde qui la référence doit la retrouver au chargement.
	PFArche::GetOrCreatePhase();


	// Paliers 10 et 11 (2026-12-12) : ouverts par la livraison de la phase 5 du jeu (copie), voir PFArche.
	CDO<UPFSchematic_MatiereDegeneree>()->PFSet(
		LOCTEXT("S_Degeneree", "Projet Fusion VI : Matière dégénérée"),
		LOCTEXT("S_Degeneree_D", "Plasma quark-gluon, blocs de matière compressée et neutronium : la matière poussée au-delà des atomes."),
		10,
		{ Amt(ChargeNeutrons, 100), Amt(FusedFrame, 200), Amt(ComputerSuper, 100) },
		{ UPFRecipe_PlasmaQG::StaticClass(), UPFRecipe_BlocCompresseFer::StaticClass(), UPFRecipe_BlocCompresseCuivre::StaticClass(),
		  UPFRecipe_BlocCompresseCalcaire::StaticClass(), UPFRecipe_BlocCompresseCharbon::StaticClass(), UPFRecipe_Neutronium::StaticClass(),
		  UPFRecipe_PlaqueNeutronium::StaticClass(), UPFRecipe_AltPateBlocs::StaticClass() },
		900.f);
	CDO<UPFSchematic_MatiereDegeneree>()->PFSetDependencies({ UPFSchematic_HautesEnergies::StaticClass() });

	CDO<UPFSchematic_ExtractionLaser1>()->PFSet(
		LOCTEXT("S_Laser1", "Projet Fusion V : Extraction laser I"),
		LOCTEXT("S_Laser1_D", "Foreuse laser et extracteur de pétrole laser : 1 200 par sortie, sans Power Shard ; module de foreuse Mk2 et module d'extracteur Mk1 pour ajouter des sorties."),
		10,
		{ Amt(EmetteurLaser, 10), Amt(FusedFrame, 100), Amt(ComputerSuper, 50) },
		{ UPFBuild_ForeuseLaser::StaticClass(), UPFBuild_ExtracteurLaser::StaticClass(), UPFBuild_ModuleForeuseMk2::StaticClass(), UPFBuild_ModuleExtracteurMk1::StaticClass() },
		900.f);
	CDO<UPFSchematic_ExtractionLaser1>()->PFSetDependencies({ UPFSchematic_HautesEnergies::StaticClass() });

	CDO<UPFSchematic_Antimatiere>()->PFSet(
		LOCTEXT("S_Antimatiere", "Projet Fusion VIII : Antimatière"),
		LOCTEXT("S_Antimatiere_D", "Antimatière (accumulateur), piège magnétique, convoyeur magnétique et charges de propulsion. DANGER : hors du circuit magnétique, l'antimatière tue tous les pionniers."),
		10,
		{ Amt(Monopole, 20), Amt(PlaqueNeutronium, 50), Amt(ProcesseurQuarks, 20) },
		{ UPFRecipe_Antimatiere::StaticClass(), UPFRecipe_ChargePropulsion::StaticClass(), UPFBuild_PiegeMagnetique::StaticClass(), UPFBuild_ConvoyeurMagnetique::StaticClass() },
		900.f);
	CDO<UPFSchematic_Antimatiere>()->PFSetDependencies({ UPFSchematic_Magnetisme::StaticClass() });

	CDO<UPFSchematic_ExtractionLaser2>()->PFSet(
		LOCTEXT("S_Laser2", "Projet Fusion IX : Extraction laser II"),
		LOCTEXT("S_Laser2_D", "Module de foreuse Mk3 (4 800 objets/min avec la foreuse laser) et module d'extracteur Mk2 (3 600 m³/min)."),
		10,
		{ Amt(TrouNoirEncapsule, 10), Amt(EmetteurLaser, 20), Amt(TemporalProcessor, 50) },
		{ UPFBuild_ModuleForeuseMk3::StaticClass(), UPFBuild_ModuleExtracteurMk2::StaticClass() },
		900.f);
	CDO<UPFSchematic_ExtractionLaser2>()->PFSetDependencies({ UPFSchematic_ExtractionLaser1::StaticClass(), UPFSchematic_Magnetisme::StaticClass() });

	CDO<UPFSchematic_Catapulte>()->PFSet(
		LOCTEXT("S_Catapulte", "Projet Fusion X : Catapulte orbitale"),
		LOCTEXT("S_Catapulte_D", "Catapulte orbitale et capsules : chaque capsule retombe au hasard sur la carte avec un butin extraterrestre (Somersloops, sphères de Mercer, limaces, disque dur)."),
		11,
		{ Amt(ChargePropulsion, 20), Amt(BlindageEtrange, 50), Amt(StabilisateurChamp, 20) },
		{ UPFBuild_CatapulteOrbitale::StaticClass(), UPFRecipe_CapsuleOrbitale::StaticClass(), UPFRecipe_LancementCapsule::StaticClass() },
		1200.f);
	CDO<UPFSchematic_Catapulte>()->PFSetDependencies({ UPFSchematic_Antimatiere::StaticClass() });

	CDO<UPFSchematic_Prospection>()->PFSet(
		LOCTEXT("S_Prospection", "Projet Fusion XI : Prospection spatiale"),
		LOCTEXT("S_Prospection_D", "Sondes d'extraction : lancées par la catapulte, elles reviennent après 10 minutes avec de l'iridium, de la poussière d'étoile ou de l'hélium-3."),
		11,
		{ Amt(CapsuleOrbitale, 10), Amt(BatteriePhotonique, 100), Amt(ChargePropulsion, 20) },
		{ UPFRecipe_SondeExtraction::StaticClass(), UPFRecipe_MissionIridium::StaticClass(), UPFRecipe_MissionPoussiere::StaticClass(), UPFRecipe_MissionHelium3::StaticClass(),
		  UPFRecipe_AltPlasmaHelium3::StaticClass(), UPFRecipe_AltCapsuleIridium::StaticClass(), UPFRecipe_AltExotiqueEtoile::StaticClass() },
		1200.f);
	CDO<UPFSchematic_Prospection>()->PFSetDependencies({ UPFSchematic_Catapulte::StaticClass() });

	CDO<UPFSchematic_Magnetisme>()->PFSet(
		LOCTEXT("S_Magnetisme", "Projet Fusion VII : Magnétisme extrême"),
		LOCTEXT("S_Magnetisme_D", "Monopôles magnétiques, bobines monopolaires, matière étrange et blindage étrange ; processeurs à quarks et stabilisateurs de champ."),
		10,
		{ Amt(Neutronium, 10), Amt(AimantSupra, 100), Amt(TemporalProcessor, 50) },
		{ UPFRecipe_Monopole::StaticClass(), UPFRecipe_BobineMonopolaire::StaticClass(), UPFRecipe_MatiereEtrange::StaticClass(),
		  UPFRecipe_BlindageEtrange::StaticClass(), UPFRecipe_AltBlindageComposite::StaticClass(), UPFRecipe_ProcesseurQuarks::StaticClass(), UPFRecipe_StabilisateurChamp::StaticClass() },
		900.f);
	CDO<UPFSchematic_Magnetisme>()->PFSetDependencies({ UPFSchematic_MatiereDegeneree::StaticClass() });

	CDO<UPFSchematic_MateriauxSpatiaux>()->PFSet(
		LOCTEXT("S_Spatiaux", "Projet Fusion XII : Matériaux spatiaux"),
		LOCTEXT("S_Spatiaux_D", "Alliage iridium-neutronium, cristal stellaire et pastille D-³He, à partir des ressources rapportées par les sondes."),
		11,
		{ Amt(BlindageEtrange, 20), Amt(BobineMonopolaire, 20), Amt(ProcesseurQuarks, 10) },
		{ UPFRecipe_AlliageIrNeutronium::StaticClass(), UPFRecipe_CristalStellaire::StaticClass(), UPFRecipe_PastilleDHe3::StaticClass(), UPFRecipe_AltEclatStellaire::StaticClass() },
		900.f);
	CDO<UPFSchematic_MateriauxSpatiaux>()->PFSetDependencies({ UPFSchematic_Prospection::StaticClass() }); // iridium, poussière d'étoile, hélium-3 des sondes

	CDO<UPFSchematic_Arche>()->PFSet(
		LOCTEXT("S_Arche", "Projet Fusion XIII : L'Arche"),
		LOCTEXT("S_Arche_D", "Sections de coque, propulseurs à antimatière, moteurs à distorsion et cœurs d'IA chroniques : les pièces de l'Arche, à livrer par l'ascenseur spatial."),
		11,
		{ Amt(StabilisateurChamp, 10), Amt(AlliageIrNeutronium, 50), Amt(CristalStellaire, 10) },
		{ UPFRecipe_ArcheCoque::StaticClass(), UPFRecipe_ArchePropulseur::StaticClass(), UPFRecipe_ArcheMoteur::StaticClass(), UPFRecipe_ArcheCoeur::StaticClass() },
		1200.f);
	CDO<UPFSchematic_Arche>()->PFSetDependencies({ UPFSchematic_MateriauxSpatiaux::StaticClass() });

	// (Jalon « Test : palier 10 » retiré le 2026-12-12 : prototype de l'Arche validé, paliers 10-11 affichés dans le HUB.)

	// ------------------------------------------------ Jalons du jeu modifiés (2026-12-10)
	{
		const auto Schematic = [](const TCHAR* Name) { return LoadGameCDO<UFGSchematic>(PFPaths::Game(FString(TEXT("Schematics/Progression/")) + Name)); };
		UFGSchematic* S_7_5 = Schematic(TEXT("Schematic_7-5"));
		UFGSchematic* S_8_1 = Schematic(TEXT("Schematic_8-1"));
		UFGSchematic* S_8_2 = Schematic(TEXT("Schematic_8-2"));
		UFGSchematic* S_8_4 = Schematic(TEXT("Schematic_8-4"));
		UFGSchematic* S_8_5 = Schematic(TEXT("Schematic_8-5"));
		UFGSchematic* S_9_1 = Schematic(TEXT("Schematic_9-1"));
		UFGSchematic* S_9_2 = Schematic(TEXT("Schematic_9-2"));
		UFGSchematic* S_9_4 = Schematic(TEXT("Schematic_9-4"));
		UFGSchematic* S_9_5 = Schematic(TEXT("Schematic_9-5"));

		// B2 / B3 : prérequis (le HUB affiche le jalon du jeu verrouillé tant que celui du mod n'est pas acheté).
		// 7-4-1 (connecteur haute vitesse) est un sous-jalon donné par 7-5 : le prérequis de 7-5 le couvre.
		UPFSchematicBase::PFAddDependency(S_7_5, { UPFSchematic_Chimie::StaticClass() });
		UPFSchematicBase::PFAddDependency(S_8_1, { UPFSchematic_NucleaireAvance::StaticClass() });
		// 9-5 (ficsonium, tapis Mk6) : la barre de ficsonium demande des charges de neutrons (2026-12-11 soir).
		UPFSchematicBase::PFAddDependency(S_9_5, { UPFSchematic_HautesEnergies::StaticClass() });
		// 9-4 (portail) : le portail demande des batteries photoniques (2026-12-24).
		UPFSchematicBase::PFAddDependency(S_9_4, { UPFSchematic_HautesEnergies::StaticClass() });

		// B4 / B5 : avec les puits d'azote et les bouteilles de gaz du jeu (8-2), la liquéfaction (le système de
		// refroidissement du jeu demande de l'azote liquide) et le conditionnement des gaz.
		// 7-5 : le mélangeur du jeu, donc tout ce qui s'y fabrique et ce qui en dépend (2026-12-24).
		UPFSchematicBase::PFAddUnlockedRecipes(S_7_5, {
			UPFRecipe_CarbonateLithium::StaticClass(), UPFRecipe_LingotLithium::StaticClass(), UPFRecipe_AltSaumureEauChaude::StaticClass(),
			UPFRecipe_AltBatterieLithium::StaticClass(), UPFRecipe_AltOscillateurLithium::StaticClass(), UPFRecipe_AltAlcladLithium::StaticClass(),
			UPFRecipe_AltLingotLithiumMethane::StaticClass(), UPFRecipe_AltAcierOxygene::StaticClass(), UPFRecipe_AltPoutreArgon::StaticClass(),
			UPFRecipe_AltPlastiqueMethane::StaticClass(), UPFRecipe_AltPlastiqueCO2::StaticClass(), UPFRecipe_AltCarburantSynthese::StaticClass(),
			UPFRecipe_AltCarburantHydrocraquage::StaticClass(), UPFRecipe_CarburantOxygene::StaticClass(), UPFRecipe_ConditionnerCarburantOxygene::StaticClass(),
			UPFRecipe_DeconditionnerCarburantOxygene::StaticClass(), UPFRecipe_AltTuyauOxycoupe::StaticClass(), UPFRecipe_AltAluminiumOxycoupe::StaticClass(),
			UPFRecipe_AltDissipateurArgon::StaticClass(), UPFRecipe_AltBoitierArgon::StaticClass(), UPFRecipe_MullerKuehne::StaticClass(),
			UPFRecipe_AltHydrogeneReformage::StaticClass(), UPFRecipe_AltBatterieGraphite::StaticClass(), UPFRecipe_AltUniteRadioAimants::StaticClass() });
		// 8-1 : la centrale nucléaire, donc les barres, les barres de contrôle et la vitrification des déchets.
		UPFSchematicBase::PFAddUnlockedRecipes(S_8_1, { UPFRecipe_AltBarreControleBore::StaticClass(), UPFRecipe_AltBarreUranium::StaticClass(), UPFRecipe_AltBarreThorium::StaticClass(),
			UPFRecipe_VitrificationUranium::StaticClass(), UPFRecipe_AltVerreBorosilicate::StaticClass() });
		// 8-4 : la foreuse Mk3, donc son module et tout ce qui recycle ses sous-produits ; le turbomoteur, donc son alternative.
		UPFSchematicBase::PFAddUnlockedRecipes(S_8_4, {
			UPFBuild_ModuleForeuse::StaticClass(),
			UPFRecipe_FerRecupere::StaticClass(), UPFRecipe_BetonLaitier::StaticClass(), UPFRecipe_LaineRoche::StaticClass(),
			UPFRecipe_FerMagnetique::StaticClass(), UPFRecipe_FerBoueRouge::StaticClass(), UPFRecipe_AltAlumineBoue::StaticClass(),
			UPFRecipe_TerresRaresSecours::StaticClass(), UPFRecipe_AltTurbomoteurNeodyme::StaticClass() });
		// 9-1 et 9-2 : diamants et oscillateurs de superposition du jeu.
		UPFSchematicBase::PFAddUnlockedRecipes(S_9_1, { UPFRecipe_AltDiamantGraphite::StaticClass() });
		UPFSchematicBase::PFAddUnlockedRecipes(S_9_2, { UPFRecipe_AltOscillateurThorium::StaticClass() });
		UPFSchematicBase::PFAddUnlockedRecipes(S_8_2, {
			UPFRecipe_LiquefactionAzote::StaticClass(), UPFRecipe_VaporisationAzote::StaticClass(), UPFRecipe_Refroid_Azote::StaticClass(),
			UPFRecipe_SyntheseAmmoniac::StaticClass(), UPFRecipe_Refroid_Ammoniac::StaticClass(), UPFRecipe_AltCadreHelium::StaticClass(), UPFRecipe_AltRefroidissementCarbo::StaticClass(),
			UPFRecipe_ConditionnerAzoteLiquide::StaticClass(), UPFRecipe_DeconditionnerAzoteLiquide::StaticClass(),
			UPFRecipe_ConditionnerOxygene::StaticClass(), UPFRecipe_DeconditionnerOxygene::StaticClass(),
			UPFRecipe_ConditionnerArgon::StaticClass(), UPFRecipe_DeconditionnerArgon::StaticClass(),
			UPFRecipe_ConditionnerMethane::StaticClass(), UPFRecipe_DeconditionnerMethane::StaticClass(),
			UPFRecipe_ConditionnerHelium::StaticClass(), UPFRecipe_DeconditionnerHelium::StaticClass(),
			UPFRecipe_ConditionnerDeuterium::StaticClass(), UPFRecipe_DeconditionnerDeuterium::StaticClass(),
			UPFRecipe_ConditionnerTritium::StaticClass(), UPFRecipe_DeconditionnerTritium::StaticClass() });
		// Carburant de fusée à l'oxygène : au même jalon que celui du jeu (acide nitrique), pour ne pas l'avancer.
		UPFSchematicBase::PFAddUnlockedRecipes(S_8_5, { UPFRecipe_AltCarburantFusee::StaticClass(), UPFRecipe_AltAcideOstwald::StaticClass(), UPFRecipe_AltCellulePlutoniumThorium::StaticClass() });

		SchematicsWithModRecipes = {
			UPFSchematic_Refroidissement::StaticClass(), UPFSchematic_Thermodynamique::StaticClass(), UPFSchematic_Chimie::StaticClass(), UPFSchematic_Gaz::StaticClass(),
			UPFSchematic_NucleaireAvance::StaticClass(), UPFSchematic_ThermoAvancee::StaticClass(), UPFSchematic_TransportRapide::StaticClass(), UPFSchematic_Fusion::StaticClass(),
			UPFSchematic_HautesEnergies::StaticClass(), UPFSchematic_MatiereDegeneree::StaticClass(), UPFSchematic_Magnetisme::StaticClass(),
			UPFSchematic_MateriauxSpatiaux::StaticClass(), UPFSchematic_Arche::StaticClass(), UPFSchematic_ExtractionLaser1::StaticClass(),
			UPFSchematic_Antimatiere::StaticClass(), UPFSchematic_ExtractionLaser2::StaticClass(), UPFSchematic_Catapulte::StaticClass(), UPFSchematic_Prospection::StaticClass() };
		for (UFGSchematic* Vanilla : { S_7_5, S_8_1, S_8_2, S_8_4, S_8_5, S_9_1, S_9_2 })
		{
			if (Vanilla) { SchematicsWithModRecipes.Add(Vanilla->GetClass()); }
		}
	}

	// ------------------------------------------- Catégorie et icône des jalons
	{
		UClass* SchematicCategory = TSoftClassPtr<UObject>(FSoftObjectPath(TEXT("/Game/FactoryGame/Schematics/SchematicCategories/SC_Production.SC_Production_C"))).LoadSynchronous();
		PFKeepAlive(SchematicCategory);
		// Icône du mod (T_Schematic_<Nom>) si elle existe, sinon celle d'un jalon du jeu proche.
		const auto IconSource = [](const TCHAR* Name) { return LoadGameCDO<UFGSchematic>(PFPaths::Game(FString(TEXT("Schematics/Progression/")) + Name)); };
		struct FLook { UPFSchematicBase* Schematic; const TCHAR* Icon; const TCHAR* Fallback; };
		const FLook Looks[] = {
			{ CDO<UPFSchematic_Refroidissement>(), TEXT("Schematic_Refroidissement"), TEXT("Schematic_3-1") },
			{ CDO<UPFSchematic_Thermodynamique>(), TEXT("Schematic_Thermodynamique"), TEXT("Schematic_5-1") },
			{ CDO<UPFSchematic_Chimie>(), TEXT("Schematic_Chimie"), TEXT("Schematic_7-5") },
			{ CDO<UPFSchematic_Gaz>(), TEXT("Schematic_Gaz"), TEXT("Schematic_5-1") },
			{ CDO<UPFSchematic_NucleaireAvance>(), TEXT("Schematic_NucleaireAvance"), TEXT("Schematic_8-1") },
			{ CDO<UPFSchematic_ThermoAvancee>(), TEXT("Schematic_ThermoAvancee"), TEXT("Schematic_5-1") },
			{ CDO<UPFSchematic_TransportRapide>(), TEXT("Schematic_TransportRapide"), TEXT("Schematic_6-3") },
			{ CDO<UPFSchematic_Fusion>(), TEXT("Schematic_Fusion"), TEXT("Schematic_5-1") },
			{ CDO<UPFSchematic_HautesEnergies>(), TEXT("Schematic_HautesEnergies"), TEXT("Schematic_9-5") },
			{ CDO<UPFSchematic_MatiereDegeneree>(), TEXT("Schematic_MatiereDegeneree"), TEXT("Schematic_9-5") },
			{ CDO<UPFSchematic_Magnetisme>(), TEXT("Schematic_Magnetisme"), TEXT("Schematic_9-5") },
			{ CDO<UPFSchematic_MateriauxSpatiaux>(), TEXT("Schematic_MateriauxSpatiaux"), TEXT("Schematic_9-5") },
			{ CDO<UPFSchematic_Arche>(), TEXT("Schematic_Arche"), TEXT("Schematic_9-5") },
			{ CDO<UPFSchematic_ExtractionLaser1>(), TEXT("Schematic_ExtractionLaser1"), TEXT("Schematic_9-5") },
			{ CDO<UPFSchematic_Antimatiere>(), TEXT("Schematic_Antimatiere"), TEXT("Schematic_9-5") },
			{ CDO<UPFSchematic_ExtractionLaser2>(), TEXT("Schematic_ExtractionLaser2"), TEXT("Schematic_9-5") },
			{ CDO<UPFSchematic_Catapulte>(), TEXT("Schematic_Catapulte"), TEXT("Schematic_9-5") },
			{ CDO<UPFSchematic_Prospection>(), TEXT("Schematic_Prospection"), TEXT("Schematic_9-5") },
		};
		for (const FLook& Look : Looks)
		{
			Look.Schematic->PFSetLook(SchematicCategory, IconSource(Look.Fallback), LoadIcon(Look.Icon));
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

	// ===================================================== Maillages des objets du mod (2026-12-21)
	// Modeles3D/Objets/SM_<IconName>.fbx importés dans /ProjetFusion/Items par Outils/pf_objets.py : tapis et objets au sol.
	{
		int32 Found = 0;
		for (UClass* Base : { UPFItemBase::StaticClass(), UPFResourceBase::StaticClass() })
		{
			TArray<UClass*> Classes;
			GetDerivedClasses(Base, Classes);
			for (UClass* Class : Classes)
			{
				if (Class->HasAnyClassFlags(CLASS_Abstract)) { continue; }
				UFGItemDescriptor* Cdo = Class->GetDefaultObject<UFGItemDescriptor>();
				if (!Cdo || Cdo->Form() != EResourceForm::RF_SOLID) { continue; }
				UPFItemBase* Item = Cast<UPFItemBase>(Cdo);
				UPFResourceBase* Res = Cast<UPFResourceBase>(Cdo);
				const FString Icon = Item ? Item->IconName : (Res ? Res->IconName : FString());
				if (Icon.IsEmpty()) { continue; }
				const FString Path = FString::Printf(TEXT("/ProjetFusion/Items/SM_%s.SM_%s"), *Icon, *Icon);
				UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
				if (!Mesh) { continue; }
				PFKeepAlive(Mesh);
				if (Item) { Item->PFSetConveyorMesh(Mesh); } else { Res->PFSetConveyorMesh(Mesh); }
				GPFOwnMeshItems.Add(Class);
				++Found;
			}
		}
		UE_LOG(LogProjetFusion, Display, TEXT("[Objets] %d objet(s) du mod avec leur propre maillage (/ProjetFusion/Items)"), Found);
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
			// 2026-12-10
			{ UPFDesc_CarbonateLithium::StaticClass(), PFPaths::Part(TEXT("Silica")) },
			{ UPFDesc_LingotLithium::StaticClass(), PFPaths::Part(TEXT("AluminumIngot")) },
			{ UPFDesc_OxydeTerresRares::StaticClass(), PFPaths::Part(TEXT("CopperDust")) },
			{ UPFDesc_LingotNeodyme::StaticClass(), PFPaths::Part(TEXT("CopperIngot")) },
			{ UPFDesc_CarbureBore::StaticClass(), PFPaths::Part(TEXT("CompactedCoal")) },
			{ UPFDesc_CelluleThorium::StaticClass(), PFPaths::Part(TEXT("UraniumCell")) },
			{ UPFDesc_Gypse::StaticClass(), PFPaths::Part(TEXT("Cement")) },
			{ UPFDesc_VerreNucleaire::StaticClass(), PFPaths::Part(TEXT("QuartzCrystal")) },
			// 2026-12-11
			{ UPFDesc_DechetsIrradies::StaticClass(), PFPaths::Part(TEXT("NuclearWaste")) },
			{ UPFDesc_TigeCuivre::StaticClass(), PFPaths::Part(TEXT("IronRod")) },
			{ UPFDesc_Graphite::StaticClass(), PFPaths::Part(TEXT("PetroleumCoke")) },
			{ UPFDesc_NitrureBore::StaticClass(), PFPaths::Part(TEXT("Silica")) },
			{ UPFDesc_StabilisateurPlasma::StaticClass(), PFPaths::Part(TEXT("MotorLightweight")) },
			{ UPFDesc_LaineRoche::StaticClass(), PFPaths::Part(TEXT("Fabric")) },
			// 2026-12-11 soir
			{ UPFDesc_MatiereExotique::StaticClass(), PFPaths::Part(TEXT("DarkMatter")) },
			{ UPFDesc_ArcheCoque::StaticClass(), PFPaths::Part(TEXT("ModularFrameFused")) },
			{ UPFDesc_CapsuleOrbitale::StaticClass(), PFPaths::Part(TEXT("ModularFrameFused")) },
			{ UPFDesc_SondeExtraction::StaticClass(), PFPaths::Part(TEXT("CrystalOscillator")) },
			{ UPFDesc_ArchePropulseur::StaticClass(), PFPaths::Part(TEXT("MotorLightweight")) },
			{ UPFDesc_ArcheMoteur::StaticClass(), PFPaths::Part(TEXT("SingularityCell")) },
			{ UPFDesc_ArcheCoeur::StaticClass(), PFPaths::Part(TEXT("TemporalProcessor")) },
			{ UPFDesc_ChargeNeutrons::StaticClass(), PFPaths::Part(TEXT("UraniumCell")) },
			{ UPFDesc_CapsuleTrouNoir::StaticClass(), PFPaths::Part(TEXT("SingularityCell")) },
			{ UPFDesc_TrouNoir::StaticClass(), PFPaths::Part(TEXT("SingularityCell")) },
			{ UPFDesc_TrouNoirEncapsule::StaticClass(), PFPaths::Part(TEXT("SingularityCell")) },
			{ UPFDesc_EmetteurLaser::StaticClass(), PFPaths::Part(TEXT("QuantumOscillator")) },
			{ UPFDesc_BatteriePhotonique::StaticClass(), PFPaths::Part(TEXT("Battery")) },
			// 2026-12-12 : paliers 10 et 11
			{ UPFDesc_BlocCompresse::StaticClass(), PFPaths::Part(TEXT("Cement")) },
			{ UPFDesc_Neutronium::StaticClass(), PFPaths::Part(TEXT("DarkMatter")) },
			{ UPFDesc_PlaqueNeutronium::StaticClass(), PFPaths::Part(TEXT("SteelPlate")) },
			{ UPFDesc_Monopole::StaticClass(), PFPaths::Part(TEXT("QuantumOscillator")) },
			{ UPFDesc_BobineMonopolaire::StaticClass(), PFPaths::Part(TEXT("Stator")) },
			{ UPFDesc_MatiereEtrange::StaticClass(), PFPaths::Part(TEXT("TimeCrystal")) },
			{ UPFDesc_BlindageEtrange::StaticClass(), PFPaths::Part(TEXT("SteelPlateReinforced")) },
			{ UPFDesc_ProcesseurQuarks::StaticClass(), PFPaths::Part(TEXT("TemporalProcessor")) },
			{ UPFDesc_StabilisateurChamp::StaticClass(), PFPaths::Part(TEXT("MotorLightweight")) },
			{ UPFDesc_Iridium::StaticClass(), PFPaths::RawRes(TEXT("OreBauxite"), TEXT("Desc_OreBauxite")) },
			{ UPFDesc_PoussiereEtoile::StaticClass(), PFPaths::Part(TEXT("Silica")) },
			{ UPFDesc_AlliageIrNeutronium::StaticClass(), PFPaths::Part(TEXT("AluminumIngot")) },
			{ UPFDesc_CristalStellaire::StaticClass(), PFPaths::Part(TEXT("Diamond")) },
			{ UPFDesc_PastilleDHe3::StaticClass(), PFPaths::Part(TEXT("NuclearWaste")) },
			{ UPFDesc_Antimatiere::StaticClass(), PFPaths::Part(TEXT("DarkMatter")) },
			{ UPFDesc_ChargePropulsion::StaticClass(), PFPaths::Part(TEXT("UraniumCell")) },
			{ UPFDesc_BidonOxygene::StaticClass(), PFPaths::Asset(PFPaths::Parts, TEXT("PackagedNitrogen"), TEXT("Desc_PackagedNitrogenGas")) },
			{ UPFDesc_BidonArgon::StaticClass(), PFPaths::Asset(PFPaths::Parts, TEXT("PackagedNitrogen"), TEXT("Desc_PackagedNitrogenGas")) },
			{ UPFDesc_BidonMethane::StaticClass(), PFPaths::Asset(PFPaths::Parts, TEXT("PackagedNitrogen"), TEXT("Desc_PackagedNitrogenGas")) },
			{ UPFDesc_BidonHelium::StaticClass(), PFPaths::Asset(PFPaths::Parts, TEXT("PackagedNitrogen"), TEXT("Desc_PackagedNitrogenGas")) },
			{ UPFDesc_BidonDeuterium::StaticClass(), PFPaths::Asset(PFPaths::Parts, TEXT("PackagedNitrogen"), TEXT("Desc_PackagedNitrogenGas")) },
			{ UPFDesc_BidonTritium::StaticClass(), PFPaths::Asset(PFPaths::Parts, TEXT("PackagedNitrogen"), TEXT("Desc_PackagedNitrogenGas")) },
			{ UPFDesc_BidonAzoteLiquide::StaticClass(), PFPaths::RawRes(TEXT("Water"), TEXT("Desc_PackagedWater")) },
			{ UPFDesc_BidonEauLourde::StaticClass(), PFPaths::RawRes(TEXT("Water"), TEXT("Desc_PackagedWater")) },
			// 2026-12-24
			{ UPFDesc_BidonCarburantOxygene::StaticClass(), PFPaths::Asset(PFPaths::Parts, TEXT("Fuel"), TEXT("Desc_Fuel")) },
			{ UPFDesc_ElectrodeGraphite::StaticClass(), PFPaths::Part(TEXT("IronRod")) },
			{ UPFDesc_PlaqueComposite::StaticClass(), PFPaths::Part(TEXT("AluminumPlate")) },
			{ UPFDesc_BobineAimants::StaticClass(), PFPaths::Part(TEXT("Stator")) },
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
	// Sans texture T_<IconName> dans le mod, on reprend l'icône d'un objet du jeu proche (en attendant les vraies icônes).
	TMap<UClass*, UClass*> IconFallbacks = ConveyorLooks;
	{
		const TPair<UClass*, TSubclassOf<UFGItemDescriptor>> FluidIcons[] = {
			{ UPFDesc_SaumureLithium::StaticClass(), Water },
			{ UPFDesc_SolutionTerresRares::StaticClass(), AluminaSolution },
			{ UPFDesc_AcideBorique::StaticClass(), SulfuricAcid },
			{ UPFDesc_CarburantOxygene::StaticClass(), TurboFuel },
			{ UPFDesc_MethaneBrut::StaticClass(), Nitrogen },
			{ UPFDesc_Hydrogene::StaticClass(), Nitrogen },
			{ UPFDesc_Plasma::StaticClass(), QuantumEnergy },
			{ UPFDesc_Ammoniac::StaticClass(), NitricAcid },
			{ UPFDesc_PlasmaQG::StaticClass(), QuantumEnergy },
			{ UPFDesc_Helium3::StaticClass(), Nitrogen },
		};
		for (const TPair<UClass*, TSubclassOf<UFGItemDescriptor>>& Pair : FluidIcons)
		{
			if (Pair.Value) { IconFallbacks.Add(Pair.Key, Pair.Value.Get()); }
		}
	}
	TArray<UClass*> ItemClasses;
	GetDerivedClasses(UPFItemBase::StaticClass(), ItemClasses);
	for (UClass* Class : ItemClasses)
	{
		if (Class->HasAnyClassFlags(CLASS_Abstract)) { continue; }
		UTexture2D* SmallIcon = LoadIcon(Class->GetDefaultObject<UPFItemBase>()->IconName);
		UTexture2D* BigIcon = SmallIcon;
		if (!SmallIcon)
		{
			UClass* const* Fallback = IconFallbacks.Find(Class);
			if (!Fallback || !*Fallback) { continue; }
			SmallIcon = UFGItemDescriptor::GetSmallIcon(*Fallback);
			BigIcon = UFGItemDescriptor::GetBigIcon(*Fallback);
			PFKeepAlive(SmallIcon);
			PFKeepAlive(BigIcon);
			UE_LOG(LogProjetFusion, Display, TEXT("Icône T_%s absente : icône de %s en attendant"), *Class->GetDefaultObject<UPFItemBase>()->IconName, *(*Fallback)->GetName());
		}
		if (SmallIcon) { UFGItemDescriptor::SetSmallIcon(Class, SmallIcon); }
		if (BigIcon) { UFGItemDescriptor::SetBigIcon(Class, BigIcon); }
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
	auto AddByproduct = [](TSubclassOf<UFGItemDescriptor> Resource, TSubclassOf<UFGItemDescriptor> Item, bool bGas)
	{
		if (Resource && Item) { DrillByproducts.Add(Resource->GetPathName(), FPFByproduct{ Item, bGas }); }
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

	PFFluid::CheckRecipeCapacities();
	UPFResearchTree::PFBuild();
	UPFResearchTree_Energies::PFBuild();
	UPFResearchTree_Materiaux::PFBuild();
	PFCodex::CreateMessages();
	UE_LOG(LogProjetFusion, Display, TEXT("Projet Fusion : données appliquées"));
}

FPFByproduct FPFContent::GetDrillByproduct(TSubclassOf<UFGResourceDescriptor> Resource)
{
	if (!Resource) { return FPFByproduct(); }
	const FPFByproduct* Found = DrillByproducts.Find(Resource->GetPathName());
	return Found ? *Found : FPFByproduct();
}

#undef LOCTEXT_NAMESPACE
