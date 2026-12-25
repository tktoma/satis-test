#include "Vehicles/PFVehicleTurbo.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/PFBalance.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "MachineEffects/PFMachineSounds.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Vehicles/PFVehicleDrive.h"
#include "WheeledVehicles/FGWheeledVehicle.h"

namespace PFEquip
{
	// PFEquipment.cpp
	UStaticMesh* Mesh(const FString& Name);
	UMaterialInterface* Material(const TCHAR* Name);
	UStaticMeshComponent* AddMesh(AActor* Owner, USceneComponent* Parent, FName Socket, UStaticMesh* InMesh, const FTransform& Relative);
}

namespace PFTurbo
{
	const TCHAR* const SoundSet = TEXT("HoverMk2");
	constexpr int32 SndTurbines = 1, SndStop = 3, SndBoost = 4;
	constexpr float Nozzle = 32.3f;          // cm : bout de la tuyère derrière le centre du modèle, à la taille 1
	constexpr float Axis = 14.6f;            // cm : hauteur de l'axe de la nacelle, le modèle étant posé sur z = 0
	constexpr float WideAngle = 12.f;        // degrés de champ de vision en plus
	constexpr float Brightness = 900.f;      // candelas à la taille 1

	/** Place des nacelles, relevée sur les modèles du jeu : axe de la nacelle (x, ± y, z) et taille. */
	struct FPlace { const TCHAR* Vehicle; FVector At; float Size; };
	const FPlace Places[] = {
		{ TEXT("Explorer"), FVector(-237.0, 36.0, 132.0), 1.f },         // derrière le châssis tubulaire, sous le coffre
		{ TEXT("Truck"), FVector(-505.0, 112.0, 223.0), 1.6f },          // au bout du châssis, sous le conteneur
		{ TEXT("Tractor"), FVector(-186.0, 48.0, 201.0), 0.9f },         // sur la paroi arrière
		{ TEXT("Golfcart"), FVector(-54.0, 17.0, 48.0), 0.42f } };
}

UPFVehicleTurboFx::UPFVehicleTurboFx()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

bool UPFVehicleTurboFx::Build()
{
	const AFGWheeledVehicle* Vehicle = Cast<AFGWheeledVehicle>(GetOwner());
	USkeletalMeshComponent* Chassis = Vehicle ? Vehicle->GetMesh() : nullptr;
	UStaticMesh* PodMesh = PFEquip::Mesh(TEXT("SM_TurboVehicule"));
	if (!Chassis || !PodMesh)
	{
		UE_LOG(LogProjetFusion, Warning, TEXT("[Véhicule] propulseurs pas posés : %s"), PodMesh ? TEXT("pas de modèle de véhicule") : TEXT("SM_TurboVehicule absent, relancer Outils/pf_equipements.py"));
		return false;
	}
	bool bKnown = false;
	for (const PFTurbo::FPlace& Place : PFTurbo::Places)
	{
		if (!Vehicle->GetClass()->GetName().Contains(Place.Vehicle)) { continue; }
		Mount = Place.At;
		Size = Place.Size;
		bKnown = true;
		break;
	}
	if (!bKnown && Chassis->GetSkeletalMeshAsset())
	{
		// Véhicule inconnu : à l'arrière de sa boîte, au tiers de sa hauteur.
		const FBox Box = Chassis->GetSkeletalMeshAsset()->GetBounds().GetBox();
		const FVector Extent = Box.GetSize();
		Size = FMath::Clamp((float)Extent.Z / 250.f, 0.4f, 1.8f);
		Mount = FVector(Box.Min.X - 15.0 * Size, FMath::Max(Extent.Y * 0.2, 18.0 * Size), Box.Min.Z + Extent.Z * 0.35);
	}

	AActor* Owner = GetOwner();
	UStaticMesh* JetMesh = PFEquip::Mesh(TEXT("SM_PF_Jet"));
	UStaticMesh* RingMesh = PFEquip::Mesh(TEXT("SM_PF_Sphere"));
	if (UMaterialInterface* Flame = PFEquip::Material(TEXT("M_PFJetHover")))
	{
		JetMaterial = UMaterialInstanceDynamic::Create(Flame, this);
		JetMaterial->SetVectorParameterValue(TEXT("Couleur"), FLinearColor(0.10f, 0.30f, 1.f));
	}
	if (UMaterialInterface* Shock = PFEquip::Material(TEXT("M_PFOndeNeutron"))) { RingMaterial = UMaterialInstanceDynamic::Create(Shock, this); }
	const FQuat Backward(FVector::RightVector, UE_HALF_PI);          // le jet du modèle descend (-Z) : couché vers l'arrière (-X)
	for (const double Side : { -1.0, 1.0 })
	{
		const FVector At(Mount.X, Mount.Y * Side, Mount.Z);
		const FVector Exit = At - FVector(PFTurbo::Nozzle * Size, 0.0, 0.0);
		UStaticMeshComponent* Pod = PFEquip::AddMesh(Owner, Chassis, NAME_None, PodMesh, FTransform(FQuat::Identity, At - FVector(0.0, 0.0, PFTurbo::Axis * Size), FVector(Size)));
		if (!Pod) { continue; }
		if (!Glow && Pod->GetMaterial(0)) { Glow = UMaterialInstanceDynamic::Create(Pod->GetMaterial(0), this); }
		if (Glow) { for (int32 i = 0; i < Pod->GetNumMaterials(); ++i) { Pod->SetMaterial(i, Glow); } }
		Pods.Add(Pod);
		if (UStaticMeshComponent* Jet = PFEquip::AddMesh(Owner, Chassis, NAME_None, JetMesh, FTransform(Backward, Exit + FVector(6.0 * Size, 0.0, 0.0), FVector(0.01))))
		{
			if (JetMaterial) { Jet->SetMaterial(0, JetMaterial); }
			Jet->SetCastShadow(false);
			Jet->SetHiddenInGame(true);
			Jets.Add(Jet);
		}
		for (int32 i = 0; i < RingsPerPod; ++i)
		{
			UStaticMeshComponent* Ring = RingMaterial ? PFEquip::AddMesh(Owner, Chassis, NAME_None, RingMesh, FTransform(FQuat::Identity, Exit, FVector(0.01))) : nullptr;
			if (!Ring) { continue; }
			Ring->SetMaterial(0, RingMaterial);
			Ring->SetCastShadow(false);
			Ring->SetHiddenInGame(true);
			Rings.Add(Ring);
		}
	}
	Light = NewObject<UPointLightComponent>(Owner);
	Light->SetMobility(EComponentMobility::Movable);
	Light->SetupAttachment(Chassis);
	Light->SetRelativeLocation(FVector(Mount.X - 90.0 * Size, 0.0, Mount.Z));
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetAttenuationRadius(900.f * Size);
	Light->SetLightColor(FLinearColor(0.25f, 0.6f, 1.f));
	Light->SetCastShadows(false);
	Light->SetIntensity(0.f);
	Light->SetVisibility(false);
	Light->RegisterComponent();
	return Pods.Num() > 0;
}

void UPFVehicleTurboFx::SetTurbo(bool bOn, bool bDriver)
{
	bDriving = bDriver;
	if (bOn != bTurbo)
	{
		bTurbo = bOn;
		const AActor* Owner = GetOwner();
		if (Owner && bBuilt) { FPFSoundBank::PlayAt(GetWorld(), PFTurbo::SoundSet, bOn ? PFTurbo::SndBoost : PFTurbo::SndStop, Owner->GetActorLocation(), bOn ? 1.3f : 0.8f, bOn ? 0.85f : 1.f); }
	}
	if (bOn) { SetComponentTickInterval(0.f); }
}

void UPFVehicleTurboFx::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Voice) { FPFSoundBank::Release(Voice, 0.f); Voice = nullptr; }
	Super::EndPlay(Reason);
}

/** Champ de vision du conducteur, élargi pendant la poussée puis rendu exactement comme il était. */
void UPFVehicleTurboFx::UpdateCamera(float DeltaTime)
{
	const bool bWanted = bTurbo && bDriving;
	if (BaseFov <= 0.f)
	{
		if (!bWanted) { return; }
		TInlineComponentArray<UCameraComponent*> Cameras(GetOwner());
		Camera = Cameras.Num() > 0 ? Cameras[0] : nullptr;
		if (!Camera.IsValid()) { return; }
		BaseFov = Camera->FieldOfView;
	}
	UCameraComponent* View = Camera.Get();
	if (!View) { BaseFov = 0.f; return; }
	const float Target = bWanted ? FMath::Min(BaseFov + PFTurbo::WideAngle, 150.f) : BaseFov;
	const float Now = FMath::FInterpTo(View->FieldOfView, Target, DeltaTime, bWanted ? 6.f : 3.5f);
	if (!bWanted && FMath::Abs(Now - BaseFov) < 0.1f)
	{
		View->SetFieldOfView(BaseFov);
		BaseFov = 0.f;
		return;
	}
	View->SetFieldOfView(Now);
}

void UPFVehicleTurboFx::UpdateSound()
{
	if (Voice && !Voice->IsPlaying()) { FPFSoundBank::Release(Voice, 0.f); Voice = nullptr; }
	if (Power <= 0.05f)
	{
		if (Voice) { FPFSoundBank::Release(Voice, 0.25f); Voice = nullptr; }
		return;
	}
	const FVector At = GetOwner()->GetActorLocation();
	if (!Voice && FPFSoundBank::HasSounds(PFTurbo::SoundSet)) { Voice = FPFSoundBank::PlayAt(GetWorld(), PFTurbo::SoundSet, PFTurbo::SndTurbines, At, 0.05f); }
	if (!Voice) { return; }
	Voice->SetWorldLocation(At);
	Voice->SetVolumeMultiplier(FMath::Max(1.1f * Power * FPFSoundBank::GetVolume(), 0.001f));
	Voice->SetPitchMultiplier(1.f + 0.5f * Power);
}

void UPFVehicleTurboFx::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const AFGWheeledVehicle* Vehicle = Cast<AFGWheeledVehicle>(GetOwner());
	if (!Vehicle || bFailed) { SetComponentTickEnabled(false); return; }
	bPhotonic = PFVehicle::IsPhotonic(Vehicle);
	if (!bBuilt)
	{
		if (!bPhotonic) { return; }
		bBuilt = Build();
		bFailed = !bBuilt;
		if (bFailed) { return; }
	}

	Power = FMath::FInterpConstantTo(Power, bTurbo ? 1.f : 0.f, DeltaTime, bTurbo ? 7.f : 3.5f);
	UpdateCamera(DeltaTime);
	UpdateSound();
	const bool bOn = Power > 0.01f;
	// Au repos, quatre vérifications par seconde suffisent.
	SetComponentTickInterval(bOn || bTurbo || BaseFov > 0.f ? 0.f : 0.25f);

	const USkeletalMeshComponent* Chassis = Vehicle->GetMesh();
	const bool bSeen = (bPhotonic || bOn) && Chassis && Chassis->IsVisible();
	for (UStaticMeshComponent* Pod : Pods) { if (Pod && Pod->GetVisibleFlag() != bSeen) { Pod->SetVisibility(bSeen); } }
	if (Glow) { Glow->SetScalarParameterValue(TEXT("Lumiere"), FMath::Lerp(3.f, 14.f, Power)); }

	const float Flicker = 0.92f + 0.08f * FMath::Sin(GetWorld()->GetTimeSeconds() * 61.f);
	for (UStaticMeshComponent* Jet : Jets)
	{
		if (!Jet) { continue; }
		if (Jet->bHiddenInGame == bOn) { Jet->SetHiddenInGame(!bOn); }
		if (bOn) { Jet->SetRelativeScale3D(FVector(1.15 * Size, 1.15 * Size, Size * Power * Flicker * 2.4)); }      // SM_PF_Jet : 10 cm de rayon, 1 m de long
	}
	if (JetMaterial && bOn) { JetMaterial->SetScalarParameterValue(TEXT("Intensite"), 2.6f * Power); }

	// Anneaux de choc : partent des tuyères, s'élargissent et se perdent derrière.
	Phase = FMath::Frac(Phase + DeltaTime * 2.4f);
	const double Exit = Mount.X - PFTurbo::Nozzle * Size;
	for (int32 i = 0; i < Rings.Num(); ++i)
	{
		UStaticMeshComponent* Ring = Rings[i];
		if (!Ring) { continue; }
		const float Age = FMath::Frac(Phase + (float)(i % RingsPerPod) / RingsPerPod);
		const bool bShown = bOn && Age < 0.92f;
		if (Ring->bHiddenInGame == bShown) { Ring->SetHiddenInGame(!bShown); }
		if (!bShown) { continue; }
		const FVector At = Ring->GetRelativeLocation();
		const double Wide = Size * Power * FMath::Lerp(0.13, 0.42, FMath::Sqrt((double)Age));              // SM_PF_Sphere : 1 m de rayon
		Ring->SetRelativeLocation(FVector(Exit - (20.0 + 260.0 * Age) * Size, At.Y, At.Z));
		Ring->SetRelativeScale3D(FVector(0.05 * Size * (1.0 - Age), Wide * (1.0 - 0.3 * Age), Wide * (1.0 - 0.3 * Age)));
	}
	if (RingMaterial && bOn) { RingMaterial->SetScalarParameterValue(TEXT("Intensite"), 0.9f * Power); }
	if (Light)
	{
		if (Light->GetVisibleFlag() != bOn) { Light->SetVisibility(bOn); }
		if (bOn) { Light->SetIntensity(PFTurbo::Brightness * Size * Power * Flicker); }
	}
}
