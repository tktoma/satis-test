#include "Heat/PFHeatLibrary.h"
#include "PFBalance.h"
#include "Buildables/FGBuildableFactory.h"
#include "Buildables/PFBuildables.h"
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
	if (const APFRadiator* Radiator = Cast<APFRadiator>(Device)) { return Radiator->GetCoolingCapacity(); }
	if (const APFFluidCooler* Cooler = Cast<APFFluidCooler>(Device)) { return Cooler->GetCoolingCapacity(); }
	return 0.f;
}

float UPFHeatLibrary::GetCoolingRadiusMeters(AFGBuildableFactory* Device)
{
	if (Cast<APFRadiator>(Device)) { return PFBalance::RadiatorRadius / 100.f; }
	if (Cast<APFFluidCooler>(Device)) { return PFBalance::FluidCoolerRadius / 100.f; }
	return 0.f;
}

TArray<AFGBuildableFactory*> UPFHeatLibrary::GetCooledMachines(AFGBuildableFactory* Device)
{
	TArray<AFGBuildableFactory*> Result;
	const float Radius = GetCoolingRadiusMeters(Device) * 100.f;
	AFGBuildableSubsystem* Buildables = Device ? AFGBuildableSubsystem::Get(Device) : nullptr;
	if (!Buildables || Radius <= 0.f) { return Result; }

	TArray<AFGBuildableFactory*> All;
	Buildables->GetTypedBuildable<AFGBuildableFactory>(All);
	const float RadiusSq = Radius * Radius;
	for (AFGBuildableFactory* Factory : All)
	{
		if (APFHeatSubsystem::IsHeatedMachine(Factory) && FVector::DistSquared(Factory->GetActorLocation(), Device->GetActorLocation()) <= RadiusSq)
		{
			Result.Add(Factory);
		}
	}
	return Result;
}

float UPFHeatLibrary::GetCoolingPerMachine(AFGBuildableFactory* Device)
{
	const int32 Count = GetCooledMachines(Device).Num();
	return Count > 0 ? GetCoolingCapacity(Device) / Count : 0.f;
}

FText UPFHeatLibrary::GetMachineDisplayName(AFGBuildableFactory* Machine)
{
	return Machine ? Machine->mDisplayName : FText::GetEmpty();
}
