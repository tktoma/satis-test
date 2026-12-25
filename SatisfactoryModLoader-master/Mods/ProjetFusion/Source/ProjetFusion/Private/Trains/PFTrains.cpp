#include "Trains/PFTrains.h"
#include "Trains/PFLocoMk2.h"
#include "Trains/PFFluidTanks.h"
#include "Trains/PFWagonMk2.h"
#include "Core/PFBalance.h"
#include "Buildables/FGBuildableRailroadStation.h"
#include "Buildables/FGBuildableTrainPlatform.h"
#include "Buildables/FGBuildableTrainPlatformCargo.h"
#include "Components/SkeletalMeshComponent.h"
#include "Content/PFContentBase.h"
#include "Curves/CurveFloat.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Engine/World.h"
#include "FGFreightWagon.h"
#include "FGInventoryComponent.h"
#include "FGLocomotive.h"
#include "FGLocomotiveMovementComponent.h"
#include "FGRailroadVehicleMovementComponent.h"
#include "FGRailroadVehicle.h"
#include "FGTrain.h"
#include "FGTrainPlatformConnection.h"
#include "Trains/PFPortFilterSubsystem.h"
#include "Patching/NativeHookManager.h"
#include "UObject/UnrealType.h"

const TCHAR* const FPFTrains::LocomotiveClassPath = TEXT("/ProjetFusion/Buildings/LocomotiveMk2/BP_LocomotiveMk2.BP_LocomotiveMk2_C");
const TCHAR* const FPFTrains::WagonClassPath = TEXT("/ProjetFusion/Buildings/WagonMk2/BP_WagonMk2.BP_WagonMk2_C");

namespace
{
	constexpr int32 MaxPlatforms = 64;                         // quais suivis de chaque côté pour trouver la gare

	/** Accès aux réglages protégés du mouvement des trains. Jamais instanciée. */
	struct FPFRailAccess : public UFGRailroadVehicleMovementComponent
	{
		static float& MaxVelocity(UFGRailroadVehicleMovementComponent* Move) { return Move->*(&FPFRailAccess::mMaxVelocity); }
		static float& MaxPayload(UFGRailroadVehicleMovementComponent* Move) { return Move->*(&FPFRailAccess::mMaxPayloadMass); }
		static float& AirBraking(UFGRailroadVehicleMovementComponent* Move) { return Move->*(&FPFRailAccess::mMaxAirBrakingEffort); }
	};
	struct FPFLocoAccess : public UFGLocomotiveMovementComponent
	{
		static FRuntimeFloatCurve& Traction(UFGLocomotiveMovementComponent* Move) { return Move->*(&FPFLocoAccess::mTractiveEffortCurve); }
		static FRuntimeFloatCurve& Braking(UFGLocomotiveMovementComponent* Move) { return Move->*(&FPFLocoAccess::mDynamicBrakingEffortCurve); }
		static float& TractiveForce(UFGLocomotiveMovementComponent* Move) { return Move->*(&FPFLocoAccess::mTractiveForce); }
		static float& TargetEffort(UFGLocomotiveMovementComponent* Move) { return Move->*(&FPFLocoAccess::mTargetTractiveEffort); }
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

	/** Vitesse où une locomotive n'a plus de traction (fin de sa courbe) : environ 120 km/h pour celle du jeu, 240 pour la Mk2. */
	float TopSpeedKmH(UFGLocomotiveMovementComponent* Move)
	{
		const FRichCurve* Curve = FPFLocoAccess::Traction(Move).GetRichCurveConst();
		return Curve && Curve->GetNumKeys() > 0 ? Curve->GetLastKey().Time : PFBalance::TrainMk2MaxSpeedKmH;
	}

	/**
	 * Train mélangé (25/12, choix de tktoma) : parmi les locomotives tournées dans le sens de la marche, la plus rapide donne la vitesse.
	 * Le jeu additionne la traction de toutes les locomotives, dans les deux sens : une Mk2 en queue poussait donc tout le train à 240 km/h.
	 * Appelé pour chaque Mk2, juste après le calcul de sa traction.
	 */
	void LimitToLeader(UFGLocomotiveMovementComponent* Move)
	{
		const AFGLocomotive* Owner = Cast<AFGLocomotive>(Move->GetOwner());
		AFGTrain* Train = Owner && FPFTrains::IsLocomotiveMk2(Owner) ? Owner->GetTrain() : nullptr;
		if (!Train) { return; }

		// Sens de la marche ; à l'arrêt, celui que demande la locomotive qui conduit.
		float Direction = Move->GetForwardSpeed();
		if (FMath::Abs(Direction) < 50.f)
		{
			const AFGLocomotive* Master = Train->GetMultipleUnitMaster();
			const UFGLocomotiveMovementComponent* Lead = Master ? Master->GetLocomotiveMovementComponent() : nullptr;
			Direction = Lead ? static_cast<float>(Lead->GetReverser()) * Lead->GetOrientation() : 0.f;
			if (Direction == 0.f) { return; }
		}

		// Vitesse de traction et vitesse permise en pilote automatique : [0] locomotives dans le bon sens, [1] toutes.
		float Top[2] = { 0.f, 0.f };
		float Allowed[2] = { 0.f, 0.f };
		float Cars = TNumericLimits<float>::Max();
		bool bMixed = false;
		const AFGRailroadVehicle* Vehicle = Train->GetFirstVehicle();
		const AFGRailroadVehicle* Previous = nullptr;
		for (int32 Step = 0; Vehicle && Step < 200; ++Step)
		{
			if (UFGLocomotiveMovementComponent* Other = Cast<UFGLocomotiveMovementComponent>(Vehicle->GetRailroadVehicleMovementComponent()))
			{
				bMixed |= !FPFTrains::IsLocomotiveMk2(Vehicle);
				const float Speed = TopSpeedKmH(Other);
				const float Max = Other->GetMaxForwardSpeed();
				for (int32 Group = Other->GetOrientation() * Direction > 0.f ? 0 : 1; Group < 2; ++Group)
				{
					Top[Group] = FMath::Max(Top[Group], Speed);
					Allowed[Group] = FMath::Max(Allowed[Group], Max);
				}
			}
			else if (const UFGRailroadVehicleMovementComponent* Car = Vehicle->GetRailroadVehicleMovementComponent())
			{
				Cars = FMath::Min(Cars, Car->GetMaxForwardSpeed());
			}
			const AFGRailroadVehicle* Front = Vehicle->GetCoupledVehicleAt(ERailroadVehicleCoupler::RVC_FRONT);
			const AFGRailroadVehicle* Back = Vehicle->GetCoupledVehicleAt(ERailroadVehicleCoupler::RVC_BACK);
			const AFGRailroadVehicle* Next = Front && Front != Previous ? Front : (Back != Previous ? Back : nullptr);
			Previous = Vehicle;
			Vehicle = Next;
		}
		if (!bMixed) { return; }
		const int32 Use = Top[0] > 0.f ? 0 : 1;            // aucune dans le bon sens (marche arrière) : la plus rapide, comme avant

		// Traction de cette Mk2 : elle s'efface dans les 10 derniers km/h.
		const float Factor = FMath::Clamp((Top[Use] - FMath::Abs(Move->GetForwardSpeed()) * 0.036f) / 10.f, 0.f, 1.f);
		if (Factor < 1.f && Top[Use] < TopSpeedKmH(Move) - 1.f)
		{
			FPFLocoAccess::TractiveForce(Move) *= Factor;
			FPFLocoAccess::TargetEffort(Move) *= Factor;
		}

		// Pilote automatique : le jeu prend le véhicule le plus lent du train, sans regarder le sens.
		const float Wanted = FMath::Min(Allowed[Use], Cars);
		FTrainConsist& Consist = Train->mConsistData;
		if (Wanted > 1.f && Consist.MaxSpeed > 1.f && !FMath::IsNearlyEqual(Consist.MaxSpeed, Wanted, 1.f))
		{
			Consist.MaxBrakeDistance *= FMath::Square(Wanted / Consist.MaxSpeed);
			Consist.MaxSpeed = Wanted;
		}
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
		UFGLocomotiveMovementComponent* MoveSample = GetMutableDefault<UFGLocomotiveMovementComponent>();
		SUBSCRIBE_METHOD_VIRTUAL_AFTER(UFGLocomotiveMovementComponent::TickTractionAndFriction, MoveSample,
			[](UFGLocomotiveMovementComponent* Self, float DeltaTime) { LimitToLeader(Self); });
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
				if (FPFTrains::IsWagonMk2(Self)) { FPFTrains::ApplyWagon(Self); }
				if (UFGRailroadVehicleMovementComponent* Move = Self->GetRailroadVehicleMovementComponent())
				{
					float& MaxVelocity = FPFRailAccess::MaxVelocity(Move);
					MaxVelocity = FMath::Max(MaxVelocity, PFBalance::TrainMk2MaxSpeedKmH);
				}
			});
		SUBSCRIBE_METHOD_VIRTUAL_AFTER(FPFWagonHook::BeginPlay, Sample,
			[](AFGFreightWagon* Self)
			{
				if (FPFTrains::IsWagonMk2(Self)) { UPFWagonFxComponent::AttachTo(Self); }
			});
	}
};

struct FPFPlatformHook : public AFGBuildableTrainPlatformCargo
{
	static void Install()
	{
		AFGBuildableTrainPlatformCargo* Sample = GetMutableDefault<AFGBuildableTrainPlatformCargo>();
		// Quais Mk2 : stock doublé. Un quai déjà posé garde ce qu'il contient, on ajoute seulement les emplacements qui manquent.
		SUBSCRIBE_METHOD_VIRTUAL(FPFPlatformHook::BeginPlay, Sample,
			[](auto& Scope, AFGBuildableTrainPlatformCargo* Self) { FPFTrains::ApplyPlatform(Self); });
		SUBSCRIBE_METHOD_VIRTUAL_AFTER(FPFPlatformHook::BeginPlay, Sample,
			[](AFGBuildableTrainPlatformCargo* Self)
			{
				UFGInventoryComponent* Stock = Self->HasAuthority() && Self->GetClass()->GetName().Contains(TEXT("QuaiFretMk2")) ? Self->GetInventory() : nullptr;
				if (Stock && Stock->GetSizeLinear() > 0 && Stock->GetSizeLinear() < PFBalance::PlatformMk2Slots) { Stock->Resize(PFBalance::PlatformMk2Slots); }
			});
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
	UPFLocomotiveFxComponent::InstallHologramHook();
	APFPortFilterSubsystem::InstallHooks();
	FPFFluidTanks::InstallHooks();
	UE_LOG(LogProjetFusion, Display, TEXT("Projet Fusion : train Mk2 installé (%.0f km/h)"), PFBalance::TrainMk2MaxSpeedKmH);
}

bool FPFTrains::IsStationMk2(const AActor* Actor)
{
	return Actor && Actor->GetClass()->GetName().Contains(TEXT("GareMk2"));
}

bool FPFTrains::IsLocomotiveMk2(const AActor* Actor)
{
	return Actor && Actor->GetClass()->GetName().Contains(TEXT("LocomotiveMk2"));
}

bool FPFTrains::IsWagonMk2(const AActor* Actor)
{
	return Actor && Actor->GetClass()->GetName().Contains(TEXT("WagonMk2"));
}

void FPFTrains::ApplyWagon(AFGFreightWagon* Wagon)
{
	if (!Wagon) { return; }
	static const FIntProperty* Slots = FindFProperty<FIntProperty>(AFGFreightWagon::StaticClass(), TEXT("mInventorySize"));
	static const FIntProperty* Fluid = FindFProperty<FIntProperty>(AFGFreightWagon::StaticClass(), TEXT("mFluidStackSizeMultiplier"));
	if (!Slots || !Fluid)
	{
		UE_LOG(LogProjetFusion, Error, TEXT("[Train Mk2] réglages d'inventaire du wagon introuvables : le wagon Mk2 garde l'inventaire du jeu"));
		return;
	}
	Slots->SetPropertyValue_InContainer(Wagon, PFBalance::WagonMk2Slots);
	Fluid->SetPropertyValue_InContainer(Wagon, PFBalance::WagonMk2FluidMultiplier);
	if (UFGRailroadVehicleMovementComponent* Move = Wagon->GetRailroadVehicleMovementComponent()) { FPFRailAccess::MaxPayload(Move) = PFBalance::WagonMk2MaxPayloadKg; }
}

void FPFTrains::ApplyPlatform(AFGBuildableTrainPlatformCargo* Platform)
{
	if (!Platform) { return; }
	const FString Name = Platform->GetClass()->GetName();
	if (Name.Contains(TEXT("QuaiFretMk2")))
	{
		static const FInt8Property* Width = FindFProperty<FInt8Property>(AFGBuildableTrainPlatformCargo::StaticClass(), TEXT("mStorageSizeX"));
		static const FInt8Property* Height = FindFProperty<FInt8Property>(AFGBuildableTrainPlatformCargo::StaticClass(), TEXT("mStorageSizeY"));
		if (!Width || !Height) { return; }
		Width->SetPropertyValue_InContainer(Platform, 8);
		Height->SetPropertyValue_InContainer(Platform, static_cast<int8>(PFBalance::PlatformMk2Slots / 8));
	}
	else if (Name.Contains(TEXT("QuaiFluideMk2")))
	{
		static const FIntProperty* Fluid = FindFProperty<FIntProperty>(AFGBuildableTrainPlatformCargo::StaticClass(), TEXT("mFluidStackSizeMultiplier"));
		if (Fluid) { Fluid->SetPropertyValue_InContainer(Platform, PFBalance::PlatformMk2FluidMultiplier); }
	}
}

void FPFTrains::ApplyFeet()
{
	static const TCHAR* const Models[3][2] = {
		{ TEXT("/ProjetFusion/Buildings/GareMk2/mesh/SM_GareMk2.SM_GareMk2"), TEXT("/Game/FactoryGame/Buildable/Factory/Train/Station/Mesh/SM_Trainstation_01.SM_Trainstation_01") },
		{ TEXT("/ProjetFusion/Buildings/QuaiFretMk2/mesh/SM_QuaiFretMk2.SM_QuaiFretMk2"), TEXT("/Game/FactoryGame/Buildable/Factory/Train/Station/Mesh/SM_DockingPlatform_01.SM_DockingPlatform_01") },
		{ TEXT("/ProjetFusion/Buildings/QuaiFluideMk2/mesh/SM_QuaiFluideMk2.SM_QuaiFluideMk2"), TEXT("/Game/FactoryGame/Buildable/Factory/Train/Station/Mesh/SM_DockingPlatform_02.SM_DockingPlatform_02") },
	};
	for (const TCHAR* const (&Pair)[2] : Models)
	{
		UStaticMesh* Ours = LoadObject<UStaticMesh>(nullptr, Pair[0], nullptr, LOAD_NoWarn | LOAD_Quiet);
		const UStaticMesh* Game = LoadObject<UStaticMesh>(nullptr, Pair[1], nullptr, LOAD_NoWarn | LOAD_Quiet);
		int32 Feet = 0;
		for (int32 Index = 1; Ours && Game && Index <= 12; ++Index)
		{
			const FName FootName(*FString::Printf(TEXT("foot_%02d"), Index));
			if (Ours->FindSocket(FootName)) { ++Feet; continue; }
			const UStaticMeshSocket* Source = Game->FindSocket(FootName);
			if (!Source) { continue; }
			UStaticMeshSocket* Foot = NewObject<UStaticMeshSocket>(Ours);
			Foot->SocketName = FootName;
			Foot->RelativeLocation = Source->RelativeLocation;
			Foot->RelativeRotation = Source->RelativeRotation;
			Foot->RelativeScale = Source->RelativeScale;
			Ours->AddSocket(Foot);
			++Feet;
		}
		PFKeepAlive(Ours);     // déchargé puis rechargé, le modèle perdrait ses pieds
		UE_LOG(LogProjetFusion, Display, TEXT("[Train Mk2] %s : %d pieds sur 12"), Ours ? *Ours->GetName() : Pair[0], Feet);
	}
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
