#include "Thermal/PFHeatLibrary.h"
#include "Core/PFBalance.h"
#include "Buildables/FGBuildableFactory.h"
#include "Machines/PFBuildables.h"
#include "FGBuildableSubsystem.h"

FPFMachineHeat UPFHeatLibrary::GetMachineHeat(AFGBuildableFactory* Machine)
{
	const APFHeatSubsystem* Heat = APFHeatSubsystem::Get(Machine);
	return (Heat && Machine) ? Heat->GetHeat(Machine) : FPFMachineHeat();
}

float UPFHeatLibrary::GetMachineTemperature(AFGBuildableFactory* Machine)
{
	return GetMachineHeat(Machine).Temperature;
}

float UPFHeatLibrary::GetMachineHeatRatio(AFGBuildableFactory* Machine)
{
	const float T = GetMachineTemperature(Machine);
	return FMath::Clamp((T - PFBalance::AmbientTemp) / (PFBalance::ShutdownTemp - PFBalance::AmbientTemp), 0.f, 1.f);
}

FLinearColor UPFHeatLibrary::GetMachineHeatColor(AFGBuildableFactory* Machine)
{
	const float Ratio = GetMachineHeatRatio(Machine);
	const FLinearColor Cold(0.15f, 0.45f, 1.f);
	const FLinearColor Warm(1.f, 0.75f, 0.1f);
	const FLinearColor Hot(1.f, 0.1f, 0.05f);
	return Ratio < 0.5f ? FLinearColor::LerpUsingHSV(Cold, Warm, Ratio * 2.f) : FLinearColor::LerpUsingHSV(Warm, Hot, (Ratio - 0.5f) * 2.f);
}

bool UPFHeatLibrary::IsMachineOverheating(AFGBuildableFactory* Machine)
{
	return GetMachineHeat(Machine).SpeedMultiplier < 0.999f;
}

bool UPFHeatLibrary::IsCoolingDevice(AFGBuildableFactory* Device)
{
	return Device && (Device->IsA<APFRadiator>() || Device->IsA<APFFluidCooler>());
}

float UPFHeatLibrary::GetCoolingCapacity(AFGBuildableFactory* Device)
{
	// Sur un client, la valeur vient du serveur (le client ne sait pas si l'appareil tourne).
	const APFHeatSubsystem* Heat = Device ? APFHeatSubsystem::Get(Device) : nullptr;
	return Heat ? Heat->GetDisplayedCoolerCapacity(Device) : APFHeatSubsystem::GetCoolerCapacity(Device);
}

float UPFHeatLibrary::GetCoolingRadiusMeters(AFGBuildableFactory* Device)
{
	return 0.f;
}

TArray<AFGBuildableFactory*> UPFHeatLibrary::GetCooledMachines(AFGBuildableFactory* Device)
{
	TArray<AFGBuildableFactory*> Result;
	const APFHeatSubsystem* Heat = Device ? APFHeatSubsystem::Get(Device) : nullptr;
	const FPFThermalNetwork* Network = Heat ? Heat->GetNetworkOf(Device) : nullptr;
	if (!Network) { return Result; }
	for (const TWeakObjectPtr<AFGBuildableFactory>& Machine : Network->Machines)
	{
		if (Machine.IsValid()) { Result.Add(Machine.Get()); }
	}
	return Result;
}

float UPFHeatLibrary::GetCoolingPerMachine(AFGBuildableFactory* Device)
{
	const APFHeatSubsystem* Heat = Device ? APFHeatSubsystem::Get(Device) : nullptr;
	const FPFThermalNetwork* Network = Heat ? Heat->GetNetworkOf(Device) : nullptr;
	return (Network && Network->Machines.Num() > 0) ? Network->Flow / Network->Machines.Num() : 0.f;
}

bool UPFHeatLibrary::GetThermalNetwork(AActor* Building, float& HeatProduced, float& CoolingAvailable, float& HeatRemoved,
	int32& MachineCount, int32& CoolerCount, int32& CableCount)
{
	HeatProduced = CoolingAvailable = HeatRemoved = 0.f;
	MachineCount = CoolerCount = CableCount = 0;
	const APFHeatSubsystem* Heat = Building ? APFHeatSubsystem::Get(Building) : nullptr;
	const FPFThermalNetwork* Network = Heat ? Heat->GetNetworkOf(Building) : nullptr;
	if (!Network) { return false; }
	HeatProduced = Network->Demand;
	CoolingAvailable = Network->Supply;
	HeatRemoved = Network->Flow;
	MachineCount = Network->Machines.Num();
	CoolerCount = Network->Coolers.Num();
	CableCount = Network->CableCount;
	return true;
}

FText UPFHeatLibrary::GetMachineDisplayName(AFGBuildableFactory* Machine)
{
	return Machine ? Machine->mDisplayName : FText::GetEmpty();
}
