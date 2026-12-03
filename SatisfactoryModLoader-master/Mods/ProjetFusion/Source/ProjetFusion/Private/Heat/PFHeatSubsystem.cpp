#include "Heat/PFHeatSubsystem.h"
#include "FGInventoryComponent.h"
#include "Resources/FGPowerShardDescriptor.h"
#include "PFBalance.h"
#include "Content/PFRecipes.h"
#include "Buildables/PFBuildables.h"
#include "Buildables/PFDrillModule.h"
#include "Buildables/FGBuildableFactory.h"
#include "Buildables/FGBuildableManufacturer.h"
#include "Buildables/FGBuildableResourceExtractor.h"
#include "Buildables/FGBuildableGeneratorNuclear.h"
#include "World/PFHeliumVent.h"
#include "FGBuildableSubsystem.h"
#include "FGSchematicManager.h"
#include "FGGasPillar.h"
#include "Subsystem/SubsystemActorManager.h"
#include "Net/UnrealNetwork.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/ScopeRWLock.h"
#include "EngineUtils.h"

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
		int32 Saved = static_cast<int32>(EPFHeatDifficulty::Realistic);
		GConfig->GetInt(PFConfigSection, PFConfigDifficulty, Saved, GGameUserSettingsIni);
		Difficulty = static_cast<EPFHeatDifficulty>(FMath::Clamp(Saved, 0, 2));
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
	GConfig->SetInt(PFConfigSection, PFConfigDifficulty, static_cast<int32>(NewDifficulty), GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

// ------------------------------------------------------------ Power Shards
void APFHeatSubsystem::TryInitSchematics()
{
	if (bSchematicsReady) { return; }
	AFGSchematicManager* Schematics = AFGSchematicManager::Get(GetWorld());
	AFGBuildableSubsystem* Buildables = AFGBuildableSubsystem::Get(GetWorld());
	// Selon l'ordre de chargement, ces sous-systèmes peuvent ne pas exister encore : on réessaiera.
	if (!Schematics || !Buildables) { return; }

	bSchematicsReady = true;
	Schematics->PurchasedSchematicDelegate.AddDynamic(this, &APFHeatSubsystem::OnSchematicPurchased);
	ApplyShardSlots();
}

void APFHeatSubsystem::OnSchematicPurchased(TSubclassOf<UFGSchematic> Schematic)
{
	if (Schematic == UPFSchematic_ThermoAvancee::StaticClass())
	{
		ApplyShardSlots();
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

namespace
{
	/** Accès à la fonction protégée qui donne les emplacements d'un type de shard. */
	struct FPFShardSlotAccess : public AFGBuildableFactory
	{
		static void OverclockSlots(const AFGBuildableFactory* Factory, TArray<int32>& OutSlots)
		{
			(Factory->*(&FPFShardSlotAccess::GetSlotsForPowerShardType))(EPowerShardType::PST_Overclock, OutSlots);
		}
	};
}

void APFHeatSubsystem::UpdateShardSlots(const TArray<AFGBuildableFactory*>& AllFactories)
{
	// Seulement après l'amélioration (jamais de retour en arrière : pas de shards éjectés).
	if (!bShardUpgrade) { return; }

	// La taille d'un emplacement se lit pour un objet donné : sans objet, le jeu renvoie
	// une taille de pile par défaut et l'emplacement semblait déjà assez grand.
	static TWeakObjectPtr<UClass> ShardClass;
	if (!ShardClass.IsValid())
	{
		ShardClass = LoadClass<UFGPowerShardDescriptor>(nullptr, TEXT("/Game/FactoryGame/Resource/Environment/Crystal/Desc_CrystalShard.Desc_CrystalShard_C"));
	}
	const TSubclassOf<UFGItemDescriptor> Shard = ShardClass.Get();

	TArray<int32> Slots;
	for (AFGBuildableFactory* Factory : AllFactories)
	{
		if (!IsHeatedMachine(Factory)) { continue; }
		UFGInventoryComponent* Inventory = Factory->GetPotentialInventory();
		if (!Inventory) { continue; }

		Slots.Reset();
		FPFShardSlotAccess::OverclockSlots(Factory, Slots);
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

	AFGBuildableSubsystem* Buildables = AFGBuildableSubsystem::Get(GetWorld());
	if (!Buildables) { return; }

	// Un seul parcours de tous les bâtiments par seconde.
	TArray<AFGBuildableFactory*> AllFactories;
	Buildables->GetTypedBuildable<AFGBuildableFactory>(AllFactories);

	if (HasAuthority())
	{
		TryInitSchematics();
		SiteAccumulator += Dt;
		UpdateWorldServices(AllFactories);
		UpdateShardSlots(AllFactories);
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
		if (APFDrillModule* Module = Cast<APFDrillModule>(Factory)) { DrillModules.Add(Module); }
	}

	if (SiteAccumulator < PFSiteScanInterval) { return; }
	SiteAccumulator = 0.f;

	// Positions utiles, collectées une seule fois.
	TArray<FVector> ToxicSites;
	for (TActorIterator<AFGGasPillar> It(GetWorld()); It; ++It) { ToxicSites.Add(It->GetActorLocation()); }
	TArray<FVector> HeliumSites;
	for (TActorIterator<APFHeliumVent> It(GetWorld()); It; ++It) { HeliumSites.Add(It->GetActorLocation()); }
	TArray<FVector> RunningReactors;
	for (AFGBuildableFactory* Factory : AllFactories)
	{
		if (Factory->IsA<AFGBuildableGeneratorNuclear>() && Factory->IsProducing()) { RunningReactors.Add(Factory->GetActorLocation()); }
	}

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
			Collector->SetSites(AnyWithin(ToxicSites, Here, PFBalance::GasSiteRadius), AnyWithin(HeliumSites, Here, PFBalance::GasSiteRadius));
		}
		else if (APFIrradiationChamber* Chamber = Cast<APFIrradiationChamber>(Factory))
		{
			Chamber->SetNearReactor(AnyWithin(RunningReactors, Chamber->GetActorLocation(), PFBalance::IrradiationRadius));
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
	if (!IsValid(Factory) || !Factory->GetCanChangePotential()) { return false; }
	if (Factory->IsA<APFRadiator>() || Factory->IsA<APFFluidCooler>() || Factory->IsA<APFSteamTurbine>()) { return false; }
	return Factory->IsA<AFGBuildableManufacturer>() || Factory->IsA<AFGBuildableResourceExtractor>();
}

void APFHeatSubsystem::UpdateHeat(float Dt, const TArray<AFGBuildableFactory*>& AllFactories)
{
	if (Difficulty == EPFHeatDifficulty::Off)
	{
		HeatStates.Reset();
		if (HasAuthority()) { PublishSpeeds(TMap<const AFGBuildableFactory*, float>()); }
		return;
	}
	const float HeatPerLoad = (Difficulty == EPFHeatDifficulty::Easy) ? PFBalance::HeatPerLoad_Easy : PFBalance::HeatPerLoad_Realistic;

	// 1. Machines suivies
	TArray<AFGBuildableFactory*> Machines;
	Machines.Reserve(AllFactories.Num());
	for (AFGBuildableFactory* Factory : AllFactories)
	{
		if (IsHeatedMachine(Factory)) { Machines.Add(Factory); }
	}

	// 2. Refroidissement : chaque appareil partage sa capacité entre les machines dans son rayon
	TMap<AFGBuildableFactory*, float> Cooling;
	auto Distribute = [&Machines, &Cooling](const FVector& Origin, float Radius, float Capacity)
	{
		if (Capacity <= 0.f) { return; }
		const float RadiusSq = Radius * Radius;
		TArray<AFGBuildableFactory*, TInlineAllocator<16>> InRange;
		for (AFGBuildableFactory* Machine : Machines)
		{
			if (FVector::DistSquared(Machine->GetActorLocation(), Origin) <= RadiusSq) { InRange.Add(Machine); }
		}
		if (InRange.Num() == 0) { return; }
		const float Share = Capacity / InRange.Num();
		for (AFGBuildableFactory* Machine : InRange) { Cooling.FindOrAdd(Machine) += Share; }
	};

	for (const AFGBuildableFactory* Factory : AllFactories)
	{
		if (const APFRadiator* Radiator = Cast<APFRadiator>(Factory))
		{
			Distribute(Radiator->GetActorLocation(), PFBalance::RadiatorRadius, Radiator->GetCoolingCapacity());
		}
		else if (const APFFluidCooler* Cooler = Cast<APFFluidCooler>(Factory))
		{
			Distribute(Cooler->GetActorLocation(), PFBalance::FluidCoolerRadius, Cooler->GetCoolingCapacity());
		}
	}

	// 3. Température et pénalité
	const float Blend = 1.f - FMath::Exp(-Dt / PFBalance::ThermalTimeConstant);
	TMap<TWeakObjectPtr<AFGBuildableFactory>, FPFMachineHeat> NewStates;
	NewStates.Reserve(Machines.Num());
	TMap<const AFGBuildableFactory*, float> NewSpeeds;

	for (AFGBuildableFactory* Machine : Machines)
	{
		FPFMachineHeat State;
		if (const FPFMachineHeat* Previous = HeatStates.Find(TWeakObjectPtr<AFGBuildableFactory>(Machine))) { State = *Previous; }
		else { State.Temperature = PFBalance::AmbientTemp; }

		State.Cooling = Cooling.FindRef(Machine);
		// La chaleur suit le travail réellement fait : une machine ralentie chauffe moins,
		// et une machine en arrêt de sécurité ne chauffe plus du tout (sinon elle ne
		// redescendait jamais sous la température de redémarrage).
		const float EffectiveLoad = ComputeLoad(Machine) * FMath::Clamp(State.SpeedMultiplier, 0.f, 1.f);
		State.TargetTemperature = FMath::Max(PFBalance::AmbientTemp, PFBalance::AmbientTemp + HeatPerLoad * EffectiveLoad - State.Cooling);
		State.Temperature += (State.TargetTemperature - State.Temperature) * Blend;

		if (State.bShutdown && State.Temperature <= PFBalance::RestartTemp) { State.bShutdown = false; }
		if (!State.bShutdown && State.Temperature >= PFBalance::ShutdownTemp) { State.bShutdown = true; }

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

	// Seul le serveur applique la pénalité (les clients ne font que l'affichage).
	if (HasAuthority()) { PublishSpeeds(MoveTemp(NewSpeeds)); }
}
