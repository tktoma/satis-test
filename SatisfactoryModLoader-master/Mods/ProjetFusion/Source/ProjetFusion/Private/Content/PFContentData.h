#pragma once

// Interne au contenu du mod (PFContent*.cpp) : chemins des objets du jeu, petites fonctions d'écriture des recettes,
// et tous les objets et machines que les recettes nomment (remplis une fois par LoadGameObjects).

#include "CoreMinimal.h"
#include "Content/PFContent.h"
#include "Content/PFItems.h"
#include "Content/PFRecipes.h"
#include "Core/PFBalance.h"
#include "Resources/FGItemDescriptor.h"

class UTexture2D;

// ============================================================ Chemins du jeu
namespace PFPaths
{
	inline const TCHAR* const Raw = TEXT("/Game/FactoryGame/Resource/RawResources/");
	inline const TCHAR* const Parts = TEXT("/Game/FactoryGame/Resource/Parts/");
	inline const TCHAR* const Factory = TEXT("/Game/FactoryGame/Buildable/Factory/");
	inline const TCHAR* const BuildMenu = TEXT("/Game/FactoryGame/Interface/UI/InGame/BuildMenu/BuildCategories/");

	/** Ex. Asset(Raw, "Water", "Desc_Water") -> /Game/.../Water/Desc_Water.Desc_Water_C */
	inline FString Asset(const TCHAR* Root, const FString& Folder, const FString& Name)
	{
		return FString::Printf(TEXT("%s%s/%s.%s_C"), Root, *Folder, *Name, *Name);
	}
	inline FString RawRes(const FString& Folder, const FString& Name) { return Asset(Raw, Folder, Name); }
	inline FString Part(const FString& Name) { return Asset(Parts, Name, TEXT("Desc_") + Name); }
	inline FString Building(const FString& Folder, const FString& Name) { return Asset(Factory, Folder, Name); }

	inline const FString BuildGun = TEXT("/Game/FactoryGame/Equipment/BuildGun/BP_BuildGun.BP_BuildGun_C");
	inline FString Smelter() { return Building(TEXT("SmelterMk1"), TEXT("Build_SmelterMk1")); }
	inline FString Foundry() { return Building(TEXT("FoundryMk1"), TEXT("Build_FoundryMk1")); }
	inline FString Constructor() { return Building(TEXT("ConstructorMk1"), TEXT("Build_ConstructorMk1")); }
	inline FString Assembler() { return Building(TEXT("AssemblerMk1"), TEXT("Build_AssemblerMk1")); }
	inline FString Manufacturer() { return Building(TEXT("ManufacturerMk1"), TEXT("Build_ManufacturerMk1")); }
	inline FString Refinery() { return Building(TEXT("OilRefinery"), TEXT("Build_OilRefinery")); }
	inline FString Blender() { return Building(TEXT("Blender"), TEXT("Build_Blender")); }
	inline FString FuelGenerator() { return Building(TEXT("GeneratorFuel"), TEXT("Build_GeneratorFuel")); }
	inline FString Packager() { return Building(TEXT("Packager"), TEXT("Build_Packager")); }
	inline FString Accelerator() { return Building(TEXT("HadronCollider"), TEXT("Build_HadronCollider")); }
	inline FString Converter() { return Building(TEXT("Converter"), TEXT("Build_Converter")); }
	inline FString QuantumEncoder() { return Building(TEXT("QuantumEncoder"), TEXT("Build_QuantumEncoder")); }

	/** Classe du jeu sous /Game/FactoryGame/ (ex. "Recipes/Blender/Recipe_CoolingSystem"). */
	inline FString Game(const FString& RelativePath)
	{
		FString Name;
		RelativePath.Split(TEXT("/"), nullptr, &Name, ESearchCase::IgnoreCase, ESearchDir::FromEnd);
		return FString::Printf(TEXT("/Game/FactoryGame/%s.%s_C"), *RelativePath, *Name);
	}
}

// ================================================== Catégories du menu de construction
namespace PFCat
{
	inline FString Production() { return FString(PFPaths::BuildMenu) + TEXT("BC_Production.BC_Production_C"); }
	inline FString Power() { return FString(PFPaths::BuildMenu) + TEXT("BC_Power.BC_Power_C"); }
	inline FString Organisation() { return FString(PFPaths::BuildMenu) + TEXT("BC_Organization.BC_Organization_C"); }
	inline FString Manufacturers() { return FString(PFPaths::BuildMenu) + TEXT("Sub_Production/SC_Manufacturers.SC_Manufacturers_C"); }
	inline FString Miners() { return FString(PFPaths::BuildMenu) + TEXT("Sub_Production/SC_Miners.SC_Miners_C"); }
	inline FString Generators() { return FString(PFPaths::BuildMenu) + TEXT("Sub_Power/SC_Generators.SC_Generators_C"); }
	inline FString Storage() { return FString(PFPaths::BuildMenu) + TEXT("Sub_Organisation/SC_Storage.SC_Storage_C"); }
	inline FString Logistics() { return FString(PFPaths::BuildMenu) + TEXT("BC_Logistics.BC_Logistics_C"); }
	inline FString Pipes() { return FString(PFPaths::BuildMenu) + TEXT("Sub_Transport/SC_Pipes.SC_Pipes_C"); }
	inline FString Belts() { return FString(PFPaths::BuildMenu) + TEXT("Sub_Transport/SC_ConveyorBelts.SC_ConveyorBelts_C"); }
	inline FString Vehicles() { return FString(PFPaths::BuildMenu) + TEXT("BC_Vehicles.BC_Vehicles_C"); }
	inline FString Trains() { return FString(PFPaths::BuildMenu) + TEXT("Sub_Transport/SC_Trains.SC_Trains_C"); }
	inline FString PipeSupports() { return FString(PFPaths::BuildMenu) + TEXT("Sub_Transport/SC_PipeSupport.SC_PipeSupport_C"); }
}

namespace PFData
{
	/** Classe d'un objet du jeu, gardée en mémoire. */
	TSubclassOf<UFGItemDescriptor> LoadItem(const FString& Path);
	/** Quantité : pour un liquide ou un gaz, Amount est en m³ (converti en unités du jeu, x1000). */
	FItemAmount Amt(TSubclassOf<UFGItemDescriptor> Item, float Amount);
	/** Icône du mod /ProjetFusion/Icons/T_<Name>, ou nul. */
	UTexture2D* LoadIcon(const FString& Name);

	inline TSoftClassPtr<UObject> In(const FString& Path) { return TSoftClassPtr<UObject>(FSoftObjectPath(Path)); }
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

	// ---------------------------------------------------- Objets du jeu et du mod
	extern TSubclassOf<UFGItemDescriptor> Water, Nitrogen, OreIron, OreCopper, OreGold, Stone, Coal, RawQuartz, Sulfur, OreBauxite, OreUranium, SulfuricAcid;
	extern TSubclassOf<UFGItemDescriptor> IronIngot, SteelIngot, Rotor, Stator, Motor, Wire, Cable, CopperSheet, Plastic, Rubber, Computer, ComputerSuper;
	extern TSubclassOf<UFGItemDescriptor> AluminumCasing, AluminumPlate, HeatSink, CoolingSystem, Battery, HeavyFrame, FusedFrame, ControlRod, NuclearWaste;
	extern TSubclassOf<UFGItemDescriptor> SteelBeam, SteelPipe, EncasedBeam, FuelRod, Concrete, Silica, AluminumScrap, AluminumIngot, AluminaSolution;
	extern TSubclassOf<UFGItemDescriptor> CompactedCoal, LiquidFuel, TurboFuel, RocketFuel, FluidCanister, GasTank, PlutoniumWaste, SAMFluctuator, SAMOre;
	extern TSubclassOf<UFGItemDescriptor> DarkMatter, DarkEnergy, QuantumEnergy, Diamond, TimeCrystal, FicsiteMesh, QuantumOscillator, TemporalProcessor;
	extern TSubclassOf<UFGItemDescriptor> SingularityCell, SAMIngot, PowerShard, UraniumCell, CopperIngot, PetroleumCoke, NonFissile, PlutoniumPellet;
	extern TSubclassOf<UFGItemDescriptor> PolymerResin, QuartzCrystal, TurboMotor, RadioControl, AILimiter, HSConnector, IronOre, IronPlate, ReinforcedPlate;
	extern TSubclassOf<UFGItemDescriptor> CrystalOscillator, GasFilter, HeavyOilResidue, NitricAcid, IronRod, HighSpeedWire, ModularFrame, PlutoniumCell;
	extern TSubclassOf<UFGItemDescriptor> PressureCube, NuclearPasta, Gunpowder, GunpowderMK2, Cartridge, Lithium, TerresRares, Laitier, BoueRouge, Bore, Thorium;
	extern TSubclassOf<UFGItemDescriptor> Glace, GlaceCarbo, Aimant, AimantSupra, Pastille, UraniumEnrichi, EauLourde, AzoteLiquide, EauChaude, Air, Oxygene;
	extern TSubclassOf<UFGItemDescriptor> Argon, GazToxique, Deuterium, Tritium, Helium, GazHelium, CO2, Methane, UF6, Carbonate, LingotLi, Oxyde, Neodyme;
	extern TSubclassOf<UFGItemDescriptor> CarbureBore, CelluleTh, Gypse, Verre, Saumure, SolutionTR, AcideBorique, CarbOxy, Electrode, PlaqueComposite;
	extern TSubclassOf<UFGItemDescriptor> BobineAimants, MethaneBrut, DechetsIrr, TigeCu, Graphite, NitrureBore, Stabilisateur, BidonAzote, LaineRoche, Hydrogene;
	extern TSubclassOf<UFGItemDescriptor> Ammoniac, MatiereExotique, ChargeNeutrons, CapsuleTrouNoir, TrouNoir, TrouNoirEncapsule, EmetteurLaser;
	extern TSubclassOf<UFGItemDescriptor> BatteriePhotonique, Plasma, ArcheCoque, CapsuleOrbitale, SondeExtraction, Balise, CapsuleRessources, CapsuleDisque, CapsuleCassee, ArchePropulseur, ArcheMoteur, ArcheCoeur;
	extern TSubclassOf<UFGItemDescriptor> PlasmaQG, BlocCompresse, Neutronium, PlaqueNeutronium, Monopole, BobineMonopolaire, MatiereEtrange, BlindageEtrange;
	extern TSubclassOf<UFGItemDescriptor> ProcesseurQuarks, StabilisateurChamp, Iridium, PoussiereEtoile, Helium3, AlliageIrNeutronium, CristalStellaire;
	extern TSubclassOf<UFGItemDescriptor> PastilleDHe3, Antimatiere, ChargePropulsion;

	// ---------------------------------------------------- Machines (où se fabrique une recette ; H = aussi à la main, à l'établi)
	extern TArray<TSoftClassPtr<UObject>> M_Collecteur, M_Tri, M_Electro, M_Tour, M_Turbine, M_Refroid, M_Irr, M_Smelter, M_Foundry, M_Constructor, M_Assembler;
	extern TArray<TSoftClassPtr<UObject>> M_Manufacturer, M_ConstructorH, M_AssemblerH, M_ManufacturerH, M_Refinery, M_Blender, M_BuildGun, M_Packager;
	extern TArray<TSoftClassPtr<UObject>> M_Accelerator, M_Accu, M_Catapulte, M_Converter, M_Encoder;

	// ---------------------------------------------------- Étapes, dans l'ordre où FPFContent::Apply les appelle
	void LoadGameObjects();
	void ApplyRecipes();        // PFContentRecipes.cpp
	void ApplyGameRecipes();    // PFContentRecipes.cpp : recettes du jeu modifiées
	void ApplyBuildings();      // PFContentBuildings.cpp
	void ApplyVehicles();       // PFContentBuildings.cpp
	void ApplyMilestones();     // PFContentMilestones.cpp
	void ApplyLooks();          // PFContentLooks.cpp : catégories, maillages, apparence sur les tapis, icônes
	void ApplyFuelsAndByproducts(); // PFContent.cpp : carburants du générateur, sous-produits des modules de foreuse
	void ApplyEquipment();      // PFContent.cpp : équipements et nobélisques
	/** Chaque recette du mod tient-elle dans les cases des machines qui la fabriquent ? (journal) */
	void CheckRecipeCapacities(); // PFContentBuildings.cpp
}
