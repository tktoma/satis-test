#include "World/PFGasLeak.h"
#include "Core/PFBalance.h"
#include "MachineEffects/PFMachineSounds.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Content/PFContentBase.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FGCharacterPlayer.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

// Outils partagés avec les équipements (PFEquipment.cpp).
namespace PFEquip
{
	UStaticMesh* Mesh(const FString& Name);
	UMaterialInterface* Material(const TCHAR* Name);
	UNiagaraSystem* Effect(const TCHAR* Path);
	UStaticMeshComponent* AddMesh(AActor* Owner, USceneComponent* Parent, FName Socket, UStaticMesh* InMesh, const FTransform& Relative);
}

namespace PFLeak
{
	const TCHAR* const SoundSet = TEXT("FuiteGaz");
	// Sons (Modeles3D/Sons/equipements_jeu.py) : 1 sifflement (boucle), 2 grondement, 3 jet, 4 plaques qui retombent.
	constexpr int32 SndHiss = 1, SndRumble = 2, SndJet = 3, SndDrop = 4;
	constexpr float SeeDistance = 16000.f;
	constexpr int32 NumPlates = 5;
}

APFGasLeak::APFGasLeak()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.f;
	bReplicates = true;
	SetNetCullDistanceSquared(FMath::Square(20000.f));
	Origin = CreateDefaultSubobject<USceneComponent>(TEXT("Origin"));
	RootComponent = Origin;
}

void APFGasLeak::BeginPlay()
{
	Super::BeginPlay();
	// Chaque fuite a son rythme, tiré de sa place (la même pour l'hôte et les invités).
	const FVector Here = GetActorLocation();
	FRandomStream Random(FMath::RoundToInt32(Here.X * 0.01) * 7919 + FMath::RoundToInt32(Here.Y * 0.01));
	Period = Random.FRandRange(13.f, 24.f);
	Offset = Random.FRandRange(0.f, Period);
}

void APFGasLeak::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Hiss) { FPFSoundBank::Release(Hiss, 0.2f); Hiss = nullptr; }
	Super::EndPlay(Reason);
}

APFGasLeak::EStage APFGasLeak::GetStage(float& OutProgress) const
{
	const AGameStateBase* State = GetWorld()->GetGameState();
	const float Now = State ? static_cast<float>(FMath::Fmod(State->GetServerWorldTimeSeconds() + Offset, static_cast<double>(Period))) : 0.f;
	const float Calm = Period - PFBalance::LeakRumbleSeconds - PFBalance::LeakJetSeconds;
	if (Now < Calm) { OutProgress = Now / Calm; return EStage::Calm; }
	if (Now < Calm + PFBalance::LeakRumbleSeconds) { OutProgress = (Now - Calm) / PFBalance::LeakRumbleSeconds; return EStage::Rumble; }
	OutProgress = (Now - Calm - PFBalance::LeakRumbleSeconds) / PFBalance::LeakJetSeconds;
	return EStage::Jet;
}

void APFGasLeak::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	float Progress = 0.f;
	const EStage Stage = GetStage(Progress);
	if (HasAuthority() && Stage == EStage::Jet) { Hurt(DeltaSeconds); }
	if (GetNetMode() == NM_DedicatedServer) { return; }

	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	const float Distance = Player && Player->PlayerCameraManager ? static_cast<float>(FVector::Dist(Player->PlayerCameraManager->GetCameraLocation(), GetActorLocation())) : 1.e9f;
	if (Distance > PFLeak::SeeDistance)
	{
		if (Hiss) { FPFSoundBank::Release(Hiss, 0.2f); Hiss = nullptr; }
		Last = Stage;
		return;
	}
	if (!bBuilt) { bBuilt = true; BuildVisual(); }
	Show(Stage, Progress, DeltaSeconds);
}

void APFGasLeak::Hurt(float DeltaSeconds)
{
	HurtTimer -= DeltaSeconds;
	if (HurtTimer > 0.f) { return; }
	HurtTimer = 0.25f;
	static TSubclassOf<UDamageType> GasDamage = nullptr;
	if (!GasDamage)
	{
		GasDamage = LoadClass<UDamageType>(nullptr, TEXT("/Game/FactoryGame/-Shared/Blueprint/DamageTypes/BP_PointDamageType_Gas.BP_PointDamageType_Gas_C"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!GasDamage) { GasDamage = UDamageType::StaticClass(); }
		PFKeepAlive(GasDamage.Get());
	}
	const FVector Here = GetActorLocation();
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* Controller = It->Get();
		AFGCharacterPlayer* Player = Controller ? Cast<AFGCharacterPlayer>(Controller->GetPawn()) : nullptr;      // en véhicule : protégé, comme pour le gaz du marais
		if (!Player || !Player->IsAliveAndWell()) { continue; }
		const FVector To = Player->GetActorLocation() - Here;
		if (To.SizeSquared2D() > FMath::Square(PFBalance::LeakRadius) || To.Z < -200.0 || To.Z > PFBalance::LeakHeight) { continue; }
		UGameplayStatics::ApplyDamage(Player, PFBalance::LeakDamage, Controller, this, GasDamage);
	}
}

void APFGasLeak::BuildVisual()
{
	Crust = PFEquip::AddMesh(this, RootComponent, NAME_None, PFEquip::Mesh(TEXT("SM_FuiteGaz_Base")), FTransform::Identity);
	for (int32 i = 0; i < PFLeak::NumPlates; ++i)
	{
		if (UStaticMeshComponent* Plate = PFEquip::AddMesh(this, RootComponent, NAME_None, PFEquip::Mesh(TEXT("SM_FuiteGaz_Plaque")), FTransform(FRotator(0.f, 360.f / PFLeak::NumPlates * i, 0.f)))) { Plates.Add(Plate); }
	}
	if (Crust) { Crust->SetCullDistance(PFLeak::SeeDistance); }
	Geyser = PFEquip::AddMesh(this, RootComponent, NAME_None, PFEquip::Mesh(TEXT("SM_PF_Geyser")), FTransform::Identity);
	if (Geyser)
	{
		Geyser->SetCastShadow(false);
		Geyser->SetVisibility(false);
		if (UMaterialInterface* Base = PFEquip::Material(TEXT("M_PFJetGaz")))
		{
			GeyserMaterial = UMaterialInstanceDynamic::Create(Base, this);
			Geyser->SetMaterial(0, GeyserMaterial);
		}
	}
	Light = NewObject<UPointLightComponent>(this);
	Light->SetMobility(EComponentMobility::Movable);
	Light->SetupAttachment(RootComponent);
	Light->SetRelativeLocation(FVector(0.0, 0.0, 60.0));
	Light->SetCastShadows(false);
	Light->bUseInverseSquaredFalloff = false;
	Light->SetAttenuationRadius(700.f);
	Light->SetLightColor(FLinearColor(0.75f, 1.f, 0.25f));
	Light->SetIntensity(0.f);
	Light->RegisterComponent();
	// Nappe de gaz au sol des piliers du jeu : elle marque l'endroit même au calme.
	if (UNiagaraSystem* Ground = PFEquip::Effect(TEXT("/Game/FactoryGame/VFX/World/GasPillar/NS_GroundGas_01.NS_GroundGas_01")))
	{
		UNiagaraFunctionLibrary::SpawnSystemAttached(Ground, RootComponent, NAME_None, FVector::ZeroVector, FRotator::ZeroRotator, FVector(0.8), EAttachLocation::KeepRelativeOffset, false, ENCPoolMethod::None, true, true);
	}
	if (UNiagaraSystem* Cloud = PFEquip::Effect(TEXT("/Game/FactoryGame/VFX/World/GasPillar/NS_GasPuff_01.NS_GasPuff_01")))
	{
		Puff = UNiagaraFunctionLibrary::SpawnSystemAttached(Cloud, RootComponent, NAME_None, FVector(0.0, 0.0, 40.0), FRotator::ZeroRotator, FVector(1.2), EAttachLocation::KeepRelativeOffset, false, ENCPoolMethod::None, false, true);
	}
}

void APFGasLeak::Show(EStage Stage, float Progress, float DeltaSeconds)
{
	Time += DeltaSeconds;
	const FVector Here = GetActorLocation();
	if (Stage != Last)
	{
		if (Stage == EStage::Rumble) { FPFSoundBank::PlayAt(GetWorld(), PFLeak::SoundSet, PFLeak::SndRumble, Here, 1.f, FMath::FRandRange(0.94f, 1.06f)); }
		else if (Stage == EStage::Jet) { FPFSoundBank::PlayAt(GetWorld(), PFLeak::SoundSet, PFLeak::SndJet, Here, 1.f, FMath::FRandRange(0.94f, 1.06f)); PuffTimer = 0.f; }
		else { FPFSoundBank::PlayAt(GetWorld(), PFLeak::SoundSet, PFLeak::SndDrop, Here, 1.f, FMath::FRandRange(0.92f, 1.08f)); }
		Last = Stage;
	}
	if (Hiss && !Hiss->IsPlaying()) { FPFSoundBank::Release(Hiss, 0.f); Hiss = nullptr; }
	if (!Hiss) { Hiss = FPFSoundBank::PlayAt(GetWorld(), PFLeak::SoundSet, PFLeak::SndHiss, Here, 0.8f, 1.f, FMath::FRandRange(0.f, 3.f)); }
	if (Hiss) { Hiss->SetVolumeMultiplier(FMath::Max(0.001f, (Stage == EStage::Calm ? 0.8f : 0.4f) * FPFSoundBank::GetVolume())); }

	// Plaques : petites respirations au calme, tremblement avant le jet, soulevées pendant.
	const float WantLift = Stage == EStage::Jet ? 1.f : (Stage == EStage::Rumble ? 0.10f + 0.25f * Progress : 0.04f + 0.04f * FMath::Sin(Time * 1.3f));
	Lift = FMath::FInterpTo(Lift, WantLift, DeltaSeconds, Stage == EStage::Jet ? 14.f : 5.f);
	const float Shiver = Stage == EStage::Rumble ? Progress : (Stage == EStage::Jet ? 0.7f : 0.f);
	const FVector Hinge(88.0, 0.0, 14.0);      // bord extérieur de la plaque (nobelisques.py)
	for (int32 i = 0; i < Plates.Num(); ++i)
	{
		if (!Plates[i]) { continue; }
		const float Tilt = 58.f * Lift * (1.f + 0.18f * FMath::Sin(i * 2.4f)) + 3.5f * Shiver * FMath::Sin(Time * 43.f + i * 1.9f);
		const FQuat Turn(FVector::RightVector, FMath::DegreesToRadians(Tilt));
		const FTransform Local(Turn, Hinge - Turn.RotateVector(Hinge));
		Plates[i]->SetRelativeTransform(Local * FTransform(FRotator(0.f, 360.f / PFLeak::NumPlates * i, 0.f)));
	}

	Force = FMath::FInterpTo(Force, Stage == EStage::Jet ? 1.f - 0.35f * Progress : 0.f, DeltaSeconds, Stage == EStage::Jet ? 9.f : 3.f);
	if (Geyser)
	{
		const bool bShow = Force > 0.02f;
		if (Geyser->GetVisibleFlag() != bShow) { Geyser->SetVisibility(bShow); }
		if (bShow)
		{
			Geyser->SetRelativeScale3D(FVector(0.55f + 0.45f * Force, 0.55f + 0.45f * Force, FMath::Max(0.05f, Force * (1.f + 0.05f * FMath::Sin(Time * 17.f)))));
			if (GeyserMaterial) { GeyserMaterial->SetScalarParameterValue(TEXT("Intensite"), 0.9f * Force); }
		}
	}
	if (Light) { Light->SetIntensity(1.2f + 0.5f * FMath::Sin(Time * 2.1f) + 5.f * (Stage == EStage::Rumble ? Progress * (0.6f + 0.4f * FMath::Sin(Time * 31.f)) : 0.f) + 14.f * Force); }
	if (Puff && Stage == EStage::Jet)
	{
		PuffTimer -= DeltaSeconds;
		if (PuffTimer <= 0.f) { PuffTimer = 1.4f; Puff->Activate(true); }
	}
}
