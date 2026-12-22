#include "Buildables/PFMachineSignals.h"
#include "PFBalance.h"
#include "Buildables/FGBuildableFactory.h"
#include "Buildables/PFBuildables.h"
#include "Buildables/PFDrillModule.h"
#include "Buildables/PFSpaceBuildables.h"
#include "FGPowerInfoComponent.h"
#include "FGProductionIndicatorInstanceComponent.h"
#include "AkAudioEvent.h"
#include "AkGameplayStatics.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

#include "PFMachineSignalsTable.inl"

namespace
{
	constexpr float SignalTick = 0.25f;           // secondes entre deux contrôles
	constexpr float SoundStartDistance = 6000.f;  // cm : le son démarre quand le joueur est plus près…
	constexpr float SoundStopDistance = 7500.f;   // … et s'arrête quand il est plus loin
	constexpr int32 SoundFadeMs = 900;
	const TCHAR* const SoundRoot = TEXT("/Game/WwiseAudio/Events/Buildable/Factory/");
	const TCHAR* const LightClassPath = TEXT("/Game/FactoryGame/Buildable/Factory/-Shared/ProductionIndicator/BP_ProductionIndicatorInstanced.BP_ProductionIndicatorInstanced_C");

	const FPFMachineSignalsDef* FindSignals(const UClass* Class)
	{
		static TMap<FString, const FPFMachineSignalsDef*> ByClass;
		if (ByClass.IsEmpty())
		{
			for (const FPFMachineSignalsDef& Def : GPFMachineSignals)
			{
				ByClass.Add(FString::Printf(TEXT("Build_%s_C"), Def.Name), &Def);
			}
		}
		for (const UClass* It = Class; It; It = It->GetSuperClass())
		{
			if (const FPFMachineSignalsDef* const* Found = ByClass.Find(It->GetName())) { return *Found; }
		}
		return nullptr;
	}
}

UPFMachineSignalsComponent::UPFMachineSignalsComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	PrimaryComponentTick.TickInterval = SignalTick;
}

void UPFMachineSignalsComponent::AttachTo(AFGBuildableFactory* Machine)
{
	if (!Machine || Machine->GetNetMode() == NM_DedicatedServer || !Machine->GetWorld() || !Machine->GetWorld()->IsGameWorld()) { return; }
	const FPFMachineSignalsDef* Def = FindSignals(Machine->GetClass());
	if (!Def || Machine->FindComponentByClass<UPFMachineSignalsComponent>()) { return; }
	UPFMachineSignalsComponent* Signals = NewObject<UPFMachineSignalsComponent>(Machine, TEXT("PFVoyantSons"));
	Signals->Build(Machine, *Def);
	Signals->RegisterComponent();
}

void UPFMachineSignalsComponent::Build(AFGBuildableFactory* Machine, const FPFMachineSignalsDef& Def)
{
	Owner = Machine;
	USceneComponent* Root = Machine->GetRootComponent();
	if (!Root) { return; }

	// Voyant du jeu. Un Blueprint qui en a déjà un (foreuse et extracteur laser, hérités) garde le sien.
	if (Def.bHasLight && !Machine->FindComponentByClass<UFGProductionIndicatorInstanceComponent>())
	{
		UClass* LightClass = LoadClass<UFGProductionIndicatorInstanceComponent>(nullptr, LightClassPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (LightClass)
		{
			Light = NewObject<UFGProductionIndicatorInstanceComponent>(Machine, LightClass, TEXT("PFVoyant"));
			Light->SetupAttachment(Root);
			Light->SetRelativeLocationAndRotation(Def.LightLocation, FRotator(0.f, Def.LightYaw, 0.f));
			Light->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Light->RegisterComponent();
		}
		else
		{
			static bool bWarned = false;
			if (!bWarned) { bWarned = true; UE_LOG(LogProjetFusion, Warning, TEXT("[Voyants] voyant du jeu introuvable : %s"), LightClassPath); }
		}
	}

	for (const TCHAR* Name : Def.Loops)
	{
		if (!Name) { continue; }
		const FString Path = FString(SoundRoot) + Name;
		const FString Full = Path + TEXT(".") + FPaths::GetCleanFilename(Path);
		if (UAkAudioEvent* Event = LoadObject<UAkAudioEvent>(nullptr, *Full, nullptr, LOAD_NoWarn | LOAD_Quiet)) { Loops.Add(Event); }
		else { UE_LOG(LogProjetFusion, Verbose, TEXT("[Sons] son du jeu introuvable : %s"), *Full); }
	}
	if (Loops.Num() > 0)
	{
		SoundPoint = NewObject<USceneComponent>(Machine, TEXT("PFPointSon"));
		SoundPoint->SetupAttachment(Root);
		SoundPoint->SetRelativeLocation(Def.SoundLocation);
		SoundPoint->RegisterComponent();
	}
}

EProductionStatus UPFMachineSignalsComponent::ComputeStatus(const AFGBuildableFactory* Machine) const
{
	// Machines sans recette du mod : leur état ne passe pas par celui de la production du jeu.
	if (const APFGasVent* Vent = Cast<APFGasVent>(Machine))
	{
		if (!Vent->HasPower()) { return EProductionStatus::IS_ERROR; }
		return Vent->GetVentedPerMinute() > 0.01f ? EProductionStatus::IS_PRODUCING : EProductionStatus::IS_STANDBY;
	}
	if (const APFMagneticTrap* Trap = Cast<APFMagneticTrap>(Machine))
	{
		return Trap->IsTrapPowered() ? EProductionStatus::IS_PRODUCING : EProductionStatus::IS_ERROR;
	}
	if (const APFDrillModule* Module = Cast<APFDrillModule>(Machine))
	{
		if (!Module->GetLinkedMiner()) { return EProductionStatus::IS_ERROR; }
		return Module->IsMinerProducing() ? EProductionStatus::IS_PRODUCING : EProductionStatus::IS_STANDBY;
	}
	if (const APFRadiator* Radiator = Cast<APFRadiator>(Machine))
	{
		return Radiator->GetFanSpeed() > 1.f ? EProductionStatus::IS_PRODUCING : EProductionStatus::IS_ERROR;
	}
	return Machine->GetProductionIndicatorStatus();
}

void UPFMachineSignalsComponent::StartSounds()
{
	if (bPlaying || !SoundPoint) { return; }
	bPlaying = true;
	for (UAkAudioEvent* Event : Loops)
	{
		int32 PlayingId = 0;
		UAkGameplayStatics::PostAkEventAttached(Event, SoundPoint, NAME_None, 0, FOnAkPostEventCallback(), TArray<FAkExternalSourceInfo>(), PlayingId, true);
		if (PlayingId != 0) { PlayingIds.Add(PlayingId); }
	}
}

void UPFMachineSignalsComponent::StopSounds()
{
	if (!bPlaying) { return; }
	bPlaying = false;
	for (const int32 PlayingId : PlayingIds) { UAkGameplayStatics::StopPlayingId(PlayingId, SoundFadeMs); }
	PlayingIds.Reset();
}

void UPFMachineSignalsComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const AFGBuildableFactory* Machine = Owner.Get();
	if (!Machine) { return; }
	const EProductionStatus Status = ComputeStatus(Machine);
	if (Light && static_cast<int32>(Status) != LastStatus)
	{
		LastStatus = static_cast<int32>(Status);
		Light->OnProductionStatusChanged(Status);
	}
	if (Loops.Num() == 0) { return; }
	const bool bRunning = Status == EProductionStatus::IS_PRODUCING || Status == EProductionStatus::IS_PRODUCING_WITH_CRYSTAL;
	const APlayerController* Player = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!bRunning || !Player || !Player->PlayerCameraManager || !SoundPoint) { StopSounds(); return; }
	const double Distance = FVector::Dist(Player->PlayerCameraManager->GetCameraLocation(), SoundPoint->GetComponentLocation());
	if (Distance < SoundStartDistance) { StartSounds(); }
	else if (Distance > SoundStopDistance) { StopSounds(); }
}

void UPFMachineSignalsComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopSounds();
	Super::EndPlay(EndPlayReason);
}
