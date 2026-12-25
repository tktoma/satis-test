#include "Trains/PFWagonMk2.h"
#include "MachineEffects/PFMachineSounds.h"
#include "Core/PFBalance.h"
#include "Trains/PFFluidTanks.h"
#include "Buildables/FGBuildableTrainPlatformCargo.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FGBuildableSubsystem.h"
#include "FGFreightWagon.h"
#include "FGInventoryComponent.h"
#include "FGTrain.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"

#include "Misc/Paths.h"
#include "UObject/UnrealType.h"

#include "PFWagonMk2Table.inl"

namespace PFWagon
{
	const TCHAR* const PaintPath = TEXT("/Game/FactoryGame/Buildable/Vehicle/-Shared/Material/MI_Locomotive.MI_Locomotive");
	const TCHAR* const Folder = TEXT("WagonMk2/mesh/");
	const TCHAR* const SoundSet = TEXT("WagonMk2");
	constexpr float DrawDistance = 50000.f;     // comme le maillage du jeu ; au-delà, le modèle d'une seule pièce
	constexpr float AnimDistance = 25000.f;
	constexpr float FlapMaxAngle = 52.f;
	constexpr float GripOpenAngle = 62.f;
	// Sons (Modeles3D/Sons/equipements_jeu.py), numéros de la table.
	constexpr int32 SndRoll = 1, SndGripClose = 2, SndGripOpen = 3, SndFlapsOpen = 4, SndFlapsClose = 5, SndLand = 6, SndPass = 7;

	FTransform RefPose(const USkeletalMesh* Asset, FName Bone)
	{
		return Asset && Asset->GetRefSkeleton().FindBoneIndex(Bone) != INDEX_NONE ? FTransform(Asset->GetComposedRefPoseMatrix(Bone)) : FTransform::Identity;
	}

	float Ease(float X) { X = FMath::Clamp(X, 0.f, 1.f); return X * X * (3.f - 2.f * X); }
}

UPFWagonFxComponent::UPFWagonFxComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UPFWagonFxComponent::AttachTo(AFGFreightWagon* Wagon)
{
	if (!Wagon || Wagon->GetNetMode() == NM_DedicatedServer || !Wagon->GetWorld() || !Wagon->GetWorld()->IsGameWorld()) { return; }
	if (Wagon->FindComponentByClass<UPFWagonFxComponent>()) { return; }
	UPFWagonFxComponent* Fx = NewObject<UPFWagonFxComponent>(Wagon, TEXT("PFWagonMk2"));
	Fx->Build(Wagon);
	Fx->RegisterComponent();
	if (USkeletalMeshComponent* Mesh = Fx->Body.Get()) { Fx->AddTickPrerequisiteComponent(Mesh); }
}

void UPFWagonFxComponent::ApplyPaint(UStaticMeshComponent* Piece) const
{
	if (!Paint) { return; }
	const int32 Slot = Piece->GetMaterialIndex(FName(TEXT("MI_Factory_Base_01")));
	Piece->SetMaterial(Slot == INDEX_NONE ? 0 : Slot, Paint);
}

UStaticMeshComponent* UPFWagonFxComponent::AddPiece(const TCHAR* MeshPath, const FString& ComponentName, USceneComponent* Parent, FName Socket, const FTransform& Relative)
{
	const FString Path = FString::Printf(TEXT("/ProjetFusion/Buildings/%s.%s"), MeshPath, *FPaths::GetCleanFilename(MeshPath));
	UStaticMesh* StaticMesh = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!StaticMesh)
	{
		UE_LOG(LogProjetFusion, Warning, TEXT("[Train Mk2] maillage absent : %s (lancer Outils/pf_trains.py dans l'éditeur)"), *Path);
		return nullptr;
	}
	UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(Owner.Get(), *ComponentName);
	Piece->SetMobility(EComponentMobility::Movable);
	Piece->SetStaticMesh(StaticMesh);
	Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Piece->SetGenerateOverlapEvents(false);
	Piece->SetCanEverAffectNavigation(false);
	Piece->bAffectDistanceFieldLighting = false;
	Piece->SetCullDistance(PFWagon::DrawDistance);
	ApplyPaint(Piece);
	Piece->SetupAttachment(Parent, Socket);
	Piece->SetRelativeTransform(Relative);
	Piece->RegisterComponent();
	AllMeshes.Add(Piece);
	return Piece;
}

void UPFWagonFxComponent::Build(AFGFreightWagon* Wagon)
{
	Owner = Wagon;
	Body = Wagon->GetMesh();
	USkeletalMeshComponent* Mesh = Body.Get();
	if (!Mesh) { return; }
	const USkeletalMesh* Asset = Mesh->GetSkeletalMeshAsset();
	const FName BodyBone(TEXT("body"));
	const FTransform BodyRest = PFWagon::RefPose(Asset, BodyBone);
	Paint = LoadObject<UMaterialInterface>(nullptr, PFWagon::PaintPath, nullptr, LOAD_NoWarn | LOAD_Quiet);

	Chassis = NewObject<USceneComponent>(Wagon, TEXT("PFWagonCaisse"));
	Chassis->SetMobility(EComponentMobility::Movable);
	Chassis->SetupAttachment(Mesh, BodyBone);
	Chassis->SetRelativeTransform(BodyRest.Inverse());
	Chassis->RegisterComponent();
	if (!AddPiece(*(FString(PFWagon::Folder) + TEXT("SM_WagonMk2_Caisse")), TEXT("PFWagonCorps"), Chassis, NAME_None, FTransform::Identity)) { return; }   // pas importé : on garde le wagon du jeu

	// Composants du jeu : conteneur (caché, mais il garde sa collision, sa visibilité et sa chute), aperçu du Blueprint, modèle lointain.
	UStaticMesh* Whole = LoadObject<UStaticMesh>(nullptr, TEXT("/ProjetFusion/Buildings/WagonMk2/mesh/SM_WagonMk2.SM_WagonMk2"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	TInlineComponentArray<UStaticMeshComponent*> Existing(Wagon);
	for (UStaticMeshComponent* Candidate : Existing)
	{
		if (!Candidate || AllMeshes.Contains(Candidate)) { continue; }
		const FString Name = Candidate->GetName();
		if (Name.StartsWith(TEXT("Carenage"))) { Candidate->SetVisibility(false, false); Candidate->SetHiddenInGame(true, false); }
		else if (Name.StartsWith(TEXT("CargoMesh"))) { Cargo = Candidate; }
		else if (Whole && Name.Contains(TEXT("LOD4")))
		{
			Candidate->EmptyOverrideMaterials();
			Candidate->SetStaticMesh(Whole);
			ApplyPaint(Candidate);
			AllMeshes.Add(Candidate);
		}
	}

	int32 Number = 0;
	for (const FPFWagonPieceDef& Def : GPFWagonPieces)
	{
		const FTransform Rest(FRotationMatrix::MakeFromXZ(Def.AxisX, Def.AxisZ).ToQuat(), Def.Location);
		const FString Name = FString::Printf(TEXT("PFWagon_%d"), Number++);
		const FName Bone(Def.Bone);
		if (Def.Role == EPFWagonRole::Os)
		{
			AddPiece(Def.Mesh, Name, Mesh, Bone, Rest.GetRelativeTransform(PFWagon::RefPose(Asset, Bone)));
			continue;
		}
		if (Def.Role == EPFWagonRole::Roue)
		{
			const FTransform OnBogie = Rest.GetRelativeTransform(PFWagon::RefPose(Asset, Bone));
			Wheels.Add(AddPiece(Def.Mesh, Name, Mesh, Bone, OnBogie), OnBogie);
			continue;
		}
		// Le conteneur du jeu est posé dans le repère du maillage du wagon (Blueprint : -253,856 sous l'os « body »).
		USceneComponent* Parent = Bone == FName(TEXT("conteneur")) && Cargo.IsValid() ? static_cast<USceneComponent*>(Cargo.Get()) : Chassis.Get();
		UStaticMeshComponent* Component = AddPiece(Def.Mesh, Name, Parent, NAME_None, Rest);
		if (!Component) { continue; }
		FPiece& Piece = Pieces.AddDefaulted_GetRef();
		Piece.Def = &Def;
		Piece.Rest = Rest;
		PieceMeshes.Add(Component);
	}

	Mesh->SetHiddenInGame(true, false);
	Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	if (Cargo.IsValid()) { Cargo->SetHiddenInGame(true, false); }
	bSounds = FPFSoundBank::HasSounds(PFWagon::SoundSet);
	LastPlace = Wagon->GetActorLocation();
}

void UPFWagonFxComponent::UpdateColors()
{
	const USkeletalMeshComponent* Mesh = Body.Get();
	AFGFreightWagon* Wagon = Owner.Get();
	if (!Mesh || !Wagon) { return; }
	const TArray<float>* Source = &Mesh->GetCustomPrimitiveData().Data;
	if (Source->Num() < 6) { Source = &Wagon->GetCustomizationData_Native().Data; }
	if (Source->Num() < 6 || *Source == Colors) { return; }
	Colors = *Source;
	for (UStaticMeshComponent* Piece : AllMeshes)
	{
		if (!Piece) { continue; }
		for (int32 i = 0; i < Colors.Num(); ++i) { Piece->SetCustomPrimitiveDataFloat(i, Colors[i]); }
	}
}

void UPFWagonFxComponent::UpdateFill(const AFGFreightWagon* Wagon)
{
	bLiquid = Wagon->GetFreightCargoType() == EFreightCargoType::FCT_Liquid;
	const UFGInventoryComponent* Inventory = Wagon->GetFreightInventory();
	const int32 Slots = Inventory ? Inventory->GetSizeLinear() : 0;
	float Total = 0.f;
	int32 Counted = 0;
	for (int32 i = 0; i < Slots; ++i)
	{
		FInventoryStack Stack;
		if (!Inventory->GetStackFromIndex(i, Stack)) { continue; }
		++Counted;
		if (!Stack.HasItems()) { continue; }
		const int32 Size = Inventory->GetSlotSize(i, Stack.Item.GetItemClass());
		if (Size > 0) { Total += FMath::Min(1.f, static_cast<float>(Stack.NumItems) / Size); }
	}
	if (bLiquid)
	{
		// Quatre cuves, un tube de niveau pour chacune.
		const FPFFluidTanks::FView Tanks = FPFFluidTanks::Read(Wagon);
		for (int32 i = 0; i < 4; ++i) { TankFill[i] = Tanks.Capacity > 0 ? FMath::Clamp(static_cast<float>(Tanks.Tanks[i].Amount) / Tanks.Capacity, 0.f, 1.f) : 0.f; }
	}
	if (Total > 0.f) { Fill = FMath::Min(1.f, Total / FMath::Max(Counted, 1)); }
	else
	{
		Fill = bCargo && !Wagon->HasAuthority() ? 1.f : 0.f;        // invité : l'inventaire n'est pas toujours envoyé
		for (float& Tank : TankFill) { Tank = Fill; }
	}
}

void UPFWagonFxComponent::UpdatePieces(float DeltaTime)
{
	Spin = FMath::FInterpTo(Spin, SpeedKmH > 1.f ? 0.4f + 5.f * SpeedKmH / PFBalance::TrainMk2MaxSpeedKmH : 0.f, DeltaTime, SpeedKmH > 1.f ? 0.8f : 0.25f);
	SpinAngle = FMath::Fmod(SpinAngle + 360.f * Spin * DeltaTime, 360.f);
	Grip = FMath::FInterpConstantTo(Grip, bGripWanted ? 1.f : 0.f, DeltaTime, 1.7f);
	ShownFill = FMath::FInterpTo(ShownFill, Fill, DeltaTime, 1.5f);
	for (int32 i = 0; i < 4; ++i) { ShownTank[i] = FMath::FInterpTo(ShownTank[i], TankFill[i], DeltaTime, 1.5f); }
	int32 Gauge = 0;

	const float Ratio = FMath::Clamp(SpeedKmH / PFBalance::TrainMk2MaxSpeedKmH, 0.f, 1.f);
	const float WantFlaps = PFWagon::FlapMaxAngle * PFWagon::Ease((Braking - 0.15f) / 0.5f) * PFWagon::Ease((SpeedKmH - 35.f) / 90.f);
	Flaps = FMath::FInterpTo(Flaps, WantFlaps, DeltaTime, 6.f);
	const bool bOut = Flaps > (bFlapsOut ? 5.f : 11.f);
	if (bOut != bFlapsOut)
	{
		bFlapsOut = bOut;
		PlayOnce(bFlapsOut ? PFWagon::SndFlapsOpen : PFWagon::SndFlapsClose, 0.5f + 0.5f * Ratio);
	}

	for (int32 i = 0; i < Pieces.Num(); ++i)
	{
		FPiece& Piece = Pieces[i];
		UStaticMeshComponent* Component = PieceMeshes[i];
		if (!Component) { continue; }
		FTransform Place = Piece.Rest;
		bool bShow = true;
		switch (Piece.Def->Role)
		{
		case EPFWagonRole::Conteneur: bShow = bCargo && !bLiquid; break;
		case EPFWagonRole::Citerne: bShow = bCargo && bLiquid; break;
		case EPFWagonRole::Niveau:
		{
			const float Level = ShownTank[Gauge++ % 4];              // les 4 tubes sont dans l'ordre des cuves
			bShow = bCargo && bLiquid && Level > 0.01f;
			Place.SetScale3D(FVector(FMath::Max(1.f, Piece.Def->Value * Level), 1.0, 1.0));
			break;
		}
		case EPFWagonRole::Prises: bShow = bCargo && (Piece.Def->Value > 0.5f) == bLiquid; break;      // ceux de la cuve sont 54 cm plus bas
		case EPFWagonRole::Barre:
			// Remplissage, avec un reflet qui court d'un bout à l'autre quand le train roule.
			bShow = bCargo && ShownFill > 0.004f && Piece.Def->Value <= ShownFill + 1.f / 12.f - 0.001f;
			if (bShow && SpeedKmH > 5.f) { bShow = FMath::Frac(Age * (0.3f + 1.6f * Ratio) - Piece.Def->Value) > 0.12f; }
			break;
		case EPFWagonRole::Verrou:
			Place = FTransform(FQuat(FVector::ForwardVector, FMath::DegreesToRadians(PFWagon::GripOpenAngle * PFWagon::Ease(1.f - Grip)))) * Piece.Rest;
			break;
		case EPFWagonRole::Volet:
			Place = FTransform(FRotator(-Flaps - (Flaps > 8.f ? 1.2f * Ratio * FMath::Sin(Age * 29.f + i) : 0.f), 0.f, 0.f)) * Piece.Rest;
			break;
		case EPFWagonRole::Volant:
			Place = FTransform(FRotator(0.f, SpinAngle * Piece.Def->Value, 0.f)) * Piece.Rest;
			break;
		default: break;
		}
		if (bShow != Piece.bShown)
		{
			Piece.bShown = bShow;
			Component->SetVisibility(bShow, false);
		}
		if (bShow) { Component->SetRelativeTransform(Place); }
	}
}

// ---------------------------------------------------------------- À quai : la grue
void UPFWagonFxComponent::UpdateCrane(const AFGFreightWagon* Wagon, bool bDocked)
{
	if (!bDocked || Distance > PFWagon::DrawDistance) { ReleaseCrane(); return; }
	if (CraneCargo.IsValid())
	{
		if (!CraneCargo->bHiddenInGame) { CraneCargo->SetHiddenInGame(true, false); }
		return;
	}
	ReleaseCrane();
	AFGBuildableSubsystem* Buildables = AFGBuildableSubsystem::Get(GetWorld());
	if (!Buildables) { return; }
	TArray<AFGBuildableTrainPlatformCargo*> Platforms;
	Buildables->GetTypedBuildable<AFGBuildableTrainPlatformCargo>(Platforms);
	static const FObjectPropertyBase* CargoProp = FindFProperty<FObjectPropertyBase>(AFGBuildableTrainPlatformCargo::StaticClass(), TEXT("mCargoMeshComponent"));
	for (const AFGBuildableTrainPlatformCargo* Platform : Platforms)
	{
		if (!IsValid(Platform) || Platform->GetDockedActor() != Wagon) { continue; }
		UStaticMeshComponent* Load = CargoProp ? Cast<UStaticMeshComponent>(CargoProp->GetObjectPropertyValue_InContainer(Platform)) : nullptr;
		if (!Load) { return; }
		// Même maillage que sur le wagon, donc même repère : nos conteneurs se posent dessus tels quels et suivent la grue.
		CraneCargo = Load;
		for (int32 i = 0; i < 2; ++i)
		{
			CraneLoads[i] = AddPiece(*(FString(PFWagon::Folder) + (i == 0 ? TEXT("SM_WagonMk2_Conteneur") : TEXT("SM_WagonMk2_Citerne"))), FString::Printf(TEXT("PFWagonGrue_%d_%d"), i, ++CraneCount), Load, NAME_None, FTransform::Identity);
			if (CraneLoads[i]) { CraneLoads[i]->SetVisibility(false, false); }
			// Le quai à fluide a sa propre animation de grue : ses pinces se ferment plus bas que celles du quai de fret.
			CraneHooks[i] = AddPiece(*(FString(PFWagon::Folder) + (i == 0 ? TEXT("SM_WagonMk2_Prises") : TEXT("SM_WagonMk2_PrisesCuve"))), FString::Printf(TEXT("PFWagonPrises_%d_%d"), i, CraneCount), Load, NAME_None, FTransform::Identity);
			if (CraneHooks[i]) { CraneHooks[i]->SetVisibility(false, false); }
		}
		Colors.Reset();                          // à repeindre aux couleurs du train
		Load->SetHiddenInGame(true, false);
		return;
	}
}

void UPFWagonFxComponent::MoveCraneLoad()
{
	const UStaticMeshComponent* Load = CraneCargo.Get();
	const USkeletalMeshComponent* Mesh = Body.Get();
	if (!Load || !Mesh) { return; }
	const bool bTank = Load->GetStaticMesh() && Load->GetStaticMesh()->GetName().Contains(TEXT("Fuel"));
	// Notre conteneur est plus large que la trappe du quai (6 m contre 4,8) : il se resserre pendant que la grue l'y emmène.
	const float Away = static_cast<float>(FVector::Dist2D(Load->GetComponentLocation(), Mesh->GetComponentLocation()));
	const float Width = FMath::Lerp(1.f, 0.78f, PFWagon::Ease((Away - 200.f) / 600.f));
	for (int32 i = 0; i < 2; ++i)
	{
		const bool bShow = Load->GetVisibleFlag() && (i == 1) == bTank;
		if (CraneHooks[i] && CraneHooks[i]->GetVisibleFlag() != bShow) { CraneHooks[i]->SetVisibility(bShow, false); }
		if (!CraneLoads[i]) { continue; }
		if (CraneLoads[i]->GetVisibleFlag() != bShow) { CraneLoads[i]->SetVisibility(bShow, false); }
		if (bShow) { CraneLoads[i]->SetRelativeScale3D(FVector(1.f, Width, 1.f)); }
	}
}

void UPFWagonFxComponent::ReleaseCrane()
{
	for (TObjectPtr<UStaticMeshComponent>& Load : CraneLoads)
	{
		if (!Load) { continue; }
		AllMeshes.Remove(Load);
		if (IsValid(Load)) { Load->DestroyComponent(); }
		Load = nullptr;
	}
	for (TObjectPtr<UStaticMeshComponent>& Hooks : CraneHooks)
	{
		if (!Hooks) { continue; }
		AllMeshes.Remove(Hooks);
		if (IsValid(Hooks)) { Hooks->DestroyComponent(); }
		Hooks = nullptr;
	}
	if (CraneCargo.IsValid()) { CraneCargo->SetHiddenInGame(false, false); }
	CraneCargo = nullptr;
}

void UPFWagonFxComponent::PlayOnce(int32 Index, float Gain, float PitchFactor)
{
	if (!bSounds || !Chassis || Age < 4.f) { return; }
	const FPFMachineSoundSetDef* Set = FPFSoundBank::FindSet(PFWagon::SoundSet);
	if (!Set || Index > Set->NumSounds || Distance > Set->Sounds[Index - 1].Range) { return; }
	const FVector Place = Chassis->GetComponentTransform().TransformPosition(Set->Sounds[Index - 1].Location);
	if (UAudioComponent* Voice = FPFSoundBank::PlayAt(GetWorld(), PFWagon::SoundSet, Index, Place, Gain, PitchFactor))
	{
		Voice->AttachToComponent(Chassis, FAttachmentTransformRules::KeepWorldTransform);
	}
}

void UPFWagonFxComponent::UpdateSounds(float DeltaTime)
{
	const FPFMachineSoundSetDef* Set = bSounds ? FPFSoundBank::FindSet(PFWagon::SoundSet) : nullptr;
	if (!Set || !Chassis) { return; }
	const float Ratio = FMath::Clamp(SpeedKmH / PFBalance::TrainMk2MaxSpeedKmH, 0.f, 1.f);

	const float Closing = LastRange < 1.e8f ? FMath::Clamp((LastRange - Distance) / DeltaTime, -7000.f, 7000.f) : 0.f;
	LastRange = Distance;
	PassTimer -= DeltaTime;
	if (Closing > 2200.f && Distance < Closing * 0.35f && PassTimer <= 0.f && Distance < 3000.f)
	{
		PassTimer = 5.f;
		PlayOnce(PFWagon::SndPass, 0.35f + 0.4f * Ratio, 0.92f + 0.2f * Ratio);
	}

	// Volants et sustentation : une boucle, seulement pour les wagons proches (un train en a parfois trente).
	const float Range = Set->Sounds[PFWagon::SndRoll - 1].Range;
	const float Target = Distance < Range ? PFWagon::Ease(Spin / 1.2f) * (0.4f + 0.6f * Ratio) : 0.f;
	RollLevel = FMath::FInterpConstantTo(RollLevel, Target, DeltaTime, 1.2f);
	if (RollVoice && (RollLevel <= 0.005f || !RollVoice->IsPlaying())) { FPFSoundBank::Release(RollVoice, 0.2f); RollVoice = nullptr; }
	if (RollLevel <= 0.005f) { return; }
	const float PitchNow = 0.7f + 0.75f * Ratio;
	if (!RollVoice)
	{
		RollVoice = FPFSoundBank::PlayAt(GetWorld(), PFWagon::SoundSet, PFWagon::SndRoll, Chassis->GetComponentTransform().TransformPosition(Set->Sounds[PFWagon::SndRoll - 1].Location), RollLevel, PitchNow, FMath::FRandRange(0.f, 4.f));
		if (RollVoice) { RollVoice->AttachToComponent(Chassis, FAttachmentTransformRules::KeepWorldTransform); }
	}
	if (RollVoice)
	{
		RollVoice->SetVolumeMultiplier(FMath::Max(0.001f, RollLevel * FPFSoundBank::GetVolume()));
		RollVoice->SetPitchMultiplier(FMath::Clamp(PitchNow * 34000.f / (34000.f - Closing), 0.4f, 2.f));
	}
}

void UPFWagonFxComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const AFGFreightWagon* Wagon = Owner.Get();
	USkeletalMeshComponent* Mesh = Body.Get();
	if (!Wagon || !Mesh || !Chassis || Pieces.Num() == 0 || DeltaTime < 1.e-4f) { return; }
	Age += DeltaTime;

	const APlayerController* Player = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	Distance = Player && Player->PlayerCameraManager ? static_cast<float>(FVector::Dist(Player->PlayerCameraManager->GetCameraLocation(), Mesh->GetComponentLocation() + FVector(0.0, 0.0, 300.0))) : 1.e9f;

	// Vitesse d'après le chemin parcouru : juste pour l'hôte et pour les invités.
	const FVector Here = Wagon->GetActorLocation();
	const float NewSpeed = FMath::Min(static_cast<float>(FVector::Dist(Here, LastPlace)) / DeltaTime * 0.036f, 400.f);
	LastPlace = Here;
	const float Before = SpeedKmH;
	SpeedKmH = FMath::FInterpTo(SpeedKmH, NewSpeed, DeltaTime, 6.f);
	const float Slowing = (Before - SpeedKmH) / DeltaTime / 0.036f;              // cm/s²
	Braking = FMath::FInterpTo(Braking, SpeedKmH > 3.f ? FMath::Clamp((Slowing - 60.f) / 200.f, 0.f, 1.f) : 0.f, DeltaTime, 4.f);

	SlowTimer += DeltaTime;
	if (SlowTimer >= 0.25f)
	{
		SlowTimer = 0.f;
		if (!Mesh->bHiddenInGame) { Mesh->SetHiddenInGame(true, false); }
		if (Cargo.IsValid() && !Cargo->bHiddenInGame) { Cargo->SetHiddenInGame(true, false); }
		if (Distance < PFWagon::DrawDistance) { UpdateColors(); }
		if (Distance < PFWagon::AnimDistance) { UpdateFill(Wagon); }
		const bool bNowCargo = Cargo.IsValid() && Cargo->GetVisibleFlag();
		if (bNowCargo && !bCargo) { PlayOnce(PFWagon::SndLand); }
		bCargo = bNowCargo;
		// Griffes : fermées sur un conteneur, sauf à quai.
		const AFGTrain* Train = Wagon->GetTrain();
		const bool bDocked = Train && Train->IsDocked();
		UpdateCrane(Wagon, bDocked);
		const bool bHold = bCargo && !bDocked;
		if (bHold != bGripWanted)
		{
			bGripWanted = bHold;
			PlayOnce(bHold ? PFWagon::SndGripClose : PFWagon::SndGripOpen);
		}
	}
	Wheels.Update(Mesh, DeltaTime, Distance < PFWagon::AnimDistance);
	if (Distance < PFWagon::AnimDistance || Age < 3.f) { UpdatePieces(DeltaTime); }
	MoveCraneLoad();
	UpdateSounds(DeltaTime);
}

void UPFWagonFxComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ReleaseCrane();
	if (RollVoice) { FPFSoundBank::Release(RollVoice, EndPlayReason == EEndPlayReason::Destroyed ? 0.3f : 0.f); RollVoice = nullptr; }
	Super::EndPlay(EndPlayReason);
}
