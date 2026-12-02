#include "Heat/PFHeatSubsystem.h"
#include "PFBalance.h"
#include "Content/PFRecipes.h"
#include "Buildables/PFBuildables.h"
#include "Buildables/FGBuildableFactory.h"
#include "Buildables/FGBuildableManufacturer.h"
#include "Buildables/FGBuildableResourceExtractor.h"
#include "FGBuildableSubsystem.h"
#include "FGSchematicManager.h"
#include "Subsystem/SubsystemActorManager.h"
#include "Net/UnrealNetwork.h"
#include "Misc/ConfigCacheIni.h"

TWeakObjectPtr<APFHeatSubsystem> APFHeatSubsystem::Instance;

static const TCHAR* PFConfigSection = TEXT("ProjetFusion");
static const TCHAR* PFConfigDifficulty = TEXT("HeatDifficulty");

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
	if (!WorldContext) { return Instance.Get(); }
	UWorld* World = WorldContext->GetWorld();
	if (!World) { return Instance.Get(); }
	USubsystemActorManager* Manager = World->GetSubsystem<USubsystemActorManager>();
	return Manager ? Manager->GetSubsystemActor<APFHeatSubsystem>() : nullptr;
}

void APFHeatSubsystem::BeginPlay()
{
	Super::BeginPlay();
	Instance = this;

	if (HasAuthority())
	{
		int32 Saved = static_cast<int32>(EPFHeatDifficulty::Realistic);
		GConfig->GetInt(PFConfigSection, PFConfigDifficulty, Saved, GGameUserSettingsIni);
		Difficulty = static_cast<EPFHeatDifficulty>(FMath::Clamp(Saved, 0, 2));

		if (AFGSchematicManager* Schematics = AFGSchematicManager::Get(GetWorld()))
		{
			Schematics->PurchasedSchematicDelegate.AddDynamic(this, &APFHeatSubsystem::OnSchematicPurchased);
		}
		ApplyShardSlots();
	}
}

void APFHeatSubsystem::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Instance.Get() == this) { Instance.Reset(); }
	Super::EndPlay(Reason);
}

void APFHeatSubsystem::SetDifficulty(EPFHeatDifficulty NewDifficulty)
{
	if (!HasAuthority()) { return; }
	Difficulty = NewDifficulty;
	GConfig->SetInt(PFConfigSection, PFConfigDifficulty, static_cast<int32>(NewDifficulty), GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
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
	AFGBuildableSubsystem* Buildables = AFGBuildableSubsystem::Get(GetWorld());
	if (!Schematics || !Buildables) { return; }

	const bool bUpgraded = Schematics->IsSchematicPurchased(UPFSchematic_ThermoAvancee::StaticClass());
	Buildables->mDefaultPotentialShardSlots = bUpgraded ? PFBalance::UpgradedShardSlots : PFBalance::DefaultShardSlots;
	UE_LOG(LogProjetFusion, Display, TEXT("Emplacements de Power Shards : %d"), Buildables->mDefaultPotentialShardSlots);
}

float APFHeatSubsystem::GetSpeedMultiplier(const AFGBuildableFactory* Factory)
{
	const APFHeatSubsystem* Self = Instance.Get();
	if (!Self) { return 1.f; }
	const float* Found = Self->SpeedMap.Find(Factory);
	return Found ? *Found : 1.f;
}

FPFMachineHeat APFHeatSubsystem::GetHeat(const AFGBuildableFactory* Factory) const
{
	const FPFMachineHeat* Found = HeatStates.Find(TWeakObjectPtr<AFGBuildableFactory>(const_cast<AFGBuildableFactory*>(Factory)));
	return Found ? *Found : FPFMachineHeat();
}

void APFHeatSubsystem::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Accumulator += DeltaSeconds;
	if (Accumulator >= PFBalance::HeatUpdateInterval)
	{
		UpdateHeat(Accumulator);
		Accumulator = 0.f;
	}
}

namespace
{
	/** Machines concernées : fabricants et extracteurs overclockables, hors appareils de refroidissement. */
	bool IsHeatedMachine(const AFGBuildableFactory* Factory)
	{
		if (!Factory || !Factory->GetCanChangePotential()) { return false; }
		if (Factory->IsA<APFRadiator>() || Factory->IsA<APFFluidCooler>() || Factory->IsA<APFSteamTurbine>()) { return false; }
		return Factory->IsA<AFGBuildableManufacturer>() || Factory->IsA<AFGBuildableResourceExtractor>();
	}

	/** Charge thermique : 1 = machine à 100 %. Suit la consommation réelle (overclock, Somersloop). */
	float ComputeLoad(const AFGBuildableFactory* Factory)
	{
		if (!Factory->IsProducing()) { return 0.f; }
		const float Base = Factory->GetProducingPowerConsumptionBase();
		if (Base > KINDA_SMALL_NUMBER)
		{
			return Factory->GetProducingPowerConsumption() / Base;
		}
		return FMath::Pow(FMath::Max(Factory->GetCurrentPotential(), 0.f), 1.321928f);
	}
}

void APFHeatSubsystem::UpdateHeat(float Dt)
{
	AFGBuildableSubsystem* Buildables = AFGBuildableSubsystem::Get(GetWorld());
	if (!Buildables) { return; }

	SpeedMap.Reset();

	if (Difficulty == EPFHeatDifficulty::Off)
	{
		HeatStates.Reset();
		return;
	}
	const float HeatPerLoad = (Difficulty == EPFHeatDifficulty::Easy) ? PFBalance::HeatPerLoad_Easy : PFBalance::HeatPerLoad_Realistic;

	// 1. Machines suivies
	TArray<AFGBuildableFactory*> AllFactories;
	Buildables->GetTypedBuildable<AFGBuildableFactory>(AllFactories);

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

	// Un seul parcours des bâtiments : les appareils de refroidissement sont aussi des AFGBuildableFactory.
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

	for (AFGBuildableFactory* Machine : Machines)
	{
		FPFMachineHeat State;
		if (const FPFMachineHeat* Previous = HeatStates.Find(Machine)) { State = *Previous; }
		else { State.Temperature = PFBalance::AmbientTemp; }

		State.Cooling = Cooling.FindRef(Machine);
		State.TargetTemperature = FMath::Max(PFBalance::AmbientTemp, PFBalance::AmbientTemp + HeatPerLoad * ComputeLoad(Machine) - State.Cooling);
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

		NewStates.Add(Machine, State);
		if (State.SpeedMultiplier < 0.999f) { SpeedMap.Add(Machine, State.SpeedMultiplier); }
	}

	HeatStates = MoveTemp(NewStates);
}
