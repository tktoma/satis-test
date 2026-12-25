#include "PFContentData.h"
#include "Engine/Texture2D.h"

namespace PFData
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


	UTexture2D* LoadIcon(const FString& Name)
	{
		const FString Path = FString::Printf(TEXT("/ProjetFusion/Icons/T_%s.T_%s"), *Name, *Name);
		UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		PFKeepAlive(Texture);
		return Texture;
	}

	TSubclassOf<UFGItemDescriptor> Water, Nitrogen, OreIron, OreCopper, OreGold, Stone, Coal, RawQuartz, Sulfur, OreBauxite, OreUranium, SulfuricAcid;
	TSubclassOf<UFGItemDescriptor> IronIngot, SteelIngot, Rotor, Stator, Motor, Wire, Cable, CopperSheet, Plastic, Rubber, Computer, ComputerSuper;
	TSubclassOf<UFGItemDescriptor> AluminumCasing, AluminumPlate, HeatSink, CoolingSystem, Battery, HeavyFrame, FusedFrame, ControlRod, NuclearWaste;
	TSubclassOf<UFGItemDescriptor> SteelBeam, SteelPipe, EncasedBeam, FuelRod, Concrete, Silica, AluminumScrap, AluminumIngot, AluminaSolution;
	TSubclassOf<UFGItemDescriptor> CompactedCoal, LiquidFuel, TurboFuel, RocketFuel, FluidCanister, GasTank, PlutoniumWaste, SAMFluctuator, SAMOre;
	TSubclassOf<UFGItemDescriptor> DarkMatter, DarkEnergy, QuantumEnergy, Diamond, TimeCrystal, FicsiteMesh, QuantumOscillator, TemporalProcessor;
	TSubclassOf<UFGItemDescriptor> SingularityCell, SAMIngot, PowerShard, UraniumCell, CopperIngot, PetroleumCoke, NonFissile, PlutoniumPellet;
	TSubclassOf<UFGItemDescriptor> PolymerResin, QuartzCrystal, TurboMotor, RadioControl, AILimiter, HSConnector, IronOre, IronPlate, ReinforcedPlate;
	TSubclassOf<UFGItemDescriptor> CrystalOscillator, GasFilter, HeavyOilResidue, NitricAcid, IronRod, HighSpeedWire, ModularFrame, PlutoniumCell;
	TSubclassOf<UFGItemDescriptor> PressureCube, NuclearPasta, Gunpowder, GunpowderMK2, Cartridge, Lithium, TerresRares, Laitier, BoueRouge, Bore, Thorium;
	TSubclassOf<UFGItemDescriptor> Glace, GlaceCarbo, Aimant, AimantSupra, Pastille, UraniumEnrichi, EauLourde, AzoteLiquide, EauChaude, Air, Oxygene;
	TSubclassOf<UFGItemDescriptor> Argon, GazToxique, Deuterium, Tritium, Helium, GazHelium, CO2, Methane, UF6, Carbonate, LingotLi, Oxyde, Neodyme;
	TSubclassOf<UFGItemDescriptor> CarbureBore, CelluleTh, Gypse, Verre, Saumure, SolutionTR, AcideBorique, CarbOxy, Electrode, PlaqueComposite;
	TSubclassOf<UFGItemDescriptor> BobineAimants, MethaneBrut, DechetsIrr, TigeCu, Graphite, NitrureBore, Stabilisateur, BidonAzote, LaineRoche, Hydrogene;
	TSubclassOf<UFGItemDescriptor> Ammoniac, MatiereExotique, ChargeNeutrons, CapsuleTrouNoir, TrouNoir, TrouNoirEncapsule, EmetteurLaser;
	TSubclassOf<UFGItemDescriptor> BatteriePhotonique, Plasma, ArcheCoque, CapsuleOrbitale, SondeExtraction, Balise, CapsuleRessources, CapsuleDisque, CapsuleCassee, ArchePropulseur, ArcheMoteur, ArcheCoeur;
	TSubclassOf<UFGItemDescriptor> PlasmaQG, BlocCompresse, Neutronium, PlaqueNeutronium, Monopole, BobineMonopolaire, MatiereEtrange, BlindageEtrange;
	TSubclassOf<UFGItemDescriptor> ProcesseurQuarks, StabilisateurChamp, Iridium, PoussiereEtoile, Helium3, AlliageIrNeutronium, CristalStellaire;
	TSubclassOf<UFGItemDescriptor> PastilleDHe3, Antimatiere, ChargePropulsion;

	TArray<TSoftClassPtr<UObject>> M_Collecteur, M_Tri, M_Electro, M_Tour, M_Turbine, M_Refroid, M_Irr, M_Smelter, M_Foundry, M_Constructor, M_Assembler;
	TArray<TSoftClassPtr<UObject>> M_Manufacturer, M_ConstructorH, M_AssemblerH, M_ManufacturerH, M_Refinery, M_Blender, M_BuildGun, M_Packager;
	TArray<TSoftClassPtr<UObject>> M_Accelerator, M_Accu, M_Catapulte, M_Converter, M_Encoder;

	void LoadGameObjects()
	{
		using namespace PFPaths;

		// ---------------------------------------------------- Objets du jeu utilisés
		Water = LoadItem(RawRes(TEXT("Water"), TEXT("Desc_Water")));
		Nitrogen = LoadItem(RawRes(TEXT("NitrogenGas"), TEXT("Desc_NitrogenGas")));
		OreIron = LoadItem(RawRes(TEXT("OreIron"), TEXT("Desc_OreIron")));
		OreCopper = LoadItem(RawRes(TEXT("OreCopper"), TEXT("Desc_OreCopper")));
		OreGold = LoadItem(RawRes(TEXT("OreGold"), TEXT("Desc_OreGold")));
		Stone = LoadItem(RawRes(TEXT("Stone"), TEXT("Desc_Stone")));
		Coal = LoadItem(RawRes(TEXT("Coal"), TEXT("Desc_Coal")));
		RawQuartz = LoadItem(RawRes(TEXT("RawQuartz"), TEXT("Desc_RawQuartz")));
		Sulfur = LoadItem(RawRes(TEXT("Sulfur"), TEXT("Desc_Sulfur")));
		OreBauxite = LoadItem(RawRes(TEXT("OreBauxite"), TEXT("Desc_OreBauxite")));
		OreUranium = LoadItem(RawRes(TEXT("OreUranium"), TEXT("Desc_OreUranium")));

		SulfuricAcid = LoadItem(Part(TEXT("SulfuricAcid")));
		IronIngot = LoadItem(Part(TEXT("IronIngot")));
		SteelIngot = LoadItem(Part(TEXT("SteelIngot")));
		Rotor = LoadItem(Part(TEXT("Rotor")));
		Stator = LoadItem(Part(TEXT("Stator")));
		Motor = LoadItem(Part(TEXT("Motor")));
		Wire = LoadItem(Part(TEXT("Wire")));
		Cable = LoadItem(Part(TEXT("Cable")));
		CopperSheet = LoadItem(Part(TEXT("CopperSheet")));
		Plastic = LoadItem(Part(TEXT("Plastic")));
		Rubber = LoadItem(Part(TEXT("Rubber")));
		Computer = LoadItem(Part(TEXT("Computer")));
		ComputerSuper = LoadItem(Part(TEXT("ComputerSuper")));
		AluminumCasing = LoadItem(Part(TEXT("AluminumCasing")));
		AluminumPlate = LoadItem(Part(TEXT("AluminumPlate")));
		HeatSink = LoadItem(Asset(Parts, TEXT("AluminumPlateReinforced"), TEXT("Desc_AluminumPlateReinforced")));
		CoolingSystem = LoadItem(Part(TEXT("CoolingSystem")));
		Battery = LoadItem(Part(TEXT("Battery")));
		HeavyFrame = LoadItem(Part(TEXT("ModularFrameHeavy")));
		FusedFrame = LoadItem(Part(TEXT("ModularFrameFused")));
		ControlRod = LoadItem(Part(TEXT("ElectromagneticControlRod")));
		NuclearWaste = LoadItem(Part(TEXT("NuclearWaste")));
		SteelBeam = LoadItem(Part(TEXT("SteelPlate")));
		SteelPipe = LoadItem(Part(TEXT("SteelPipe")));
		EncasedBeam = LoadItem(Part(TEXT("SteelPlateReinforced")));
		FuelRod = LoadItem(Part(TEXT("NuclearFuelRod")));
		Concrete = LoadItem(Part(TEXT("Cement")));
		Silica = LoadItem(Part(TEXT("Silica")));
		AluminumScrap = LoadItem(Part(TEXT("AluminumScrap")));
		AluminumIngot = LoadItem(Part(TEXT("AluminumIngot")));
		AluminaSolution = LoadItem(Asset(Parts, TEXT("Alumina"), TEXT("Desc_AluminaSolution")));
		CompactedCoal = LoadItem(Part(TEXT("CompactedCoal")));
		LiquidFuel = LoadItem(Asset(Parts, TEXT("Fuel"), TEXT("Desc_LiquidFuel")));
		TurboFuel = LoadItem(Asset(Parts, TEXT("Turbofuel"), TEXT("Desc_LiquidTurboFuel")));
		RocketFuel = LoadItem(Part(TEXT("RocketFuel")));
		FluidCanister = LoadItem(Part(TEXT("FluidCanister")));
		GasTank = LoadItem(Part(TEXT("GasTank")));
		PlutoniumWaste = LoadItem(Asset(Parts, TEXT("NuclearWaste"), TEXT("Desc_PlutoniumWaste")));
		SAMFluctuator = LoadItem(Part(TEXT("SAMFluctuator")));
		// Fin de partie du jeu (palier « Hautes énergies », 2026-12-11 soir)
		SAMOre = LoadItem(RawRes(TEXT("SAM"), TEXT("Desc_SAM")));
		DarkMatter = LoadItem(Part(TEXT("DarkMatter")));
		DarkEnergy = LoadItem(Part(TEXT("DarkEnergy")));
		QuantumEnergy = LoadItem(Part(TEXT("QuantumEnergy")));
		Diamond = LoadItem(Part(TEXT("Diamond")));
		TimeCrystal = LoadItem(Part(TEXT("TimeCrystal")));
		FicsiteMesh = LoadItem(Part(TEXT("FicsiteMesh")));
		QuantumOscillator = LoadItem(Part(TEXT("QuantumOscillator")));
		TemporalProcessor = LoadItem(Part(TEXT("TemporalProcessor")));
		SingularityCell = LoadItem(Part(TEXT("SingularityCell")));
		SAMIngot = LoadItem(Part(TEXT("SAMIngot")));
		PowerShard = LoadItem(Asset(TEXT("/Game/FactoryGame/Resource/Environment/"), TEXT("Crystal"), TEXT("Desc_CrystalShard")));
		UraniumCell = LoadItem(Part(TEXT("UraniumCell")));
		CopperIngot = LoadItem(Part(TEXT("CopperIngot")));
		PetroleumCoke = LoadItem(Part(TEXT("PetroleumCoke")));
		NonFissile = LoadItem(Asset(Parts, TEXT("Non-FissibleUranium"), TEXT("Desc_NonFissibleUranium")));
		PlutoniumPellet = LoadItem(Part(TEXT("PlutoniumPellet")));
		PolymerResin = LoadItem(Part(TEXT("PolymerResin")));
		QuartzCrystal = LoadItem(Part(TEXT("QuartzCrystal")));
		TurboMotor = LoadItem(Part(TEXT("MotorLightweight")));
		RadioControl = LoadItem(Part(TEXT("ModularFrameLightweight")));
		AILimiter = LoadItem(Part(TEXT("CircuitBoardHighSpeed")));
		HSConnector = LoadItem(Part(TEXT("HighSpeedConnector")));
		IronOre = LoadItem(RawRes(TEXT("OreIron"), TEXT("Desc_OreIron")));
		IronPlate = LoadItem(Part(TEXT("IronPlate")));
		ReinforcedPlate = LoadItem(Part(TEXT("IronPlateReinforced")));
		CrystalOscillator = LoadItem(Part(TEXT("CrystalOscillator")));
		GasFilter = LoadItem(Part(TEXT("Filter")));
		HeavyOilResidue = LoadItem(Part(TEXT("HeavyOilResidue")));
		NitricAcid = LoadItem(Part(TEXT("NitricAcid")));
		IronRod = LoadItem(Part(TEXT("IronRod")));
		HighSpeedWire = LoadItem(Part(TEXT("HighSpeedWire")));
		ModularFrame = LoadItem(Part(TEXT("ModularFrame")));
		PlutoniumCell = LoadItem(Part(TEXT("PlutoniumCell")));
		PressureCube = LoadItem(Part(TEXT("PressureConversionCube")));
		NuclearPasta = LoadItem(Asset(Parts, TEXT("SpaceElevatorParts"), TEXT("Desc_SpaceElevatorPart_9")));
		Gunpowder = LoadItem(Asset(Parts, TEXT("GunPowder"), TEXT("Desc_Gunpowder")));
		GunpowderMK2 = LoadItem(Asset(Parts, TEXT("GunPowder"), TEXT("Desc_GunpowderMK2")));
		Cartridge = LoadItem(Part(TEXT("CartridgeStandard")));

		// ---------------------------------------------------------- Objets du mod
		Lithium = I<UPFDesc_Lithium>();
		TerresRares = I<UPFDesc_TerresRares>();
		Laitier = I<UPFDesc_Laitier>();
		BoueRouge = I<UPFDesc_BoueRouge>();
		Bore = I<UPFDesc_Bore>();
		Thorium = I<UPFDesc_Thorium>();
		Glace = I<UPFDesc_Glace>();
		GlaceCarbo = I<UPFDesc_GlaceCarbonique>();
		Aimant = I<UPFDesc_AimantPermanent>();
		AimantSupra = I<UPFDesc_AimantSupra>();
		Pastille = I<UPFDesc_PastilleFusion>();
		UraniumEnrichi = I<UPFDesc_UraniumEnrichi>();
		EauLourde = I<UPFDesc_EauLourde>();
		AzoteLiquide = I<UPFDesc_AzoteLiquide>();
		EauChaude = I<UPFDesc_EauChaude>();
		Air = I<UPFDesc_AirAmbiant>();
		Oxygene = I<UPFDesc_Oxygene>();
		Argon = I<UPFDesc_Argon>();
		GazToxique = I<UPFDesc_GazToxique>();
		Deuterium = I<UPFDesc_Deuterium>();
		Tritium = I<UPFDesc_Tritium>();
		Helium = I<UPFDesc_Helium>();
		GazHelium = I<UPFDesc_GazHelium>();
		CO2 = I<UPFDesc_CO2>();
		Methane = I<UPFDesc_Methane>();
		UF6 = I<UPFDesc_UF6>();
		// Produits transformés (2026-12-10)
		Carbonate = I<UPFDesc_CarbonateLithium>();
		LingotLi = I<UPFDesc_LingotLithium>();
		Oxyde = I<UPFDesc_OxydeTerresRares>();
		Neodyme = I<UPFDesc_LingotNeodyme>();
		CarbureBore = I<UPFDesc_CarbureBore>();
		CelluleTh = I<UPFDesc_CelluleThorium>();
		Gypse = I<UPFDesc_Gypse>();
		Verre = I<UPFDesc_VerreNucleaire>();
		Saumure = I<UPFDesc_SaumureLithium>();
		SolutionTR = I<UPFDesc_SolutionTerresRares>();
		AcideBorique = I<UPFDesc_AcideBorique>();
		CarbOxy = I<UPFDesc_CarburantOxygene>();
		Electrode = I<UPFDesc_ElectrodeGraphite>();
		PlaqueComposite = I<UPFDesc_PlaqueComposite>();
		BobineAimants = I<UPFDesc_BobineAimants>();
		// Équilibrage du 2026-12-11
		MethaneBrut = I<UPFDesc_MethaneBrut>();
		DechetsIrr = I<UPFDesc_DechetsIrradies>();
		TigeCu = I<UPFDesc_TigeCuivre>();
		Graphite = I<UPFDesc_Graphite>();
		NitrureBore = I<UPFDesc_NitrureBore>();
		Stabilisateur = I<UPFDesc_StabilisateurPlasma>();
		BidonAzote = I<UPFDesc_BidonAzoteLiquide>();
		LaineRoche = I<UPFDesc_LaineRoche>();
		Hydrogene = I<UPFDesc_Hydrogene>();
		Ammoniac = I<UPFDesc_Ammoniac>();
		MatiereExotique = I<UPFDesc_MatiereExotique>();
		ChargeNeutrons = I<UPFDesc_ChargeNeutrons>();
		CapsuleTrouNoir = I<UPFDesc_CapsuleTrouNoir>();
		TrouNoir = I<UPFDesc_TrouNoir>();
		TrouNoirEncapsule = I<UPFDesc_TrouNoirEncapsule>();
		EmetteurLaser = I<UPFDesc_EmetteurLaser>();
		BatteriePhotonique = I<UPFDesc_BatteriePhotonique>();
		Plasma = I<UPFDesc_Plasma>();
		ArcheCoque = I<UPFDesc_ArcheCoque>();
		CapsuleOrbitale = I<UPFDesc_CapsuleOrbitale>();
		SondeExtraction = I<UPFDesc_SondeExtraction>();
		Balise = I<UPFDesc_Balise>();
		CapsuleRessources = I<UPFDesc_CapsuleRessources>();
		CapsuleDisque = I<UPFDesc_CapsuleDisque>();
		CapsuleCassee = I<UPFDesc_CapsuleCassee>();
		ArchePropulseur = I<UPFDesc_ArchePropulseur>();
		ArcheMoteur = I<UPFDesc_ArcheMoteur>();
		ArcheCoeur = I<UPFDesc_ArcheCoeur>();
		PlasmaQG = I<UPFDesc_PlasmaQG>();
		BlocCompresse = I<UPFDesc_BlocCompresse>();
		Neutronium = I<UPFDesc_Neutronium>();
		PlaqueNeutronium = I<UPFDesc_PlaqueNeutronium>();
		Monopole = I<UPFDesc_Monopole>();
		BobineMonopolaire = I<UPFDesc_BobineMonopolaire>();
		MatiereEtrange = I<UPFDesc_MatiereEtrange>();
		BlindageEtrange = I<UPFDesc_BlindageEtrange>();
		ProcesseurQuarks = I<UPFDesc_ProcesseurQuarks>();
		StabilisateurChamp = I<UPFDesc_StabilisateurChamp>();
		Iridium = I<UPFDesc_Iridium>();
		PoussiereEtoile = I<UPFDesc_PoussiereEtoile>();
		Helium3 = I<UPFDesc_Helium3>();
		AlliageIrNeutronium = I<UPFDesc_AlliageIrNeutronium>();
		CristalStellaire = I<UPFDesc_CristalStellaire>();
		PastilleDHe3 = I<UPFDesc_PastilleDHe3>();
		Antimatiere = I<UPFDesc_Antimatiere>();
		ChargePropulsion = I<UPFDesc_ChargePropulsion>();

		// --------------------------------------------------------------- Machines
		M_Collecteur = { In(FPFContent::BuildPath(TEXT("CollecteurGaz"))) };
		M_Tri = { In(FPFContent::BuildPath(TEXT("MachineTri"))) };
		M_Electro = { In(FPFContent::BuildPath(TEXT("Electrolyseur"))) };
		M_Tour = { In(FPFContent::BuildPath(TEXT("TourRefroidissement"))) };
		M_Turbine = { In(FPFContent::BuildPath(TEXT("TurbineVapeur"))) };
		M_Refroid = { In(FPFContent::BuildPath(TEXT("Refroidisseur"))) };
		M_Irr = { In(FPFContent::BuildPath(TEXT("ChambreIrradiation"))) };
		M_Smelter = { In(Smelter()) };
		M_Foundry = { In(Foundry()) };
		M_Constructor = { In(Constructor()) };
		M_Assembler = { In(Assembler()) };
		M_Manufacturer = { In(Manufacturer()) };
		// 2026-12-12 : pièces solides fabricables aussi à la main à l'établi, comme les pièces du jeu (pas les objets radioactifs ni le trou noir).
		const FString WorkBench = TEXT("/Game/FactoryGame/Buildable/-Shared/WorkBench/BP_WorkBenchComponent.BP_WorkBenchComponent_C");
		M_ConstructorH = { In(Constructor()), In(WorkBench) };
		M_AssemblerH = { In(Assembler()), In(WorkBench) };
		M_ManufacturerH = { In(Manufacturer()), In(WorkBench) };
		M_Refinery = { In(Refinery()) };
		M_Blender = { In(Blender()) };
		M_BuildGun = { In(BuildGun) };
		M_Packager = { In(Packager()) };
		M_Accelerator = { In(Accelerator()) };
		M_Accu = { In(FPFContent::BuildPath(TEXT("Accumulateur"))) };
		M_Catapulte = { In(FPFContent::BuildPath(TEXT("CatapulteOrbitale"))) };
		M_Converter = { In(Converter()) };
		M_Encoder = { In(QuantumEncoder()) };
	}
}
