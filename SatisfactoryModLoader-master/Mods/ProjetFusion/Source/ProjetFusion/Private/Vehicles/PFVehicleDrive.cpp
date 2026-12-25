#include "Vehicles/PFVehicleDrive.h"
#include "Core/PFBalance.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Content/PFItems.h"
#include "Content/PFResearch.h"
#include "Engine/World.h"
#include "Equipment/PFPlayerBattery.h"
#include "FGCharacterPlayer.h"
#include "FGInventoryComponent.h"
#include "FGPlayerController.h"
#include "InputCoreTypes.h"
#include "Patching/NativeHookManager.h"
#include "Physics/Experimental/PhysScene_Chaos.h"
#include "Physics/PhysicsInterfaceCore.h"
#include "PhysicsEngine/BodyInstance.h"
#include "SimpleVehicle.h"
#include "UI/PFRemoteCallObject.h"
#include "UObject/UnrealType.h"
#include "Vehicles/PFVehicleTurbo.h"
#include "WheeledVehicles/FGWheeledVehicle.h"
#include "WheeledVehicles/FGWheeledVehicleIdentifier.h"
#include "WheeledVehicles/FGWheeledVehicleMovementComponent.h"

namespace PFVehicle
{
	/** Accès à la simulation du véhicule, protégée dans le composant d'Unreal. Jamais construit. */
	struct FSimulationAccess : public UChaosVehicleMovementComponent
	{
		static UChaosVehicleSimulation* Get(UChaosVehicleMovementComponent* Movement) { return (Movement->*(&FSimulationAccess::VehicleSimulationPT)).Get(); }
	};

	const FFloatProperty* FloatProp(const TCHAR* Name)
	{
		const FFloatProperty* Found = FindFProperty<FFloatProperty>(AFGWheeledVehicle::StaticClass(), Name);
		if (!Found) { UE_LOG(LogProjetFusion, Error, TEXT("[Véhicule] champ du jeu introuvable : %s"), Name); }
		return Found;
	}
	const FFloatProperty* FuelProp() { static const FFloatProperty* P = FloatProp(TEXT("mCurrentFuelAmount")); return P; }
	const FFloatProperty* ConsumptionProp() { static const FFloatProperty* P = FloatProp(TEXT("mManualFuelConsumption")); return P; }

	bool IsAutopilot(const AFGWheeledVehicle* Vehicle)
	{
		const AFGWheeledVehicleIdentifier* Identifier = Vehicle->GetVehicleIdentifier();
		return Identifier && Identifier->IsAutopilotEnabled();
	}

	/** Vitesse max d'origine (cm/s) : moteur au régime max sur le dernier rapport. */
	float BaseTopSpeed(const UFGWheeledVehicleMovementComponent* Movement)
	{
		const TArray<float>& Gears = Movement->TransmissionSetup.ForwardGearRatios;
		const UChaosVehicleWheel* Wheel = Movement->WheelSetups.Num() > 0 && Movement->WheelSetups[0].WheelClass ? Movement->WheelSetups[0].WheelClass->GetDefaultObject<UChaosVehicleWheel>() : nullptr;
		const float Ratio = Gears.Num() > 0 ? Gears.Last() * Movement->TransmissionSetup.FinalRatio : 0.f;
		return Wheel && Ratio > 0.f ? Movement->EngineSetup.MaxRPM * UE_TWO_PI / 60.f / Ratio * Wheel->WheelRadius : 0.f;
	}

	/**
	 * Vitesse max multipliée par Factor. Le pont est allongé d'autant, le couple augmenté d'autant (même poussée aux roues) et la traînée de l'air
	 * divisée par le carré : le véhicule garde ses rapports, son bruit et ses accélérations, sur une échelle de vitesse plus grande.
	 * Les réglages du composant ne sont jamais modifiés : un véhicule reconstruit par le jeu repart de l'origine, et Factor est remis ici.
	 */
	void ApplyFactor(AFGWheeledVehicle* Vehicle, float Factor)
	{
		UFGWheeledVehicleMovementComponent* Movement = Vehicle ? Vehicle->GetVehicleMovementComponent() : nullptr;
		UChaosVehicleSimulation* Simulation = Movement ? FSimulationAccess::Get(Movement) : nullptr;
		FBodyInstance* Body = Vehicle && Vehicle->GetMesh() ? Vehicle->GetMesh()->GetBodyInstance() : nullptr;
		if (!Simulation || !Simulation->PVehicle || !Body || Factor < 1.f) { return; }
		if (!Simulation->PVehicle->HasEngine() || !Simulation->PVehicle->HasTransmission()) { return; }
		const float Ratio = Movement->TransmissionSetup.FinalRatio / Factor;
		if (FMath::IsNearlyEqual(Simulation->PVehicle->GetTransmission()->Setup().FinalDriveRatio, Ratio, Ratio * 0.0005f)) { return; }
		const float Torque = Movement->EngineSetup.MaxTorque * Factor;
		const float Drag = Movement->DragCoefficient / FMath::Square(Factor);
		FPhysicsCommand::ExecuteWrite(Body->GetPhysicsActor(), [Simulation, Ratio, Torque, Drag](const FPhysicsActorHandle& Chassis)
		{
			Simulation->PVehicle->GetTransmission()->AccessSetup().FinalDriveRatio = Ratio;
			Simulation->PVehicle->GetEngine()->SetMaxTorque(Torque);
			Simulation->PVehicle->GetAerodynamics().SetDragCoefficient(Drag);
		});
	}
}

/**
 * Plantage du 26/12 (tktoma, 00:33, Explorer garé et joueur parti) : Unreal libère les suspensions d'un véhicule dont la physique est retirée ou
 * refaite, mais sa simulation en garde l'adresse. Un calcul de physique déjà lancé ou en attente les lisait alors dans de la mémoire rendue
 * (FSuspensionConstraintPhysicsProxy::UpdateTargetOnPhysicsThread). Avant de les libérer : finir le calcul en cours et vider cette liste. Un
 * calcul resté en attente saute alors les suspensions, et un véhicule refait reçoit les nouvelles.
 */
void PFVehicle::InstallHooks()
{
	UChaosWheeledVehicleMovementComponent* Sample = GetMutableDefault<UFGWheeledVehicleMovementComponent>();
	SUBSCRIBE_METHOD_VIRTUAL(UChaosWheeledVehicleMovementComponent::OnDestroyPhysicsState, Sample, [](auto& Scope, UChaosWheeledVehicleMovementComponent* Movement)
	{
		UChaosVehicleSimulation* Simulation = Movement ? FSimulationAccess::Get(Movement) : nullptr;
		if (!Simulation) { return; }
		UWorld* World = Movement->GetWorld();
		if (FPhysScene* Scene = World ? World->GetPhysicsScene() : nullptr) { Scene->WaitPhysScenes(); }
		TArray<FPhysicsConstraintHandle> NoConstraint;
		Simulation->UpdateConstraintHandles(NoConstraint);
	});
	UE_LOG(LogProjetFusion, Display, TEXT("[Véhicule] protection des suspensions posée"));
}

PFVehicle::FFuel PFVehicle::GetFuel(const AFGWheeledVehicle* Vehicle)
{
	FFuel Fuel;
	if (!Vehicle) { return Fuel; }
	FInventoryStack Stack;
	const UFGInventoryComponent* Tank = Vehicle->GetFuelInventory();
	if (Tank && Tank->GetSizeLinear() > 0 && Tank->GetStackFromIndex(0, Stack) && Stack.NumItems > 0)
	{
		Fuel.Next = Stack.Item.GetItemClass();
		Fuel.Count = Stack.NumItems;
	}
	Fuel.ChargeMJ = FuelProp() ? FMath::Max(0.f, FuelProp()->GetPropertyValue_InContainer(Vehicle)) : 0.f;
	const AFGWheeledVehicleIdentifier* Identifier = Vehicle->GetVehicleIdentifier();
	Fuel.Item = Fuel.ChargeMJ > 0.f && Identifier && Identifier->GetFuelTypeDescriptor() ? Identifier->GetFuelTypeDescriptor() : Fuel.Next;
	Fuel.CapacityMJ = Fuel.Item ? FMath::Max(UFGItemDescriptor::GetEnergyValue(Fuel.Item), Fuel.ChargeMJ) : Fuel.ChargeMJ;
	return Fuel;
}

bool PFVehicle::NeedsFuel(const AFGWheeledVehicle* Vehicle)
{
	static const FBoolProperty* Needs = FindFProperty<FBoolProperty>(AFGWheeledVehicle::StaticClass(), TEXT("mNeedsFuelToDrive"));
	return Vehicle && (!Needs || Needs->GetPropertyValue_InContainer(Vehicle));
}

bool PFVehicle::IsPhotonic(const AFGWheeledVehicle* Vehicle)
{
	if (!NeedsFuel(Vehicle)) { return false; }
	const TSubclassOf<UFGItemDescriptor> Item = GetFuel(Vehicle).Item;
	return Item && Item->IsChildOf(UPFDesc_BatteriePhotonique::StaticClass());
}

float PFVehicle::FullThrottleMW(const AFGWheeledVehicle* Vehicle, int32 Gear)
{
	const float Base = Vehicle ? Vehicle->GetClass()->GetDefaultObject<AFGWheeledVehicle>()->GetManualFuelConsumption() : 0.f;
	return Base * FMath::Square(1.f + PFBalance::VehicleGearShare * Gear);
}

float PFVehicle::GetThrottle(const AFGWheeledVehicle* Vehicle)
{
	const UFGWheeledVehicleMovementComponent* Movement = Vehicle ? Vehicle->GetVehicleMovementComponent() : nullptr;
	return Movement ? FMath::Abs(Movement->GetModifiedThrottleInput()) : 0.f;
}

// ================================================================ État du conducteur
AFGWheeledVehicle* APFPlayerBattery::GetDriven() const
{
	return Driven.Get();
}

void APFPlayerBattery::SetVehicleDrive(int32 NewGear, bool bTurbo)
{
	Gear = FMath::Clamp(NewGear, 0, PFResearch::GetVehicleGears(GetWorld()));
	bTurboAsked = bTurbo;
}

/** Touches du conducteur : Maj monte une vitesse, Ctrl en descend une, le clic droit tenu lance le turbo. Libres en véhicule dans le jeu. */
void APFPlayerBattery::ReadVehicleKeys()
{
	AFGPlayerController* Controller = Cast<AFGPlayerController>(Driven->GetController());
	if (!Controller) { return; }
	const int32 OldGear = Gear;
	const bool bOldAsked = bTurboAsked;
	const bool bUp = Controller->IsInputKeyDown(EKeys::LeftShift);
	const bool bDown = Controller->IsInputKeyDown(EKeys::LeftControl);
	if ((bUp || bDown) && !bGearKeyHeld) { Gear += bUp ? 1 : -1; }
	bGearKeyHeld = bUp || bDown;
	Gear = FMath::Clamp(Gear, 0, PFResearch::GetVehicleGears(GetWorld()));
	bTurboAsked = Controller->IsInputKeyDown(EKeys::RightMouseButton);
	if (HasAuthority() || (Gear == OldGear && bTurboAsked == bOldAsked)) { return; }
	if (UPFRemoteCallObject* Remote = Controller->GetRemoteCallObjectOfClass<UPFRemoteCallObject>()) { Remote->Server_SetVehicleDrive((uint8)Gear, bTurboAsked); }
}

/** Le conducteur descend : le véhicule reprend ses réglages d'origine. */
void APFPlayerBattery::ReleaseVehicle()
{
	AFGWheeledVehicle* Vehicle = Driven.Get();
	Driven.Reset();
	bTurboOn = false;
	bTurboAsked = false;
	bGearKeyHeld = false;
	DriveFactor = 1.f;
	if (!IsValid(Vehicle)) { return; }
	PFVehicle::ApplyFactor(Vehicle, 1.f);
	if (HasAuthority() && PFVehicle::ConsumptionProp()) { PFVehicle::ConsumptionProp()->SetPropertyValue_InContainer(Vehicle, PFVehicle::FullThrottleMW(Vehicle, 0)); }
	if (UPFVehicleTurboFx* Fx = Vehicle->FindComponentByClass<UPFVehicleTurboFx>()) { Fx->SetTurbo(false, false); }
}

void APFPlayerBattery::UpdateVehicle(float DeltaSeconds)
{
	AFGWheeledVehicle* Vehicle = IsValid(Character) ? Cast<AFGWheeledVehicle>(Character->GetDrivenVehicle()) : nullptr;
	if (!IsValid(Vehicle)) { Vehicle = nullptr; }
	if (Driven.Get() != Vehicle)
	{
		ReleaseVehicle();
		Driven = Vehicle;
		if (Vehicle)
		{
			Gear = FMath::Clamp((int32)VehicleGear, 0, PFResearch::GetVehicleGears(GetWorld()));
			const PFVehicle::FFuel Fuel = PFVehicle::GetFuel(Vehicle);
			UE_LOG(LogProjetFusion, Display, TEXT("[Véhicule] %s conduit : vitesse %d sur %d, max d'origine %.0f km/h, %s entamé : %.0f MJ, %d dans la case"), *Vehicle->GetName(), Gear,
				PFResearch::GetVehicleGears(GetWorld()), PFVehicle::BaseTopSpeed(Vehicle->GetVehicleMovementComponent()) * 0.036f, *GetNameSafe(Fuel.Item.Get()), Fuel.ChargeMJ, Fuel.Count);
		}
	}
	const bool bLocal = Vehicle && Vehicle->IsLocallyControlled();
	if (bLocal) { ReadVehicleKeys(); }

	// ---------------- Jauge du turbo : elle se recharge même à pied, donc descendre du véhicule ne sert à rien.
	if (HasAuthority() || bLocal)
	{
		if (!bTurboAsked) { bTurboSpent = false; }
		const bool bMay = Vehicle && bTurboAsked && !bTurboSpent && !PFVehicle::IsAutopilot(Vehicle) && PFVehicle::IsPhotonic(Vehicle);
		const bool bWas = bTurboOn;
		bTurboOn = bMay && TurboCharge > (bWas ? 0.f : PFBalance::VehicleTurboMinimum);
		TurboCharge = FMath::Clamp(TurboCharge + DeltaSeconds * (bTurboOn ? -1.f / PFBalance::VehicleTurboSeconds : 1.f / PFBalance::VehicleTurboRecharge), 0.f, 1.f);
		if (bTurboOn && TurboCharge <= 0.f) { bTurboOn = false; bTurboSpent = true; }
	}
	if (!Vehicle)
	{
		if (HasAuthority() && bVehicleTurbo) { bVehicleTurbo = false; ForceNetUpdate(); }
		return;
	}

	// ---------------- Hôte : dépense, et état envoyé aux autres joueurs.
	if (HasAuthority())
	{
		if (VehicleGear != Gear || bVehicleTurbo != bTurboOn)
		{
			VehicleGear = (uint8)Gear;
			bVehicleTurbo = bTurboOn;
			ForceNetUpdate();
		}
		if (const FFloatProperty* Consumption = PFVehicle::ConsumptionProp())
		{
			const float Wanted = PFVehicle::FullThrottleMW(Vehicle, Gear);
			if (!FMath::IsNearlyEqual(Consumption->GetPropertyValue_InContainer(Vehicle), Wanted, 0.01f)) { Consumption->SetPropertyValue_InContainer(Vehicle, Wanted); }
		}
		if (const FFloatProperty* Amount = bTurboOn ? PFVehicle::FuelProp() : nullptr)
		{
			Amount->SetPropertyValue_InContainer(Vehicle, FMath::Max(0.f, Amount->GetPropertyValue_InContainer(Vehicle) - PFBalance::VehicleTurboMW * DeltaSeconds));
		}
	}

	// ---------------- Conducteur : vitesse max et poussée. Le pilote automatique garde les réglages du jeu.
	if (bLocal)
	{
		const bool bManual = !PFVehicle::IsAutopilot(Vehicle) && !Vehicle->IsSimulated();
		const float Wanted = bManual ? 1.f + PFBalance::VehicleGearShare * Gear + (bTurboOn ? PFBalance::VehicleTurboShare : 0.f) : 1.f;
		DriveFactor = FMath::Max(1.f, FMath::FInterpConstantTo(DriveFactor, Wanted, DeltaSeconds, 1.2f));
		PFVehicle::ApplyFactor(Vehicle, DriveFactor);
		const UFGWheeledVehicleMovementComponent* Movement = Vehicle->GetVehicleMovementComponent();
		if (bManual && bTurboOn && Movement && !Movement->IsInAir())
		{
			const FVector Ahead = Vehicle->GetActorForwardVector();
			const float Speed = FVector::DotProduct(Vehicle->GetMesh()->GetPhysicsLinearVelocity(), Ahead);
			if (Speed < PFVehicle::BaseTopSpeed(Movement) * Wanted) { Vehicle->GetMesh()->AddForce(Ahead * PFBalance::VehicleTurboPush, NAME_None, true); }
		}
	}

	// ---------------- Effet, sur chaque écran.
	if (GetNetMode() == NM_DedicatedServer) { return; }
	const bool bPhotonic = PFVehicle::IsPhotonic(Vehicle);
	UPFVehicleTurboFx* Fx = Vehicle->FindComponentByClass<UPFVehicleTurboFx>();
	if (!Fx && bPhotonic)
	{
		Fx = NewObject<UPFVehicleTurboFx>(Vehicle, TEXT("PFVehicleTurboFx"));
		Fx->RegisterComponent();
	}
	if (Fx) { Fx->SetTurbo((bLocal || HasAuthority()) ? bTurboOn : bVehicleTurbo, bLocal); }
}
