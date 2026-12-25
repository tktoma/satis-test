#include "Trains/PFLocoMk2.h"
#include "MachineEffects/PFMachineFx.h"
#include "MachineEffects/PFMachineSounds.h"
#include "Trains/PFTrains.h"
#include "Core/PFBalance.h"
#include "AkComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FGGameState.h"
#include "FGLocomotive.h"
#include "FGLocomotiveMovementComponent.h"
#include "FGPowerCircuit.h"
#include "FGPowerInfoComponent.h"
#include "FGRailroadVehicle.h"
#include "FGTrain.h"
#include "FGTrainSoundComponent.h"
#include "GameFramework/PlayerController.h"
#include "Hologram/FGRailroadVehicleHologram.h"
#include "Materials/MaterialInterface.h"
#include "Particles/ParticleSystemComponent.h"
#include "Patching/NativeHookManager.h"
#include "UObject/UnrealType.h"

#include "PFLocoMk2Table.inl"

namespace PFLoco
{
	const TCHAR* const PaintPath = TEXT("/Game/FactoryGame/Buildable/Vehicle/-Shared/Material/MI_Locomotive.MI_Locomotive");
	const TCHAR* const PreviewName = TEXT("Carenage");          // composant posé dans le Blueprint par Outils/pf_trains.py (aperçu avant la pose)
	const TCHAR* const FarName = TEXT("SM_Locomotive_LOD4");    // composant du jeu, visible au-delà de 500 m
	const TCHAR* const SoundSet = TEXT("LocomotiveMk2");
	constexpr float DrawDistance = 50000.f;    // comme le maillage du jeu ; au-delà, le modèle d'une seule pièce
	constexpr float AnimDistance = 40000.f;
	constexpr float FinsOnKmH = 120.f;
	constexpr float FinsOffKmH = 95.f;
	constexpr float FlapGameAngle = 34.f;      // ouverture maximale des volets du jeu (degrés)
	constexpr float FlapMaxAngle = 62.f;
	constexpr float MaxTilt = 3.f;             // degrés, dans les courbes
	constexpr float SoundOfAir = 34000.f;      // cm/s, pour l'effet Doppler
	constexpr int32 NumLights = 12;

	// Sons (Modeles3D/Sons/train_jeu.py), numéros de la table.
	constexpr int32 SndIdle = 1, SndDrive = 2, SndAir = 3, SndRegen = 4, SndPowerOn = 5, SndPowerOff = 6, SndStart = 7, SndStop = 8,
		SndFlapsOpen = 9, SndFlapsClose = 10, SndFins = 11, SndPass = 12, SndDetail = 13, NumLoops = 4;

	float Smooth(float X) { X = FMath::Clamp(X, 0.f, 1.f); return X * X * (3.f - 2.f * X); }
	float Range(float X, float A, float B) { return Smooth((X - A) / (B - A)); }

	FTransform RefPose(const USkeletalMesh* Asset, FName Bone)
	{
		return Asset && Asset->GetRefSkeleton().FindBoneIndex(Bone) != INDEX_NONE ? FTransform(Asset->GetComposedRefPoseMatrix(Bone)) : FTransform::Identity;
	}

	/** Toutes les locomotives du train sont-elles des Mk2 (avec leurs sons) ? Sinon on garde le bruit de moteur du jeu. */
	bool OnlyMk2(const AFGTrain* Train)
	{
		const AFGRailroadVehicle* Vehicle = Train->GetFirstVehicle();
		const AFGRailroadVehicle* Previous = nullptr;
		for (int32 Step = 0; Vehicle && Step < 200; ++Step)
		{
			if (Vehicle->IsA<AFGLocomotive>() && !FPFTrains::IsLocomotiveMk2(Vehicle)) { return false; }
			const AFGRailroadVehicle* Front = Vehicle->GetCoupledVehicleAt(ERailroadVehicleCoupler::RVC_FRONT);
			const AFGRailroadVehicle* Back = Vehicle->GetCoupledVehicleAt(ERailroadVehicleCoupler::RVC_BACK);
			const AFGRailroadVehicle* Next = Front && Front != Previous ? Front : (Back != Previous ? Back : nullptr);
			Previous = Vehicle;
			Vehicle = Next;
		}
		return true;
	}
}

// ---------------------------------------------------------------- Aperçu avant la pose
struct FPFTrainHologramHook : public AFGRailroadVehicleHologram
{
	static void Install()
	{
		AFGRailroadVehicleHologram* Sample = GetMutableDefault<AFGRailroadVehicleHologram>();
		SUBSCRIBE_METHOD_VIRTUAL_AFTER(FPFTrainHologramHook::SetupComponent, Sample,
			[](USceneComponent* Result, AFGHologram* Self, USceneComponent* AttachParent, UActorComponent* Template, const FName& ComponentName, const FName& SocketName)
			{
				if (!Result || !Self) { return; }
				const UClass* BuildClass = Self->GetBuildClass();
				if (!BuildClass) { return; }
				const FString Name = BuildClass->GetName();
				const bool bSkeletal = Result->IsA<USkeletalMeshComponent>();
				if (bSkeletal && Name.Contains(TEXT("LocomotiveMk2"))) { Result->SetHiddenInGame(true, false); }
				// Wagon Mk2 (24/12) : le conteneur du jeu est un maillage à part, à cacher aussi.
				else if (Name.Contains(TEXT("WagonMk2")) && (bSkeletal || ComponentName.ToString().Contains(TEXT("CargoMesh")) || (Template && Template->GetName().Contains(TEXT("CargoMesh"))))) { Result->SetHiddenInGame(true, false); }
			});
	}
};

void UPFLocomotiveFxComponent::InstallHologramHook()
{
	FPFTrainHologramHook::Install();
}

// ---------------------------------------------------------------- Construction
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
	UPFLocomotiveFxComponent* Fx = NewObject<UPFLocomotiveFxComponent>(Locomotive, TEXT("PFLocoMk2"));
	Fx->Build(Locomotive);
	Fx->RegisterComponent();
	if (USkeletalMeshComponent* Mesh = Fx->Body.Get()) { Fx->AddTickPrerequisiteComponent(Mesh); }
}

void UPFLocomotiveFxComponent::ApplyPaint(UStaticMeshComponent* Piece) const
{
	if (!Paint) { return; }
	const int32 Slot = Piece->GetMaterialIndex(FName(TEXT("MI_Factory_Base_01")));
	Piece->SetMaterial(Slot == INDEX_NONE ? 0 : Slot, Paint);
}

UStaticMeshComponent* UPFLocomotiveFxComponent::AddPiece(const TCHAR* MeshName, const FString& ComponentName, USceneComponent* Parent, FName Socket, const FTransform& Relative)
{
	const FString Path = FString::Printf(TEXT("/ProjetFusion/Buildings/LocomotiveMk2/mesh/%s.%s"), MeshName, MeshName);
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
	Piece->SetCullDistance(PFLoco::DrawDistance);
	ApplyPaint(Piece);
	Piece->SetupAttachment(Parent, Socket);
	Piece->SetRelativeTransform(Relative);
	Piece->RegisterComponent();
	AllMeshes.Add(Piece);
	return Piece;
}

void UPFLocomotiveFxComponent::Build(AFGLocomotive* Locomotive)
{
	Owner = Locomotive;
	Body = Locomotive->GetMesh();
	USkeletalMeshComponent* Mesh = Body.Get();
	if (!Mesh) { return; }
	const USkeletalMesh* Asset = Mesh->GetSkeletalMeshAsset();
	const FName BodyBone(TEXT("body"));
	BoneInMesh = PFLoco::RefPose(Asset, BodyBone);
	Paint = LoadObject<UMaterialInterface>(nullptr, PFLoco::PaintPath, nullptr, LOAD_NoWarn | LOAD_Quiet);

	// La caisse suit l'os « body » (mise sous tension, arrêt) ; nos mouvements s'ajoutent dessus.
	Chassis = NewObject<USceneComponent>(Locomotive, TEXT("PFLocoCaisse"));
	Chassis->SetMobility(EComponentMobility::Movable);
	Chassis->SetupAttachment(Mesh, BodyBone);
	Chassis->SetRelativeTransform(BoneInMesh.Inverse());
	Chassis->RegisterComponent();

	if (!AddPiece(TEXT("SM_LocomotiveMk2_Caisse"), TEXT("PFLocoCorps"), Chassis, NAME_None, FTransform::Identity)) { return; }   // pas importé : on garde la locomotive du jeu

	// Aperçu du Blueprint et modèle lointain du jeu.
	UStaticMesh* Whole = LoadObject<UStaticMesh>(nullptr, TEXT("/ProjetFusion/Buildings/LocomotiveMk2/mesh/SM_LocomotiveMk2.SM_LocomotiveMk2"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	TInlineComponentArray<UStaticMeshComponent*> Existing(Locomotive);
	for (UStaticMeshComponent* Candidate : Existing)
	{
		if (!Candidate) { continue; }
		if (Candidate->GetName().StartsWith(PFLoco::PreviewName)) { Candidate->SetVisibility(false, false); Candidate->SetHiddenInGame(true, false); }
		else if (Whole && Candidate->GetName().StartsWith(PFLoco::FarName))
		{
			Candidate->EmptyOverrideMaterials();
			Candidate->SetStaticMesh(Whole);
			ApplyPaint(Candidate);
			AllMeshes.Add(Candidate);
		}
	}

	int32 Number = 0;
	for (const FPFLocoPieceDef& Def : GPFLocoPieces)
	{
		const FName Bone(Def.Bone);
		const FTransform Rest(FRotationMatrix::MakeFromXZ(Def.AxisX, Def.AxisZ).ToQuat(), Def.Location);
		const FTransform BoneRef = PFLoco::RefPose(Asset, Bone);
		const FString Name = FString::Printf(TEXT("PFLoco_%d"), Number++);
		if (Def.Role == EPFLocoRole::Os)
		{
			AddPiece(Def.Mesh, Name, Mesh, Bone, Rest.GetRelativeTransform(BoneRef));
			continue;
		}
		if (Def.Role == EPFLocoRole::Roue)
		{
			const FTransform OnBogie = Rest.GetRelativeTransform(BoneRef);
			Wheels.Add(AddPiece(Def.Mesh, Name, Mesh, Bone, OnBogie), OnBogie);
			continue;
		}
		UStaticMeshComponent* Component = AddPiece(Def.Mesh, Name, Chassis, NAME_None, Rest);
		if (!Component) { continue; }
		FPiece& Piece = Pieces.AddDefaulted_GetRef();
		Piece.Def = &Def;
		Piece.Rest = Rest;
		Piece.BoneRest = BoneRef.GetRelativeTransform(BoneInMesh);
		PieceMeshes.Add(Component);
	}

	// Le maillage du jeu n'est plus dessiné, mais il continue de bouger : ses os portent et animent nos pièces.
	Mesh->SetHiddenInGame(true, false);
	Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	// Arcs : le long des tubes accélérateurs (traction) et des patins jusqu'au rail (freinage).
	for (int32 Side = -1; Side <= 1; Side += 2)
	{
		const FPFFxEffectDef Drive = { TEXT("arc"), FVector(-104.0, Side * 262.0, 196.0), FVector(208.0, 0.0, 0.0), 0.9f };
		if (UFXSystemComponent* Arc = UPFMachineFxComponent::SpawnEffect(Chassis, Drive)) { DriveArcs.Add(Arc); }
		for (int32 End = -1; End <= 1; End += 2)
		{
			const FPFFxEffectDef Brake = { TEXT("arc"), FVector(End * 389.0 - 85.0, Side * 186.0, 42.0), FVector(170.0, -Side * 14.0, -14.0), 0.8f };
			if (UFXSystemComponent* Arc = UPFMachineFxComponent::SpawnEffect(Mesh, Brake)) { BrakeArcs.Add(Arc); }
		}
	}

	bSounds = FPFSoundBank::HasSounds(PFLoco::SoundSet);
	Loops.SetNum(PFLoco::NumLoops);
	LoopLevel.Init(0.f, PFLoco::NumLoops);
	LastYaw = static_cast<float>(Locomotive->GetActorRotation().Yaw);
	bPowered = Locomotive->HasPower();
	Power = bPowered ? 1.f : 0.f;
}

// ---------------------------------------------------------------- Couleurs : celles que le joueur a choisies pour la locomotive
void UPFLocomotiveFxComponent::UpdateColors()
{
	const USkeletalMeshComponent* Mesh = Body.Get();
	AFGLocomotive* Locomotive = Owner.Get();
	if (!Mesh || !Locomotive) { return; }
	const TArray<float>* Source = &Mesh->GetCustomPrimitiveData().Data;
	if (Source->Num() < 6) { Source = &Locomotive->GetCustomizationData_Native().Data; }
	if (Source->Num() < 6 || *Source == Colors) { return; }
	Colors = *Source;
	for (UStaticMeshComponent* Piece : AllMeshes)
	{
		if (!Piece) { continue; }
		for (int32 i = 0; i < Colors.Num(); ++i) { Piece->SetCustomPrimitiveDataFloat(i, Colors[i]); }
	}
}

// ---------------------------------------------------------------- État du train
void UPFLocomotiveFxComponent::UpdateState(const AFGLocomotive* Locomotive, const UFGLocomotiveMovementComponent* Move, float DeltaTime)
{
	const float Speed = Move->GetForwardSpeed();
	const float RawAcceleration = FMath::Clamp((Speed - SignedSpeed) / DeltaTime, -1200.f, 1200.f);
	Acceleration = FMath::FInterpTo(Acceleration, RawAcceleration, DeltaTime, 5.f);
	SignedSpeed = Speed;
	SpeedKmH = FMath::Abs(Speed) * 0.036f;
	SpeedRatio = FMath::Clamp(SpeedKmH / PFBalance::TrainMk2MaxSpeedKmH, 0.f, 1.f);

	// Commandes de la locomotive de tête ; pour les autres (attelées, ou autres joueurs), l'accélération parle.
	const float Along = Speed >= 0.f ? Acceleration : -Acceleration;
	const float WantThrottle = FMath::Max(FMath::Clamp(Move->GetThrottle(), 0.f, 1.f), SpeedKmH > 1.f ? FMath::Clamp(Along / 150.f, 0.f, 1.f) : 0.f);
	const float WantBrake = SpeedKmH > 1.f ? FMath::Max3(FMath::Clamp(Move->GetDynamicBrake(), 0.f, 1.f), FMath::Clamp(Move->GetAirBrake(), 0.f, 1.f), FMath::Clamp((-Along - 60.f) / 200.f, 0.f, 1.f)) : 0.f;
	Throttle = FMath::FInterpTo(Throttle, WantBrake > 0.2f ? 0.f : WantThrottle, DeltaTime, 3.f);
	Braking = FMath::FInterpTo(Braking, WantBrake, DeltaTime, 4.f);
	bBraking = bBraking ? Braking > 0.08f : Braking > 0.2f;

	const bool bNowPowered = Locomotive->HasPower();
	if (bNowPowered != bPowered)
	{
		bPowered = bNowPowered;
		++PowerFlips;
		if (Age > 4.f) { PlayOnce(bPowered ? PFLoco::SndPowerOn : PFLoco::SndPowerOff); }
	}
	Power = FMath::FInterpConstantTo(Power, bPowered ? 1.f : 0.f, DeltaTime, bPowered ? 0.5f : 0.4f);

	// tktoma (25/12) : « avec no power le train avance à 30 km/h ». Le jeu coupe pourtant la traction sans courant : on relève ce qui se passe.
	ReportTimer += DeltaTime;
	if (ReportTimer >= 5.f)
	{
		const UWorld* World = Locomotive->GetWorld();
		const AFGGameState* State = World ? World->GetGameState<AFGGameState>() : nullptr;
		const bool bCheat = State && State->GetCheatNoPower();
		const UFGPowerInfoComponent* Info = Locomotive->GetPowerInfo();
		if (SpeedKmH > 5.f && Info && (!bPowered || bCheat || PowerFlips > 0))
		{
			UE_LOG(LogProjetFusion, Display, TEXT("[Train Mk2] %.0f km/h, courant : %s, option No Power : %s, %d coupure(s) ou retour(s) en %.0f s, accélérateur %.0f %%, traction demandée %.0f %%, électricité %.0f / %.0f MW, circuit : %s"),
				SpeedKmH, bPowered ? TEXT("oui") : TEXT("non"), bCheat ? TEXT("oui") : TEXT("non"), PowerFlips, ReportTimer, Move->GetThrottle() * 100.f,
				Move->GetTractiveEffortPct() * 100.f, Info->GetActualConsumption(), Info->GetTargetConsumption(), Info->GetPowerCircuit() ? TEXT("oui") : TEXT("non"));
		}
		ReportTimer = 0.f;
		PowerFlips = 0;
	}

	// Départ et arrêt.
	StartClock += DeltaTime;
	StopClock += DeltaTime;
	const bool bMoving = bWasMoving ? SpeedKmH > 0.6f : (SpeedKmH > 1.2f || (bPowered && Move->GetThrottle() > 0.05f));
	if (bMoving != bWasMoving)
	{
		if (bMoving)
		{
			if (StandStill > 1.5f && Age > 4.f) { StartClock = 0.f; PlayOnce(PFLoco::SndStart); }
		}
		else if (Age > 4.f)
		{
			StopClock = 0.f;
			PitchSpeed += 3.5f * FMath::Sign(Pitch);      // la caisse rebondit sur ses aimants
			PlayOnce(PFLoco::SndStop);
		}
		bWasMoving = bMoving;
	}
	StandStill = bMoving ? 0.f : StandStill + DeltaTime;

	const float Yaw = static_cast<float>(Locomotive->GetActorRotation().Yaw);
	const float YawRate = FMath::DegreesToRadians(FMath::FindDeltaAngleDegrees(LastYaw, Yaw)) / DeltaTime;
	LastYaw = Yaw;
	LateralG = FMath::FInterpTo(LateralG, FMath::Clamp(Speed * YawRate / 980.f, -1.f, 1.f), DeltaTime, 2.5f);

	// Ailerons (avec un écart entre sortie et rentrée) et ouverture des aérofreins, pour leurs sons.
	const bool bWantFins = bPowered && SpeedKmH > (bFinsOut ? PFLoco::FinsOffKmH : PFLoco::FinsOnKmH);
	if (bWantFins != bFinsOut) { bFinsOut = bWantFins; PlayOnce(PFLoco::SndFins, 1.f, bFinsOut ? 1.f : 0.92f); }
	Fins = FMath::FInterpConstantTo(Fins, bFinsOut ? 1.f : 0.f, DeltaTime, 0.8f);
}

// ---------------------------------------------------------------- Mouvements de la caisse
void UPFLocomotiveFxComponent::UpdateChassis(float DeltaTime)
{
	// Ressort de tangage : nez levé à la traction, plongée au freinage, petit rebond à l'arrêt.
	const float Charge = StartClock < 1.4f ? PFLoco::Smooth(StartClock / 1.2f) : 0.f;      // la locomotive se ramasse avant de partir
	const float Target = FMath::Clamp(Acceleration / 300.f, -1.f, 1.f) * 0.75f - 0.35f * Charge;
	const float Step = FMath::Min(DeltaTime, 0.05f);
	PitchSpeed += ((Target - Pitch) * 26.f - PitchSpeed * 4.2f) * Step;
	Pitch = FMath::Clamp(Pitch + PitchSpeed * Step, -1.4f, 1.4f);
	Roll = FMath::FInterpTo(Roll, FMath::Clamp(LateralG * 14.f, -1.f, 1.f) * PFLoco::MaxTilt * PFLoco::Range(SpeedKmH, 20.f, 90.f), DeltaTime, 2.f);
	const float Hover = Power * 0.7f * FMath::Sin(Age * 1.7f) * (1.f - SpeedRatio);
	Heave = FMath::FInterpTo(Heave, -4.f * PFLoco::Range(SpeedKmH, 90.f, 200.f) - 2.f * Charge, DeltaTime, 1.8f);

	const FVector Pivot(0.0, 0.0, 240.0);
	const FQuat Turn = FRotator(Pitch, 0.f, Roll).Quaternion();
	const FTransform Motion(Turn, Pivot + FVector(0.0, 0.0, Heave + Hover) - Turn.RotateVector(Pivot));
	Chassis->SetRelativeTransform(Motion * BoneInMesh.Inverse());
}

// ---------------------------------------------------------------- Pièces mobiles
void UPFLocomotiveFxComponent::UpdatePieces(float DeltaTime)
{
	const USkeletalMeshComponent* Mesh = Body.Get();
	const FTransform BodyNow = Mesh->GetSocketTransform(FName(TEXT("body")), RTS_Component);
	const float SpinTarget = bPowered ? 0.10f + 0.90f * FMath::Max(SpeedRatio, 0.35f * Throttle) : 0.f;
	Spin = FMath::FInterpTo(Spin, SpinTarget, DeltaTime, SpinTarget > Spin ? 1.1f : 0.5f);
	const float Cruise = PFLoco::Range(SpeedKmH, 110.f, 170.f) * (1.f - PFLoco::Smooth(Braking * 3.f));
	float LargestFlap = 0.f;

	for (int32 i = 0; i < Pieces.Num(); ++i)
	{
		FPiece& Piece = Pieces[i];
		UStaticMeshComponent* Component = PieceMeshes[i];
		const EPFLocoRole Role = Piece.Def->Role;
		if (!Component || Role == EPFLocoRole::Barre) { continue; }
		FTransform Place = Piece.Rest;
		if (Role == EPFLocoRole::Volet || Role == EPFLocoRole::Moteur || Role == EPFLocoRole::Turbine)
		{
			const FTransform Bone = Mesh->GetSocketTransform(FName(Piece.Def->Bone), RTS_Component).GetRelativeTransform(BodyNow);
			if (Role == EPFLocoRole::Volet)
			{
				// Même déclenchement que les volets du jeu, mais ils s'ouvrent davantage quand le train va vite, et vibrent dans le vent.
				const float Game = FMath::RadiansToDegrees(static_cast<float>(Bone.GetRotation().AngularDistance(Piece.BoneRest.GetRotation())));
				float Angle = FMath::Clamp(Game, 0.f, PFLoco::FlapGameAngle) * (1.f + 1.1f * SpeedRatio);
				Angle = FMath::Max(Angle, 46.f * PFLoco::Range(SpeedKmH, 60.f, 180.f) * PFLoco::Smooth((Braking - 0.15f) / 0.5f));
				if (Angle > 8.f) { Angle += 1.4f * SpeedRatio * FMath::Sin(Age * 31.f + i * 1.7f); }
				Piece.Angle = FMath::FInterpTo(Piece.Angle, FMath::Min(Angle, PFLoco::FlapMaxAngle), DeltaTime, 9.f);
				LargestFlap = FMath::Max(LargestFlap, Piece.Angle);
				Place = FTransform(FRotator(-Piece.Angle, 0.f, 0.f)) * Piece.Rest;
			}
			else
			{
				const float Out = static_cast<float>((Bone.GetLocation() - Piece.BoneRest.GetLocation()).Size());
				const float Slide = FMath::Min(Out, 16.f) * (1.f - 0.65f * Cruise) * (1.f + 0.3f * Braking);
				Place.AddToTranslation(FVector(0.0, FMath::Sign(Piece.Def->Location.Y) * Slide, 0.0));
				if (Role == EPFLocoRole::Turbine)
				{
					Piece.Angle = FMath::Fmod(Piece.Angle + 360.f * 5.5f * Spin * DeltaTime, 360.f);
					Place = FTransform(FRotator(0.f, Piece.Angle * Piece.Def->Value, 0.f)) * Place;
				}
			}
		}
		else if (Role == EPFLocoRole::TurbineToit)
		{
			Piece.Angle = FMath::Fmod(Piece.Angle + 360.f * 3.2f * Spin * DeltaTime, 360.f);
			Place = FTransform(FRotator(0.f, Piece.Angle * Piece.Def->Value, 0.f)) * Place;
		}
		else if (Role == EPFLocoRole::Aileron)
		{
			const float Delay = Piece.Def->Location.X > 0.0 ? 0.f : 0.2f;                   // le nez d'abord, puis l'arrière
			Place.AddToTranslation(Piece.Def->AxisZ * Piece.Def->Value * PFLoco::Smooth((Fins - Delay) / 0.8f));
		}
		Component->SetRelativeTransform(Place);
	}

	const bool bWantFlaps = LargestFlap > (bFlapsOut ? 5.f : 11.f);
	if (bWantFlaps != bFlapsOut)
	{
		bFlapsOut = bWantFlaps;
		PlayOnce(bFlapsOut ? PFLoco::SndFlapsOpen : PFLoco::SndFlapsClose, 0.55f + 0.45f * SpeedRatio);
	}
}

// ---------------------------------------------------------------- Lumières de charge de l'épine dorsale
void UPFLocomotiveFxComponent::UpdateLights(float DeltaTime)
{
	const float Sense = SignedSpeed >= 0.f ? 1.f : -1.f;
	const float Rate = SpeedKmH > 1.f ? (0.45f + 2.6f * SpeedRatio) * (bBraking ? -1.f : 1.f) * Sense : 0.28f;     // tours de l'épine par seconde
	LightPhase = FMath::Frac(LightPhase + Rate * DeltaTime + 1.f);
	const bool bStarting = StartClock < 1.6f;
	const float Width = SpeedKmH > 1.f ? 0.22f + 0.45f * FMath::Max(Throttle, Braking) : 0.2f;
	const bool bFlash = bStarting && StartClock > 1.25f && FMath::Fmod(StartClock, 0.12f) < 0.06f;
	for (int32 i = 0; i < Pieces.Num(); ++i)
	{
		FPiece& Piece = Pieces[i];
		if (Piece.Def->Role != EPFLocoRole::Barre || !PieceMeshes[i]) { continue; }
		const float Rank = Piece.Def->Value;                       // 0 à l'arrière, 1 à l'avant
		bool bLit = false;
		if (Power > 0.f && Power < 1.f) { bLit = Rank <= Power; }  // mise sous tension : l'épine se remplit ; coupure : elle se vide
		else if (Power >= 1.f)
		{
			if (bStarting) { bLit = !bFlash && Rank <= StartClock / 1.15f; }
			else { bLit = FMath::Frac(LightPhase - Rank * 0.92f + 2.f) < Width; }
		}
		if (bLit != Piece.bShown)
		{
			Piece.bShown = bLit;
			PieceMeshes[i]->SetVisibility(bLit, false);
		}
	}
}

void UPFLocomotiveFxComponent::UpdateArcs()
{
	auto Switch = [](TArray<TObjectPtr<UFXSystemComponent>>& Arcs, bool& bOn, bool bWanted)
	{
		if (bOn == bWanted) { return; }
		bOn = bWanted;
		for (UFXSystemComponent* Arc : Arcs)
		{
			if (!Arc) { continue; }
			if (bOn) { Arc->Activate(true); }
			else { Arc->Deactivate(); }
		}
	};
	const bool bNear = Distance < 15000.f && bPowered;
	Switch(DriveArcs, bDriveArcs, bNear && ((StartClock > 0.75f && StartClock < 2.6f) || (Throttle > 0.15f && SpeedKmH > 100.f)));
	Switch(BrakeArcs, bBrakeArcs, bNear && bBraking && SpeedKmH > (bBrakeArcs ? 45.f : 60.f));
}

// ---------------------------------------------------------------- Sons
void UPFLocomotiveFxComponent::PlayOnce(int32 Index, float Gain, float PitchFactor)
{
	if (!bSounds || !Chassis) { return; }
	const FPFMachineSoundSetDef* Set = FPFSoundBank::FindSet(PFLoco::SoundSet);
	if (!Set || Index > Set->NumSounds || Distance > Set->Sounds[Index - 1].Range) { return; }
	const FVector Place = Chassis->GetComponentTransform().TransformPosition(Set->Sounds[Index - 1].Location);
	if (UAudioComponent* Voice = FPFSoundBank::PlayAt(GetWorld(), PFLoco::SoundSet, Index, Place, Gain, PitchFactor))
	{
		Voice->AttachToComponent(Chassis, FAttachmentTransformRules::KeepWorldTransform);      // le son part avec le train
	}
}

void UPFLocomotiveFxComponent::StopAllLoops(float FadeSeconds)
{
	for (int32 i = 0; i < Loops.Num(); ++i)
	{
		FPFSoundBank::Release(Loops[i], FadeSeconds);
		Loops[i] = nullptr;
		LoopLevel[i] = 0.f;
	}
}

void UPFLocomotiveFxComponent::MuteGameEngine(const AFGLocomotive* Locomotive)
{
	// Ralenti, moteur, bruit de moteur et vent du jeu sont sur un même composant ; rails, freins des roues et grincements sur deux autres.
	const AFGTrain* Train = Locomotive->GetTrain();
	UFGTrainSoundComponent* GameSounds = Train ? Train->FindComponentByClass<UFGTrainSoundComponent>() : nullptr;
	const FObjectPropertyBase* Prop = GameSounds ? FindFProperty<FObjectPropertyBase>(UFGTrainSoundComponent::StaticClass(), TEXT("mEnginesAkComponent")) : nullptr;
	UAkComponent* Engines = Prop ? Cast<UAkComponent>(Prop->GetObjectPropertyValue_InContainer(GameSounds)) : nullptr;
	if (!Engines) { return; }
	const bool bMute = PFLoco::OnlyMk2(Train);
	if (bMute || bGameMuted) { Engines->SetOutputBusVolume(bMute ? 0.f : 1.f); }
	bGameMuted = bMute;
}

void UPFLocomotiveFxComponent::UpdateSounds(float DeltaTime)
{
	const FPFMachineSoundSetDef* Set = bSounds ? FPFSoundBank::FindSet(PFLoco::SoundSet) : nullptr;
	if (!Set || !Chassis) { return; }

	// Effet Doppler et passage devant le joueur.
	const float Closing = LastRange < 1.e8f ? FMath::Clamp((LastRange - Distance) / DeltaTime, -7000.f, 7000.f) : 0.f;
	PassTimer -= DeltaTime;
	if (Closing > 2200.f && Distance < Closing * 0.55f && PassTimer <= 0.f && Distance < 5000.f && Distance > 400.f)
	{
		PassTimer = 6.f;
		PlayOnce(PFLoco::SndPass, 0.45f + 0.55f * SpeedRatio, 0.9f + 0.25f * SpeedRatio);
	}
	LastRange = Distance;
	const float Doppler = PFLoco::SoundOfAir / (PFLoco::SoundOfAir - Closing);

	if (!bWasMoving && bPowered)
	{
		DetailTimer -= DeltaTime;
		if (DetailTimer <= 0.f) { DetailTimer = FMath::FRandRange(6.f, 15.f); PlayOnce(PFLoco::SndDetail); }
	}

	const float Launch = StartClock < 1.2f ? 0.f : 1.f;           // la propulsion prend juste après la charge
	const float Wanted[PFLoco::NumLoops] = {
		Power * (1.f - 0.55f * PFLoco::Range(SpeedKmH, 10.f, 120.f)),
		Power * Launch * PFLoco::Smooth(SpeedKmH / 14.f) * (0.45f + 0.30f * SpeedRatio + 0.35f * Throttle) * (1.f - 0.5f * Braking),
		FMath::Pow(PFLoco::Range(SpeedKmH, 45.f, 235.f), 1.4f) * (1.f + 0.35f * PFLoco::Smooth(FlapOpen)),
		Power * PFLoco::Smooth(Braking * 1.6f) * PFLoco::Range(SpeedKmH, 6.f, 60.f) };
	const float Pitches[PFLoco::NumLoops] = {
		0.80f + 0.20f * Power + 0.10f * SpeedRatio,
		0.62f + 0.95f * SpeedRatio + 0.06f * Throttle,
		0.82f + 0.35f * SpeedRatio,
		0.55f + 0.95f * SpeedRatio };
	for (int32 i = 0; i < PFLoco::NumLoops; ++i)
	{
		const float Range = Set->Sounds[i].Range;
		const float Target = Distance < Range ? Wanted[i] : 0.f;
		LoopLevel[i] = FMath::FInterpConstantTo(LoopLevel[i], Target, DeltaTime, 1.3f);
		if (LoopLevel[i] <= 0.005f)
		{
			if (Loops[i]) { FPFSoundBank::Release(Loops[i], 0.2f); Loops[i] = nullptr; }
			continue;
		}
		if (!IsValid(Loops[i]))
		{
			const FVector Place = Chassis->GetComponentTransform().TransformPosition(Set->Sounds[i].Location);
			Loops[i] = FPFSoundBank::PlayAt(GetWorld(), PFLoco::SoundSet, i + 1, Place, LoopLevel[i], Pitches[i], FMath::FRandRange(0.f, 6.f));
			if (Loops[i]) { Loops[i]->AttachToComponent(Chassis, FAttachmentTransformRules::KeepWorldTransform); }
		}
		if (Loops[i])
		{
			Loops[i]->SetVolumeMultiplier(FMath::Max(0.001f, LoopLevel[i] * FPFSoundBank::GetVolume()));
			Loops[i]->SetPitchMultiplier(FMath::Clamp(Pitches[i] * Doppler, 0.4f, 2.f));
		}
	}
}

// ---------------------------------------------------------------- Image par image
void UPFLocomotiveFxComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const AFGLocomotive* Locomotive = Owner.Get();
	USkeletalMeshComponent* Mesh = Body.Get();
	const UFGLocomotiveMovementComponent* Move = Locomotive ? Locomotive->GetLocomotiveMovementComponent() : nullptr;
	if (!Move || !Mesh || !Chassis || Pieces.Num() == 0 || DeltaTime < 1.e-4f) { return; }
	Age += DeltaTime;

	const APlayerController* Player = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	Distance = Player && Player->PlayerCameraManager ? static_cast<float>(FVector::Dist(Player->PlayerCameraManager->GetCameraLocation(), Mesh->GetComponentLocation() + FVector(0.0, 0.0, 300.0))) : 1.e9f;

	SlowTimer += DeltaTime;
	if (SlowTimer >= 0.25f)
	{
		SlowTimer = 0.f;
		UpdateColors();
		if (bSounds) { MuteGameEngine(Locomotive); }
		if (!Mesh->bHiddenInGame) { Mesh->SetHiddenInGame(true, false); }
	}

	UpdateState(Locomotive, Move, DeltaTime);
	Wheels.Update(Mesh, DeltaTime, Distance < PFLoco::AnimDistance);
	if (Distance < PFLoco::AnimDistance)
	{
		if (Locomotive->IsDerailed()) { Pitch = Roll = Heave = PitchSpeed = 0.f; Chassis->SetRelativeTransform(BoneInMesh.Inverse()); }
		else { UpdateChassis(DeltaTime); }
		UpdatePieces(DeltaTime);
		UpdateLights(DeltaTime);
	}
	FlapOpen = FMath::FInterpTo(FlapOpen, bFlapsOut ? 1.f : 0.f, DeltaTime, 3.f);
	UpdateArcs();
	UpdateSounds(DeltaTime);
}

void UPFLocomotiveFxComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopAllLoops(EndPlayReason == EEndPlayReason::Destroyed ? 0.3f : 0.f);
	Super::EndPlay(EndPlayReason);
}
