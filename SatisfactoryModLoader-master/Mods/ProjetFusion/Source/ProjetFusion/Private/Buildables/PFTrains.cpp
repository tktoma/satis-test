#include "Buildables/PFTrains.h"
#include "Buildables/PFLocoMk2.h"
#include "Buildables/PFWagonMk2.h"
#include "PFBalance.h"
#include "Buildables/FGBuildableRailroadStation.h"
#include "Buildables/FGBuildableTrainPlatform.h"
#include "Buildables/FGBuildableTrainPlatformCargo.h"
#include "Components/SkeletalMeshComponent.h"
#include "Curves/CurveFloat.h"
#include "Engine/World.h"
#include "FGFreightWagon.h"
#include "FGInventoryComponent.h"
#include "FGLocomotive.h"
#include "FGLocomotiveMovementComponent.h"
#include "FGRailroadVehicleMovementComponent.h"
#include "FGTrainPlatformConnection.h"
#include "World/PFPortFilterSubsystem.h"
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
