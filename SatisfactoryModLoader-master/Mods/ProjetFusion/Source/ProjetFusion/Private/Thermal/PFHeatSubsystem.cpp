#include "Thermal/PFHeatSubsystem.h"
#include "Core/PFText.h"
#include "Machines/PFUpgrade.h"
#include "Content/PFAlternates.h"
#include "Content/PFContent.h"
#include "Content/PFItems.h"
#include "FGInventoryComponent.h"
#include "Thermal/PFShardUtils.h"
#include "Core/PFBalance.h"
#include "Content/PFRecipes.h"
#include "Content/PFResearch.h"
#include "Machines/PFBuildables.h"
#include "Machines/PFDrillModule.h"
#include "Space/PFSpaceSubsystem.h"
#include "Machines/PFFusionReactor.h"
#include "Thermal/PFThermal.h"
#include "Buildables/FGBuildableFactory.h"
#include "Buildables/FGBuildableManufacturer.h"
#include "Buildables/FGBuildableResourceExtractor.h"
#include "Buildables/FGBuildableGeneratorNuclear.h"
#include "Buildables/FGBuildableGeneratorFuel.h"
#include "Buildables/FGBuildableFrackingActivator.h"
#include "Buildables/FGBuildableFrackingExtractor.h"
#include "Resources/FGResourceNodeFrackingSatellite.h"
#include "Core/PFSettings.h"
#include "World/PFHeliumVent.h"
#include "FGVolumeMapArea.h"
#include "World/PFMapArea.h"
#include "FGBuildableSubsystem.h"
#include "FGSchematicManager.h"
#include "FGUnlockSubsystem.h"
#include "FGRecipeManager.h"
#include "Equipment/FGObjectScanner.h"
#include "World/PFZoneBeacon.h"
#include "FGGasPillar.h"
#include "Subsystem/SubsystemActorManager.h"
#include "Net/UnrealNetwork.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/ScopeRWLock.h"
#include "EngineUtils.h"
#include "FGChatManager.h"
#include "Resources/FGItemDescriptor.h"

FRWLock APFHeatSubsystem::SpeedLock;
TMap<const AFGBuildableFactory*, float> APFHeatSubsystem::SpeedMap;

static const TCHAR* PFConfigSection = TEXT("ProjetFusion");
static const TCHAR* PFConfigDifficulty = TEXT("HeatDifficulty");
/** Les recherches de sites (piliers de gaz, sources d'hélium, centrales) se font toutes les 5 s. */
static constexpr float PFSiteScanInterval = 5.f;

APFHeatSubsystem::APFHeatSubsystem()
{
	ReplicationPolicy = ESubsystemReplicationPolicy::SpawnOnServer_Replicate;
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	PrimaryActorTick.TickInterval = 0.f;
}

void APFHeatSubsystem::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(APFHeatSubsystem, Difficulty);
	DOREPLIFETIME(APFHeatSubsystem, ReplicatedHeat);
	DOREPLIFETIME(APFHeatSubsystem, ReplicatedCoolers);
	DOREPLIFETIME(APFHeatSubsystem, ReplicatedNetworks);
}

APFHeatSubsystem* APFHeatSubsystem::Get(const UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	USubsystemActorManager* Manager = World ? World->GetSubsystem<USubsystemActorManager>() : nullptr;
	return Manager ? Manager->GetSubsystemActor<APFHeatSubsystem>() : nullptr;
}

void APFHeatSubsystem::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority())
	{
		// Difficulté (2026-12-24) : choisie dans les options avant de créer la partie, puis gardée dans la sauvegarde. Une partie d'avant
		// ce jour garde le réglage qui était mémorisé sur ce PC.
		if (SavedDifficulty < 0)
		{
			SavedDifficulty = static_cast<int32>(EPFHeatDifficulty::Realistic);
			if (PFSettings::IsLoadedGame(GetWorld())) { GConfig->GetInt(PFConfigSection, PFConfigDifficulty, SavedDifficulty, GGameUserSettingsIni); }
			else { SavedDifficulty = PFSettings::GetNewGameDifficulty(GetWorld()); }
		}
		SavedDifficulty = FMath::Clamp(SavedDifficulty, 0, static_cast<int32>(EPFHeatDifficulty::Extreme));
		Difficulty = static_cast<EPFHeatDifficulty>(SavedDifficulty);
		for (const FPFSavedHeat& Saved : SavedHeat)
		{
			if (!IsValid(Saved.Machine) || !FMath::IsFinite(Saved.Temperature)) { continue; }
			FPFMachineHeat& State = HeatStates.FindOrAdd(TWeakObjectPtr<AFGBuildableFactory>(Saved.Machine));
			State.Temperature = FMath::Clamp(Saved.Temperature, 0.f, 2000.f);
			State.bShutdown = Saved.bShutdown;
		}
		UE_LOG(LogProjetFusion, Display, TEXT("[Chaleur] difficulté %d, %d température(s) relue(s)"), SavedDifficulty, SavedHeat.Num());
		SavedHeat.Reset();
		TryInitSchematics();
	}
}

void APFHeatSubsystem::EndPlay(const EEndPlayReason::Type Reason)
{
	PublishSpeeds(TMap<const AFGBuildableFactory*, float>());
	Super::EndPlay(Reason);
}

void APFHeatSubsystem::SetDifficulty(EPFHeatDifficulty NewDifficulty)
{
	if (!HasAuthority()) { return; }
	Difficulty = NewDifficulty;
	SavedDifficulty = static_cast<int32>(NewDifficulty);
}

void APFHeatSubsystem::PreSaveGame_Implementation(int32 saveVersion, int32 gameVersion)
{
	SavedDifficulty = static_cast<int32>(Difficulty);
	SavedHeat.Reset();
	for (const TPair<TWeakObjectPtr<AFGBuildableFactory>, FPFMachineHeat>& Pair : HeatStates)
	{
		AFGBuildableFactory* Machine = Pair.Key.Get();
		// Une machine froide n'a rien à garder.
		if (!Machine || (Pair.Value.Temperature < PFBalance::AmbientTemp + 5.f && !Pair.Value.bShutdown)) { continue; }
		FPFSavedHeat& Out = SavedHeat.AddDefaulted_GetRef();
		Out.Machine = Machine;
		Out.Temperature = Pair.Value.Temperature;
		Out.bShutdown = Pair.Value.bShutdown;
	}
}

// ------------------------------------------------------------ Bâtiments suivis
uint16 APFHeatSubsystem::KindOf(const AFGBuildableFactory* Factory)
{
	if (!Factory) { return 0; }
	static TMap<const UClass*, uint16> Kinds;
	const UClass* Class = Factory->GetClass();
	if (const uint16* Found = Kinds.Find(Class)) { return *Found; }

	uint16 Kind = 0;
	const bool bPassive = Factory->IsA<APFSteamTurbine>() || Factory->IsA<APFCoolingTower>();
	if (Factory->IsA<APFRadiator>() || Factory->IsA<APFFluidCooler>()) { Kind |= KindCooler; }
	else if (Factory->IsA<APFColdReservoir>()) { Kind |= KindReservoir; }
	else if (Factory->IsA<APFFusionReactor>()) { Kind |= KindLoad | KindFusion; }
	else if (!bPassive && Factory->GetCanChangePotential())
	{
		if (Factory->IsA<AFGBuildableManufacturer>() || Factory->IsA<AFGBuildableResourceExtractor>()) { Kind |= KindLoad | KindHeated; }
		else if (Factory->IsA<AFGBuildableFrackingActivator>()) { Kind |= KindLoad; }
		else if (Factory->IsA<AFGBuildableGeneratorFuel>())
		{
			// Charbon, carburant, nucléaire. Les brûleurs de biomasse n'ont pas de froid à leur palier.
			for (const UClass* Current = Class; Current; Current = Current->GetSuperClass())
			{
				const FString Name = Current->GetName();
				if (Name == TEXT("Build_GeneratorCoal_C") || Name == TEXT("Build_GeneratorFuel_C") || Name == TEXT("Build_GeneratorNuclear_C")) { Kind |= KindLoad | KindGenerator; break; }
			}
		}
	}
	if (Factory->IsA<AFGBuildableFrackingExtractor>()) { Kind |= KindWell; }
	if (Factory->IsA<APFDrillModule>()) { Kind |= KindDrillModule; }
	if (Factory->IsA<APFGasCollector>()) { Kind |= KindCollector; }
	if (Class->GetPathName().StartsWith(TEXT("/ProjetFusion/"))) { Kind |= KindMod; }
	Kinds.Add(Class, Kind);
	return Kind;
}

float APFHeatSubsystem::GetHeatPerLoad(EPFHeatDifficulty Level)
{
	switch (Level)
	{
	case EPFHeatDifficulty::Off: return 0.f;
	case EPFHeatDifficulty::Easy: return PFBalance::HeatPerLoad_Easy;
	case EPFHeatDifficulty::Extreme: return PFBalance::HeatPerLoad_Extreme;
	default: return PFBalance::HeatPerLoad_Realistic;
	}
}

float APFHeatSubsystem::GetHeatFactor(const AFGBuildableFactory* Factory)
{
	if (!(KindOf(Factory) & KindGenerator)) { return 1.f; }
	if (Factory->IsA<AFGBuildableGeneratorNuclear>()) { return PFBalance::NuclearHeatFactor * (1.f - PFBalance::GeneratorWaterRelief); }
	const FString Name = Factory->GetClass()->GetName();
	return Name.Contains(TEXT("GeneratorCoal")) ? 1.f - PFBalance::GeneratorWaterRelief : 1.f;
}

void APFHeatSubsystem::OnBuildableListChanged(AFGBuildable* Buildable)
{
	if (bListsDirty || !Buildable) { return; }
	const AFGBuildableFactory* Factory = Cast<AFGBuildableFactory>(Buildable);
	if (Factory ? KindOf(Factory) != 0 : (Buildable->IsA<APFThermalCable>() || Buildable->IsA<APFThermalJunction>())) { bListsDirty = true; }
}

void APFHeatSubsystem::RefreshLists()
{
	AFGBuildableSubsystem* Buildables = AFGBuildableSubsystem::Get(GetWorld());
	if (!Buildables) { return; }
	if (!bListsBound)
	{
		bListsBound = true;
		Buildables->mBuildableAddedDelegate.AddDynamic(this, &APFHeatSubsystem::OnBuildableListChanged);
		Buildables->mBuildableRemovedDelegate.AddDynamic(this, &APFHeatSubsystem::OnBuildableListChanged);
	}
	const double Now = FPlatformTime::Seconds();
	if (!bListsDirty && Now - LastListRefresh < 10.0) { return; }
	bListsDirty = false;
	LastListRefresh = Now;
	KnownFactories.Reset();
	KnownCables.Reset();
	KnownJunctions.Reset();
	for (AFGBuildable* Buildable : Buildables->GetAllBuildablesRef())
	{
		if (!IsValid(Buildable)) { continue; }
		if (AFGBuildableFactory* Factory = Cast<AFGBuildableFactory>(Buildable)) { if (KindOf(Factory) != 0) { KnownFactories.Add(Factory); } }
		else if (APFThermalCable* Cable = Cast<APFThermalCable>(Buildable)) { KnownCables.Add(Cable); }
		else if (APFThermalJunction* Junction = Cast<APFThermalJunction>(Buildable)) { KnownJunctions.Add(Junction); }
	}
	for (auto It = PortCache.CreateIterator(); It; ++It) { if (!It.Key().IsValid()) { It.RemoveCurrent(); } }
}

// ------------------------------------------------------------ Power Shards
void APFHeatSubsystem::TryInitSchematics()
{
	if (bSchematicsReady) { return; }
	AFGSchematicManager* Schematics = AFGSchematicManager::Get(GetWorld());
	AFGBuildableSubsystem* Buildables = AFGBuildableSubsystem::Get(GetWorld());
	// Selon l'ordre de chargement, ces sous-systèmes peuvent ne pas exister encore : on réessaiera.
	if (!Schematics || !Buildables) { return; }

	if (!AFGUnlockSubsystem::Get(GetWorld())) { return; }

	bSchematicsReady = true;
	Schematics->PurchasedSchematicDelegate.AddDynamic(this, &APFHeatSubsystem::OnSchematicPurchased);
	ApplyShardSlots();
	ApplyScannableResources();
	ApplyModUnlocks();
	ApplyResearch();
}

void APFHeatSubsystem::ApplyResearch()
{
	PFResearch::GetHeatModifiers(GetWorld(), ResearchHeatReduction, ResearchLoadThreshold);
	UE_LOG(LogProjetFusion, Display, TEXT("[M.A.M.] chaleur -%.0f %%, seuil de charge +%.0f %%"), ResearchHeatReduction * 100.f, ResearchLoadThreshold * 100.f);
}

void APFHeatSubsystem::OnSchematicPurchased(TSubclassOf<UFGSchematic> Schematic)
{
	if (PFResearch::AllSchematics().Contains(Schematic))
	{
		ApplyResearch();
		if (Schematic == UPFResearch_GazToxique::StaticClass()) { ApplyScannableResources(); }
	}
	if (Schematic == UPFSchematic_ThermoAvancee::StaticClass())
	{
		ApplyShardSlots();
	}
	if (Schematic == UPFSchematic_Catapulte::StaticClass()) { ApplyModUnlocks(); }   // recette sans produit : lancement de capsule
	if (Schematic == UPFSchematic_Gaz::StaticClass() || Schematic == UPFSchematic_Chimie::StaticClass())
	{
		ApplyScannableResources();
	}
}

void APFHeatSubsystem::ApplyModUnlocks()
{
	AFGSchematicManager* Schematics = AFGSchematicManager::Get(GetWorld());
	AFGRecipeManager* Recipes = AFGRecipeManager::Get(GetWorld());
	if (!Schematics || !Recipes) { return; }
	int32 Added = 0;
	for (const TSubclassOf<UFGSchematic>& Schematic : FPFContent::GetSchematicsWithModRecipes())
	{
		if (!Schematic || !Schematics->IsSchematicPurchased(Schematic)) { continue; }
		for (const TSubclassOf<UFGRecipe>& Recipe : UPFSchematicBase::PFGetModRecipes(Schematic))
		{
			if (Recipe && !Recipes->IsRecipeAvailable(Recipe))
			{
				Recipes->AddAvailableRecipe(Recipe);
				++Added;
				UE_LOG(LogProjetFusion, Display, TEXT("Recette %s donnée (jalon %s déjà acheté)"), *Recipe->GetName(), *Schematic->GetName());
			}
		}
	}
	UE_LOG(LogProjetFusion, Display, TEXT("Recettes du mod rattrapées sur les jalons déjà achetés : %d"), Added);

	// Alternatives passées dans les disques durs (2026-12-24) : celles qu'une partie a déjà reçues de ses jalons lui restent,
	// et leur schéma est marqué acquis, sinon un disque dur proposerait une recette qu'on a déjà.
	TArray<TSubclassOf<UFGSchematic>> Owned;
	const TArray<TSubclassOf<UFGSchematic>> Alternates = PFAlternates::AllSchematics();
	for (const TSubclassOf<UFGSchematic>& Schematic : Alternates)
	{
		if (!Schematic || Schematics->IsSchematicPurchased(Schematic)) { continue; }
		const TArray<TSubclassOf<UFGRecipe>> Unlocked = UPFSchematicBase::PFGetModRecipes(Schematic);
		if (Unlocked.Num() > 0 && Recipes->IsRecipeAvailable(Unlocked[0])) { Owned.Add(Schematic); }
	}
	if (Owned.Num() > 0) { Schematics->GiveAccessToSchematics(Owned, nullptr, ESchematicUnlockFlags::Force | ESchematicUnlockFlags::BlockTelemetry | ESchematicUnlockFlags::SuppressNarrativeMessages); }
	UE_LOG(LogProjetFusion, Display, TEXT("[Disques durs] alternatives du mod : %d, déjà dans cette partie : %d"), Alternates.Num(), Owned.Num());
}

void APFHeatSubsystem::ApplyScannableResources()
{
	// Roue du scanner de ressources (demande de tktoma, 2026-12-10). Refait à chaque chargement : marche aussi
	// pour une partie où le jalon était déjà acheté avant cet ajout.
	AFGSchematicManager* Schematics = AFGSchematicManager::Get(GetWorld());
	AFGUnlockSubsystem* Unlocks = AFGUnlockSubsystem::Get(GetWorld());
	if (!Schematics || !Unlocks) { return; }
	const bool bGas = Schematics->IsSchematicPurchased(UPFSchematic_Gaz::StaticClass());
	// 2026-12-10 : le lithium et les terres rares passent au jalon « Chimie » (« Gaz » le donnait déjà avant).
	const bool bChemistry = bGas || Schematics->IsSchematicPurchased(UPFSchematic_Chimie::StaticClass());
	if (!bChemistry) { return; }
	for (const TSubclassOf<UFGResourceDescriptor> Resource : { TSubclassOf<UFGResourceDescriptor>(UPFDesc_Lithium::StaticClass()), TSubclassOf<UFGResourceDescriptor>(UPFDesc_TerresRares::StaticClass()) })
	{
		const FScannableResourcePair Pair(Resource, EResourceNodeType::Node);
		if (!Unlocks->IsNodeScannable(Pair))
		{
			Unlocks->UnlockScannableResource(Pair);
			UE_LOG(LogProjetFusion, Display, TEXT("Scanner de ressources : %s ajouté"), *GetNameSafe(Resource));
		}
	}

	// Scanner d'objets : zones de gaz toxique et d'hélium (balises posées par APFSitesSubsystem).
	if (!bGas) { return; }
	const TArray<TSubclassOf<UFGItemDescriptor>> AlreadyScannable = Unlocks->GetScannableObjects(GetDefault<AFGObjectScanner>());
	const bool bToxic = PFResearch::HasToxicGas(GetWorld());   // 2026-12-24 : recherche du M.A.M.
	for (const TSubclassOf<UFGItemDescriptor> Zone : { TSubclassOf<UFGItemDescriptor>(UPFDesc_ZoneToxique::StaticClass()), TSubclassOf<UFGItemDescriptor>(UPFDesc_ZoneHelium::StaticClass()) })
	{
		if (!bToxic && Zone == UPFDesc_ZoneToxique::StaticClass()) { continue; }
		if (AlreadyScannable.Contains(Zone)) { continue; }
		FScannableObjectData Data;
		Data.ItemDescriptor = Zone;
		Data.ActorsAllowedToScan.Add(AFGObjectScanner::StaticClass());
		Unlocks->UnlockScannableObject(Data);
		UE_LOG(LogProjetFusion, Display, TEXT("Scanner d'objets : %s ajouté"), *GetNameSafe(Zone));
	}
}

void APFHeatSubsystem::ApplyShardSlots()
{
	AFGSchematicManager* Schematics = AFGSchematicManager::Get(GetWorld());
	if (!Schematics) { return; }

	// L'interface du jeu n'affiche que 3 emplacements : on garde ces 3 cases,
	// mais chacune accepte 2 shards (affiché « x/2 » par le jeu). Voir UpdateShardSlots.
	bShardUpgrade = Schematics->IsSchematicPurchased(UPFSchematic_ThermoAvancee::StaticClass());
	UE_LOG(LogProjetFusion, Display, TEXT("Shards par emplacement d'overclock : %d"), bShardUpgrade ? PFBalance::UpgradedShardsPerSlot : 1);
}

void APFHeatSubsystem::UpdateShardSlots(const TArray<AFGBuildableFactory*>& AllFactories)
{
	// Seulement après l'amélioration (jamais de retour en arrière : pas de shards éjectés).
	if (!bShardUpgrade) { return; }

	// La taille d'un emplacement se lit pour un objet donné : sans objet, le jeu renvoie
	// une taille de pile par défaut et l'emplacement semblait déjà assez grand.
	const TSubclassOf<UFGItemDescriptor> Shard = PFShardUtils::ShardClass();

	TArray<int32> Slots;
	for (AFGBuildableFactory* Factory : AllFactories)
	{
		if (!IsHeatedMachine(Factory)) { continue; }
		UFGInventoryComponent* Inventory = Factory->GetPotentialInventory();
		if (!Inventory) { continue; }

		PFShardUtils::OverclockSlots(Factory, Slots);
		for (const int32 Index : Slots)
		{
			if (Inventory->IsValidIndex(Index) && Inventory->GetSlotSize(Index, Shard) != PFBalance::UpgradedShardsPerSlot)
			{
				Inventory->AddArbitrarySlotSize(Index, PFBalance::UpgradedShardsPerSlot);
			}
		}
	}
}

// ------------------------------------------------------------ Lecture par les hooks
float APFHeatSubsystem::GetSpeedMultiplier(const AFGBuildableFactory* Factory)
{
	FReadScopeLock Lock(SpeedLock);
	const float* Found = SpeedMap.Find(Factory);
	return Found ? *Found : 1.f;
}

void APFHeatSubsystem::PublishSpeeds(TMap<const AFGBuildableFactory*, float>&& NewSpeeds)
{
	FWriteScopeLock Lock(SpeedLock);
	SpeedMap = MoveTemp(NewSpeeds);
}

void APFHeatSubsystem::DebugSetTemperature(AFGBuildableFactory* Factory, float Temperature)
{
	if (!Factory) { return; }
	FPFMachineHeat& State = HeatStates.FindOrAdd(TWeakObjectPtr<AFGBuildableFactory>(Factory));
	State.Temperature = Temperature;
	UE_LOG(LogProjetFusion, Display, TEXT("[Test] %s : température imposée à %.0f °C"), *Factory->GetName(), Temperature);
}

FPFMachineHeat APFHeatSubsystem::GetHeat(const AFGBuildableFactory* Factory) const
{
	const FPFMachineHeat* Found = HeatStates.Find(TWeakObjectPtr<AFGBuildableFactory>(const_cast<AFGBuildableFactory*>(Factory)));
	return Found ? *Found : FPFMachineHeat();
}

// ------------------------------------------------------------------- Tick
void APFHeatSubsystem::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Modules de foreuse : à chaque image, pour suivre le débit de la foreuse.
	if (HasAuthority())
	{
		FPFUpgrade::Tick(GetWorld());
		for (int32 i = DrillModules.Num() - 1; i >= 0; --i)
		{
			if (APFDrillModule* Module = DrillModules[i].Get()) { Module->GameThreadUpdate(DeltaSeconds); }
			else { DrillModules.RemoveAtSwap(i); }
		}
	}

	HeatAccumulator += DeltaSeconds;
	if (HeatAccumulator < PFBalance::HeatUpdateInterval) { return; }
	const float Dt = HeatAccumulator;
	HeatAccumulator = 0.f;

	RefreshLists();
	// Seulement les bâtiments qui comptent pour le mod (voir KindOf).
	TArray<AFGBuildableFactory*> AllFactories;
	AllFactories.Reserve(KnownFactories.Num());
	for (const TWeakObjectPtr<AFGBuildableFactory>& Known : KnownFactories)
	{
		if (AFGBuildableFactory* Factory = Known.Get()) { AllFactories.Add(Factory); }
	}

	if (HasAuthority())
	{
		TryInitSchematics();
		SiteAccumulator += Dt;
		UpdateWorldServices(AllFactories);
		if (PortPass % 4 == 0) { UpdateShardSlots(AllFactories); }   // toutes les 2 s
	}
	UpdateHeat(Dt, AllFactories);
}

// ------------------------------------------------ Services du monde (serveur)
void APFHeatSubsystem::UpdateWorldServices(const TArray<AFGBuildableFactory*>& AllFactories)
{
	// Liste des modules de foreuse (nouveaux modules compris).
	DrillModules.Reset();
	for (AFGBuildableFactory* Factory : AllFactories)
	{
		if (KindOf(Factory) & KindDrillModule) { DrillModules.Add(static_cast<APFDrillModule*>(Factory)); }
	}

	// Électricité des modules : +10 MW par module sur la foreuse rattachée, valeur d'origine rendue sinon.
	{
		static TSet<TWeakObjectPtr<AFGBuildableFactory>> BoostedMiners;
		TMap<AFGBuildableFactory*, float> ModulesPerMiner;
		for (const TWeakObjectPtr<APFDrillModule>& ModulePtr : DrillModules)
		{
			const APFDrillModule* Module = ModulePtr.Get();
			AFGBuildableFactory* Miner = Module ? Module->GetLinkedMiner() : nullptr;
			// Foreuse et extracteur laser : leur électricité (modules compris) est gérée par APFSpaceSubsystem.
			if (!Miner || APFDrillModule::IsLaserDrill(Miner) || APFDrillModule::IsLaserPump(Miner)) { continue; }
			ModulesPerMiner.FindOrAdd(Miner) += Module->GetModulePowerMW();
		}
		for (auto It = BoostedMiners.CreateIterator(); It; ++It)
		{
			AFGBuildableFactory* Miner = It->Get();
			if (!Miner) { It.RemoveCurrent(); continue; }
			if (!ModulesPerMiner.Contains(Miner)) { PFSetFactoryExtraPower(Miner, 0.f); It.RemoveCurrent(); }
		}
		for (const TPair<AFGBuildableFactory*, float>& Pair : ModulesPerMiner)
		{
			PFSetFactoryExtraPower(Pair.Key, Pair.Value);
			BoostedMiners.Add(Pair.Key);
		}
	}

	// Électricité des bâtiments du mod : consommation imposée, connexions reliées, trace [Courant] toutes les 10 s.
	static double LastPowerLog = 0.0;
	const double Now = FPlatformTime::Seconds();
	const bool bLogPower = Now - LastPowerLog >= 10.0;
	if (bLogPower) { LastPowerLog = Now; }
	for (AFGBuildableFactory* Factory : AllFactories) { if (KindOf(Factory) & KindMod) { PFCheckBuildingPower(Factory, bLogPower); } }

	if (SiteAccumulator < PFSiteScanInterval) { return; }
	SiteAccumulator = 0.f;

	// Positions utiles, collectées une seule fois.
	TArray<FVector> ToxicSites;
	for (TActorIterator<AFGGasPillar> It(GetWorld()); It; ++It) { ToxicSites.Add(It->GetActorLocation()); }
	TArray<FVector> HeliumSites;
	for (TActorIterator<APFHeliumVent> It(GetWorld()); It; ++It) { HeliumSites.Add(It->GetActorLocation()); }
	// Région riche en hélium : celle de la carte du jeu dont le nom contient PFBalance::HeliumAreaKeyword (le marais).
	UWorld* World = GetWorld();
	auto InHeliumArea = [World](const FVector& Here)
	{
		const TSubclassOf<UFGMapArea> Area = PFGetMapAreaAt(World, Here);
		return Area && GetNameSafe(Area).Contains(PFBalance::HeliumAreaKeyword);
	};
	auto AnyWithin = [](const TArray<FVector>& Points, const FVector& Here, float Radius)
	{
		const float RadiusSq = Radius * Radius;
		for (const FVector& Point : Points)
		{
			if (FVector::DistSquared(Point, Here) <= RadiusSq) { return true; }
		}
		return false;
	};

	for (AFGBuildableFactory* Factory : AllFactories)
	{
		if (APFGasCollector* Collector = Cast<APFGasCollector>(Factory))
		{
			const FVector Here = Collector->GetActorLocation();
			// Priorité : source d'hélium proche > pilier de gaz toxique proche (aussi dans le marais) > région du marais > air.
			const bool bToxic = AnyWithin(ToxicSites, Here, PFBalance::GasSiteRadius);
			const bool bHelium = AnyWithin(HeliumSites, Here, PFBalance::GasSiteRadius) || (!bToxic && InHeliumArea(Here));
			Collector->SetSites(bToxic, bHelium);
			UE_LOG(LogProjetFusion, Verbose, TEXT("[Zone] collecteur %s : région %s, toxique %d, hélium %d"), *Collector->GetName(),
				*GetNameSafe(PFGetMapAreaAt(World, Here)), bToxic ? 1 : 0, bHelium ? 1 : 0);
			Collector->UpdateAutoRecipe();
		}
	}
}

// ------------------------------------------------------------------ Chaleur
namespace
{
	/** Charge thermique : 1 = machine à 100 %. Suit la consommation réelle (overclock, Somersloop). */
	float ComputeLoad(const AFGBuildableFactory* Factory)
	{
		if (!Factory->IsProducing()) { return 0.f; }
		// Foreuse et extracteur laser : la chaleur suit le débit demandé au gisement (charge calculée par APFSpaceSubsystem).
		const float LaserLoad = APFSpaceSubsystem::GetLaserHeatLoad(Factory);
		if (LaserLoad >= 0.f) { return LaserLoad; }
		// Centrales du jeu : même loi que les machines, selon leur vitesse (elles brûlent toujours à plein, « full blast »).
		if (APFHeatSubsystem::KindOf(Factory) & APFHeatSubsystem::KindGenerator) { return FMath::Pow(FMath::Max(Factory->GetCurrentPotential(), 0.f), 1.321928f); }
		const float Base = Factory->GetProducingPowerConsumptionBase();
		if (Base > KINDA_SMALL_NUMBER)
		{
			return FMath::Max(Factory->GetProducingPowerConsumption() / Base, 0.f);
		}
		return FMath::Pow(FMath::Max(Factory->GetCurrentPotential(), 0.f), 1.321928f);
	}
}

bool APFHeatSubsystem::IsHeatedMachine(const AFGBuildableFactory* Factory)
{
	return IsValid(Factory) && (KindOf(Factory) & KindHeated) != 0;
}

void APFHeatSubsystem::AlertOverheat(const TArray<AFGBuildableFactory*>& NewShutdowns)
{
	UWorld* World = GetWorld();
	if (!World) { return; }
	PendingOverheatCount += NewShutdowns.Num();
	const double Now = World->GetTimeSeconds();
	if (PendingOverheatCount == 0 || Now - LastOverheatAlertTime < PFBalance::OverheatAlertInterval) { return; }
	AFGChatManager* Chat = AFGChatManager::Get(World);
	if (!Chat) { return; }

	// Machine nommée : la dernière arrêtée (sinon, seulement le nombre).
	FString Text;
	const AFGBuildableFactory* Named = NewShutdowns.Num() > 0 ? NewShutdowns.Last() : nullptr;
	if (IsValid(Named))
	{
		const FVector Loc = Named->GetActorLocation() / 100.f; // en mètres (coordonnées Unreal / 100)
		Text = PF_PRINTF(TEXT("Surchauffe : %s en arrêt d'urgence (X %.0f m, Y %.0f m, Z %.0f m). Redémarrage à %.0f °C."), TEXT("Overheat: %s in emergency shutdown (X %.0f m, Y %.0f m, Z %.0f m). Restarts at %.0f °C."),
			*UFGItemDescriptor::GetItemName(Named->GetBuiltWithDescriptor()).ToString(), Loc.X, Loc.Y, Loc.Z, PFBalance::RestartTemp);
		if (PendingOverheatCount > 1) { Text += PF_PRINTF(TEXT(" (%d machines arrêtées depuis la dernière alerte)"), TEXT(" (%d machines shut down since the last alert)"), PendingOverheatCount); }
	}
	else
	{
		Text = PF_PRINTF(TEXT("Surchauffe : %d machine(s) en arrêt d'urgence depuis la dernière alerte. /pf_chaleur près d'une machine pour le détail."), TEXT("Overheat: %d machine(s) in emergency shutdown since the last alert. Type /pf_chaleur near a machine for details."), PendingOverheatCount);
	}

	FChatMessageStruct Message;
	// Message « personnalisé » : le chat affiche alors notre expéditeur et sa couleur (en « système », il affiche SYSTEM en bleu).
	Message.MessageType = EFGChatMessageType::CMT_CustomMessage;
	Message.MessageText = FText::FromString(Text);
	Message.MessageSender = FText::FromString(TEXT("Projet Fusion"));
	Message.MessageSenderColor = FLinearColor(1.f, 0.35f, 0.1f);
	Chat->BroadcastChatMessage(Message);
	UE_LOG(LogProjetFusion, Display, TEXT("%s"), *Text);

	LastOverheatAlertTime = Now;
	PendingOverheatCount = 0;
}

bool APFHeatSubsystem::IsThermalLoad(const AFGBuildableFactory* Factory)
{
	return IsValid(Factory) && (KindOf(Factory) & KindLoad) != 0;
}

float APFHeatSubsystem::GetFusionHeat() const
{
	switch (Difficulty)
	{
	case EPFHeatDifficulty::Off: return 0.f;
	default: return PFBalance::FusionHeat * GetHeatPerLoad(Difficulty) / PFBalance::HeatPerLoad_Realistic;
	}
}

float APFHeatSubsystem::GetFreeCooling(const AFGBuildableFactory* Factory, float OwnHeat) const
{
	const FPFThermalNetwork* Net = GetNetworkOf(Factory);
	return Net ? FMath::Max(Net->Supply - FMath::Max(Net->Demand - OwnHeat, 0.f), 0.f) : 0.f;
}

void APFHeatSubsystem::UpdateHeat(float Dt, const TArray<AFGBuildableFactory*>& AllFactories)
{
	// Numéros d'affichage sur tapis des objets du mod (le jeu les attribue à son propre démarrage).
	FPFContent::EnsureConveyorItemIndices();

	// Ports thermiques (serveur et clients : l'hologramme du câble doit pouvoir s'y accrocher).
	EnsureThermalPorts(AllFactories);
	// Ports de bâtiments démontés : on les oublie (sinon la liste grossit toute la partie).
	for (auto It = CheckedPorts.CreateIterator(); It; ++It)
	{
		if (!It->IsValid()) { It.RemoveCurrent(); }
	}

	// Client : pas de simulation (il n'a pas l'activité des machines, voir FPFReplicatedHeat).
	// Il oriente les supports pour son hologramme et affiche ce que le serveur envoie.
	if (!HasAuthority())
	{
		if (++SnapPass % 2 == 0)
		{
			TArray<APFThermalCable*> Cables;
			for (const TWeakObjectPtr<APFThermalCable>& Cable : KnownCables) { if (Cable.IsValid()) { Cables.Add(Cable.Get()); } }
			OrientSnapPoints(Cables);
		}
		ApplyReplicatedHeat();
		return;
	}

	if (Difficulty == EPFHeatDifficulty::Off)
	{
		HeatStates.Reset();
		Networks.Reset();
		NetworkIndex.Reset();
		PublishSpeeds(TMap<const AFGBuildableFactory*, float>());
		ReplicatedHeat.Reset();
		ReplicatedCoolers.Reset();
		ReplicatedNetworks.Reset();
		// Chaleur désactivée : la centrale à fusion n'a pas besoin de refroidissement.
		for (AFGBuildableFactory* Factory : AllFactories)
		{
			if (APFFusionReactor* Reactor = Cast<APFFusionReactor>(Factory)) { Reactor->SetThermalState(0.f, 0.f, false, PFBalance::AmbientTemp); }
			if (KindOf(Factory) & KindCooler) { PFSetThermostat(Factory, 0.f); }
		}
		return;
	}
	const float HeatPerLoad = GetHeatPerLoad(Difficulty);

	// 1. Machines suivies
	TArray<AFGBuildableFactory*> Machines;
	Machines.Reserve(AllFactories.Num());
	for (AFGBuildableFactory* Factory : AllFactories)
	{
		if (IsThermalLoad(Factory)) { Machines.Add(Factory); }
	}

	// 2. Chaleur produite par chaque machine. Une machine en surchauffe garde sa vitesse (seul son rendement baisse),
	//    elle chauffe donc toujours autant ; une machine en arrêt de sécurité ne produit plus et ne chauffe plus.
	TMap<AFGBuildableFactory*, float> HeatProduced;
	HeatProduced.Reserve(Machines.Num());
	for (AFGBuildableFactory* Machine : Machines)
	{
		// Centrale à fusion : chaleur fixe des aimants tant qu'ils sont alimentés (allumage ou plasma), quelle que soit la charge.
		if (const APFFusionReactor* Reactor = Cast<APFFusionReactor>(Machine))
		{
			HeatProduced.Add(Machine, Reactor->AreMagnetsEnergized() ? GetFusionHeat() : 0.f);
			continue;
		}
		const float Load = ComputeLoad(Machine);
		// Facile : seul l'overclock chauffe (partie au-dessus de 100 %) ; difficile : toute la charge chauffe.
		// Recherches du M.A.M. : seuil (la charge ne chauffe qu'au-delà) et réduction de la chaleur (2026-12-11).
		const float HeatingLoad = (Difficulty == EPFHeatDifficulty::Easy)
			? FMath::Max(Load - 1.f - ResearchLoadThreshold, 0.f)
			: FMath::Max(Load - ResearchLoadThreshold, 0.f);
		float Heat = HeatPerLoad * HeatingLoad * (1.f - ResearchHeatReduction) * GetHeatFactor(Machine);
		// Arrêt de sécurité : plus de chaleur, même si le jeu laisse le bâtiment « en marche » (pressuriseur de puits).
		if (const FPFMachineHeat* Last = HeatStates.Find(TWeakObjectPtr<AFGBuildableFactory>(Machine)); Last && Last->bShutdown) { Heat = 0.f; }
		// Somersloop : production amplifiée, chaleur amplifiée.
		if (Machine->GetCurrentProductionBoost() > 1.001f) { Heat *= PFBalance::SomersloopHeatFactor; }
		HeatProduced.Add(Machine, Heat);
	}

	// Refroidissement : uniquement par les réseaux thermiques (câbles et raccords).
	TMap<AFGBuildableFactory*, float> Cooling;
	SolveThermalNetworks(Dt, AllFactories, HeatProduced, Cooling);

	// 3. Température et pénalité
	TMap<TWeakObjectPtr<AFGBuildableFactory>, FPFMachineHeat> NewStates;
	NewStates.Reserve(Machines.Num());
	TMap<const AFGBuildableFactory*, float> NewSpeeds;
	TArray<AFGBuildableFactory*> NewShutdowns;

	for (AFGBuildableFactory* Machine : Machines)
	{
		FPFMachineHeat State;
		if (const FPFMachineHeat* Previous = HeatStates.Find(TWeakObjectPtr<AFGBuildableFactory>(Machine))) { State = *Previous; }
		else { State.Temperature = PFBalance::AmbientTemp; }

		State.Cooling = Cooling.FindRef(Machine);
		State.TargetTemperature = FMath::Max(PFBalance::AmbientTemp, PFBalance::AmbientTemp + HeatProduced.FindRef(Machine) - State.Cooling);
		// Inertie rapide, d'autant plus rapide que l'écart est grand.
		const float Gap = FMath::Abs(State.TargetTemperature - State.Temperature);
		const float Tau = PFBalance::ThermalTimeConstant / (1.f + Gap / PFBalance::ThermalGapScale);
		State.Temperature += (State.TargetTemperature - State.Temperature) * (1.f - FMath::Exp(-Dt / FMath::Max(Tau, 0.05f)));

		if (State.bShutdown && State.Temperature <= PFBalance::RestartTemp) { State.bShutdown = false; }
		if (!State.bShutdown && State.Temperature >= PFBalance::ShutdownTemp) { State.bShutdown = true; NewShutdowns.Add(Machine); }

		if (State.bShutdown)
		{
			State.SpeedMultiplier = 0.f;
		}
		else if (State.Temperature <= PFBalance::PenaltyStartTemp)
		{
			State.SpeedMultiplier = 1.f;
		}
		else
		{
			const float Alpha = (State.Temperature - PFBalance::PenaltyStartTemp) / (PFBalance::ShutdownTemp - PFBalance::PenaltyStartTemp);
			State.SpeedMultiplier = FMath::Lerp(1.f, PFBalance::MinSpeedBeforeShutdown, FMath::Clamp(Alpha, 0.f, 1.f));
		}

		NewStates.Add(TWeakObjectPtr<AFGBuildableFactory>(Machine), State);
		if (State.SpeedMultiplier < 0.999f) { NewSpeeds.Add(Machine, State.SpeedMultiplier); }
	}

	HeatStates = MoveTemp(NewStates);
	// Puits : le débit de chaque extracteur suit aussi l'état de son pressuriseur (surchauffe, arrêt).
	for (AFGBuildableFactory* Machine : Machines)
	{
		if (!(KindOf(Machine) & KindWell)) { continue; }
		AFGResourceNodeFrackingSatellite* Satellite = Cast<AFGResourceNodeFrackingSatellite>(static_cast<AFGBuildableFrackingExtractor*>(Machine)->GetExtractableResource().GetObject());
		AFGResourceNodeFrackingCore* Core = Satellite ? Satellite->GetCore().Get() : nullptr;
		AFGBuildableFrackingActivator* Activator = Core ? Core->GetActivator().Get() : nullptr;
		const float* Found = Activator ? NewSpeeds.Find(Activator) : nullptr;
		if (!Found) { continue; }
		const float Pressure = *Found;                       // copié : l'ajout ci-dessous peut déplacer la table
		const float* Own = NewSpeeds.Find(Machine);
		NewSpeeds.Add(Machine, (Own ? *Own : 1.f) * Pressure);
	}
	PublishSpeeds(MoveTemp(NewSpeeds));
	if (HasAuthority() && (NewShutdowns.Num() > 0 || PendingOverheatCount > 0)) { AlertOverheat(NewShutdowns); }

	// Centrale à fusion : état thermique calculé ici (thread de jeu) et lu par son Factory_Tick (autre thread),
	// qui ne doit ni chercher le sous-système ni lire les réseaux (2026-12-09 : allumage lancé sans refroidissement).
	const float FusionHeat = GetFusionHeat();
	const float FusionRequired = FMath::Max(FusionHeat - (PFBalance::PenaltyStartTemp - PFBalance::AmbientTemp), 0.f);
	for (AFGBuildableFactory* Machine : Machines)
	{
		if (APFFusionReactor* Reactor = Cast<APFFusionReactor>(Machine))
		{
			const FPFMachineHeat* State = HeatStates.Find(TWeakObjectPtr<AFGBuildableFactory>(Machine));
			Reactor->SetThermalState(GetFreeCooling(Machine, HeatProduced.FindRef(Machine)), FusionRequired,
				State && State->bShutdown, State ? State->Temperature : PFBalance::AmbientTemp);

			// Trace [Fusion-froid] toutes les 5 s (diagnostic du 2026-12-09 : refroidissement qui varie 1200 / 400 / 0).
			static double LastColdTrace = 0.0;
			const double Now = FPlatformTime::Seconds();
			if (Now - LastColdTrace >= 5.0)
			{
				LastColdTrace = Now;
				const FPFThermalNetwork* Net = GetNetworkOf(Machine);
				FString CoolerList;
				if (Net)
				{
					for (const TWeakObjectPtr<AFGBuildableFactory>& CoolerPtr : Net->Coolers)
					{
						const AFGBuildableFactory* Cooler = CoolerPtr.Get();
						if (!Cooler) { continue; }
						CoolerList += FString::Printf(TEXT(" [%s : %s, %.0f °C, %.0f %%]"), *Cooler->GetName(),
							Cooler->IsProducing() ? TEXT("en marche") : TEXT("ARRÊT"), GetCoolerCapacity(Cooler), Cooler->GetCurrentPotential() * 100.f);
					}
				}
				UE_LOG(LogProjetFusion, Verbose, TEXT("[Fusion-froid] %s : aimants %s, chaleur %.0f, refroidissement reçu %.0f, %.0f °C (cible %.0f)%s, réseau %s (chaleur %.0f, froid %.0f, %d câble(s))%s"),
					*Machine->GetName(), Reactor->AreMagnetsEnergized() ? TEXT("alimentés") : TEXT("au repos"), HeatProduced.FindRef(Machine),
					State ? State->Cooling : 0.f, State ? State->Temperature : 0.f, State ? State->TargetTemperature : 0.f,
					(State && State->bShutdown) ? TEXT(" SURCHAUFFE") : TEXT(""), Net ? TEXT("oui") : TEXT("AUCUN"),
					Net ? Net->Demand : 0.f, Net ? Net->Supply : 0.f, Net ? Net->CableCount : 0, *CoolerList);
			}
		}
	}

	// Partie à plusieurs : envoi de l'état aux clients.
	if (GetNetMode() != NM_Standalone) { BuildReplicatedHeat(); }
}

// ------------------------------------------------------------- Réplication
namespace
{
	uint16 Pack10(float Value) { return static_cast<uint16>(FMath::Clamp(FMath::RoundToInt(Value * 10.f), 0, 65535)); }
	uint32 Pack10Big(float Value) { return static_cast<uint32>(FMath::Clamp(FMath::RoundToInt64(Value * 10.0), int64(0), int64(MAX_uint32))); }
}

void APFHeatSubsystem::BuildReplicatedHeat()
{
	// Seuls les réseaux qui contiennent une machine ou un refroidisseur intéressent les clients.
	TMap<int32, int16> Remap;
	TArray<FPFReplicatedNetwork> NewNetworks;
	for (int32 Index = 0; Index < Networks.Num() && NewNetworks.Num() < MAX_int16; ++Index)
	{
		const FPFThermalNetwork& Net = Networks[Index];
		if (Net.Machines.Num() == 0 && Net.Coolers.Num() == 0) { continue; }
		Remap.Add(Index, static_cast<int16>(NewNetworks.Num()));
		FPFReplicatedNetwork& Out = NewNetworks.AddDefaulted_GetRef();
		Out.Demand10 = Pack10Big(Net.Demand);
		Out.Supply10 = Pack10Big(Net.Supply);
		Out.Flow10 = Pack10Big(Net.Flow);
		Out.CableCount = static_cast<uint16>(FMath::Min(Net.CableCount, 65535));
	}
	auto NetworkFor = [this, &Remap](const AActor* Actor) -> int16
	{
		const int32* Index = NetworkIndex.Find(TWeakObjectPtr<const AActor>(Actor));
		const int16* Mapped = Index ? Remap.Find(*Index) : nullptr;
		return Mapped ? *Mapped : int16(-1);
	};

	TArray<FPFReplicatedHeat> NewHeat;
	NewHeat.Reserve(HeatStates.Num());
	for (const TPair<TWeakObjectPtr<AFGBuildableFactory>, FPFMachineHeat>& Pair : HeatStates)
	{
		AFGBuildableFactory* Machine = Pair.Key.Get();
		if (!Machine) { continue; }
		FPFReplicatedHeat& Out = NewHeat.AddDefaulted_GetRef();
		Out.Machine = Machine;
		Out.Temperature10 = Pack10(Pair.Value.Temperature);
		Out.Target10 = Pack10(Pair.Value.TargetTemperature);
		Out.Cooling10 = Pack10(Pair.Value.Cooling);
		Out.SpeedPercent = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(Pair.Value.SpeedMultiplier * 100.f), 0, 100));
		Out.bShutdown = Pair.Value.bShutdown;
		Out.Network = NetworkFor(Machine);
	}

	TArray<FPFReplicatedCooler> NewCoolers;
	for (const FPFThermalNetwork& Net : Networks)
	{
		for (const TWeakObjectPtr<AFGBuildableFactory>& CoolerPtr : Net.Coolers)
		{
			if (AFGBuildableFactory* Cooler = CoolerPtr.Get())
			{
				FPFReplicatedCooler& Out = NewCoolers.AddDefaulted_GetRef();
				Out.Cooler = Cooler;
				Out.Capacity10 = Pack10(GetCoolerCapacity(Cooler));
				Out.Network = NetworkFor(Cooler);
			}
		}
	}

	// Réaffecter seulement si quelque chose a changé (évite de marquer la propriété à renvoyer).
	auto SameHeat = [](const FPFReplicatedHeat& A, const FPFReplicatedHeat& B)
	{
		return A.Machine == B.Machine && A.Temperature10 == B.Temperature10 && A.Target10 == B.Target10 && A.Cooling10 == B.Cooling10
			&& A.SpeedPercent == B.SpeedPercent && A.bShutdown == B.bShutdown && A.Network == B.Network;
	};
	auto SameCooler = [](const FPFReplicatedCooler& A, const FPFReplicatedCooler& B)
	{
		return A.Cooler == B.Cooler && A.Capacity10 == B.Capacity10 && A.Network == B.Network;
	};
	auto SameNetwork = [](const FPFReplicatedNetwork& A, const FPFReplicatedNetwork& B)
	{
		return A.Demand10 == B.Demand10 && A.Supply10 == B.Supply10 && A.Flow10 == B.Flow10 && A.CableCount == B.CableCount;
	};
	auto Differs = [](const auto& Old, const auto& New, const auto& Same)
	{
		if (Old.Num() != New.Num()) { return true; }
		for (int32 i = 0; i < Old.Num(); ++i) { if (!Same(Old[i], New[i])) { return true; } }
		return false;
	};
	if (Differs(ReplicatedHeat, NewHeat, SameHeat)) { ReplicatedHeat = MoveTemp(NewHeat); }
	if (Differs(ReplicatedCoolers, NewCoolers, SameCooler)) { ReplicatedCoolers = MoveTemp(NewCoolers); }
	if (Differs(ReplicatedNetworks, NewNetworks, SameNetwork)) { ReplicatedNetworks = MoveTemp(NewNetworks); }
}

void APFHeatSubsystem::ApplyReplicatedHeat()
{
	HeatStates.Reset();
	Networks.Reset();
	NetworkIndex.Reset();
	ClientCoolerCapacity.Reset();

	Networks.SetNum(ReplicatedNetworks.Num());
	for (int32 Index = 0; Index < ReplicatedNetworks.Num(); ++Index)
	{
		const FPFReplicatedNetwork& In = ReplicatedNetworks[Index];
		FPFThermalNetwork& Net = Networks[Index];
		Net.Demand = In.Demand10 / 10.f;
		Net.Supply = In.Supply10 / 10.f;
		Net.Flow = In.Flow10 / 10.f;
		Net.CableCount = In.CableCount;
	}
	for (const FPFReplicatedHeat& In : ReplicatedHeat)
	{
		AFGBuildableFactory* Machine = In.Machine.Get(); // nul si le bâtiment n'est pas connu de ce client
		if (!Machine) { continue; }
		FPFMachineHeat State;
		State.Temperature = In.Temperature10 / 10.f;
		State.TargetTemperature = In.Target10 / 10.f;
		State.Cooling = In.Cooling10 / 10.f;
		State.SpeedMultiplier = In.SpeedPercent / 100.f;
		State.bShutdown = In.bShutdown;
		HeatStates.Add(TWeakObjectPtr<AFGBuildableFactory>(Machine), State);
		if (Networks.IsValidIndex(In.Network))
		{
			Networks[In.Network].Machines.Add(Machine);
			NetworkIndex.Add(TWeakObjectPtr<const AActor>(Machine), In.Network);
		}
	}
	for (const FPFReplicatedCooler& In : ReplicatedCoolers)
	{
		AFGBuildableFactory* Cooler = In.Cooler.Get();
		if (!Cooler) { continue; }
		ClientCoolerCapacity.Add(TWeakObjectPtr<const AFGBuildableFactory>(Cooler), In.Capacity10 / 10.f);
		if (Networks.IsValidIndex(In.Network))
		{
			Networks[In.Network].Coolers.Add(Cooler);
			NetworkIndex.Add(TWeakObjectPtr<const AActor>(Cooler), In.Network);
		}
	}
}
