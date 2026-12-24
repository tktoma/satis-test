#include "MachineEffects/PFMachineSignals.h"
#include "MachineEffects/PFMachineSounds.h"
#include "Core/PFBalance.h"
#include "Buildables/FGBuildableFactory.h"
#include "Buildables/FGBuildableTrainPlatform.h"
#include "Machines/PFBuildables.h"
#include "Machines/PFDrillModule.h"
#include "Space/PFSpaceBuildables.h"
#include "FGPowerInfoComponent.h"
#include "FGProductionIndicatorInstanceComponent.h"
#include "AkAudioEvent.h"
#include "AkGameplayStatics.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"

#include "PFMachineSignalsTable.inl"

namespace
{
	constexpr float SignalTick = 0.25f;           // secondes entre deux contrôles
	constexpr float SoundStartDistance = 6000.f;  // cm : le son démarre quand le joueur est plus près…
	constexpr float SoundStopDistance = 7500.f;   // … et s'arrête quand il est plus loin
	constexpr int32 SoundFadeMs = 900;
	const TCHAR* const SoundRoot = TEXT("/Game/WwiseAudio/Events/Buildable/Factory/");
	const TCHAR* const LightClassPath = TEXT("/Game/FactoryGame/Buildable/Factory/-Shared/ProductionIndicator/BP_ProductionIndicatorInstanced.BP_ProductionIndicatorInstanced_C");

	// Gyrophare du piège : même place que dans piege_magnetique.py.
	const FVector BeaconLocation(300.0, 290.0, 559.0);
	const FLinearColor BeaconColor(1.f, 0.02f, 0.01f);
	constexpr float BeaconTurnsPerSecond = 1.1f;
	constexpr float AlarmSeconds = 12.f;          // l'alarme sonne ce temps-là, le gyrophare tourne jusqu'au retour du courant
	const TCHAR* const AlarmPath = TEXT("/Game/WwiseAudio/Events/Buildable/Factory/Fracker/Play_FrackerSmasher_Alarm.Play_FrackerSmasher_Alarm");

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

	if (Machine->IsA<APFMagneticTrap>()) { BuildBeacon(Machine); }

	// Antenne d'état du jeu. Foreuse et extracteur laser héritent de celle de la foreuse Mk3 / de l'extracteur, placée pour le modèle
	// du jeu : elle est remplacée par la nôtre, à sa place sur notre modèle.
	if (Def.bHasLight)
	{
		UClass* LightClass = LoadClass<UFGProductionIndicatorInstanceComponent>(nullptr, LightClassPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (LightClass)
		{
			TInlineComponentArray<UFGProductionIndicatorInstanceComponent*> Inherited(Machine);
			for (UFGProductionIndicatorInstanceComponent* Old : Inherited) { if (Old) { Old->DestroyComponent(); } }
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

	// Sons du mod importés (PFMachineSounds, 23/12) : ils remplacent les boucles du jeu et l'alarme.
	const bool bOwnSounds = FPFSoundBank::HasSounds(Def.Name);
	if (bOwnSounds) { AlarmEvent = nullptr; }
	for (const TCHAR* Name : Def.Loops)
	{
		if (!Name || bOwnSounds) { continue; }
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

void UPFMachineSignalsComponent::BuildBeacon(AFGBuildableFactory* Machine)
{
	Beacon = NewObject<USceneComponent>(Machine, TEXT("PFGyrophare"));
	Beacon->SetMobility(EComponentMobility::Movable);
	Beacon->SetupAttachment(Machine->GetRootComponent());
	Beacon->SetRelativeLocation(BeaconLocation);
	Beacon->RegisterComponent();
	UMaterialInterface* Glow = LoadObject<UMaterialInterface>(nullptr, PFBalance::CableEffectMaterialPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
	static const TCHAR* const Meshes[2] = { TEXT("SM_PiegeMagnetique_Gyrophare"), TEXT("SM_PiegeMagnetique_Faisceau") };
	for (int32 Index = 0; Index < 2; ++Index)
	{
		const FString Path = FString::Printf(TEXT("/ProjetFusion/Buildings/PiegeMagnetique/mesh/%s.%s"), Meshes[Index], Meshes[Index]);
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Mesh || !Glow)
		{
			UE_LOG(LogProjetFusion, Warning, TEXT("[Voyants] gyrophare du piège incomplet : %s (lancer Outils/pf_machines.py dans l'éditeur)"), *Path);
			continue;
		}
		UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(Machine, *FString::Printf(TEXT("PFGyrophare_%d"), Index));
		Comp->SetMobility(EComponentMobility::Movable);
		Comp->SetStaticMesh(Mesh);
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetCastShadow(false);
		Comp->SetupAttachment(Beacon);
		Comp->RegisterComponent();
		UMaterialInstanceDynamic* Mat = UMaterialInstanceDynamic::Create(Glow, Comp);
		Mat->SetVectorParameterValue(TEXT("Couleur"), BeaconColor);
		Mat->SetScalarParameterValue(TEXT("Intensite"), Index == 0 ? 3.f : 0.22f);
		for (int32 Slot = 0; Slot < Comp->GetNumMaterials(); ++Slot) { Comp->SetMaterial(Slot, Mat); }
		BeaconMaterials.Add(Mat);
	}
	BeaconLight = NewObject<USpotLightComponent>(Machine, TEXT("PFGyrophareLumiere"));
	BeaconLight->SetMobility(EComponentMobility::Movable);
	BeaconLight->SetupAttachment(Beacon);
	BeaconLight->SetRelativeRotation(FRotator(-12.f, 0.f, 0.f));
	BeaconLight->IntensityUnits = ELightUnits::Candelas;
	BeaconLight->Intensity = 1500.f;
	BeaconLight->LightColor = FColor(255, 24, 12);
	BeaconLight->AttenuationRadius = 2200.f;
	BeaconLight->InnerConeAngle = 10.f;
	BeaconLight->OuterConeAngle = 26.f;
	BeaconLight->CastShadows = false;
	BeaconLight->RegisterComponent();
	Beacon->SetVisibility(false, true);
	AlarmEvent = LoadObject<UAkAudioEvent>(nullptr, AlarmPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
}

void UPFMachineSignalsComponent::StopAlarm()
{
	if (AlarmId != 0) { UAkGameplayStatics::StopPlayingId(AlarmId, SoundFadeMs); }
	AlarmId = 0;
}

void UPFMachineSignalsComponent::TickBeacon(float DeltaTime)
{
	const APFMagneticTrap* Trap = Cast<APFMagneticTrap>(Owner.Get());
	if (!Beacon || !Trap) { return; }
	const bool bPowered = Trap->IsTrapPowered();
	bHadPower |= bPowered;
	// Un piège qui n'a jamais eu de courant (pas encore câblé) ne sonne pas.
	if (bPowered || !bHadPower)
	{
		if (BeaconSeconds >= 0.f)
		{
			BeaconSeconds = -1.f;
			Beacon->SetVisibility(false, true);
			StopAlarm();
			SetComponentTickInterval(SignalTick);
		}
		return;
	}
	if (BeaconSeconds < 0.f)
	{
		BeaconSeconds = 0.f;
		Beacon->SetVisibility(true, true);
		SetComponentTickInterval(0.f);                 // rotation fluide : à chaque image pendant la coupure
		if (AlarmEvent)
		{
			UAkGameplayStatics::PostAkEventAttached(AlarmEvent, Beacon, NAME_None, 0, FOnAkPostEventCallback(), TArray<FAkExternalSourceInfo>(), AlarmId, true);
		}
	}
	else
	{
		BeaconSeconds += DeltaTime;
	}
	if (BeaconSeconds > AlarmSeconds) { StopAlarm(); }
	BeaconAngle = FMath::Fmod(BeaconAngle + BeaconTurnsPerSecond * 360.f * DeltaTime, 360.f);
	Beacon->SetRelativeRotation(FRotator(0.f, BeaconAngle, 0.f));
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
	if (Machine->IsA<AFGBuildableTrainPlatform>())             // gare et quais Mk2 : leurs volants tournent dès qu'il y a du courant
	{
		return Machine->HasPower() ? EProductionStatus::IS_PRODUCING : EProductionStatus::IS_ERROR;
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
	TickBeacon(DeltaTime);
	SinceCheck += DeltaTime;
	if (SinceCheck < 0.9f * SignalTick) { return; }
	SinceCheck = 0.f;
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
	StopAlarm();
	Super::EndPlay(EndPlayReason);
}
