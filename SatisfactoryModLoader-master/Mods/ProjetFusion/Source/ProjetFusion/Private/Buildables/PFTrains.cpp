#include "Buildables/PFTrains.h"
#include "Buildables/PFMachineFx.h"
#include "PFBalance.h"
#include "AkAudioEvent.h"
#include "AkGameplayStatics.h"
#include "Buildables/FGBuildableRailroadStation.h"
#include "Buildables/FGBuildableTrainPlatform.h"
#include "Buildables/FGBuildableTrainPlatformCargo.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Curves/CurveFloat.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FGFreightWagon.h"
#include "FGLocomotive.h"
#include "FGLocomotiveMovementComponent.h"
#include "FGRailroadVehicleMovementComponent.h"
#include "FGTrainPlatformConnection.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "Particles/ParticleSystemComponent.h"
#include "Patching/NativeHookManager.h"
#include "UObject/UnrealType.h"

const TCHAR* const FPFTrains::LocomotiveClassPath = TEXT("/ProjetFusion/Buildings/LocomotiveMk2/BP_LocomotiveMk2.BP_LocomotiveMk2_C");

namespace
{
	const TCHAR* const PaintPath = TEXT("/Game/FactoryGame/Buildable/Vehicle/-Shared/Material/MI_Locomotive.MI_Locomotive");
	const TCHAR* const TurbinePath = TEXT("/Game/WwiseAudio/Events/Buildable/Factory/Generator/Generator_Coal/MixDown/Play_B_Generator_Coal_MixDown_TurbineLoop.Play_B_Generator_Coal_MixDown_TurbineLoop");
	const TCHAR* const BodyComponentName = TEXT("Carenage");   // composant posé dans le Blueprint par Outils/pf_trains.py (visible dès l'hologramme)
	constexpr float ArcSpeedKmH = 100.f;
	constexpr float SoundDistance = 6000.f;                    // cm
	constexpr int32 MaxPlatforms = 64;                         // quais suivis de chaque côté pour trouver la gare

	/** Accès aux réglages protégés du mouvement des trains. Jamais instanciée. */
	struct FPFRailAccess : public UFGRailroadVehicleMovementComponent
	{
		static float& MaxVelocity(UFGRailroadVehicleMovementComponent* Move) { return Move->*(&FPFRailAccess::mMaxVelocity); }
		static float& AirBraking(UFGRailroadVehicleMovementComponent* Move) { return Move->*(&FPFRailAccess::mMaxAirBrakingEffort); }
	};
	struct FPFLocoAccess : public UFGLocomotiveMovementComponent
	{
		static FRuntimeFloatCurve& Traction(UFGLocomotiveMovementComponent* Move) { return Move->*(&FPFLocoAccess::mTractiveEffortCurve); }
		static FRuntimeFloatCurve& Braking(UFGLocomotiveMovementComponent* Move) { return Move->*(&FPFLocoAccess::mDynamicBrakingEffortCurve); }
		static FRuntimeFloatCurve& Regeneration(UFGLocomotiveMovementComponent* Move) { return Move->*(&FPFLocoAccess::mRegenerativePowerCurve); }
	};

	/** Même courbe, étirée le long des vitesses et multipliée (la courbe du jeu, partagée, n'est pas touchée). */
	void StretchCurve(FRuntimeFloatCurve& Curve, float SpeedFactor, float ValueFactor)
	{
		const FRichCurve* Source = Curve.GetRichCurveConst();
		if (!Source || Source->GetNumKeys() == 0) { return; }
		FRichCurve Stretched;
		for (const FRichCurveKey& Key : Source->GetConstRefOfKeys())
		{
			const FKeyHandle Handle = Stretched.AddKey(Key.Time * SpeedFactor, Key.Value * ValueFactor);
			FRichCurveKey& Copy = Stretched.GetKey(Handle);
			Copy.InterpMode = Key.InterpMode;
			Copy.TangentMode = Key.TangentMode;
			Copy.ArriveTangent = Key.ArriveTangent * ValueFactor / SpeedFactor;
			Copy.LeaveTangent = Key.LeaveTangent * ValueFactor / SpeedFactor;
		}
		Stretched.PreInfinityExtrap = Source->PreInfinityExtrap;
		Stretched.PostInfinityExtrap = Source->PostInfinityExtrap;
		Curve.EditorCurveData = Stretched;
		Curve.ExternalCurve = nullptr;
	}

	/** Réglages d'une locomotive Mk2 posée ou chargée, avant son BeginPlay. */
	void SetupLocomotive(AFGLocomotive* Locomotive)
	{
		FPFTrains::ApplyPower(Locomotive);
		UFGLocomotiveMovementComponent* Move = Locomotive->GetLocomotiveMovementComponent();
		if (!Move) { return; }
		FPFRailAccess::MaxVelocity(Move) = PFBalance::TrainMk2MaxSpeedKmH;
		FPFRailAccess::AirBraking(Move) *= PFBalance::TrainMk2BrakeFactor;
		StretchCurve(FPFLocoAccess::Traction(Move), PFBalance::TrainMk2SpeedFactor, PFBalance::TrainMk2TractionFactor);
		StretchCurve(FPFLocoAccess::Braking(Move), PFBalance::TrainMk2SpeedFactor, PFBalance::TrainMk2BrakeFactor);
		StretchCurve(FPFLocoAccess::Regeneration(Move), PFBalance::TrainMk2SpeedFactor, 1.f);
	}

	/** Durées de chargement d'un quai : celles du jeu, ou deux fois plus courtes dans une gare Mk2 ; la grue suit. */
	void SetPlatformSpeed(AFGBuildableTrainPlatformCargo* Platform, bool bFast)
	{
		static const TCHAR* const Names[4] = { TEXT("mTimeToCompleteLoad"), TEXT("mTimeToSwapLoadVisibility"), TEXT("mTimeToCompleteUnload"), TEXT("mTimeToSwapUnloadVisibility") };
		const float Factor = bFast ? 1.f / PFBalance::StationMk2LoadSpeed : 1.f;
		const UObject* Defaults = Platform->GetClass()->GetDefaultObject();
		for (const TCHAR* Name : Names)
		{
			if (const FFloatProperty* Prop = FindFProperty<FFloatProperty>(AFGBuildableTrainPlatformCargo::StaticClass(), Name))
			{
				Prop->SetPropertyValue_InContainer(Platform, Prop->GetPropertyValue_InContainer(Defaults) * Factor);
			}
		}
		TInlineComponentArray<USkeletalMeshComponent*> Meshes(Platform);
		for (USkeletalMeshComponent* Mesh : Meshes)
		{
			if (Mesh) { Mesh->GlobalAnimRateScale = bFast ? PFBalance::StationMk2LoadSpeed : 1.f; }
		}
	}
}

/** Pour atteindre les fonctions virtuelles protégées dans les hooks. Jamais instanciées. */
struct FPFLocomotiveHook : public AFGLocomotive
{
	static void Install()
	{
		AFGLocomotive* Sample = GetMutableDefault<AFGLocomotive>();
		SUBSCRIBE_METHOD_VIRTUAL(FPFLocomotiveHook::BeginPlay, Sample,
			[](auto& Scope, AFGLocomotive* Self)
			{
				if (FPFTrains::IsLocomotiveMk2(Self)) { SetupLocomotive(Self); }
			});
		SUBSCRIBE_METHOD_VIRTUAL_AFTER(FPFLocomotiveHook::BeginPlay, Sample,
			[](AFGLocomotive* Self)
			{
				if (!FPFTrains::IsLocomotiveMk2(Self)) { return; }
				if (UFGLocomotiveMovementComponent* Move = Self->GetLocomotiveMovementComponent())
				{
					Move->ComputeConstants();
					UE_LOG(LogProjetFusion, Display, TEXT("[Train Mk2] %s : %.0f km/h, traction %.0f kN, 60 à 250 MW"), *Self->GetName(),
						Move->GetMaxForwardSpeed() * 0.036f, Move->GetMaxTractiveEffort() * 1.e-5f);
				}
				UPFLocomotiveFxComponent::AttachTo(Self);
			});
	}
};

struct FPFWagonHook : public AFGFreightWagon
{
	static void Install()
	{
		AFGFreightWagon* Sample = GetMutableDefault<AFGFreightWagon>();
		SUBSCRIBE_METHOD_VIRTUAL(FPFWagonHook::BeginPlay, Sample,
			[](auto& Scope, AFGFreightWagon* Self)
			{
				if (UFGRailroadVehicleMovementComponent* Move = Self->GetRailroadVehicleMovementComponent())
				{
					float& MaxVelocity = FPFRailAccess::MaxVelocity(Move);
					MaxVelocity = FMath::Max(MaxVelocity, PFBalance::TrainMk2MaxSpeedKmH);
				}
			});
	}
};

struct FPFPlatformHook : public AFGBuildableTrainPlatformCargo
{
	static void Install()
	{
		AFGBuildableTrainPlatformCargo* Sample = GetMutableDefault<AFGBuildableTrainPlatformCargo>();
		// Hôte : le jeu dit quelle gare lance le chargement.
		SUBSCRIBE_METHOD_VIRTUAL(FPFPlatformHook::NotifyTrainDocked, Sample,
			[](auto& Scope, AFGBuildableTrainPlatformCargo* Self, AFGRailroadVehicle* Vehicle, AFGBuildableRailroadStation* Station)
			{
				SetPlatformSpeed(Self, FPFTrains::IsStationMk2(Station));
			});
		// Autres joueurs : seule l'animation de la grue compte, la gare est retrouvée en suivant les quais.
		SUBSCRIBE_METHOD_VIRTUAL(FPFPlatformHook::OnRep_UpdateDockingStatus, Sample,
			[](auto& Scope, AFGBuildableTrainPlatformCargo* Self)
			{
				SetPlatformSpeed(Self, FPFTrains::IsUnderStationMk2(Self));
			});
	}
};

void FPFTrains::InstallHooks()
{
	FPFLocomotiveHook::Install();
	FPFWagonHook::Install();
	FPFPlatformHook::Install();
	UE_LOG(LogProjetFusion, Display, TEXT("Projet Fusion : train Mk2 installé (%.0f km/h)"), PFBalance::TrainMk2MaxSpeedKmH);
}

bool FPFTrains::IsTrainBuilding(const FString& AssetName)
{
	return AssetName == TEXT("GareMk2") || AssetName == TEXT("QuaiFretMk2") || AssetName == TEXT("QuaiFluideMk2");
}

bool FPFTrains::IsStationMk2(const AActor* Actor)
{
	return Actor && Actor->GetClass()->GetName().Contains(TEXT("GareMk2"));
}

bool FPFTrains::IsLocomotiveMk2(const AActor* Actor)
{
	return Actor && Actor->GetClass()->GetName().Contains(TEXT("LocomotiveMk2"));
}

void FPFTrains::ApplyPower(AFGLocomotive* Locomotive)
{
	if (!Locomotive) { return; }
	if (const FStructProperty* Prop = FindFProperty<FStructProperty>(AFGLocomotive::StaticClass(), TEXT("mPowerConsumption")))
	{
		FFloatInterval* Power = Prop->ContainerPtrToValuePtr<FFloatInterval>(Locomotive);
		Power->Min = PFBalance::TrainMk2IdleMW;
		Power->Max = PFBalance::TrainMk2MaxMW;
	}
}

bool FPFTrains::IsUnderStationMk2(const AFGBuildableTrainPlatform* Platform)
{
	if (!Platform) { return false; }
	TInlineComponentArray<UFGTrainPlatformConnection*> Starts(Platform);
	for (UFGTrainPlatformConnection* Start : Starts)
	{
		UFGTrainPlatformConnection* Here = Start;
		for (int32 Step = 0; Here && Step < MaxPlatforms; ++Step)
		{
			UFGTrainPlatformConnection* Next = Here->GetConnectedTo();
			AActor* NextPlatform = Next ? Next->GetOwner() : nullptr;
			if (!NextPlatform || NextPlatform == Platform) { break; }
			if (NextPlatform->IsA<AFGBuildableRailroadStation>())
			{
				if (IsStationMk2(NextPlatform)) { return true; }
				break;
			}
			Here = nullptr;                                    // l'autre bout de ce quai
			TInlineComponentArray<UFGTrainPlatformConnection*> Ends(NextPlatform);
			for (UFGTrainPlatformConnection* End : Ends) { if (End != Next) { Here = End; break; } }
		}
	}
	return false;
}

// ------------------------------------------------------------------ Carénage de la locomotive
UPFLocomotiveFxComponent::UPFLocomotiveFxComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UPFLocomotiveFxComponent::AttachTo(AFGLocomotive* Locomotive)
{
	if (!Locomotive || Locomotive->GetNetMode() == NM_DedicatedServer || !Locomotive->GetWorld() || !Locomotive->GetWorld()->IsGameWorld()) { return; }
	if (Locomotive->FindComponentByClass<UPFLocomotiveFxComponent>()) { return; }
	UPFLocomotiveFxComponent* Fx = NewObject<UPFLocomotiveFxComponent>(Locomotive, TEXT("PFCarenageFx"));
	Fx->Build(Locomotive);
	Fx->RegisterComponent();
}

UStaticMeshComponent* UPFLocomotiveFxComponent::AddPiece(const TCHAR* MeshName, const FString& ComponentName, const FTransform& InMeshSpace)
{
	AFGLocomotive* Locomotive = Owner.Get();
	USkeletalMeshComponent* Mesh = Body.Get();
	if (!Locomotive || !Mesh) { return nullptr; }
	const FString Path = FString::Printf(TEXT("/ProjetFusion/Buildings/LocomotiveMk2/mesh/%s.%s"), MeshName, MeshName);
	UStaticMesh* StaticMesh = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!StaticMesh)
	{
		UE_LOG(LogProjetFusion, Warning, TEXT("[Train Mk2] maillage absent : %s (lancer Outils/pf_trains.py dans l'éditeur)"), *Path);
		return nullptr;
	}
	// Le corps est déjà là s'il vient du Blueprint ; sinon on le crée. Dans les deux cas il suit l'os de la caisse (balancement en marche).
	UStaticMeshComponent* Piece = nullptr;
	TInlineComponentArray<UStaticMeshComponent*> Existing(Locomotive);
	for (UStaticMeshComponent* Candidate : Existing)
	{
		if (Candidate && Candidate->GetName().StartsWith(ComponentName)) { Piece = Candidate; break; }
	}
	const bool bNew = Piece == nullptr;
	if (bNew) { Piece = NewObject<UStaticMeshComponent>(Locomotive, *ComponentName); }
	Piece->SetMobility(EComponentMobility::Movable);
	Piece->SetStaticMesh(StaticMesh);
	Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (Paint) { Piece->SetMaterial(0, Paint); }
	const FName Bone(TEXT("body"));
	const FTransform Relative = InMeshSpace.GetRelativeTransform(BoneInMesh);
	if (bNew)
	{
		Piece->SetupAttachment(Mesh, Bone);
		Piece->SetRelativeTransform(Relative);
		Piece->RegisterComponent();
	}
	else
	{
		Piece->AttachToComponent(Mesh, FAttachmentTransformRules::KeepRelativeTransform, Bone);
		Piece->SetRelativeTransform(Relative);
	}
	Pieces.Add(Piece);
	return Piece;
}

void UPFLocomotiveFxComponent::Build(AFGLocomotive* Locomotive)
{
	Owner = Locomotive;
	Body = Locomotive->GetMesh();
	USkeletalMeshComponent* Mesh = Body.Get();
	if (!Mesh) { return; }
	if (const USkeletalMesh* Asset = Mesh->GetSkeletalMeshAsset())
	{
		if (Asset->GetRefSkeleton().FindBoneIndex(TEXT("body")) != INDEX_NONE) { BoneInMesh = FTransform(Asset->GetComposedRefPoseMatrix(FName(TEXT("body")))); }
	}
	Paint = LoadObject<UMaterialInterface>(nullptr, PaintPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
	TurbineEvent = LoadObject<UAkAudioEvent>(nullptr, TurbinePath, nullptr, LOAD_NoWarn | LOAD_Quiet);

	AddPiece(TEXT("SM_LocomotiveMk2"), BodyComponentName, FTransform::Identity);
	const FPFFxMachineDef* Def = UPFMachineFxComponent::FindDefByName(TEXT("LocomotiveMk2"));
	if (!Def) { return; }
	for (int32 i = 0; i < Def->NumRotors; ++i)
	{
		const FPFFxRotorDef& R = Def->Rotors[i];
		const FTransform Place(FRotationMatrix::MakeFromZ(R.Axis).ToQuat(), R.Location);
		if (UStaticMeshComponent* Rotor = AddPiece(R.Mesh, FString::Printf(TEXT("PFTurbine_%d"), i), Place))
		{
			Rotors.Add(Rotor);
			RotorDegPerSec.Add(R.TurnsPerSecond * 360.f);
		}
	}
	for (int32 i = 0; i < Def->NumEffects; ++i)
	{
		if (UFXSystemComponent* Arc = UPFMachineFxComponent::SpawnEffect(Mesh, Def->Effects[i])) { Arcs.Add(Arc); }
	}
}

void UPFLocomotiveFxComponent::UpdateColors()
{
	USkeletalMeshComponent* Mesh = Body.Get();
	if (!Mesh) { return; }
	const TArray<float> Data = Mesh->GetCustomPrimitiveData().Data;
	if (Data.Num() < 6) { return; }                            // le jeu n'a pas encore posé les couleurs
	// Couleurs voulues : celles de la locomotive, primaire et secondaire échangées. Sans elles : ce que le jeu a posé sur le maillage.
	AFGLocomotive* Locomotive = Owner.Get();
	const TArray<float>* Chosen = Locomotive ? &Locomotive->GetCustomizationData_Native().Data : nullptr;
	const bool bKnown = Chosen && Chosen->Num() >= 6;
	const TArray<float>& Source = bKnown ? *Chosen : Data;
	const TArray<float> Wanted = { Source[3], Source[4], Source[5], Source[0], Source[1], Source[2] };
	bool bOurs = SwappedColors.Num() == 6 && (!bKnown || SwappedColors == Wanted);
	for (int32 i = 0; bOurs && i < 6; ++i) { bOurs = FMath::IsNearlyEqual(Data[i], SwappedColors[i], 1.e-4f); }
	if (bOurs) { return; }
	SwappedColors = Wanted;
	for (int32 i = 0; i < 6; ++i) { Mesh->SetCustomPrimitiveDataFloat(i, SwappedColors[i]); }
	for (UStaticMeshComponent* Piece : Pieces)
	{
		if (!Piece) { continue; }
		for (int32 i = 0; i < Data.Num(); ++i) { Piece->SetCustomPrimitiveDataFloat(i, i < 6 ? SwappedColors[i] : Data[i]); }
	}
}

void UPFLocomotiveFxComponent::SetSound(bool bOn)
{
	if (bOn == (SoundId != 0)) { return; }
	if (!bOn)
	{
		UAkGameplayStatics::StopPlayingId(SoundId, 900);
		SoundId = 0;
		return;
	}
	if (TurbineEvent && Rotors.Num() > 0 && Rotors.Last())
	{
		UAkGameplayStatics::PostAkEventAttached(TurbineEvent, Rotors.Last(), NAME_None, 0, FOnAkPostEventCallback(), TArray<FAkExternalSourceInfo>(), SoundId, true);
	}
}

void UPFLocomotiveFxComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const AFGLocomotive* Locomotive = Owner.Get();
	const UFGLocomotiveMovementComponent* Move = Locomotive ? Locomotive->GetLocomotiveMovementComponent() : nullptr;
	if (!Move) { return; }

	const float SpeedKmH = FMath::Abs(Move->GetForwardSpeed()) * 0.036f;
	const bool bPowered = Locomotive->HasPower();

	SinceColors += DeltaTime;
	if (SinceColors >= 0.25f)
	{
		SinceColors = 0.f;
		UpdateColors();
		const APlayerController* Player = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
		const bool bNear = Player && Player->PlayerCameraManager
			&& FVector::DistSquared(Player->PlayerCameraManager->GetCameraLocation(), Locomotive->GetActorLocation()) < FMath::Square(SoundDistance);
		SetSound(bNear && bPowered && SpeedKmH > 3.f);
	}

	const bool bWantArcs = bPowered && SpeedKmH > (bArcsOn ? ArcSpeedKmH - 10.f : ArcSpeedKmH);
	if (bWantArcs != bArcsOn)
	{
		bArcsOn = bWantArcs;
		for (UFXSystemComponent* Arc : Arcs)
		{
			if (!Arc) { continue; }
			if (bArcsOn) { Arc->Activate(true); }
			else { Arc->Deactivate(); }
		}
	}

	// Turbines : ralenti dès que la locomotive a du courant, plein régime à la vitesse maximale.
	const float Target = bPowered ? 0.12f + 0.88f * FMath::Clamp(SpeedKmH / PFBalance::TrainMk2MaxSpeedKmH, 0.f, 1.f) : 0.f;
	Spin += (Target - Spin) * FMath::Min(1.f, (Target > Spin ? 1.2f : 0.6f) * DeltaTime);
	if (Spin < 0.002f) { return; }
	for (int32 i = 0; i < Rotors.Num(); ++i)
	{
		if (Rotors[i]) { Rotors[i]->AddLocalRotation(FRotator(0.f, RotorDegPerSec[i] * Spin * DeltaTime, 0.f)); }
	}
}

void UPFLocomotiveFxComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SetSound(false);
	Super::EndPlay(EndPlayReason);
}
